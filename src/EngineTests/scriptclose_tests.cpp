// What a script leaves with the game is let go while the script closes (src/ui/scriptclose.h). Small scripts run in the real
// UiEngine, which here has no window and draws nothing.
//
// Before December 24, 2026, listeners on an event of the game stayed on it after the script was gone. The first test then counted
// too many hits, and the second could find a fault: a function that is let go after its Lua state is closed.
#include "surfaceengine.h"

#include <soundengine.h>
#include <ui.h>
#include <items.hpp>
#include <doubleclick.h>
#include <FileLoader.h>
#include "doctest/doctest.h"

#include <windows.h>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

// The sound that a script gets for any file, see "Sounds of scripts"
static TRef<ISoundTemplate> g_ptemplateSound;

namespace SoundEngine {
    HRESULT CreateWaveFileSoundTemplate(TRef<ISoundTemplate>& ptemplate, const ZString&)
    {
        ptemplate = g_ptemplateSound;
        return S_OK;
    }
}

namespace {
    // One script, in a file of its own because Lua reads it from there
    class ScriptLoader : public IFileLoader {
    private:
        std::string m_strFile;

    public:
        ScriptLoader()
        {
            char szFolder[MAX_PATH] = {}, szFile[MAX_PATH] = {};
            GetTempPathA(MAX_PATH, szFolder);
            GetTempFileNameA(szFolder, "hrs", 0, szFile);
            m_strFile = szFile;
        }
        ~ScriptLoader() { DeleteFileA(m_strFile.c_str()); }

        void SetScript(const std::string& strScript) { std::ofstream(m_strFile, std::ios::trunc) << strScript; }

        bool        HasFile(const ZString& path) override { return path == ZString("test.lua"); }
        ZString     FindFilePath(const ZString& path) override { return HasFile(path) ? ZString(m_strFile.c_str()) : ZString(); }
        ZString     GetFilePath(const ZString& path) override { return FindFilePath(path); }
        TRef<ZFile> GetFile(const ZString&) override { return nullptr; }
    };

    int g_cFaults = 0;

