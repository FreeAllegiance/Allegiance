// Scripts of the new screens, run with made-up values in the real UiEngine and without a window: the windows that open from the newer home
// screen, and where the flying screen's panels say that a training mission points at them. A script that asks for something that isn't
// there fails here instead of showing the old window in the game.
//
// The fonts of the scripts keep their textures until the end, and the tests run in the order of the files' names. So only other tests of
// scripts may come after this one: those of the texture calls need places that are free.
//
// With HELIUM_PICTURES_OUT set to a folder the windows are saved there, one .png for each and size, to look at.
#include "surfaceengine.h"
#include "d3dxpictures.h"
#include "enginedevice.h"
#include "picturecontext.h"

#include <set>
#include <ui.h>
#include <FileLoader.h>
#include "hudpartmouse.h"
#include "hudplaces.h"
#include "livebaserules.h"
#include "shipviews.h"
#include "trainingpointers.h"
#include "twoplaces.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {
    typedef std::map<std::string, std::shared_ptr<Exposer>> Values;
    typedef std::map<std::string, std::function<bool()>>    Actions;

    std::string GetVariable(const char* szName)
    {
        char sz[MAX_PATH] = {};
        GetEnvironmentVariableA(szName, sz, MAX_PATH);
        return sz;
    }

    // The game's scripts: HELIUM_ARTWORK, or the folder Artwork beside this repository
    std::string FindScripts()
    {
        const std::string named = GetVariable("HELIUM_ARTWORK");
        if (!named.empty())
            return named;
        char sz[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, sz, MAX_PATH);
        std::string folder = sz;
        for (int i = 0; i < 5; i++)     // objsv143, FZRetail, EngineTests, the .exe, and the repository itself
            folder = folder.substr(0, folder.find_last_of('\\'));
        return folder + "\\Artwork";
    }

    class ScriptLoader : public IFileLoader {
    public:
        bool        HasFile(const ZString& path) override { return !FindFilePath(path).IsEmpty(); }
        ZString     GetFilePath(const ZString& path) override { return FindFilePath(path); }
        TRef<ZFile> GetFile(const ZString&) override { return nullptr; }
        ZString     FindFilePath(const ZString& path) override
        {
            const std::string strFile = FindScripts() + "\\" + (const char*)(PCC)path;
            return GetFileAttributesA(strFile.c_str()) == INVALID_FILE_ATTRIBUTES ? ZString() : ZString(strFile.c_str());
        }
    };

    // The engine's side of a script. Fonts and drawings are textures of a device that draws nothing.
    class ScriptRunner {
    private:
        TRef<SurfaceEngine> m_pengine;
        TRef<UiEngine>      m_pui;

    public:
        ScriptRunner()
        {
            UseEngineDevice(GetTestDevice(), true);
            CVRAMManager::Get()->Initialise();
            UiEngine::SetGlobalFileLoader(std::make_shared<ScriptLoader>());
            // with HELIUM_PICTURES_OUT set to a folder, lua.log there says why a script failed
            UiEngine::m_stringLogPath = GetVariable("HELIUM_PICTURES_OUT").empty() ? "" : GetVariable("HELIUM_PICTURES_OUT") + "\\lua.log";
            m_pengine = new SurfaceEngine();
            m_pui = UiEngine::Create(nullptr, m_pengine, nullptr, [](std::string) {});
        }
        ~ScriptRunner()
        {
            m_pui = nullptr;
            m_pengine = nullptr;
            UiEngine::SetGlobalFileLoader(nullptr);
            UiEngine::m_stringLogPath = "";
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
        }

        // For a script that runs already, as when the player changes the size of the game's window. It is much quicker than to run it again
        void SetSize(const WinPoint& size) { m_pengine->psize->SetValue(size); }

        // Nothing at all came of a script that failed
        TRef<Image> Run(const std::string& strScript, const Actions& actions, const Values& values, const WinPoint& size)
        {
            m_pengine->psize->SetValue(size);
            TRef<Image> pimage = m_pui->LoadImageFromLua(UiScreenConfiguration::Create(strScript, actions, values));
            pimage->Update();
            return pimage;
        }
    };

    template <typename T, typename Given>
    std::shared_ptr<Exposer> Live(const Given& value)
    {
        return TypeExposer<TRef<TStaticValue<T>>>::Create((TStaticValue<T>*)new SimpleModifiableValue<T>(T(value)));
    }
    // One that the test changes while the script runs
    template <typename T>
    std::shared_ptr<Exposer> Changing(const TRef<SimpleModifiableValue<T>>& pvalue)
    {
        return TypeExposer<TRef<TStaticValue<T>>>::Create((TStaticValue<T>*)pvalue);
    }
    std::shared_ptr<Exposer> Text(const char* sz) { return Live<ZString>(sz); }
    std::shared_ptr<Exposer> Plain(bool value) { return TypeExposer<bool>::Create(value); }
    std::shared_ptr<Exposer> Plain(float value) { return TypeExposer<float>::Create(value); }
    std::shared_ptr<Exposer> Plain(const char* value) { return TypeExposer<std::string>::Create(value); }
    std::shared_ptr<Exposer> Items(ContainerList* plist) { return TypeExposer<TRef<ContainerList>>::Create(plist); }
    std::shared_ptr<Exposer> Sink() { return TypeExposer<TRef<IEventSink>>::Create((IEventSink*)new CallbackSink([]() { return true; })); }
    std::shared_ptr<Exposer> Source() { return TypeExposer<TRef<IEventSource>>::Create((IEventSource*)new EventSourceImpl()); }

    const WinPoint c_sizes[] = { WinPoint(1024, 768), WinPoint(1366, 768), WinPoint(2560, 1440) };

    // A window with its dark rim, in the middle of the game's window
    void CheckWindow(ScriptRunner& runner, const char* szScript, const std::vector<std::string>& actionNames, const Values& values)
    {
        Actions actions;
        for (const std::string& strName : actionNames)
            actions[strName] = []() { return true; };
        TRef<Image> pimage;
        for (const WinPoint& size : c_sizes) {
            CAPTURE(szScript);
            CAPTURE(size.X());
            if (!pimage)
                pimage = runner.Run(szScript, actions, values, size);
            runner.SetSize(size);
            pimage->Update();
            const Rect bounds = pimage->GetBounds().GetRect();
            REQUIRE(!bounds.IsEmpty());
            CHECK(bounds.XMin() > 0);
            CHECK(bounds.YMin() > 0);
            CHECK(std::fabs(bounds.XMin() + bounds.XMax() - size.X()) <= 2);
            CHECK(std::fabs(bounds.YMin() + bounds.YMax() - size.Y()) <= 2);

            const std::string folder = GetVariable("HELIUM_PICTURES_OUT");
            if (!folder.empty()) {
                std::string strName = szScript;
                strName = strName.substr(strName.find_last_of('/') + 1);
                TRef<PictureContext> pcontext = new PictureContext(size.X(), size.Y());
                pimage->Render(pcontext);
                const std::string file = folder + "\\" + strName + "-" + std::to_string(size.X()) + ".png";
                CHECK(pcontext->Save(std::wstring(file.begin(), file.end())));
            }
        }
    }

    // What the panels of the flying screen show, with something in all of them
    Values GetFlyingValues(bool bModernPlaces)
    {
        Values values;
        for (const char* sz : { "In command", "In base", "Command map open", "In turret", "Has vote", "Old news shows", "Old vote shows", "New typing shows",
                                "Old typing shows", "New bar shows", "State box shows", "Old pills show", "Has lives", "Has kills", "Old orders show", "New ship shows",
                                "Is pod", "Flash", "Old target shows", "Old tips show", "Artifact", "Vector lock", "Flag", "Chat typing", "Autopilot", "Cloaked" })
            values[sz] = Live<bool>(false);
        for (const char* sz : { "Has target", "Target is ship", "Target has armor", "Target has shield", "Target in range", "New chat shows", "New target shows",
                                "New orders show", "Seen", "Map open", "Weapons open" })
            values[sz] = Live<bool>(true);
        values["Modern places"] = Live<bool>(bModernPlaces);
        for (const char* sz : { "Target name", "Target bonus", "Target range", "Target speed", "Target intercept", "Target kind", "Vote question", "Vote keys",
                                "Room title", "Room countdown", "Queued order", "Accepted order", "Speed", "Signature", "Bonus", "Ship type", "Location",
                                "Chat typing to", "Chat typed text", "Tip 1", "Tip 2", "Tip 3", "News 1", "News 2", "News 3", "News 4" })
            values[sz] = Text("25");
        for (const char* sz : { "Thrust", "Fuel", "Ammo", "Energy", "Armor", "Shield", "Target armor", "Target shield", "Target red", "Target green", "Target blue",
                                "Chat text size" })
            values[sz] = Live<float>(1.0f);
        values["Old room bottom"] = Live<float>(0.0f);
        values["Chat lines"] = Live<float>(6.0f);
        values["Chat rows"] = Live<float>(6.0f);
        values["Chat line height"] = Live<float>(17.0f);
        values["New chat bottom"] = Live<float>(77.0f);
        values["Old chat drop"] = Live<float>(0.0f);
        values["Messages drop"] = Live<float>(0.0f);
        values["Old target bottom"] = Live<float>(0.0f);
        for (int i = 1; i <= 8; ++i) {
            values["Room line " + std::to_string(i)] = Text("");
            values["Room kind " + std::to_string(i)] = Live<float>(0.0f);
            values["Has weapon icon " + std::to_string(i)] = Plain(false);
        }
        values["Target side"] = Items(new ContainerList({ new UiObjectContainer({ { "Red", Plain(1.0f) }, { "Green", Plain(0.5f) }, { "Blue", Plain(0.5f) } }) }));
        values["Target icon"] = Items(new ContainerList({}));
        TRef<ContainerList> pweapons = new ContainerList({});
        for (int i = 0; i < 7; ++i)
            pweapons->InsertAtEnd(new UiObjectContainer({ { "Key", Text("1") }, { "Name", Text("PW Gat Gun 1") }, { "Text", Text("100") }, { "Icon", Plain(1.0f) },
                { "Dim", Plain(false) }, { "Bar", Live<float>(0.0f) }, { "Fraction", Live<float>(0.0f) }, { "Picked", Live<bool>(i == 0) }, { "Out of ammo", Live<bool>(false) } }));
        values["Weapon rows"] = Items(pweapons);
        return values;
    }

    struct Pointer { PointerPlace place; bool bShown; };

    // Where a script says that a movable part is, kept as HudPart does in src/WinTrek/hudparts.cpp: it is empty again as soon as the script closes,
    // also when that fails after it said so. Reading a number of a script that is gone damages the memory.
    class PartBox {
    private:
        std::shared_ptr<std::vector<TRef<Number>>> m_pnumbers = std::make_shared<std::vector<TRef<Number>>>();

    public:
        void AddTo(Values& values)
        {
            typedef std::function<void(sol::this_state, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> BoxFunction;
            const auto pnumbers = m_pnumbers;
            values["Part box"] = TypeExposer<BoxFunction>::Create(BoxFunction(
                [pnumbers](sol::this_state state, TRef<Number> px, TRef<Number> py, TRef<Number> pwidth, TRef<Number> pheight, TRef<Number> pshown, TRef<Number> pline, TRef<Number> pend) {
                    *pnumbers = { px, py, pwidth, pheight, pshown, pline, pend };
                    AtScriptClose(state, [pnumbers, px]() {
                        if (!pnumbers->empty() && (Number*)pnumbers->front() == (Number*)px)
                            pnumbers->clear();
                    });
                }
            ));
        }
        bool IsEmpty() const { return m_pnumbers->empty(); }
        float X() const { return Read(0); }
        float Y() const { return Read(1); }
        float Width() const { return Read(2); }
        float Height() const { return Read(3); }
        float LineHeight() const { return Read(5); }

    private:
        float Read(size_t i) const
        {
            REQUIRE(i < m_pnumbers->size());
            Number* pnumber = (*m_pnumbers)[i];
            pnumber->Update();
            return pnumber->GetValue();
        }
    };

    class Mouse : public IInputProvider {
    public:
        void SetCursorPos(const Point&) override {}
        bool IsDoubleClick() override { return false; }
        ITimerEventSource* GetTimer() override { return nullptr; }
        IKeyboardInput* GetFocus() override { return nullptr; }
        bool IsFocus(IKeyboardInput*) override { return false; }
        void SetFocus(IKeyboardInput*) override {}
        void RemoveFocus(IKeyboardInput*) override {}
        void ShowCursor(bool) override {}
    };

    // Counts what it gets, in its place or everywhere. With bHolds it keeps the mouse from a press until it is let go, as space does
    class MouseCounter : public Image {
    private:
        const Rect  m_rect;
        const bool  m_bHolds;

    public:
        int         cDown = 0, cUp = 0, cOther = 0;
        bool        bOver = false;

        MouseCounter(const Rect& rect, bool bHolds) : m_rect(rect), m_bHolds(bHolds) {}
        const Rect& GetRect() const { return m_rect; }
        MouseResult HitTest(IInputProvider*, const Point& point, bool) override { return m_rect.Inside(point) ? MouseResultHit() : MouseResult(); }
        void MouseEnter(IInputProvider*, const Point&) override { bOver = true; }
        void MouseLeave(IInputProvider*) override { bOver = false; }
        MouseResult Button(IInputProvider*, const Point&, int button, bool, bool, bool bDown) override
        {
            if (button > 1) {
                ++cOther;
                return MouseResultRelease();
            }
            ++(bDown ? cDown : cUp);
            return !m_bHolds ? MouseResult() : bDown ? (MouseResult)MouseResultCapture() : (MouseResult)MouseResultRelease();
        }
    };

    // For a test that isn't about them
    std::shared_ptr<Exposer> AnyPointerPlace()
    {
        typedef std::function<void(sol::this_state, std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> PlaceFunction;
        return TypeExposer<PlaceFunction>::Create(PlaceFunction(
            [](sol::this_state, std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>) {}));
    }

    // What menubase/livebase.lua can be told to do and what it reads, with a text or a value for everything, and nothing open. The lines of the chat are missing
    Actions GetHangarActions()
    {
        Actions actions;
        for (const char* sz : { "chat.type", "launch", "live.back", "live.follow", "live.free", "live.launch.1", "live.launch.2", "live.menu", "live.probe", "live.ships", "live.warning", "live.whole",
                                "loot.give", "loot.invest", "loot.keep", "open.briefing", "open.invest", "open.loadout", "open.setup", "open.teams", "open.teleport", "order.wings", "start.match" })
            actions[sz] = []() { return true; };
        for (int i = 1; i <= 10; ++i) {
            for (const char* sz : { "order.to.", "order.verb.", "order.wing." })
                actions[sz + std::to_string(i)] = []() { return true; };
        }
        return actions;
    }

    Values GetHangarValues()
    {
        Values values;
        for (const char* sz : { "Can invest", "Can invest loot", "Can start match", "Chat typing", "Chat urgent", "Has briefing", "Invest open", "Live can follow",
                                "Live follows", "Live free camera", "Live notice is urgent", "Live other ships", "Live probe asked", "Live ship just taken", "Live ships open", "Loot is commander", "Loot to commander", "Map open",
                                "Setup open", "Show loot setting", "Teams open", "Teleport open", "Wings open" })
            values[sz] = Live<bool>(false);
        for (int i = 1; i <= 9; ++i)
            values["Verb on " + std::to_string(i)] = Live<bool>(true);
        for (const char* sz : { "Chat text size", "Hull", "Shields", "Recipient", "Verb" })
            values[sz] = Live<float>(1.0f);
        for (const char* sz : { "Aboard whom", "Base", "Chat typed text", "Chat typing to", "Countdown", "Kill bonus", "Launch", "Live base 1", "Live base 2",
                                "Live base 1 state", "Live base 2 state", "Live launch from", "Live no radar", "Live no view", "Live notice", "Live warning", "Live warning button",
                                "Loot amount 1", "Loot amount 2", "Loot amount 3", "Loot from 1", "Loot from 2", "Loot from 3", "Loot owner", "Loot total", "Money", "Orders",
                                "Recipient name", "Rock hint", "Ship", "Waiting room" })
            values[sz] = Text("25");
        for (int i = 1; i <= 10; ++i)
            values["Wing " + std::to_string(i)] = Text("Alpha");
        values["Live base 1 warning"] = values["Live base 2 warning"] = Live<bool>(false);
        values["Buttons start look"] = Plain("");
        values["Live ship"] = values["Live ships"] = Items(new ContainerList({}));
        for (const char* sz : { "Chat page up", "Chat page down", "Chat newest" })
            values[sz] = Source();
        return values;
    }
}

TEST_SUITE("Scripts of the home windows and the pointers" * doctest::skip(GetFileAttributesA(FindScripts().c_str()) == INVALID_FILE_ATTRIBUTES))
{
    TEST_CASE("the servers on the local network")
    {
        ScriptRunner runner;
        for (int cServers : { 0, 1, 12 }) {
            TRef<ContainerList> pservers = new ContainerList({});
            for (int i = 0; i < cServers; ++i)
                pservers->InsertAtEnd(new UiObjectContainer({ { "Index", Plain((float)i) }, { "Name", Plain(i == 1 ? std::string(80, 'W').c_str() : "Garage game") },
                    { "Players", Plain("4/10") }, { "Chosen", Live<bool>(i == 0) }, { "Click", Sink() }, { "Double click", Sink() } }));
            for (bool bSearching : { true, false }) {
                const Values values = { { "Servers", Items(pservers) }, { "Searching", Live<bool>(bSearching) }, { "Can join", Live<bool>(cServers > 0) },
                    { "time", TypeExposer<TRef<Number>>::Create(new Number(0.6f)) } };
                CheckWindow(runner, "menuintroscreen/lan_servers.lua", { "search", "cancel", "join" }, values);
            }
        }
    }

    TEST_CASE("signing in")
    {
        ScriptRunner runner;
        for (bool bHasPassword : { false, true }) {
            for (float focus : { 1.0f, 2.0f }) {
                const Values values = { { "Prompt", Plain(bHasPassword ? "" : "Enter a call sign to use for this game.") }, { "Name label", Plain("Callsign") },
                    { "Name", Text(std::string(bHasPassword ? 256 : 24, 'W').c_str()) }, { "Focus", Live<float>(focus) }, { "Has password", Plain(bHasPassword) },
                    { "Stars", Text("********") }, { "Saves password", Live<bool>(true) }, { "Can log on", Live<bool>(focus == 1.0f) } };
                CheckWindow(runner, "menuintroscreen/sign_in.lua",
                    { "type name", "type password", "save password", "sign up", "cd key", "cancel", "log on" }, values);
            }
        }
    }

    TEST_CASE("a CD key")
    {
        ScriptRunner runner;
        for (const std::string& strKey : { std::string(), std::string("ABCD-EFGH"), std::string(30, 'W') }) {
            const Values values = { { "Key", Text(strKey.c_str()) }, { "Focus", Live<float>(1.0f) }, { "Can save", Live<bool>(!strKey.empty()) } };
            CheckWindow(runner, "menuintroscreen/cd_key.lua", { "type", "cancel", "save" }, values);
        }
    }

    TEST_CASE("an update, before the first file, on its way and done")
    {
        ScriptRunner runner;
        for (float done : { 0.0f, 0.03f, 1.0f, 0.6f }) {
            const bool bStarted = done > 0;
            const Values values = { { "List", Live<float>(1.0f) }, { "Check", Live<float>(bStarted ? 1.0f : 0.4f) }, { "Download", Live<float>(done) },
                { "File", Text(bStarted ? "File 3 of 12: a_file_with_a_long_name_that_does_not_fit_in_the_window_at_all.mdl" : "") },
                { "Time left", Text(bStarted ? "About 2 minutes left" : "") } };
            CheckWindow(runner, "menuintroscreen/update.lua", { "stop" }, values);
        }
    }

    // What is around the two live pictures while the player looks at a sector (flying/look.lua), and the gauges over the smaller one
    TEST_CASE("the window with the ship or the sector, in every view and with every warning")
    {
        ScriptRunner runner;
        const char* const vszAreas[] = { "frame", "second", "large" };
        for (bool bCommand : { true, false }) {
            Values values = GetFlyingValues(!bCommand);
            values["In command"] = Live<bool>(bCommand);
            values["New ship shows"] = Live<bool>(bCommand);
            TRef<SimpleModifiableValue<float>> pview = new SimpleModifiableValue<float>(0.0f), pwarning = new SimpleModifiableValue<float>(0.0f),
                pedge = new SimpleModifiableValue<float>(0.0f), ptop = new SimpleModifiableValue<float>(0.0f);
            TRef<SimpleModifiableValue<ZString>> pstrLooking = new SimpleModifiableValue<ZString>(ZString());
            values["Look view"] = Changing(pview);
            values["Look warning"] = Changing(pwarning);
            values["Look edge"] = Changing(pedge);
            values["Top taken"] = Changing(ptop);
            values["Looking"] = Changing(pstrLooking);
            values["Look title height"] = Live<float>(28.0f);
            for (const char* szArea : vszAreas) {
                values[std::string("Look ") + szArea + " x"] = Live<float>(600.0f);
                values[std::string("Look ") + szArea + " y"] = Live<float>(400.0f);
                values[std::string("Look ") + szArea + " width"] = Live<float>(328.0f);
                values[std::string("Look ") + szArea + " height"] = Live<float>(250.0f);
            }
            for (const char* sz : { "Look title", "Look sector", "Look map", "Look line", "Look way back", "Look hint", "Look keys" })
                values[sz] = Text("Your ship is being hit");
            values["Press look close"] = Sink();
            values["Press look bars"] = Sink();
            values["Corner taken"] = Live<float>(bCommand ? 0.0f : 280.0f);
            values["Gauges x"] = Live<float>(764.0f);
            values["Gauges y"] = Live<float>(539.0f);
            values["Gauges scale"] = Live<float>(0.46f);

            const auto fnCheckEach = [&](const std::function<void()>& fnCheck) {
                for (int view = 0; view <= 4; ++view) {
                    for (int warning = 0; bCommand == (view != 2) && warning <= 2; ++warning) {
                        CAPTURE(view);
                        CAPTURE(warning);
                        pview->SetValue((float)view);
                        pwarning->SetValue((float)warning);
                        pedge->SetValue((float)(warning % 3));
                        ptop->SetValue(warning == 2 ? 1.0f : 0.0f);
                        pstrLooking->SetValue(bCommand && warning != 0 ? "Kassano" : ""); // our own sector has no button back
                        fnCheck();
                    }
                }
            };
            for (const WinPoint& size : c_sizes) {
                CAPTURE(size.X());
                TRef<Image> pimage = runner.Run("flying/look.lua", {}, values, size);
                fnCheckEach([&]() {
                    pimage->Update();
                    // One pixel is all that is left of a script with nothing to show, and nothing of one that failed
                    CHECK(pimage->GetBounds().GetRect().XSize() > 1);
                });
            }
            TRef<Image> pgauges = runner.Run("flying/gauges.lua", {}, values, WinPoint(1366, 768));
            fnCheckEach([&]() {
                pgauges->Update();
                const Rect gauges = pgauges->GetBounds().GetRect();
                CHECK(gauges.XMax() > 764);
                CHECK(gauges.XMax() < 600 + 328);
                CHECK(gauges.YMax() < 400 + 250);
            });
        }
    }

    // The game loads it before the first look, with the values that LookPanel starts with: the window has no size yet
    TEST_CASE("the window with the ship before the player has looked at another sector")
    {
        ScriptRunner runner;
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            Values values = GetFlyingValues(true);
            for (const char* sz : { "Look view", "Look edge", "Look warning", "Corner taken", "Top taken" })
                values[sz] = Live<float>(0.0f);
            for (const char* szArea : { "frame", "second", "large" }) {
                for (const char* szSide : { " x", " y", " width", " height" })
                    values[std::string("Look ") + szArea + szSide] = Live<float>(0.0f);
            }
            for (const char* sz : { "Look title", "Look sector", "Look map", "Look line", "Look way back", "Look hint", "Look keys", "Looking" })
                values[sz] = Text("");
            values["Press look close"] = Sink();
            values["Press look bars"] = Sink();
            TRef<SimpleModifiableValue<float>> ptitle = new SimpleModifiableValue<float>(0.0f);
            values["Look title height"] = TypeExposer<TRef<TStaticValue<float>>>::Create((TStaticValue<float>*)ptitle);

            TRef<Image> pimage = runner.Run("flying/look.lua", {}, values, size);
            CHECK(pimage->GetBounds().GetRect().XSize() > 1);
            ptitle->SetValue(28.0f);
            pimage->Update();
            CHECK(pimage->GetBounds().GetRect().XSize() > 1);
        }
    }

    // "The other way round": the window with the sector is at the top right. A long text in the middle, and the bar of its part, end before it.
    // At the top middle the chat does too
    TEST_CASE("the messages and the chat end before the window with the sector")
    {
        ScriptRunner runner;
        const char* const szLong = "The commander asks for a probe in Kassano, and after that for two more of them beside the aleph to Tierankeen and Aeroflex. ";
        for (bool bModernPlaces : { false, true }) {
            TRef<SimpleModifiableValue<bool>> pbPointer = new SimpleModifiableValue<bool>(false);
            TRef<SimpleModifiableValue<float>> pbottom = new SimpleModifiableValue<float>(0.0f), pleft = new SimpleModifiableValue<float>(0.0f);
            Values values = GetFlyingValues(bModernPlaces);
            values["Parts pointer"] = values["Part pointer"] = Changing(pbPointer);
            values["Corner taken"] = Changing(pbottom);
            values["Corner left"] = Changing(pleft);
            values["Has vote"] = Live<bool>(true);
            for (const char* sz : { "News 1", "Room title", "Room line 1", "Vote question" })
                values[sz] = Text(szLong);
            values["Pointer place"] = AnyPointerPlace();
            TRef<ContainerList> plines = new ContainerList({});
            plines->InsertAtEnd(new UiObjectContainer({ { "Red", Plain(1.0f) }, { "Green", Plain(1.0f) }, { "Blue", Plain(1.0f) }, { "Leader", Plain(false) },
                { "Name", Text("Commander:") }, { "Text", Text(szLong) } }));
            for (const char* szPanel : { "news", "room", "vote", "chat" }) {
                const bool bChat = std::string(szPanel) == "chat";
                if (bChat) {
                    values["Chat lines"] = Items(plines);
                    for (const char* sz : { "Chat page up", "Chat page down", "Chat newest" })
                        values[sz] = Source();
                }
                values["Part name"] = Plain(bChat ? "chat" : "news");
                PartBox box;
                box.AddTo(values);
                TRef<Image> pimage;     // the box is empty without it
                for (const WinPoint& size : { WinPoint(1024, 768), WinPoint(1320, 990), WinPoint(1920, 1080), WinPoint(2560, 1440), WinPoint(3840, 2160) }) {
                    const ViewArea frame = GetShipViewLayout(shipViewSwapped, (float)size.X(), (float)size.Y()).frame;
                    pbottom->SetValue(frame.bottom);
                    pleft->SetValue(frame.left);
                    if (pimage)
                        runner.SetSize(size);
                    else
                        pimage = runner.Run(std::string("flying/") + szPanel + ".lua", {}, values, size);
                    for (bool bPointer : { false, true }) {
                        CAPTURE(bModernPlaces);
                        CAPTURE(size.X());
                        CAPTURE(bPointer);
                        CAPTURE(szPanel);
                        pbPointer->SetValue(bPointer);
                        pimage->Update();
                        const Rect rect = pimage->GetBounds().GetRect();
                        CHECK(rect.XMax() > 1);
                        CHECK(rect.XMax() < frame.left);
                        REQUIRE_FALSE(box.IsEmpty());
                        CHECK(box.X() + box.Width() < frame.left);
                    }
                }
            }
        }
    }

    TEST_CASE("the map at the top right goes under the window with the sector, and its bar has room between them")
    {
        ScriptRunner runner;
        for (const WinPoint& size : { WinPoint(1024, 768), WinPoint(1320, 990), WinPoint(1920, 1080), WinPoint(2560, 1440), WinPoint(3840, 2160) }) {
            const ViewArea frame = GetShipViewLayout(shipViewSwapped, (float)size.X(), (float)size.Y()).frame;
            for (bool bPointer : { false, true }) {
                Values values = GetFlyingValues(true);
                values["Parts pointer"] = Live<bool>(bPointer);
                values["Part pointer"] = Live<bool>(bPointer);
                values["Corner taken"] = Live<float>(frame.bottom);
                values["Corner left"] = Live<float>(frame.left);
                values["Pointer place"] = AnyPointerPlace();
                typedef std::function<void(sol::this_state, int, TRef<PointValue>, TRef<FontValue>, TRef<Number>)> MapFunction;
                values["Map place"] = TypeExposer<MapFunction>::Create(MapFunction([](sol::this_state, int, TRef<PointValue>, TRef<FontValue>, TRef<Number>) {}));
                for (const char* sz : { "Map modern", "Map flash", "Map note is warning", "Map counts open", "Map has large" })
                    values[sz] = Live<bool>(true);
                for (const char* sz : { "Map hint", "Map name", "Map note", "Map assets", "Map rocks" })
                    values[sz] = Text("25");
                for (const char* sz : { "Map sectors", "Map links" })
                    values[sz] = Items(new ContainerList({}));
                for (const char* sz : { "Map toggle counts", "Map toggle large", "Map leave" })
                    values[sz] = Sink();
                for (const char* sz : { "Map move", "Map press", "Map drag", "Map release", "Map right press" })
                    values[sz] = TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([](Point) { return true; }));
                values["Part name"] = Plain("map");
                PartBox box;
                box.AddTo(values);
                CAPTURE(size.X());
                CAPTURE(bPointer);
                TRef<Image> pimage = runner.Run("flying/flight_map.lua", {}, values, size);
                REQUIRE(!pimage->GetBounds().GetRect().IsEmpty());
                REQUIRE_FALSE(box.IsEmpty());
                CHECK(box.Y() > frame.bottom + (bPointer ? 17.0f : 0.0f));      // the letters on the bar are at least 17 high
                CHECK(box.Y() + box.Height() < size.Y() * 0.75f);               // the weapons need what is left
            }
        }
    }

    // All but the map's, which needs more of the game than its values
    TEST_CASE("every panel of the flying screen says where a training mission points at it")
    {
        ScriptRunner runner;
        for (bool bModernPlaces : { false, true }) {
            for (const WinPoint& size : c_sizes) {
                std::map<std::string, Pointer> pointers;
                typedef std::function<void(sol::this_state, std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> PlaceFunction;
                Values values = GetFlyingValues(bModernPlaces);
                values["Pointer place"] = TypeExposer<PlaceFunction>::Create(PlaceFunction(
                    [&pointers](sol::this_state, std::string strPart, TRef<Number> px, TRef<Number> py, TRef<Number> pxBend, TRef<Number> pyBend, TRef<Number> pshown) {
                        for (Number* pnumber : { (Number*)px, (Number*)py, (Number*)pxBend, (Number*)pyBend, (Number*)pshown })
                            pnumber->Update();
                        pointers[strPart] = { { px->GetValue(), py->GetValue(), pxBend->GetValue(), pyBend->GetValue() }, pshown->GetValue() > 0.5f };
                    }
                ));
                CAPTURE(bModernPlaces);
                CAPTURE(size.X());
                for (const char* szPanel : { "target", "tips", "orders", "gauges", "weapons" }) {
                    CAPTURE(szPanel);
                    CHECK(!runner.Run(std::string("flying/") + szPanel + ".lua", {}, values, size)->GetBounds().GetRect().IsEmpty());
                }
                TRef<ContainerList> plines = new ContainerList({});
                plines->InsertAtEnd(new UiObjectContainer({ { "Red", Plain(1.0f) }, { "Green", Plain(1.0f) }, { "Blue", Plain(1.0f) }, { "Leader", Plain(false) },
                    { "Name", Text("Commander:") }, { "Text", Text("Press the ENTER key to begin a chat.") } }));
                values["Chat lines"] = Items(plines);
                for (const char* sz : { "Chat page up", "Chat page down", "Chat newest" })
                    values[sz] = Source();
                CHECK(!runner.Run("flying/chat.lua", {}, values, size)->GetBounds().GetRect().IsEmpty());

                for (const char* szPart : { "Speed", "Thrust", "Fuel", "Energy", "Ammo", "Armor", "Shield", "Chat", "Weapons", "Target", "Orders", "Seen", "Bonus" }) {
                    CAPTURE(szPart);
                    REQUIRE(pointers.count(szPart) == 1);
                    const Pointer& pointer = pointers[szPart];
                    CHECK(pointer.bShown);
                    CHECK(pointer.place.x > 0);
                    CHECK(pointer.place.x < size.X());
                    CHECK(pointer.place.y > 0);
                    CHECK(pointer.place.y < size.Y());
                    CHECK(pointer.place.xBend != pointer.place.x);
                }
                REQUIRE(pointers.count("Instruction") == 1);
                CHECK(pointers["Instruction"].place.x == size.X() / 2);
                CHECK(pointers["Instruction"].place.yBend > pointers["Instruction"].place.y);

                // left and right of the middle, as the gauges are
                CHECK(pointers["Thrust"].place.x < size.X() / 2);
                CHECK(pointers["Fuel"].place.x > size.X() / 2);
                CHECK(pointers["Armor"].place.x < size.X() / 2);
                CHECK(pointers["Shield"].place.x > size.X() / 2);
                // the chat goes to the other corner with the choice of places
                CHECK((pointers["Chat"].place.y > size.Y() / 2) == bModernPlaces);
            }
        }
    }

    TEST_CASE("Transparency: space shows through the ground of a part as soon as the slider moves, its words stay, and 0 is the look it had")
    {
        ScriptRunner runner;
        const WinPoint size(1366, 768);
        Values values = GetFlyingValues(true);
        values["Pointer place"] = AnyPointerPlace();
        for (const char* sz : { "Has vote", "Has lives", "Has kills" })
            values[sz] = Live<bool>(true);
        values["Lives"] = Text("Lives: 3");
        values["Kills"] = Text("Kills: 2");
        values["Has clock"] = Live<bool>(false);
        values["Clock"] = Text("");
        // Of the gauges only thin tracks and the inside of the signs fade, which is less than the edges of the letters bring. whole_gauge_tests.cpp has those
        const struct { const char* szPanel; const char* szGround; bool bBrighter; } panels[] = {
            { "target", "Ground target", true }, { "tips", "Ground messages", true }, { "vote", "Ground news", true }, { "news", "Ground news", true },
            { "lives", "Ground others", true }, { "gauges", "Ground bars", false }, { "weapons", "Ground weapons", true }
        };
        for (const auto& panel : panels) {
            CAPTURE(panel.szPanel);
            const std::string strScript = std::string("flying/") + panel.szPanel + ".lua";
            struct Look { float brightness; std::vector<std::string> texts; };
            const auto fnLook = [&size](Image* pimage) {
                pimage->Update();
                TRef<PictureContext> pcontext = new PictureContext(size.X(), size.Y());
                pcontext->FillInfinite(Color(1, 1, 1));     // the brightest space there is
                pimage->Render(pcontext);
                Look look = { pcontext->GetBrightness(), {} };
                for (const auto& text : pcontext->GetTexts())
                    look.texts.push_back(text.str);
                return look;
            };
            // without the value, as before December 26, 2026
            const Look before = fnLook(runner.Run(strScript, {}, values, size));
            REQUIRE(!before.texts.empty());

            TRef<SimpleModifiableValue<float>> pshare = new SimpleModifiableValue<float>(1.0f);
            Values withGround = values;
            withGround[panel.szGround] = TypeExposer<TRef<TStaticValue<float>>>::Create((TStaticValue<float>*)pshare);
            TRef<Image> pimage = runner.Run(strScript, {}, withGround, size);
            const Look first = fnLook(pimage);
            CHECK(first.brightness == before.brightness);
            CHECK(first.texts == before.texts);

            pshare->SetValue(0.525f);
            const Look half = fnLook(pimage);
            if (panel.bBrighter)
                CHECK(half.brightness > first.brightness);
            CHECK(half.brightness != first.brightness);
            CHECK(half.texts.size() > first.texts.size());      // the edges of the letters
            for (const std::string& str : first.texts)
                CHECK(std::count(half.texts.begin(), half.texts.end(), str) >= std::count(first.texts.begin(), first.texts.end(), str));

            pshare->SetValue(0.05f);
            if (panel.bBrighter)
                CHECK(fnLook(pimage).brightness > half.brightness);
            pshare->SetValue(1.0f);
            const Look back = fnLook(pimage);
            CHECK(back.brightness == first.brightness);
            CHECK(back.texts == first.texts);
        }
    }

    TEST_CASE("Transparency: the sector shows through the panels of the live hangar, and 0 is the look they had")
    {
        ScriptRunner runner;
        Values values = GetHangarValues();
        for (const char* sz : { "Chat lines", "Chat notices" })
            values[sz] = Items(new ContainerList({}));
        for (const char* sz : { "Chat rows", "Part x", "Part held x", "Part y", "Part held y", "Part mode" })
            values[sz] = Live<float>(0.0f);
        values["Part name"] = Plain("chat");
        for (const char* sz : { "New order", "Aboard", "Live looking" })
            values[sz] = Text("");
        values["Live view buttons"] = Live<bool>(false);
        PartBox box;
        box.AddTo(values);
        TRef<Image> pwithout = runner.Run("menubase/livebase.lua", GetHangarActions(), values, c_sizes[0]);
        TRef<SimpleModifiableValue<float>> pshare = new SimpleModifiableValue<float>(1.0f);
        values["Ground hangar"] = TypeExposer<TRef<TStaticValue<float>>>::Create((TStaticValue<float>*)pshare);
        TRef<Image> pimage = runner.Run("menubase/livebase.lua", GetHangarActions(), values, c_sizes[0]);
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            runner.SetSize(size);
            const auto fnBrightness = [&size](Image* pimage) {
                pimage->Update();
                pimage->Update();
                TRef<PictureContext> pcontext = new PictureContext(size.X(), size.Y());
                pcontext->FillInfinite(Color(1, 1, 1));
                pimage->Render(pcontext);
                CHECK(!pcontext->GetTexts().empty());
                return pcontext->GetBrightness();
            };
            const float before = fnBrightness(pwithout);
            CHECK(fnBrightness(pimage) == before);
            pshare->SetValue(0.525f);
            const float half = fnBrightness(pimage);
            CHECK(half > before);
            pshare->SetValue(0.05f);
            CHECK(fnBrightness(pimage) > half);
            pshare->SetValue(1.0f);
            CHECK(fnBrightness(pimage) == before);
        }
    }

    Values HangarWithChat(PartBox& box)
    {
        Values values = GetHangarValues();
        for (const char* sz : { "Chat lines", "Chat notices" })
            values[sz] = Items(new ContainerList({}));
        for (const char* sz : { "Chat rows", "Part x", "Part held x", "Part y", "Part held y", "Part mode" })
            values[sz] = Live<float>(0.0f);
        values["Part name"] = Plain("chat");
        for (const char* sz : { "New order", "Aboard", "Live looking" })
            values[sz] = Text("");
        values["Live view buttons"] = Live<bool>(false);
        box.AddTo(values);
        return values;
    }

    void OpenInvestments(Actions& actions, Values& values, ContainerList* prows)
    {
        for (const char* sz : { "invest.all", "invest.close", "invest.part", "invest.show.all", "invest.show.completed" })
            actions[sz] = []() { return true; };
        for (int i = 0; i < 10; ++i)
            actions["invest.group." + std::to_string(i)] = []() { return true; };
        values["Invest open"] = Live<bool>(true);
        for (const char* sz : { "Invest can", "Invest can part", "Invest show all", "Invest show completed" })
            values[sz] = Live<bool>(false);
        for (const char* sz : { "Invest button", "Invest cost", "Invest description", "Invest empty", "Invest name", "Invest needs", "Invest part button", "Invest time" })
            values[sz] = Text("");
        for (int i = 0; i < 10; ++i)
            values["Invest tab " + std::to_string(i)] = Live<float>(0.0f);
        values["Invest scroll"] = TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(new SimpleModifiableValue<float>(0.0f));
        values["Invest rows"] = Items(prows);
    }

    void OpenTeams(Values& values, ContainerList* prows)
    {
        values["Teams open"] = Live<bool>(true);
        values["Teams tabs"] = Items(new ContainerList({}));
        values["Teams rows"] = Items(prows);
        values["Teams reversed"] = Live<bool>(false);
        for (const char* sz : { "Teams faction", "Teams selected", "Teams deposits", "Teams clock" })
            values[sz] = Text("");
        for (const char* sz : { "Teams tab", "Teams sort", "Teams wing" })
            values[sz] = Live<float>(0.0f);
        for (int i = 0; i < 10; ++i) {
            values["Teams wing " + std::to_string(i)] = Text("Red");
            values["Teams button " + std::to_string(i)] = Live<float>(0.0f);
        }
    }

    // Draw the whole screen with just the place we want to measure on the bitmap.
    float BrightnessAt(Image* pimage, int x, int y, int width, int height, const Color& behind)
    {
        TRef<PictureContext> pcontext = new PictureContext(width, height);
        pcontext->FillInfinite(behind);
        pcontext->Translate(Point((float)-x, (float)-y));
        pimage->Render(pcontext);
        return pcontext->GetBrightness();
    }

    TEST_CASE("The large Teams and Investments windows stay dark over a bright sector")
    {
        ScriptRunner runner;
        Actions actions = GetHangarActions();
        PartBox chat, window;
        Values values = HangarWithChat(chat);
        values["Ground hangar"] = Live<float>(0.0f);
        std::string name, prefix;
        SUBCASE("Teams") {
            name = "teams";
            prefix = "Team Part ";
            OpenTeams(values, new ContainerList({}));
            actions["teams.large"] = actions["teams.small"] = []() { return true; };
        }
        SUBCASE("Investments") {
            name = "investments";
            prefix = "Invest Part ";
            OpenInvestments(actions, values, new ContainerList({}));
            actions["invest.large"] = actions["invest.small"] = []() { return true; };
            for (int i = 0; i < 6; ++i) {
                values["Invest group name " + std::to_string(i)] = Plain("Ships");
                values["Invest lock " + std::to_string(i)] = Live<float>(0.0f);
            }
        }
        values["Base big " + name] = Live<bool>(true);
        Values part;
        window.AddTo(part);
        values[prefix + "box"] = part.at("Part box");
        values[prefix + "scale"] = Live<float>(1.0f);
        for (const char* sz : { "x", "y", "held x", "held y", "mode" })
            values[prefix + sz] = Live<float>(0.0f);
        const std::string bar = name + " bar ";
        values[bar + "title"] = Plain(name.c_str());
        values[bar + "shown"] = values[bar + "loose"] = Live<bool>(false);
        for (const char* sz : { "x", "y", "width", "height" })
            values[bar + sz] = Live<float>(0.0f);
        for (const char* sz : { "press", "corner press", "drag", "release" })
            values[bar + sz] = TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([](Point) { return true; }));
        values[bar + "pin"] = Sink();

        TRef<Image> pimage = runner.Run("menubase/livebase.lua", actions, values, WinPoint(1920, 1080));
        pimage->Update();
        pimage->Update();
        REQUIRE_FALSE(window.IsEmpty());
        // In the empty list, well below the headings and to the left of the details.
        const float light = BrightnessAt(pimage, (int)window.X() + 500, (int)window.Y() + 400, 1, 1, Color(1, 1, 0));
        REQUIRE(light >= 0);
        CHECK(light < 0.2f);
    }

    TEST_CASE("The small Teams list stacks both pilot pictures and leaves room for our name")
    {
        ScriptRunner runner;
        PartBox chat;
        Values values = HangarWithChat(chat);
        TRef<ContainerList> prows = new ContainerList({});
        prows->InsertAtEnd(new UiObjectContainer({
            { "Me", Plain(true) }, { "Old", Plain(false) }, { "Asking", Plain(false) }, { "Selected", Live<bool>(false) },
            { "Pilot activity", Live<float>(1.0f) }, { "Pilot role", Live<float>(6.0f) }, { "Name", Text("Thalloid@Vet") },
            { "Ship", Text("") }, { "Place", Text("") }, { "Wing", Text("") }, { "Rank", Text("") }, { "Kills", Text("") },
            { "Money", Text("") }, { "State", Text("") }, { "Click", Sink() }, { "Menu", Sink() }
        }));
        OpenTeams(values, prows);
        const WinPoint size(1920, 1080);
        TRef<Image> pimage = runner.Run("menubase/livebase.lua", GetHangarActions(), values, size);
        pimage->Update();
        pimage->Update();
        TRef<PictureContext> pcontext = new PictureContext(size.X(), size.Y());
        pimage->Render(pcontext);

        // livebase.lua and teams.lua round each length separately at the wide layout's scale.
        const auto px = [](int n) { return (int)roundf(n * (1920.0f / 1366)); };
        const int left = size.X() - px(16) - px(580) + px(10);
        const int top = px(16) + px(8) + px(38) + px(2) + px(23) + px(1);
        const int picturesEnd = left + px(5) + px(18);
        bool name = false, you = false;
        for (const auto& text : pcontext->GetTexts()) {
            if (text.y < top || text.y >= top + px(37))
                continue;
            if (text.str.find("Thall") == 0 && text.y < top + px(18)) {
                CHECK(text.x >= picturesEnd);
                CHECK(text.x + text.width >= picturesEnd + 60);
                name = true;
            }
            if (text.str == "(you)" && text.y >= top + px(17))
                you = true;
        }
        CHECK(name);
        CHECK(you);
        // The other columns are empty. Only the name paints this far along the first line.
        CHECK(BrightnessAt(pimage, picturesEnd + 60, top + px(4), 32, px(13), Color(0, 0, 0)) > 0.12f);
        // Stay inside the first 24 design pixels and clear of the middle and the row edges.
        for (int y : { 4, 26 }) {
            CAPTURE(y);
            CHECK(BrightnessAt(pimage, left + px(10), top + px(y), px(8), px(7), Color(0, 0, 0)) > 0.2f);
        }
    }

    // They fill most of the panel, so it stayed dark while they had a solid ground. The rows are empty, because letters would be measured too
    TEST_CASE("Transparency: the rows of Investments fade with their panel in the live hangar")
    {
        ScriptRunner runner;
        Actions actions = GetHangarActions();
        PartBox box;
        Values values = HangarWithChat(box);
        TRef<ContainerList> prows = new ContainerList({});
        OpenInvestments(actions, values, prows);
        TRef<SimpleModifiableValue<float>> pshare = new SimpleModifiableValue<float>(1.0f);
        values["Ground hangar"] = Changing(pshare);
        TRef<Image> pimage = runner.Run("menubase/livebase.lua", actions, values, c_sizes[0]);

        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            runner.SetSize(size);
            const auto fnBrightness = [&](int cRows, float share) {
                prows->RemoveAll();
                for (int i = 0; i < cRows; ++i)
                    prows->InsertAtEnd(new UiObjectContainer({ { "Name", Text("") }, { "Price", Text("") }, { "Status", Text("") }, { "Alert", Live<bool>(false) },
                        { "Selected", Live<bool>(false) }, { "Available", Live<bool>(false) }, { "Paid", Live<float>(0.0f) }, { "Built", Live<float>(0.0f) },
                        { "Picture", Plain("") }, { "Has classic picture", Plain(false) }, { "Enter", Sink() }, { "Leave", Sink() }, { "Click", Sink() },
                        { "Double click", Sink() }, { "Right click", Sink() } }));
                pshare->SetValue(share);
                pimage->Update();
                pimage->Update();
                TRef<PictureContext> pcontext = new PictureContext(size.X(), size.Y());
                pcontext->FillInfinite(Color(1, 1, 1));
                pimage->Render(pcontext);
                return pcontext->GetBrightness();
            };
            const float dark = fnBrightness(0, 1.0f), clear = fnBrightness(0, 0.05f), clearWithRows = fnBrightness(5, 0.05f);
            REQUIRE(clear > dark);
            CHECK(clearWithRows < clear);   // the rows are there
            CHECK(clear - clearWithRows < (clear - dark) / 10);   // 2 of 100 with a ground that fades, and more than 20 with a solid one
        }
    }

    // Job 10a. The rest of a movable part is in src/UnitTests/hudplaces_tests.cpp
    TEST_CASE("the chat of the flying screen has exactly as many lines as the player chose, 1 to 20, and never leaves the screen")
    {
        ScriptRunner runner;
        for (bool bModernPlaces : { false, true }) {
            for (const WinPoint& size : c_sizes) {
                Values values = GetFlyingValues(bModernPlaces);
                for (const char* sz : { "Room title", "Room countdown", "News 1", "News 2", "News 3", "News 4" })
                    values[sz] = Text("");      // these would take room from it
                TRef<ContainerList> plines = new ContainerList({});
                for (int i = 0; i < 30; ++i)
                    plines->InsertAtEnd(new UiObjectContainer({ { "Red", Plain(1.0f) }, { "Green", Plain(1.0f) }, { "Blue", Plain(1.0f) }, { "Leader", Plain(false) },
                        { "Name", Text("Pilot:") }, { "Text", Text("Hello") } }));
                values["Chat lines"] = Items(plines);
                for (const char* sz : { "Chat page up", "Chat page down", "Chat newest" })
                    values[sz] = Source();
                TRef<SimpleModifiableValue<float>> prows = new SimpleModifiableValue<float>(1.0f), pmode = new SimpleModifiableValue<float>(0.0f),
                    px = new SimpleModifiableValue<float>(0.0f), py = new SimpleModifiableValue<float>(0.0f);
                const auto fnLive = [](SimpleModifiableValue<float>* pvalue) { return TypeExposer<TRef<Number>>::Create((Number*)pvalue); };
                values["Chat rows"] = fnLive(prows);
                values["Part name"] = Plain("chat");
                values["Part mode"] = fnLive(pmode);
                values["Part x"] = values["Part held x"] = fnLive(px);
                values["Part y"] = values["Part held y"] = fnLive(py);
                PartBox box;
                box.AddTo(values);
                CAPTURE(bModernPlaces);
                CAPTURE(size.X());

                // without this value the script fails, and only after it said where the chat is
                TRef<Image> pfailed = runner.Run("flying/chat.lua", {}, values, size);
                CHECK(pfailed->GetBounds().GetRect().IsEmpty());
                CHECK(box.IsEmpty());

                values["Pointer place"] = AnyPointerPlace();
                TRef<Image> pimage = runner.Run("flying/chat.lua", {}, values, size);
                REQUIRE(!pimage->GetBounds().GetRect().IsEmpty());
                REQUIRE_FALSE(box.IsEmpty());
                for (float mode : { 0.0f, 1.0f, 2.0f }) {   // where the game puts it, where the player did, and held by the mouse
                    for (float corner : { 0.0f, 1.0f }) {
                        pmode->SetValue(mode);
                        px->SetValue(mode == 2 ? corner * 9000 - 100 : corner);
                        py->SetValue(mode == 2 ? corner * 9000 - 100 : corner);
                        for (int cRows = 1; cRows <= 20; ++cRows) {
                            CAPTURE(mode);
                            CAPTURE(corner);
                            CAPTURE(cRows);
                            prows->SetValue((float)cRows);
                            CHECK((int)(box.Height() / box.LineHeight()) == cRows);     // what is around the lines is less than a line high
                            CHECK(box.X() >= 0);
                            CHECK(box.Y() >= 0);
                            CHECK(box.X() + box.Width() <= size.X());
                            CHECK(box.Y() + box.Height() <= size.Y());
                            if (mode > 0) {
                                CHECK(box.X() == corner * (size.X() - box.Width()));
                                CHECK(box.Y() == corner * (size.Y() - box.Height()));
                            }
                        }
                    }
                }
                pimage = nullptr;
                CHECK(box.IsEmpty());
            }
        }
    }

    // Job 10a. It once went over the sector as soon as there was one line more above the orders. A lesson has the same script.
    TEST_CASE("the chat of the live hangar stays under the orders and beside the sector until the player moves it")
    {
        ScriptRunner runner;
        const Actions actions = GetHangarActions();

        const auto fnLive = [](SimpleModifiableValue<float>* pvalue) { return TypeExposer<TRef<Number>>::Create((Number*)pvalue); };
        const auto fnLiveText = [](SimpleModifiableValue<ZString>* pvalue) { return TypeExposer<TRef<StringValue>>::Create((StringValue*)pvalue); };
        for (int cNotices : { 0, 6 }) {
            Values values = GetHangarValues();
            TRef<ContainerList> plines = new ContainerList({}), pnotices = new ContainerList({});
            for (int i = 0; i < 30; ++i)
                plines->InsertAtEnd(new UiObjectContainer({ { "Red", Plain(1.0f) }, { "Green", Plain(1.0f) }, { "Blue", Plain(1.0f) }, { "Leader", Plain(false) },
                    { "Own side", Plain(true) }, { "Name", Text("Pilot:") }, { "Text", Text("Hello") } }));
            for (int i = 0; i < cNotices; ++i)
                pnotices->InsertAtEnd(new UiObjectContainer({ { "Text", Text("You received a payday") } }));
            values["Chat lines"] = Items(plines);
            values["Chat notices"] = Items(pnotices);

            TRef<SimpleModifiableValue<float>> prows = new SimpleModifiableValue<float>(1.0f), pmode = new SimpleModifiableValue<float>(0.0f);
            values["Chat rows"] = fnLive(prows);
            values["Part name"] = Plain("chat");
            values["Part mode"] = fnLive(pmode);
            values["Part x"] = values["Part held x"] = Live<float>(1.0f);
            values["Part y"] = values["Part held y"] = Live<float>(0.0f);
            TRef<SimpleModifiableValue<ZString>> pstrNewOrder = new SimpleModifiableValue<ZString>(ZString()), pstrAboard = new SimpleModifiableValue<ZString>(ZString()),
                pstrLooking = new SimpleModifiableValue<ZString>(ZString());
            values["New order"] = fnLiveText(pstrNewOrder);
            values["Aboard"] = fnLiveText(pstrAboard);
            values["Live looking"] = fnLiveText(pstrLooking);
            TRef<SimpleModifiableValue<bool>> pbViewButtons = new SimpleModifiableValue<bool>(false);   // they stand over the row beside the chat
            values["Live view buttons"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pbViewButtons);
            PartBox box;
            box.AddTo(values);
            TRef<Image> pimage;
            for (const WinPoint& size : { WinPoint(1024, 768), WinPoint(1366, 768), WinPoint(1920, 1080), WinPoint(2560, 1440), WinPoint(3840, 2160) }) {
                CAPTURE(size.X());
                CAPTURE(cNotices);
                if (!pimage)
                    pimage = runner.Run("menubase/livebase.lua", actions, values, size);
                runner.SetSize(size);
                pimage->Update();
                REQUIRE(!pimage->GetBounds().GetRect().IsEmpty());
                REQUIRE_FALSE(box.IsEmpty());

                const bool bNarrow = size.X() < size.Y() * 1.5f;
                const float scale = std::min(size.X() / (bNarrow ? 1024.0f : 1366.0f), size.Y() / 768.0f);
                const float margin = (bNarrow ? 14.0f : 16.0f) * scale;
                const LiveViewSpace space = GetLiveViewSpace((float)size.X(), (float)size.Y());     // the sector is an oval in it
                const auto fnCheck = [&]() {
                    for (bool bNewOrder : { false, true }) {
                        for (bool bAboard : { false, true }) {
                            for (int cRows : { 1, 2, 3, 7, 20 }) {
                                CAPTURE(bNewOrder);
                                CAPTURE(bAboard);
                                CAPTURE(cRows);
                                prows->SetValue((float)cRows);
                                pstrNewOrder->SetValue(bNewOrder ? "goto Garrison" : "");
                                pstrLooking->SetValue(bNewOrder ? "Looking at Aegis" : "");
                                pstrAboard->SetValue(bAboard ? "Gunner 1" : "");

                                // where the player put it, it has every line
                                pmode->SetValue(1.0f);
                                const float fullHeight = box.Height();
                                CHECK(fullHeight >= cRows * box.LineHeight());
                                CHECK(box.X() + box.Width() == size.X());
                                CHECK(box.Y() == 0);

                                // where the game puts it
                                pmode->SetValue(0.0f);
                                CHECK(std::fabs(box.X() - margin) <= 1);
                                CHECK(std::fabs(box.Y() + box.Height() - (size.Y() - margin)) <= 2);
                                CHECK(box.Height() >= std::min(cRows, 3) * box.LineHeight());
                                if (cNotices == 0) {
                                    const int cShown = cRows - (int)std::lround((fullHeight - box.Height()) / box.LineHeight());
                                    CHECK(cShown >= std::min(cRows, bAboard ? 3 : 7));     // there is room for 7 when nobody is in a turret
                                    CHECK(cShown <= cRows);
                                }
                                // the heights of what is over it in livebase.lua and orders.lua. The bar over the chat is at least 14 high, and 6 of it may lie on the orders
                                const float ordersBottom = margin + (27 + (bNewOrder ? 24 : 0) + 28 + 64 + 4 + (bAboard ? 58 : 0) + 8 + 326) * scale;
                                CHECK(box.Y() >= ordersBottom + 5 * scale);
                                const float across = (box.X() + box.Width() - (space.left + space.right) / 2) / ((space.right - space.left) / 2);
                                const float down = (box.Y() - 14 * scale - (space.top + space.bottom) / 2) / ((space.bottom - space.top) / 2);
                                CHECK(across < 0);
                                CHECK(down > 0);
                                CHECK(across * across + down * down >= 1);
                            }
                        }
                    }
                };
                for (bool bViewButtons : { false, true }) {
                    CAPTURE(bViewButtons);
                    pbViewButtons->SetValue(bViewButtons);
                    fnCheck();
                }
            }
        }
    }

    TEST_CASE("the investments and the teams of the live hangar are as large as the game takes them for")
    {
        std::ifstream file(FindScripts() + "\\menubase\\livebase.lua", std::ios::binary);
        const std::string script((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        REQUIRE(!script.empty());
        // the sector goes beside them (GetLiveViewSpace)
        CHECK(script.find("local small_width = " + std::to_string((int)c_livePanelWidth)) != std::string::npos);
        CHECK(script.find("local small_height = " + std::to_string((int)c_livePanelHeight)) != std::string::npos);
    }

    // Job 5a. The line with the countdown was over the buttons and pushed them down as soon as a second player waited, away from a click that was on its way
    TEST_CASE("the buttons of the waiting room in the live hangar stay in place when the countdown comes and goes")
    {
        ScriptRunner runner;
        Mouse mouse;
        int cStart = 0, cSetup = 0;
        Actions actions = GetHangarActions();
        actions["start.match"] = [&cStart]() { ++cStart; return true; };
        actions["open.setup"] = [&cSetup]() { ++cSetup; return true; };
        Values values = GetHangarValues();
        TRef<SimpleModifiableValue<bool>> pbOwner = new SimpleModifiableValue<bool>(true);
        values["Can start match"] = Changing(pbOwner);
        for (const char* sz : { "Chat lines", "Chat notices" })
            values[sz] = Items(new ContainerList({}));
        for (const char* sz : { "Chat rows", "Part x", "Part held x", "Part y", "Part held y", "Part mode" })
            values[sz] = Live<float>(0.0f);
        values["Part name"] = Plain("chat");
        for (const char* sz : { "New order", "Aboard", "Live looking" })
            values[sz] = Text("");
        values["Live view buttons"] = Live<bool>(false);
        TRef<SimpleModifiableValue<ZString>> pstrCountdown = new SimpleModifiableValue<ZString>(ZString());
        values["Countdown"] = TypeExposer<TRef<StringValue>>::Create((StringValue*)pstrCountdown);
        PartBox box;
        box.AddTo(values);
        TRef<Image> pimage = runner.Run("menubase/livebase.lua", actions, values, c_sizes[0]);
        for (const WinPoint& size : c_sizes) {
            runner.SetSize(size);
            for (bool bOwner : { true, false }) {
                CAPTURE(size.X());
                CAPTURE(bOwner);
                pbOwner->SetValue(bOwner);

                // what a click does at each place of the bar, as one letter: s starts the match, g opens Game setup
                const auto fnClicks = [&]() {
                    std::string clicks;
                    pimage->Update();
                    for (int y = 0; y < size.Y() / 5; y += 4) {
                        for (int x = size.X() / 4; x < size.X() * 3 / 4; x += 16) {
                            const Point point((float)x, (float)(size.Y() - y));
                            cStart = cSetup = 0;
                            if (pimage->HitTest(&mouse, point, false).Test(MouseResultHit())) {
                                pimage->Button(&mouse, point, 0, false, true, true);
                                pimage->Button(&mouse, point, 0, true, true, false);
                                pimage->Update();       // only a click changes something
                            }
                            clicks += cStart ? 's' : cSetup ? 'g' : '.';
                        }
                    }
                    return clicks;
                };
                const std::string before = fnClicks();
                CHECK((before.find('s') != std::string::npos) == bOwner);
                CHECK(before.find('g') != std::string::npos);
                pstrCountdown->SetValue("The match starts in 30 seconds");
                CHECK(fnClicks() == before);
                pstrCountdown->SetValue("");
                CHECK(fnClicks() == before);
            }
        }
    }

    // The numbers are over the waiting room, whose buttons have to work meanwhile
    TEST_CASE("the last seconds before the match take no click")
    {
        ScriptRunner runner;
        Mouse mouse;
        for (const WinPoint& size : c_sizes) {
            Values values;
            values["Count"] = Live<float>(3.0f);
            TRef<Image> pimage = runner.Run("global/matchcount.lua", {}, values, size);
            CHECK_FALSE(pimage->HitTest(&mouse, Point(size.X() / 2.0f, size.Y() / 2.0f), false).Test(MouseResultHit()));
        }
    }

    // The briefing no longer opens by itself, so this is the only way to it
    TEST_CASE("the live hangar has a Briefing button in the match after a waiting room, and none in other games")
    {
        ScriptRunner runner;
        Mouse mouse;
        int cBriefing = 0;
        Actions actions = GetHangarActions();
        actions["open.briefing"] = [&cBriefing]() { ++cBriefing; return true; };
        Values values = GetHangarValues();
        for (const char* sz : { "Chat lines", "Chat notices" })
            values[sz] = Items(new ContainerList({}));
        for (const char* sz : { "Chat rows", "Part x", "Part held x", "Part y", "Part held y", "Part mode" })
            values[sz] = Live<float>(0.0f);
        values["Part name"] = Plain("chat");
        for (const char* sz : { "New order", "Aboard", "Live looking" })
            values[sz] = Text("");
        values["Live view buttons"] = Live<bool>(false);
        TRef<SimpleModifiableValue<bool>> pbHasBriefing = new SimpleModifiableValue<bool>(true);
        values["Has briefing"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pbHasBriefing);
        PartBox box;
        box.AddTo(values);
        TRef<Image> pimage = runner.Run("menubase/livebase.lua", actions, values, c_sizes[0]);
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            runner.SetSize(size);

            // the button is left of the right column, under the map
            const auto fnClicks = [&]() {
                cBriefing = 0;
                pimage->Update();
                for (int y = size.Y() / 4; y < size.Y() * 3 / 5; y += 8) {
                    for (int x = size.X() / 2; x < size.X(); x += 8) {
                        const Point point((float)x, (float)(size.Y() - y));
                        if (pimage->HitTest(&mouse, point, false).Test(MouseResultHit())) {
                            pimage->Button(&mouse, point, 0, false, true, true);
                            pimage->Button(&mouse, point, 0, true, true, false);
                            pimage->Update();       // only a click changes something
                        }
                    }
                }
                return cBriefing;
            };
            pbHasBriefing->SetValue(true);
            CHECK(fnClicks() > 0);
            pbHasBriefing->SetValue(false);
            CHECK(fnClicks() == 0);
        }
    }

    // One click on the ship opens the list, and one more takes a ship from it. The list is beside the ship, so a double click on the ship takes none
    TEST_CASE("the list of ships in the live hangar takes the ship that is clicked, never a gray one or our own, and closes with a click beside it")
    {
        ScriptRunner runner;
        Mouse mouse;
        int cToggle = 0, cLoadout = 0, cLaunch = 0, cOther = 0, cUnder = 0;
        Actions actions = GetHangarActions();
        for (auto& action : actions)
            action.second = [&cOther]() { ++cOther; return true; };
        actions["live.ships"] = [&cToggle]() { ++cToggle; return true; };
        actions["open.loadout"] = [&cLoadout]() { ++cLoadout; return true; };
        actions["launch"] = [&cLaunch]() { ++cLaunch; return true; };
        Values values = GetHangarValues();
        for (const char* sz : { "Chat lines", "Chat notices" })
            values[sz] = Items(new ContainerList({}));
        for (const char* sz : { "Chat rows", "Part x", "Part held x", "Part y", "Part held y", "Part mode" })
            values[sz] = Live<float>(0.0f);
        values["Part name"] = Plain("chat");
        for (const char* sz : { "New order", "Aboard", "Live looking" })
            values[sz] = Text("");
        values["Live view buttons"] = Live<bool>(true); // some of them are under the list
        values["Ship"] = Text("Fighter");
        values["Live other ships"] = Live<bool>(true);

        // a free one, our own, a gray one and one more to take. Then the third can be paid
        int rgcTaken[4] = {};
        TRef<SimpleModifiableValue<bool>> pbGray = new SimpleModifiableValue<bool>(true);
        TRef<ContainerList> pships = new ContainerList({});
        for (int i = 0; i < 4; ++i) {
            int& cTaken = rgcTaken[i];
            pships->InsertAtEnd(new UiObjectContainer({ { "Name", Text("Stealth Fighter") }, { "Price", Text(i == 1 ? "" : "$250") },
                { "Note", Text(i == 1 ? "Flying now" : i == 2 ? "$50 short" : "") }, { "Now", Live<bool>(i == 1) },
                { "Gray", i == 2 ? TypeExposer<TRef<Boolean>>::Create((Boolean*)pbGray) : Live<bool>(false) },
                { "Click", TypeExposer<TRef<IEventSink>>::Create((IEventSink*)new CallbackSink([&cTaken]() { ++cTaken; return true; })) } }));
        }
        values["Live ships"] = Items(pships);
        TRef<SimpleModifiableValue<bool>> pbOpen = new SimpleModifiableValue<bool>(false);
        values["Live ships open"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pbOpen);
        TRef<SimpleModifiableValue<bool>> pbTaken = new SimpleModifiableValue<bool>(false);
        values["Live ship just taken"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pbTaken);
        PartBox box;
        box.AddTo(values);
        TRef<Image> pimage = runner.Run("menubase/livebase.lua", actions, values, c_sizes[0]);
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            runner.SetSize(size);

            // what a click does at each place of the right half, as one letter: s opens or closes the list, 1 to 4 takes that ship, o is any other button
            const auto fnClicks = [&]() {
                std::string clicks;
                pimage->Update();
                for (int y = 4; y < size.Y(); y += 8) {
                    for (int x = size.X() / 3; x < size.X(); x += 16) {
                        const Point point((float)x, (float)(size.Y() - y));
                        cToggle = cLoadout = cLaunch = cOther = 0;
                        std::fill(std::begin(rgcTaken), std::end(rgcTaken), 0);
                        if (pimage->HitTest(&mouse, point, false).Test(MouseResultHit())) {
                            pimage->Button(&mouse, point, 0, false, true, true);
                            pimage->Button(&mouse, point, 0, true, true, false);
                            pimage->Update();       // only a click changes something
                        }
                        const int iTaken = (int)(std::find(std::begin(rgcTaken), std::end(rgcTaken), 1) - std::begin(rgcTaken));
                        clicks += iTaken < 4 ? (char)('1' + iTaken) : cToggle ? 's' : cLoadout ? 'l' : cLaunch ? 'g' : cOther ? 'o' : '.';
                    }
                }
                return clicks;
            };
            const auto fnHas = [](const std::string& clicks, char c) { return clicks.find(c) != std::string::npos; };

            pbGray->SetValue(true);
            const std::string closed = fnClicks();
            CHECK(fnHas(closed, 's'));
            CHECK(fnHas(closed, 'l'));
            CHECK(fnHas(closed, 'g'));
            CHECK_FALSE(fnHas(closed, '1'));

            pbOpen->SetValue(true);
            const std::string open = fnClicks();
            CHECK(fnHas(open, '1'));
            CHECK_FALSE(fnHas(open, '2'));
            CHECK_FALSE(fnHas(open, '3'));
            CHECK(fnHas(open, '4'));
            CHECK_FALSE(fnHas(open, 'l')); // a click elsewhere only closes it
            CHECK_FALSE(fnHas(open, 'g'));
            CHECK_FALSE(fnHas(open, 'o'));
            REQUIRE(open.size() == closed.size());
            int cShipTakes = 0;
            for (size_t i = 0; i < open.size(); ++i)
                cShipTakes += closed[i] == 's' && open[i] != 's';
            CHECK(cShipTakes == 0); // the second click of a double click on the ship

            pbGray->SetValue(false);
            CHECK(fnHas(fnClicks(), '3'));

            // the second click of a double click on a row does nothing, and everything beside the list works at once
            pbOpen->SetValue(false);
            pbTaken->SetValue(true);
            const std::string taken = fnClicks();
            REQUIRE(taken.size() == closed.size());
            int cThrough = 0, cLost = 0;
            for (size_t i = 0; i < taken.size(); ++i) {
                cUnder += open[i] != 's' && closed[i] == 'o';
                cThrough += open[i] != 's' && taken[i] != '.';
                cLost += open[i] == 's' && taken[i] != closed[i];
            }
            CHECK(cThrough == 0);
            CHECK(cLost == 0);
            CHECK(fnHas(taken, 'g'));

            pbTaken->SetValue(false);
            CHECK(fnClicks() == closed);
        }
        CHECK(cUnder > 0); // or the test above would prove nothing
    }

    // Items 12 and 15 of the roadmap. What a click does at each place of the screen: 0 to 6 is a door, g is Launch, the letters a to d are the ships of the list
    TEST_CASE("the live hangar has a button for each door and none for a door that isn't there, and Launch takes no click before it is open")
    {
        ScriptRunner runner;
        Mouse mouse;
        std::string did;
        Actions actions = GetHangarActions();
        for (auto& action : actions)
            action.second = []() { return true; };
        actions["launch"] = [&did]() { did += 'g'; return true; };
        for (int i = 0; i <= 6; ++i)
            actions["door." + std::to_string(i)] = [&did, i]() { did += (char)('0' + i); return true; };
        Values values = GetHangarValues();
        for (const char* sz : { "Chat lines", "Chat notices" })
            values[sz] = Items(new ContainerList({}));
        for (const char* sz : { "Chat rows", "Part x", "Part held x", "Part y", "Part held y", "Part mode" })
            values[sz] = Live<float>(0.0f);
        values["Part name"] = Plain("chat");
        for (const char* sz : { "New order", "Aboard", "Live looking", "Live base 1", "Live base 2" })
            values[sz] = Text("");
        values["Live view buttons"] = Live<bool>(true);
        TRef<ContainerList> pships = new ContainerList({});
        for (int i = 0; i < 4; ++i)
            pships->InsertAtEnd(new UiObjectContainer({ { "Name", Text("Stealth Fighter") }, { "Price", Text("$250") }, { "Note", Text("") }, { "Now", Live<bool>(false) },
                { "Gray", Live<bool>(false) }, { "Click", TypeExposer<TRef<IEventSink>>::Create((IEventSink*)new CallbackSink([&did, i]() { did += (char)('a' + i); return true; })) } }));
        values["Live ships"] = Items(pships);
        TRef<SimpleModifiableValue<bool>> pbShips = new SimpleModifiableValue<bool>(false), pbLaunch = new SimpleModifiableValue<bool>(true);
        values["Live ships open"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pbShips);
        values["Launch open"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pbLaunch);
        TRef<SimpleModifiableValue<float>> pfDoors = new SimpleModifiableValue<float>(0.0f), pfLit = new SimpleModifiableValue<float>(0.0f);
        values["Door count"] = TypeExposer<TRef<Number>>::Create((Number*)pfDoors);
        values["Lit door"] = TypeExposer<TRef<Number>>::Create((Number*)pfLit);
        values["Door hint"] = Text("Door 2 faces the aleph to Alpha Centauri.");
        TRef<SimpleModifiableValue<float>> rgpfX[6], rgpfY[6];
        for (int i = 0; i < 6; ++i) {
            rgpfX[i] = new SimpleModifiableValue<float>(-1.0f);
            rgpfY[i] = new SimpleModifiableValue<float>(-1.0f);
            values["Door " + std::to_string(i + 1) + " x"] = TypeExposer<TRef<Number>>::Create((Number*)rgpfX[i]);
            values["Door " + std::to_string(i + 1) + " y"] = TypeExposer<TRef<Number>>::Create((Number*)rgpfY[i]);
        }
        PartBox box;
        box.AddTo(values);
        TRef<Image> pimage = runner.Run("menubase/livebase.lua", actions, values, c_sizes[0]);
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            runner.SetSize(size);
            const auto fnClicks = [&]() {
                std::set<char> found;
                pimage->Update();
                for (int y = 4; y < size.Y(); y += 8) {
                    for (int x = 4; x < size.X(); x += 12) {
                        const Point point((float)x, (float)(size.Y() - y));
                        did.clear();
                        if (pimage->HitTest(&mouse, point, false).Test(MouseResultHit())) {
                            pimage->Button(&mouse, point, 0, false, true, true);
                            pimage->Button(&mouse, point, 0, true, true, false);
                        }
                        CHECK(did.size() <= 1);     // never two things with one click
                        found.insert(did.begin(), did.end());
                    }
                }
                return std::string(found.begin(), found.end());
            };
            for (int cDoors = 0; cDoors <= 6; ++cDoors) {
                CAPTURE(cDoors);
                pfDoors->SetValue((float)cDoors);
                pfLit->SetValue((float)(cDoors > 1 ? cDoors : 0));
                const std::string doors = cDoors > 1 ? std::string("0123456").substr(0, cDoors + 1) : ""; // with one door there is nothing to choose
                pbLaunch->SetValue(true);
                CHECK(fnClicks() == doors + "g");
                pbLaunch->SetValue(false);
                CHECK(fnClicks() == doors);
                pbShips->SetValue(true);
                CHECK(fnClicks() == "abcd");        // the list of ships still opens, with all its rows
                pbShips->SetValue(false);
            }
            // The numbers on the doors in the picture. One that is hidden takes no click, and the list of ships lies over them
            pfDoors->SetValue(0.0f);
            for (int i = 0; i < 3; ++i) {
                rgpfX[i]->SetValue(std::floor(size.X() * (0.42f + 0.05f * i)));
                rgpfY[i]->SetValue(std::floor(size.Y() * 0.45f));
            }
            CHECK(fnClicks() == "123");
            pbShips->SetValue(true);
            CHECK(fnClicks() == "abcd");
            pbShips->SetValue(false);
            rgpfX[1]->SetValue(-1.0f);
            CHECK(fnClicks() == "13");
            for (int i = 0; i < 3; ++i)
                rgpfX[i]->SetValue(-1.0f);
            CHECK(fnClicks() == "");
        }
    }

    // Job 10b. The large map in space and the one of the command view say their place in the same way as this map
    TEST_CASE("every other part of the HUD goes to all four corners at any size, never leaves the screen, and goes back to where it started")
    {
        const struct { const char* szPart; const char* szPanel; } parts[] = {
            { "target", "target" }, { "tips", "tips" }, { "news", "news" }, { "news", "vote" }, { "news", "room" },
            { "weapons", "weapons" }, { "cargo", "cargo" }, { "map", "flight_map" },
        };
        ScriptRunner runner;
        const auto fnLive = [](SimpleModifiableValue<float>* pvalue) { return TypeExposer<TRef<Number>>::Create((Number*)pvalue); };
        for (const auto& part : parts) {
            CAPTURE(part.szPanel);
            Values values = GetFlyingValues(false);
            values["Has vote"] = Live<bool>(true);
            values["Cargo rows"] = values["Weapon rows"];
            values["Pointer place"] = AnyPointerPlace();

            typedef std::function<void(sol::this_state, int, TRef<PointValue>, TRef<FontValue>, TRef<Number>)> MapFunction;
            values["Map place"] = TypeExposer<MapFunction>::Create(MapFunction([](sol::this_state, int, TRef<PointValue>, TRef<FontValue>, TRef<Number>) {}));
            for (const char* sz : { "Map modern", "Map flash", "Map note is warning", "Map counts open", "Map has large" })
                values[sz] = Live<bool>(true);
            for (const char* sz : { "Map hint", "Map name", "Map note", "Map assets", "Map rocks" })
                values[sz] = Text("25");
            for (const char* sz : { "Map sectors", "Map links" })
                values[sz] = Items(new ContainerList({}));
            for (const char* sz : { "Map toggle counts", "Map toggle large", "Map leave" })
                values[sz] = Sink();
            for (const char* sz : { "Map move", "Map press", "Map drag", "Map release", "Map right press" })
                values[sz] = TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([](Point) { return true; }));

            TRef<SimpleModifiableValue<float>> pmode = new SimpleModifiableValue<float>(0.0f), pscale = new SimpleModifiableValue<float>(1.0f),
                px = new SimpleModifiableValue<float>(0.0f), py = new SimpleModifiableValue<float>(0.0f);
            values["Part name"] = Plain(part.szPart);
            values["Part mode"] = values[std::string(part.szPart) + " bar mode"] = fnLive(pmode);
            values["Part x"] = values["Part held x"] = fnLive(px);
            values["Part y"] = values["Part held y"] = fnLive(py);
            values["Part size"] = values["Part scale"] = fnLive(pscale);
            PartBox box;
            box.AddTo(values);
            TRef<Image> pimage;
            for (const WinPoint& size : c_sizes) {
                CAPTURE(size.X());
                if (!pimage)
                    pimage = runner.Run(std::string("flying/") + part.szPanel + ".lua", {}, values, size);
                runner.SetSize(size);
                pimage->Update();
                REQUIRE(!pimage->GetBounds().GetRect().IsEmpty());
                REQUIRE_FALSE(box.IsEmpty());

                const auto fnCheckInside = [&]() {
                    CHECK(box.X() >= 0);
                    CHECK(box.Y() >= 0);
                    CHECK(box.X() + box.Width() <= size.X());
                    CHECK(box.Y() + box.Height() <= size.Y());
                };
                const float xStart = box.X(), yStart = box.Y(), width = box.Width(), height = box.Height();
                CHECK(width > 0);
                CHECK(height > 0);
                fnCheckInside();

                pmode->SetValue(1.0f);
                for (float scale : { 1.0f, c_hudSizeMin, 1.5f, c_hudSizeMax }) {
                    CAPTURE(scale);
                    // as HudPart::Update does it, one step in each frame
                    pscale->SetValue(scale);
                    for (int i = 0; i < 20; ++i)
                        pscale->SetValue(GetHudSizeThatFits(pscale->GetValue(), box.Width(), box.Height(), (float)size.X(), (float)size.Y()));
                    CHECK(std::fabs(box.Width() - width * pscale->GetValue()) <= 3);
                    for (float xCorner : { 0.0f, 1.0f }) {
                        for (float yCorner : { 0.0f, 1.0f }) {
                            CAPTURE(xCorner);
                            CAPTURE(yCorner);
                            px->SetValue(xCorner);
                            py->SetValue(yCorner);
                            fnCheckInside();
                            CHECK(box.X() == xCorner * (size.X() - box.Width()));
                            CHECK(box.Y() == yCorner * (size.Y() - box.Height()));
                        }
                    }
                }

                for (const auto& pvalue : { pmode, px, py })
                    pvalue->SetValue(0.0f);
                pscale->SetValue(1.0f);
                CHECK(box.X() == xStart);
                CHECK(box.Y() == yStart);
                CHECK(box.Width() == width);
                CHECK(box.Height() == height);
            }
        }
    }

    TEST_CASE("a click on a line of the chat that names a sector counts, on the sender's name too, and under a line of several rows")
    {
        Mouse mouse;
        ScriptRunner runner;
        const WinPoint size(2560, 1440);
        int cClicks = 0;
        TRef<ContainerList> plines = new ContainerList({});
        const auto fnAdd = [&](const char* szName, const std::string& strText, bool bNamesSector) {
            plines->InsertAtEnd(new UiObjectContainer({ { "Red", Plain(1.0f) }, { "Green", Plain(1.0f) }, { "Blue", Plain(1.0f) }, { "Leader", Plain(false) },
                { "Name", Text(szName) }, { "Text", Text(strText.c_str()) }, { "Names sector", Plain(bNamesSector) },
                { "Show sector", TypeExposer<TRef<IEventSink>>::Create((IEventSink*)new CallbackSink([&cClicks]() { ++cClicks; return true; })) } }));
        };
        std::string strLong;
        for (int i = 0; i < 25; ++i)
            strLong += "You weren't ready. ";
        fnAdd("HQ", strLong, false);
        fnAdd("Starling@Vet", "we need a probe in wasp", true);
        fnAdd("Starling@Vet", "we need a probe somewhere", false);

        Values values = GetFlyingValues(false);
        values["Pointer place"] = AnyPointerPlace();
        values["Chat lines"] = Items(plines);
        for (const char* sz : { "Chat page up", "Chat page down", "Chat newest" })
            values[sz] = Source();
        TRef<SimpleModifiableValue<bool>> pbClicks = new SimpleModifiableValue<bool>(true);
        values["Chat clicks"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pbClicks);
        PartBox box;
        box.AddTo(values);
        TRef<Image> pimage = runner.Run("flying/chat.lua", {}, values, size);
        REQUIRE_FALSE(box.IsEmpty());
        REQUIRE(box.Height() > box.LineHeight() * 4);   // the long one has several rows

        // Across is from 0 at the left of the box to 1 at the right, and the rows count from the bottom. The height of the point does too, as
        // EngineWindow::HandleMouseMessage has it.
        const auto fnClick = [&](float across, int row) {
            const Point point(box.X() + box.Width() * across, size.Y() - (box.Y() + box.Height() - box.LineHeight() * (row + 0.6f)));
            const int cBefore = cClicks;
            pimage->Update();
            const bool bHit = pimage->HitTest(&mouse, point, false).Test(MouseResultHit());
            for (bool bDown : { true, false }) {
                pimage->Update();
                pimage->Button(&mouse, point, 0, !bDown, true, bDown);
            }
            CHECK(bHit == (cClicks > cBefore));     // everywhere else the click is for what is under the chat
            return cClicks - cBefore;
        };
        for (float across : { 0.05f, 0.35f }) {     // the name and the text
            CAPTURE(across);
            CHECK(fnClick(across, 0) == 0);
            CHECK(fnClick(across, 1) == 1);
            CHECK(fnClick(across, 2) == 0);
            CHECK(fnClick(across, 3) == 0);
        }
        CHECK(fnClick(0.9f, 1) == 0);               // after the end of the text

        // not in the cockpit
        pbClicks->SetValue(false);
        CHECK(fnClick(0.05f, 1) == 0);
        CHECK(fnClick(0.35f, 1) == 0);
    }

    TEST_CASE("a moved part that comes over an older one gets the mouse there, and a pull goes on")
    {
        Mouse mouse;
        TRef<MouseCounter> pbar = new MouseCounter(Rect(100, 100, 500, 130), true), polder = new MouseCounter(Rect(0, 0, 250, 800), false);
        TRef<ModifiableBoolean> pover = new ModifiableBoolean(false);
        const TRef<Image> pparts = new GroupImage(new GroupImage(pbar));
        // as ConsoleImage has them: over the older parts, those, and under them
        TRef<GroupImage> pimage = new GroupImage(polder, new OneOfTwoPlaces(pparts, pover, false));
        pimage->AddImageToTop(new OneOfTwoPlaces(pparts, pover, true));

        // as EngineWindow::HandleMouseMessage does it
        bool bCaptured = false, bHit = false;
        const auto fnMove = [&](const Point& point) {
            MouseResult result = pimage->HitTest(&mouse, point, bCaptured);
            while (result.Test(MouseResultRelease())) {
                pimage->RemoveCapture();
                bCaptured = false;
                result = pimage->HitTest(&mouse, point, bCaptured);
            }
            bHit = result.Test(MouseResultHit());
        };
        const auto fnButton = [&](const Point& point, bool bDown) {
            fnMove(point);
            const MouseResult result = pimage->Button(&mouse, point, 0, bCaptured, bHit, bDown);
            if (result.Test(MouseResultRelease())) {
                pimage->RemoveCapture();
                bCaptured = false;
            }
            else if (result.Test(MouseResultCapture()))
                bCaptured = true;
        };
        const Point onBoth(200, 110), onBar(300, 110), onOlder(50, 600), inSpace(700, 600);
        const auto fnCounts = [&](const Point& point) {     // whether a press there is for the part, also without a move of the mouse before
            const int cBar = pbar->cDown, cOlder = polder->cDown;
            fnButton(point, true);
            fnButton(point, false);
            CHECK_FALSE(bCaptured);
            CHECK(pbar->cDown + polder->cDown == cBar + cOlder + 1);
            return pbar->cDown > cBar;
        };

        CHECK_FALSE(fnCounts(onBoth));      // the older part is over it
        CHECK(fnCounts(onBar));
        pover->SetValue(true);              // the mouse is on it while it changes its place, both ways
        CHECK(fnCounts(onBar));
        pover->SetValue(false);
        CHECK(fnCounts(onBar));
        pover->SetValue(true);
        CHECK(fnCounts(onBoth));
        CHECK_FALSE(fnCounts(onOlder));     // where it isn't, the older one gets the click

        // while it is pulled, its place changes to and fro
        for (bool bStart : { false, true }) {
            pover->SetValue(bStart);
            const int cUp = pbar->cUp;
            fnButton(onBar, true);
            for (bool bOver : { !bStart, bStart, !bStart }) {
                pover->SetValue(bOver);
                for (const Point& point : { onOlder, onBoth, inSpace }) {
                    fnMove(point);
                    CHECK(bCaptured);
                    CHECK(bHit == pbar->GetRect().Inside(point));
                }
            }
            fnButton(inSpace, false);
            CHECK_FALSE(bCaptured);
            CHECK(pbar->cUp == cUp + 1);
        }

        // The two places in two groups, as the bar of "News and votes" has them. The mouse rests on it when a vote comes and goes.
        pimage = new GroupImage(new GroupImage(new OneOfTwoPlaces(pparts, pover, true)), new GroupImage(new OneOfTwoPlaces(pparts, pover, false)));
        for (bool bOver : { true, false, true, false }) {
            CAPTURE(bOver);
            fnMove(onBar);
            pover->SetValue(bOver);
            CHECK(fnCounts(onBar));
        }
        // and it comes and goes during a pull, with the next press right after that
        for (bool bOver : { true, false }) {
            CAPTURE(bOver);
            fnButton(onBar, true);
            pover->SetValue(bOver);
            fnButton(onBar, false);
            CHECK_FALSE(bCaptured);
            CHECK(fnCounts(onBar));
        }
    }

    TEST_CASE("a bar that is pulled goes over the others with its part, and the pull goes on")
    {
        Mouse mouse;
        // two bars of which one lies half over the other, and the part of the second one, under the first
        TRef<MouseCounter> pbarA = new MouseCounter(Rect(100, 100, 500, 130), true), pbarB = new MouseCounter(Rect(300, 100, 700, 130), true),
            ppartA = new MouseCounter(Rect(100, 130, 500, 400), false), ppartB = new MouseCounter(Rect(300, 130, 700, 400), false);
        TRef<WrapImage> pplaceA = new WrapImage(Image::GetEmpty()), pplaceB = new WrapImage(ppartB);
        TRef<GroupImage> pmoved = new GroupImage();
        for (Image* pimage : { (Image*)pplaceA, (Image*)pbarA, (Image*)pplaceB, (Image*)pbarB })
            pmoved->AddImageToTop(pimage);
        const TRef<Image> pimage = new GroupImage(pmoved);

        // as EngineWindow::HandleMouseMessage does it
        bool bCaptured = false, bHit = false;
        const auto fnMove = [&](const Point& point) {
            MouseResult result = pimage->HitTest(&mouse, point, bCaptured);
            while (result.Test(MouseResultRelease())) {
                pimage->RemoveCapture();
                bCaptured = false;
                result = pimage->HitTest(&mouse, point, bCaptured);
            }
            bHit = result.Test(MouseResultHit());
        };
        const auto fnButton = [&](const Point& point, bool bDown) {
            fnMove(point);
            const MouseResult result = pimage->Button(&mouse, point, 0, bCaptured, bHit, bDown);
            if (result.Test(MouseResultRelease())) {
                pimage->RemoveCapture();
                bCaptured = false;
            }
            else if (result.Test(MouseResultCapture()))
                bCaptured = true;
        };
        const auto fnGets = [&](MouseCounter* pcounter, const Point& point) {
            const int c = pcounter->cDown, cAll = pbarA->cDown + pbarB->cDown + ppartA->cDown + ppartB->cDown;
            fnButton(point, true);
            fnButton(point, false);
            CHECK_FALSE(bCaptured);
            CHECK(pbarA->cDown + pbarB->cDown + ppartA->cDown + ppartB->cDown == cAll + 1);
            return pcounter->cDown == c + 1;
        };
        // as ArrangeMoved in flyingpanels.cpp does it
        const auto fnRaise = [&pmoved](WrapImage* pplace, Image* ppart, Image* pbar) {
            pplace->SetImage(ppart);
            pmoved->MoveImageToTop(pplace);
            pmoved->MoveImageToTop(pbar);
        };
        const Point onA(150, 110), onBothBars(400, 110), onBothParts(400, 300), inSpace(900, 600);

        CHECK(fnGets(pbarA, onA));
        CHECK(fnGets(pbarB, onBothBars));
        CHECK(fnGets(ppartB, onBothParts));

        const int cUp = pbarA->cUp;
        fnButton(onA, true);
        CHECK(bCaptured);
        fnRaise(pplaceA, ppartA, pbarA);        // the first move of the pull does it
        for (const Point& point : { onBothBars, onBothParts, inSpace, onA }) {
            fnMove(point);
            CHECK(bCaptured);
            CHECK(bHit == pbarA->GetRect().Inside(point));
        }
        fnButton(inSpace, false);
        CHECK_FALSE(bCaptured);
        CHECK(pbarA->cUp == cUp + 1);
        CHECK(fnGets(pbarA, onBothBars));
        CHECK(fnGets(ppartA, onBothParts));

        // the mouse is on it while the other one goes over it
        fnMove(onBothBars);
        fnRaise(pplaceB, ppartB, pbarB);
        CHECK(fnGets(pbarB, onBothBars));
        CHECK(fnGets(ppartB, onBothParts));
        CHECK(fnGets(pbarA, onA));
    }

    TEST_CASE("a moved part takes the clicks from what it hides, and nothing else")
    {
        Mouse mouse;
        const Rect rectAll(0, 0, 1000, 800);
        bool bSolid = true;
        // the part from 100 to 500 across, with a line of its own that takes clicks, and under it two buttons, one of them half
        TRef<MouseCounter> pline = new MouseCounter(Rect(100, 100, 500, 130), false), pbutton = new MouseCounter(Rect(200, 200, 300, 250), false),
            pbeside = new MouseCounter(Rect(450, 200, 600, 250), false), pspace = new MouseCounter(rectAll, true);
        TRef<Image> ppart = new GroupImage(pline, new HudPartMouse(
            [&bSolid](const Point& point) { return bSolid && Rect(100, 100, 500, 400).Inside(point); }, [&pspace]() -> Image* { return pspace; }));
        // as ConsoleImage has them: the moved parts, the panels, space
        TRef<Image> pimage = new GroupImage(new GroupImage(new WrapImage(ppart)), new GroupImage(pbutton, pbeside), pspace);

        // as EngineWindow::HandleMouseMessage does it
        bool bCaptured = false, bHit = false;
        const auto fnMove = [&](const Point& point) {
            MouseResult result = pimage->HitTest(&mouse, point, bCaptured);
            while (result.Test(MouseResultRelease())) {
                pimage->RemoveCapture();
                bCaptured = false;
                result = pimage->HitTest(&mouse, point, bCaptured);
            }
            bHit = result.Test(MouseResultHit());
        };
        const auto fnButton = [&](const Point& point, int button, bool bDown) {
            fnMove(point);
            const MouseResult result = pimage->Button(&mouse, point, button, bCaptured, bHit, bDown);
            if (result.Test(MouseResultRelease())) {
                pimage->RemoveCapture();
                bCaptured = false;
            }
            else if (result.Test(MouseResultCapture()))
                bCaptured = true;
        };
        const auto fnClick = [&](const Point& point, int button) {
            fnButton(point, button, true);
            fnButton(point, button, false);
        };
        const Point onButton(250, 220), onHalf(480, 220), onOtherHalf(550, 220), onLine(300, 110), onPart(150, 300), inSpace(800, 600);

        for (int button : { 0, 1 }) {
            CAPTURE(button);
            for (const auto& pcounter : { pline, pbutton, pbeside, pspace })
                pcounter->cDown = pcounter->cUp = pcounter->cOther = 0;

            bSolid = true;
            for (const Point& point : { onButton, onHalf, onPart }) {
                fnClick(point, button);
                CHECK_FALSE(bCaptured);
            }
            CHECK(pbutton->cDown + pbeside->cDown + pspace->cDown + pline->cDown == 0);
            CHECK_FALSE(pspace->bOver);         // so no name of something in space either
            fnClick(onLine, button);            // what the part itself does goes on
            CHECK(pline->cDown == 1);
            fnClick(onOtherHalf, button);       // and what is beside it
            CHECK(pbeside->cDown == 1);
            CHECK(pspace->cDown == 0);

            // a pull or a box that starts beside the part, goes over it, and ends there or on the other side
            for (const Point& end : { onButton, inSpace }) {
                pspace->cDown = pspace->cUp = 0;
                fnButton(inSpace, button, true);
                CHECK(bCaptured);
                for (const Point& point : { onPart, onButton, onLine, end })
                    fnMove(point);
                CHECK(bCaptured);
                fnButton(end, button, false);
                CHECK_FALSE(bCaptured);
                CHECK(pspace->cDown == 1);
                CHECK(pspace->cUp == 1);
            }
            CHECK(pbutton->cUp == 0);

            // a press on the part starts nothing, wherever it ends
            pspace->cDown = 0;
            fnButton(onPart, button, true);
            fnMove(inSpace);
            CHECK_FALSE(bCaptured);
            fnButton(inSpace, button, false);
            CHECK_FALSE(bCaptured);
            CHECK(pspace->cDown == 0);
            fnClick(inSpace, button);
            CHECK(pspace->cDown == 1);

            // it turns solid while space has the mouse, and the other way around
            for (bool bBefore : { false, true }) {
                pspace->cDown = pspace->cUp = 0;
                bSolid = bBefore;
                fnButton(inSpace, button, true);
                bSolid = !bBefore;
                fnButton(onPart, button, false);
                CHECK_FALSE(bCaptured);
                CHECK(pspace->cDown == 1);
                CHECK(pspace->cUp == 1);
            }

            // over space, or while the mouse flies the ship, everything is as if it weren't there
            pspace->cDown = pbutton->cDown = 0;
            bSolid = true;
            fnMove(onPart);
            bSolid = false;
            fnClick(onPart, button);
            fnClick(onButton, button);
            CHECK(pspace->cDown == 1);
            CHECK(pbutton->cDown == 1);
        }

        // the wheel and the middle button are for the camera, over the part too
        bSolid = true;
        for (int button : { 2, 3, 8, 9 })
            fnClick(onPart, button);
        CHECK(pspace->cOther == 8);
        CHECK_FALSE(bCaptured);
    }

    TEST_CASE("the bar and the corner of a part follow the mouse, and only the pin pins it")
    {
        Mouse mouse;
        ScriptRunner runner;
        const WinPoint size(1366, 768);
        TRef<SimpleModifiableValue<float>> px = new SimpleModifiableValue<float>(400.0f), py = new SimpleModifiableValue<float>(300.0f);
        TRef<SimpleModifiableValue<bool>> pshown = new SimpleModifiableValue<bool>(true);
        std::map<std::string, int> heard;
        Point moved(0, 0);
        const auto fnPoint = [&heard, &moved](const std::string& strName, bool bMoves) {
            return TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([&heard, &moved, strName, bMoves](Point point) {
                ++heard[strName];
                if (bMoves)
                    moved = moved + point;
                return true;
            }));
        };
        Values values = GetFlyingValues(false);
        values["Bar of"] = Plain("chat");
        values["chat bar title"] = Plain("Chat");
        values["chat bar shown"] = TypeExposer<TRef<Boolean>>::Create((Boolean*)pshown);
        values["chat bar loose"] = Live<bool>(true);
        values["chat bar x"] = TypeExposer<TRef<Number>>::Create((Number*)px);
        values["chat bar y"] = TypeExposer<TRef<Number>>::Create((Number*)py);
        values["chat bar width"] = Live<float>(460.0f);
        values["chat bar height"] = Live<float>(125.0f);
        for (const char* sz : { "press", "corner press", "release" })
            values[std::string("chat bar ") + sz] = fnPoint(sz, false);
        values["chat bar drag"] = fnPoint("drag", true);
        values["chat bar pin"] = TypeExposer<TRef<IEventSink>>::Create((IEventSink*)new CallbackSink([&heard]() { ++heard["pin"]; return true; }));

        TRef<Image> pimage = runner.Run("flying/handles.lua", {}, values, size);
        // as EngineWindow::HandleMouseMessage does it, where the height counts from the bottom
        const auto fnMove = [&](const Point& point, bool bHeld) {
            pimage->Update();
            return pimage->HitTest(&mouse, Point(point.X(), size.Y() - point.Y()), bHeld).Test(MouseResultHit());
        };
        const auto fnButton = [&](const Point& point, bool bDown) {
            pimage->Update();
            pimage->Button(&mouse, Point(point.X(), size.Y() - point.Y()), 0, !bDown, true, bDown);
        };

        // the middle of the part itself is free, for what is under it
        CHECK_FALSE(fnMove(Point(600, 360), false));

        CHECK(fnMove(Point(500, 290), false));
        fnButton(Point(500, 290), true);
        for (int i = 1; i <= 10; ++i) {
            fnMove(Point(500.0f + i * 20, 290.0f + i * 5), true);
            px->SetValue(400.0f + i * 20);      // the part goes with it, and the distance has to stay right
            py->SetValue(300.0f + i * 5);
        }
        fnButton(Point(700, 340), false);
        CHECK(heard["press"] == 1);
        CHECK(heard["release"] == 1);
        CHECK(heard["corner press"] == 0);
        CHECK(moved.X() == 200);
        CHECK(moved.Y() == 50);

        // the corner of where it is now
        CHECK(fnMove(Point(600 + 460 - 5, 350 + 125 - 5), false));
        fnButton(Point(600 + 460 - 5, 350 + 125 - 5), true);
        fnButton(Point(600 + 460 - 5, 350 + 125 - 5), false);
        CHECK(heard["corner press"] == 1);
        CHECK(heard["press"] == 1);

        // the right end of the bar
        CHECK(fnMove(Point(600 + 460 - 8, 340), false));
        fnButton(Point(600 + 460 - 8, 340), true);
        fnButton(Point(600 + 460 - 8, 340), false);
        CHECK(heard["pin"] == 1);
        CHECK(heard["press"] == 1);

        pshown->SetValue(false);
        CHECK_FALSE(fnMove(Point(700, 340), false));
    }
}