    // Also sees the faults that Release catches itself
    LONG CALLBACK CountFault(EXCEPTION_POINTERS* pinfo)
    {
        if (pinfo->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
            ++g_cFaults;
        return EXCEPTION_CONTINUE_SEARCH;
    }

    // The game's side: an event, a list, and a value of the script that it keeps
    class Game {
    private:
        std::shared_ptr<ScriptLoader>   m_ploader = std::make_shared<ScriptLoader>();
        void*                           m_phandler;

    public:
        TRef<EventSourceImpl>   ppage = new EventSourceImpl();
        TRef<ContainerList>     plines = new ContainerList({});
        std::shared_ptr<TRef<Number>> ppkept = std::make_shared<TRef<Number>>();
        std::shared_ptr<int>    pcHits = std::make_shared<int>(0);
        TRef<UiEngine>          pui;

        Game(ISoundEngine* psoundEngine = nullptr)
        {
            g_cFaults = 0;
            m_phandler = AddVectoredExceptionHandler(1, CountFault);
            UiEngine::SetGlobalFileLoader(m_ploader);
            pui = UiEngine::Create(nullptr, new SurfaceEngine(), psoundEngine, [](std::string) {});
            for (const char* szText : { "one", "two" })
                plines->InsertAtEnd(new UiObjectContainer({ { "Text", StringExposer::CreateStatic(szText) } }));
        }
        ~Game()
        {
            RemoveVectoredExceptionHandler(m_phandler);
            UiEngine::SetGlobalFileLoader(nullptr);
        }

        TRef<Image> Load(const std::string& strScript)
        {
            m_ploader->SetScript(strScript + "\nreturn Image.Extent(Point.Create(10, 10), Color.Create(1, 1, 1))\n");

            const std::shared_ptr<int> pcHitsHere = pcHits;
            const std::shared_ptr<TRef<Number>> ppkeptHere = ppkept;
            std::map<std::string, std::shared_ptr<Exposer>> map;
            map["Page"] = TypeExposer<TRef<IEventSource>>::Create((IEventSource*)(EventSourceImpl*)ppage);
            map["Lines"] = TypeExposer<TRef<ContainerList>>::Create(plines);
            typedef std::function<void(sol::this_state, TRef<Number>)> KeepFunction;
            map["Keep"] = TypeExposer<KeepFunction>::Create(KeepFunction([ppkeptHere](sol::this_state state, TRef<Number> pnumber) {
                *ppkeptHere = pnumber;
                AtScriptClose(state, [ppkeptHere, pnumber]() {
                    if ((Number*)*ppkeptHere == (Number*)pnumber)
                        *ppkeptHere = nullptr;
                });
            }));

            TRef<Image> pimage = pui->LoadImageFromLua(UiScreenConfiguration::Create("test.lua", {
                { "hit", [pcHitsHere]() { ++*pcHitsHere; return true; } },
            }, map));
            pimage->Update();
            return pimage;
        }

        bool  HasKept() const { return (Number*)*ppkept != nullptr; }
        float GetKept() const { (*ppkept)->Update(); return (*ppkept)->GetValue(); }
    };

    const char* const c_szHit = "Event.OnEvent(Screen.GetExternalEventSink('hit'), Screen.Get('Page'))\n";

    // As the chat does it: the listener holds a value that comes from a list made by functions of the script.
    const char* const c_szPosition =
        "local lines = List.Map(Screen.Get('Lines'), function (line) return line:GetString('Text') end)\n"
        "local position = Number.CreateEventSink(0)\n"
        "Event.OnEvent(position, Screen.Get('Page'), function () return Number.Create(0) + position + List.Count(lines) end)\n"
        "Screen.Get('Keep')(Number.Create(0) + position)\n";
}

TEST_SUITE("Closing a script")
{
    TEST_CASE("An event of the game reaches a script once, and no longer when the script is gone")
    {
        Game game;
        TRef<Image> pimage = game.Load(c_szHit);
        REQUIRE_FALSE(pimage->GetBounds().GetRect().IsEmpty()); // or the script failed
        game.ppage->Trigger();
        CHECK(*game.pcHits == 1);

        // a change of colors loads all scripts again
        game.pui->TriggerReload();
        game.ppage->Trigger();
        CHECK(*game.pcHits == 2);
        game.pui->TriggerReload();
        game.pui->TriggerReload();
        game.ppage->Trigger();
        CHECK(*game.pcHits == 3);

        pimage = nullptr;
        game.ppage->Trigger();
        CHECK(*game.pcHits == 3);
        CHECK(g_cFaults == 0);
    }

    TEST_CASE("A script that closes before the game's event and values leaves nothing behind")
    {
        for (int cReloads = 0; cReloads < 3; ++cReloads) {
            Game game;
            TRef<Image> pimage = game.Load(c_szPosition);
            REQUIRE(game.HasKept());    // or the script failed
            CHECK(game.GetKept() == 0);
            game.ppage->Trigger();
            CHECK(game.GetKept() == 2);

            // the old script closes after the new one gave its value, which has to stay
            for (int i = 0; i < cReloads; ++i) {
                game.pui->TriggerReload();
                pimage->Update();
                REQUIRE(game.HasKept());
                CHECK(game.GetKept() == 0);
                game.ppage->Trigger();
                CHECK(game.GetKept() == 2);
            }

            pimage = nullptr;
            CHECK_FALSE(game.HasKept());
            game.plines->InsertAtEnd(new UiObjectContainer({ { "Text", StringExposer::CreateStatic("three") } }));
            game.ppage->Trigger();
            game.ppage = nullptr;
            CHECK(g_cFaults == 0);
        }
    }

    TEST_CASE("A script that fails halfway leaves nothing behind")
    {
        Game game;
        TRef<Image> pimage = game.Load(std::string(c_szHit) + c_szPosition + "error('on purpose')\n");
        CHECK(pimage->GetBounds().GetRect().IsEmpty());
        CHECK_FALSE(game.HasKept());
        game.ppage->Trigger();
        CHECK(*game.pcHits == 0);
        CHECK(g_cFaults == 0);
    }
}

namespace {
    // A sound that writes down how loud it was made
    class Sound : public ISoundInstance, public ISoundTweakable {
    private:
        std::shared_ptr<std::vector<float>> m_pgains;

    public:
        Sound(const std::shared_ptr<std::vector<float>>& pgains) : m_pgains(pgains) {}

        HRESULT                 Stop(bool) override { return S_OK; }
        HRESULT                 IsPlaying() override { return S_FALSE; }
        IEventSource*           GetFinishEventSource() override { return nullptr; }
        TRef<ISoundTweakable>   GetISoundTweakable() override { return this; }
        TRef<ISoundTweakable3D> GetISoundTweakable3D() override { return nullptr; }
        HRESULT                 SetGain(float fGain) override { m_pgains->push_back(fGain); return S_OK; }
        HRESULT                 SetPitch(float) override { return S_OK; }
        HRESULT                 SetPriority(float) override { return S_OK; }
    };

    class SoundTemplate : public ISoundTemplate {
    public:
        std::shared_ptr<std::vector<float>> pgains = std::make_shared<std::vector<float>>();
        bool                                bFails = false;

        HRESULT CreateSound(TRef<ISoundInstance>& psound, ISoundBufferSource*, ISoundPositionSource*) override
        {
            if (bFails)
                return E_FAIL;
            psound = new Sound(pgains);
            return S_OK;
        }
    };

    class SilentSoundEngine : public ISoundEngine {
    public:
        HRESULT             Update() override { return S_OK; }
        ISoundBufferSource* GetBufferSource() override { return nullptr; }
        HRESULT             GetNumPlayingVirtualBuffers(int& c) override { c = 0; return S_OK; }
        HRESULT             SetQuality(Quality) override { return S_OK; }
        HRESULT             EnableHardware(bool) override { return S_OK; }
        HRESULT             SetListener(ISoundListener*) override { return S_OK; }
        HRESULT             SetDistanceFactor(float) override { return S_OK; }
        HRESULT             SetRolloffFactor(float) override { return S_OK; }
        HRESULT             SetDopplerFactor(float) override { return S_OK; }
    };
}

TEST_SUITE("Sounds of scripts")
{
    // Before December 24, 2026, the buttons of the new menus were always at the loudest.
    TEST_CASE("They have the player's level for sound effects, also right after a change")
    {
        TRef<SoundTemplate> ptemplate = new SoundTemplate();
        g_ptemplateSound = ptemplate;
        {
            TRef<ISoundEngine> psoundEngine = new SilentSoundEngine();
            Game game(psoundEngine);
            TRef<ModifiableNumber> pnumGain = new ModifiableNumber(-27.0f);
            UiEngine::SetSoundGain(pnumGain);
            TRef<Image> pimage = game.Load("Event.OnEvent(Screen.CreatePlaySoundSink('test.lua'), Screen.Get('Page'))\n");
            REQUIRE_FALSE(pimage->GetBounds().GetRect().IsEmpty()); // or the script failed

            game.ppage->Trigger();
            pnumGain->SetValue(-40.0f);
            game.ppage->Trigger();
            UiEngine::SetSoundGain(nullptr);
            game.ppage->Trigger();
            CHECK(*ptemplate->pgains == std::vector<float>{ -27.0f, -40.0f, 0.0f });

            // a sound that can't be made is left out
            ptemplate->bFails = true;
            game.ppage->Trigger();
            CHECK(ptemplate->pgains->size() == 3);
            CHECK(g_cFaults == 0);
        }
        g_ptemplateSound = nullptr;
    }
}

TEST_SUITE("Double click")
{
    TEST_CASE("A hand that moves a little between two presses still makes one")
    {
        CHECK_FALSE(IsAwayFromClick(0, 0));     // Windows can report a move without one
        CHECK_FALSE(IsAwayFromClick(1, -1));
        CHECK_FALSE(IsAwayFromClick(-6, 6));
        CHECK(IsAwayFromClick(7, 0));
        CHECK(IsAwayFromClick(-7, 0));
        CHECK(IsAwayFromClick(0, 7));
        CHECK(IsAwayFromClick(0, -7));
    }

    // What a row of a list hears: the double click comes before the second click, so the game can tell them apart.
    TEST_CASE("A row hears its double click before the second click")
    {
        class Mouse : public IInputProvider {
        public:
            bool bDouble = false;
            void SetCursorPos(const Point&) override {}
            bool IsDoubleClick() override { return bDouble; }
            ITimerEventSource* GetTimer() override { return nullptr; }
            IKeyboardInput* GetFocus() override { return nullptr; }
            bool IsFocus(IKeyboardInput*) override { return false; }
            void SetFocus(IKeyboardInput*) override {}
            void RemoveFocus(IKeyboardInput*) override {}
            void ShowCursor(bool) override {}
        } mouse;
        TRef<MouseEventImage> prow = new MouseEventImage(Image::GetEmpty());
        std::string strHeard;
        TRef<IEventSink> pclick = new CallbackSink([&strHeard]() { strHeard += "click "; return true; });
        TRef<IEventSink> pdouble = new CallbackSink([&strHeard]() { strHeard += "double "; return true; });
        TRef<IEventSource> psourceClick = prow->GetEventSource("mouse.left.click");
        TRef<IEventSource> psourceDouble = prow->GetEventSource("mouse.left.doubleclick");
        psourceClick->AddSink(pclick);
        psourceDouble->AddSink(pdouble);
        for (bool bSecond : { false, true }) {
            mouse.bDouble = bSecond;
            prow->Button(&mouse, Point(5, 5), 0, false, true, true);
            prow->Button(&mouse, Point(5, 5), 0, true, true, false);
        }
        CHECK(strHeard == "click double click ");
    }
}
