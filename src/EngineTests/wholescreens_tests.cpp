// The scripts of whole screens, run with made-up values in the real UiEngine and painted without a window. A script that asks for
// something that isn't there, or that draws nothing, fails here instead of showing the old screen in the game.
//
// With HELIUM_PICTURES_OUT set to a folder the pictures are saved there, one .png for each screen and size, to look at.
//
// The fonts of the screens keep their textures until the end. The tests run in the order of the files' names, so nothing may come after
// this one: the tests of the texture calls need places that are free.
#include "surfaceengine.h"
#include "d3dxpictures.h"
#include "enginedevice.h"
#include "picturecontext.h"

#include <BackendDX9.h>
#include <ui.h>
#include <FileLoader.h>
#include "doctest/doctest.h"

#include <algorithm>
#include <functional>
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
    std::string FindArtwork()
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

    class ArtworkLoader : public IFileLoader {
    private:
        std::string m_strFolder;

    public:
        ArtworkLoader(const std::string& strFolder) : m_strFolder(strFolder) {}

        bool        HasFile(const ZString& path) override { return !FindFilePath(path).IsEmpty(); }
        ZString     GetFilePath(const ZString& path) override { return FindFilePath(path); }
        TRef<ZFile> GetFile(const ZString&) override { return nullptr; }
        ZString     FindFilePath(const ZString& path) override
        {
            const std::string strFile = m_strFolder + "\\" + (const char*)(PCC)path;
            return GetFileAttributesA(strFile.c_str()) == INVALID_FILE_ATTRIBUTES ? ZString() : ZString(strFile.c_str());
        }
    };

    // The engine's side of a script. Fonts and drawings are textures of a device that draws nothing.
    class Drawer {
    public:
        TRef<SurfaceEngine> pengine;
        TRef<UiEngine>      pui;

        Drawer()
        {
            UseEngineDevice(GetTestDevice(), true);
            CVRAMManager::Get()->Initialise();
            UiEngine::SetGlobalFileLoader(std::make_shared<ArtworkLoader>(FindArtwork()));
            // why a script failed
            if (!GetVariable("HELIUM_PICTURES_OUT").empty())
                UiEngine::m_stringLogPath = GetVariable("HELIUM_PICTURES_OUT") + "\\lua.log";
            pengine = new SurfaceEngine();
            pui = UiEngine::Create(nullptr, pengine, nullptr, [](std::string) {});
        }
        ~Drawer()
        {
            pui = nullptr;
            pengine = nullptr;
            UiEngine::SetGlobalFileLoader(nullptr);
            UiEngine::m_stringLogPath = "";
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
        }

        // Checks that the script runs, stays inside the window and writes something, and hands back what it wrote, for each size.
        // It runs once and then gets each size, as when the player changes the size of the game's window: that is much quicker than to
        // run it for each. fnPlace changes the values that go with a size
        std::vector<std::vector<PictureContext::Text>> Draw(const std::string& strName, const std::string& strScript, const Actions& actions,
                  const Values& values, const std::vector<WinPoint>& sizes, const std::function<void(const WinPoint&)>& fnPlace = nullptr)
        {
            TRef<Image> pimage;
            std::vector<std::vector<PictureContext::Text>> texts;
            for (const WinPoint& size : sizes) {
                pengine->psize->SetValue(size);
                if (fnPlace)
                    fnPlace(size);
                if (!pimage)
                    pimage = pui->LoadImageFromLua(UiScreenConfiguration::Create(strScript, actions, values));
                texts.push_back(Draw(strName, strScript, pimage, size));
            }
            return texts;
        }

    private:
        std::vector<PictureContext::Text> Draw(const std::string& strName, const std::string& strScript, Image* pimage, const WinPoint& size)
        {
            CAPTURE(strScript);
            CAPTURE(size.X());
            pimage->Update();
            // the game shrinks a screen that is larger than the window
            const Rect bounds = pimage->GetBounds().GetRect();
            REQUIRE(!bounds.IsEmpty());
            CHECK(bounds.XMin() >= 0);
            CHECK(bounds.YMin() >= 0);
            CHECK(bounds.XMax() == size.X());
            CHECK(bounds.YMax() == size.Y());

            // nothing looks at the pixels unless they are saved
            const std::string folder = GetVariable("HELIUM_PICTURES_OUT");
            TRef<PictureContext> pcontext = new PictureContext(size.X(), size.Y(), !folder.empty());
            pimage->Render(pcontext);
            CHECK(!pcontext->GetTexts().empty());
            if (!folder.empty()) {
                const std::string file = folder + "\\" + strName + "-" + std::to_string(size.X()) + "x" + std::to_string(size.Y()) + ".png";
                CHECK(pcontext->Save(std::wstring(file.begin(), file.end())));
            }
            return pcontext->GetTexts();
        }
    };

    std::shared_ptr<Exposer> LiveText(const std::string& str)
    {
        return TypeExposer<TRef<TStaticValue<ZString>>>::Create((TStaticValue<ZString>*)new SimpleModifiableValue<ZString>(ZString(str.c_str())));
    }
    std::shared_ptr<Exposer> LiveValue(float value)
    {
        return TypeExposer<TRef<TStaticValue<float>>>::Create((TStaticValue<float>*)new SimpleModifiableValue<float>(value));
    }
    std::shared_ptr<Exposer> LiveValue(bool value)
    {
        return TypeExposer<TRef<TStaticValue<bool>>>::Create((TStaticValue<bool>*)new SimpleModifiableValue<bool>(value));
    }
    std::shared_ptr<Exposer> Plain(bool value) { return TypeExposer<bool>::Create(value); }
    std::shared_ptr<Exposer> Plain(float value) { return TypeExposer<float>::Create(value); }
    std::shared_ptr<Exposer> Plain(const char* value) { return TypeExposer<std::string>::Create(value); }
    std::shared_ptr<Exposer> Items(ContainerList* plist) { return TypeExposer<TRef<ContainerList>>::Create(plist); }
    std::shared_ptr<Exposer> EventSource() { return TypeExposer<TRef<IEventSource>>::Create((IEventSource*)new EventSourceImpl()); }

    bool Nothing() { return true; }

    // Where the game shows one of its pictures
    class StandIn : public Image
    {
        const Rect m_rect;
        void CalcBounds() override { m_bounds.SetRect(m_rect); }

    public:
        StandIn(float width, float height) : m_rect(0, 0, width, height) {}
        void Render(Context* pcontext) override { pcontext->FillRect(m_rect, Color(0.25f, 0.3f, 0.45f)); }
    };

    Values WithColor(Values values, float red, float green, float blue)
    {
        values["Red"] = Plain(red);
        values["Green"] = Plain(green);
        values["Blue"] = Plain(blue);
        return values;
    }

    // Of the addresses of this program. They run out before the memory of the PC does
    int GetFreeMegabytes()
    {
        MEMORYSTATUSEX memory = { sizeof(memory) };
        GlobalMemoryStatusEx(&memory);
        return (int)(memory.ullAvailVirtual >> 20);
    }

    const std::vector<WinPoint> c_sizes = { WinPoint(1024, 768), WinPoint(1920, 1080), WinPoint(2560, 1440) };
}

TEST_SUITE("Scripts of whole screens" * doctest::skip(GetFileAttributesA(FindArtwork().c_str()) == INVALID_FILE_ATTRIBUTES))
{
    TEST_CASE("the picture at the start")
    {
        Drawer drawer;
        drawer.Draw("start", "global/start.lua", {}, {}, c_sizes);
    }

    TEST_CASE("the last seconds before the match")
    {
        Drawer drawer;
        for (int count : { 3, 2, 1 })
            drawer.Draw("count-" + std::to_string(count), "global/matchcount.lua", {}, { { "Count", LiveValue((float)count) } }, c_sizes);
    }

    TEST_CASE("the results")
    {
        const float colors[3][3] = { { 0.95f, 0.75f, 0.3f }, { 0.5f, 0.6f, 1 }, { 0.85f, 0.55f, 0.9f } };
        auto fnMakeRow = [&](const std::vector<std::string>& cells, int team, bool bMine, bool bLeader, bool bPink) {
            Values row = WithColor({ { "Mine", Plain(bMine) }, { "Leader", Plain(bLeader) }, { "Pink", Plain(bPink) } },
                                   colors[team][0], colors[team][1], colors[team][2]);
            for (size_t i = 0; i < cells.size(); i++)
                row["Cell " + std::to_string(i)] = LiveText(cells[i]);
            return new UiObjectContainer(row);
        };

        Actions actions = { { "send", Nothing }, { "save", Nothing }, { "back", Nothing }, { "room", Nothing } };
        for (int i = 0; i < 10; i++) {
            actions["sort.team." + std::to_string(i)] = Nothing;
            actions["sort.player." + std::to_string(i)] = Nothing;
        }

        // usual, and then everything at once with the longest names
        for (bool bFull : { false, true }) {
            const std::string strLongest(24, 'W');
            TRef<ContainerList> pteams = new ContainerList({}), pplayers = new ContainerList({}), plines = new ContainerList({});
            const char* const teams[] = { "Iron Fist", "Belter Union", "Copper Saints" };
            for (int i = 0; i < (bFull ? 6 : 2); i++)
                pteams->InsertAtEnd(fnMakeRow({ std::to_string(i + 1), bFull ? strLongest : teams[i], "6", "2", "0", "1", bFull ? "1048" : "48", "31" },
                                              i % 3, false, false, false));
            const char* const names[] = { "Kestrel", "Dunmore", "Halcyon", "Vesper_9", "Tamsin", "Orrery", "Quillon" };
            for (int i = 0; i < (bFull ? 80 : 14); i++)
                pplayers->InsertAtEnd(fnMakeRow({ std::to_string(i + 1), bFull && i % 2 ? strLongest : names[i % 7], bFull ? "Rear Admiral of WWWW" : "Lieutenant",
                                                  "3", "1", bFull ? "14120" : "412", "19", "14", "28", bFull ? "11:59" : "0:42" }, i % 3 % (bFull ? 3 : 2),
                                                i == 2, i < 2, bFull && i % 4 == 3));
            const char* const said[] = { "Good game, everyone.", "That last bomber run was something.", "scores saved to scores-2026-12-15_20.42.xml" };
            for (int i = 0; i < (bFull ? 40 : 3); i++)
                plines->InsertAtEnd(new UiObjectContainer(WithColor({ { "Name", LiveText(bFull ? strLongest + " (all):" : std::string(names[i]) + ":") },
                    { "Text", LiveText(said[i % 3]) }, { "Own side", Plain(i % 2 == 0) }, { "Leader", Plain(i == 1) } }, 1, 0.8f, 0.4f)));

            const Values values = {
                { "Title", LiveText(bFull ? "You have been defeated." : "You are victorious!") },
                { "Reason", LiveText(bFull ? strLongest + " won by destroying every base of " + strLongest + " and all the others." : "Iron Fist won by destroying every enemy base.") },
                { "Next label", LiveText(bFull ? "Next waiting room in" : "Next game in") }, { "Next value", LiveText(bFull ? "28 s" : "1:45") },
                { "Way out", LiveValue(bFull ? 1.0f : 0.0f) }, { "Squad game", Plain(bFull) }, { "Shows ejects", LiveValue(bFull) }, { "Has pink", LiveValue(bFull) },
                { "Teams", Items(pteams) }, { "Team sort", LiveValue(6.0f) }, { "Team highest first", LiveValue(true) },
                { "Players", Items(pplayers) }, { "Player sort", LiveValue(bFull ? 9.0f : 5.0f) }, { "Player highest first", LiveValue(!bFull) },
                { "Chat lines", Items(plines) }, { "Chat text size", LiveValue(2.0f) },
                { "Chat page up", EventSource() }, { "Chat page down", EventSource() }, { "Chat newest", EventSource() },
                { "Typed", LiveText(bFull ? std::string(40, 'W') + " and this is where the cursor is, at the end of a text that is too long for its line" : "") },
            };
            Drawer drawer;
            drawer.Draw(bFull ? "results-full" : "results", "global/results.lua", actions, values, c_sizes);
        }
    }

    TEST_CASE("the training screens")
    {
        const char* const lessons[][2] = {
            { "Introduction", "Introduction to Helium Run and the hangar." },
            { "Basic flight", "Learn the basics of spaceflight." },
            { "Basic weaponry", "Learn how to use the weapon and targeting systems." },
            { "Enemy engagement", "Learn about intersector travel and economics." },
            { "Command view", "Train to become a mission commander." },
            { "Practice arena", "Practice your combat skills in a simulated arena." },
            { "Support role 1 (nanning)", "Learn how to repair ships and stations." },
        };
        Drawer drawer;
        const int cLessons = (int)std::size(lessons);
        for (int chosen : { 1, 6 }) {
            TRef<ContainerList> plist = new ContainerList({});
            Values values = { { "Lessons", Items(plist) }, { "Lesson count", Plain((float)cLessons) }, { "Chosen", LiveValue((float)chosen) } };
            for (int i = 0; i < cLessons; i++) {
                const auto fnSink = []() { return TypeExposer<TRef<IEventSink>>::Create((IEventSink*)new CallbackSink(Nothing)); };
                plist->InsertAtEnd(new UiObjectContainer(Values({
                    { "Index", Plain((float)i) }, { "Name", Plain(lessons[i][0]) }, { "Text", Plain(lessons[i][1]) }, { "Chosen", LiveValue(i == chosen) },
                    { "Click", fnSink() }, { "Double click", fnSink() },
                })));
                const std::string strIndex = std::to_string(i);
                values["Name " + strIndex] = Plain(lessons[i][0]);
                values["Text " + strIndex] = Plain(lessons[i][1]);
                // the game's pictures are of this size
                values["Picture " + strIndex] = TypeExposer<TRef<Image>>::Create((Image*)new StandIn(400, 327));
            }
            drawer.Draw("training-" + std::to_string(chosen + 1), "global/training.lua", { { "launch", Nothing }, { "back", Nothing } }, values, c_sizes);
        }

        // a lesson that has no slides of its own in training/lessons.lua or not as many as voices, and some that do: pictures, rings, the longest words
        struct Slide { const char* szName; const char* szLesson; int count; int slide; bool bOwn; };
        const Slide slides[] = {
            { "slides", "tm_9_unknown", 12, 10, false }, { "slides-count", "tm_1_introduction", 14, 2, false }, { "slides-story", "tm_1_introduction", 15, 2, true },
            { "slides-hangar", "tm_1_introduction", 15, 11, true }, { "slides-loadout", "tm_3_basic_weaponry", 13, 9, true }, { "slides-command", "tm_5_command_view", 26, 16, true },
            { "slides-build", "tm_5_command_view", 26, 22, true }, { "slides-nanite", "tm_8_nanite", 5, 5, true }, { "slides-after", "tm_4_enemy_engagement_post", 1, 1, true },
        };
        for (const Slide& slide : slides) {
            const auto fnNumber = []() { return TRef<SimpleModifiableValue<float>>(new SimpleModifiableValue<float>(0.0f)); };
            const TRef<SimpleModifiableValue<float>> px = fnNumber(), py = fnNumber(), pwidth = fnNumber(), pheight = fnNumber();
            const auto fnLive = [](SimpleModifiableValue<float>* pvalue) { return TypeExposer<TRef<TStaticValue<float>>>::Create((TStaticValue<float>*)pvalue); };
            const auto fnPlace = [&](const WinPoint& size) {
                // as Slideshow::PlaceSlide does it
                const float x = (float)size.X(), y = (float)size.Y(), scale = std::min(x / 1024, y / 768);
                const float width = floorf(800 * scale + 0.5f), height = floorf(600 * scale + 0.5f);
                px->SetValue(floorf((x - width) / 2));
                py->SetValue(floorf((y - 768 * scale) / 2 + 64 * scale));
                pwidth->SetValue(width);
                pheight->SetValue(height);
            };
            const auto pbOwn = std::make_shared<bool>(!slide.bOwn);
            const std::string strCount = "Slide " + std::to_string(slide.slide) + " of " + std::to_string(slide.count);
            const Values values = {
                { "Title", Plain("Support role 1 (nanning)") }, { "Slide", LiveText(strCount.c_str()) }, { "Lesson", Plain(slide.szLesson) },
                { "Slide count", Plain((float)slide.count) }, { "Slide number", LiveValue((float)slide.slide) },
                { "Own slides", TypeExposer<std::function<void(bool)>>::Create([pbOwn](bool bOwn) { *pbOwn = bOwn; }) },
                { "Picture x", fnLive(px) }, { "Picture y", fnLive(py) }, { "Picture width", fnLive(pwidth) }, { "Picture height", fnLive(pheight) },
            };
            drawer.Draw(slide.szName, "global/slides.lua", { { "next", Nothing }, { "leave", Nothing } }, values, c_sizes, fnPlace);
            CHECK(*pbOwn == slide.bOwn);
        }
    }

    TEST_CASE("the help")
    {
        // every key that the script asks for, with the longest text that fits on one
        const auto fnText = [](const std::string& str) { return Plain(str.c_str()); };
        for (bool bFull : { false, true }) {
            Values values;
            for (int vk = 1; vk < 256; vk++) {
                const bool bLetter = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9');
                const std::string strKey = std::to_string(vk);
                values["Key name " + strKey] = fnText(bLetter ? std::string(1, (char)vk) : vk >= 112 && vk <= 123 ? "F" + std::to_string(vk - 111) : "Delete");
                values["Key text " + strKey] = fnText(bFull ? "Thruster downwards" : vk % 5 == 0 ? "" : "Friendly miner");
                values["Key group " + strKey] = Plain((float)(!bFull && vk % 5 == 0 ? 0 : 1 + vk % 4));
            }
            values["Other keys"] = fnText(bFull ? "Num 5: Free look, F13: Boost, Num Lock: Target friendly, Num 1: Friendly bomber" : "");
            const int most[] = { 10, 10, 7, 6, 9, 8, 6 };
            for (int section = 0; section < 7; section++) {
                values["Count " + std::to_string(section)] = Plain((float)most[section]);
                for (int i = 0; i < most[section]; i++) {
                    const std::string strLine = std::to_string(section) + "." + std::to_string(i);
                    values["Keys " + strLine] = fnText(i == 4 ? "Shift+T F U I O B H J K" : bFull ? "Page Down or Backspace" : "Tab, S, A, D");
                    values["Text " + strLine] = fnText(bFull ? "Enemy base, miner, bomber" : "Thrust");
                }
            }
            values["Map text"] = fnText("Press Backspace to switch mouse mode. Hover over a sector to look at it. Left click to set autopilot. "
                                        "In-base and in-flight menus work differently.");
            values["Scout text"] = fnText("Always load a Nanite gun in cargo. Press Ctrl+1 to switch it with the Gat gun.");
            values["Hint"] = fnText(bFull ? "" : "If you don't see a mouse pointer in flight, press V.");
            Drawer drawer;
            for (bool bKeyboard : { false, true }) {
                std::vector<WinPoint> sizes;
                for (const WinPoint& size : c_sizes) {
                    // as in helppanel.cpp
                    if ((std::min(size.X() / 1280.0f, size.Y() / 720.0f) >= 1.25f) == bKeyboard)
                        sizes.push_back(size);
                }
                REQUIRE(!sizes.empty());
                values["Keyboard"] = Plain(bKeyboard);
                drawer.Draw(bFull ? "help-full" : "help", "global/help.lua", { { "close", Nothing }, { "wiki", Nothing }, { "discord", Nothing } }, values, sizes);
            }
        }
    }

    TEST_CASE("the window with the sliders for transparency")
    {
        const char* const names[] = { "All of them", "Map", "Weapons", "Cargo", "Target", "News and votes", "Messages", "Chat", "Round bars", "Sector window",
            "Live hangar", "Everything else" };
        const auto fnShared = [](float value) { return TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(new SimpleModifiableValue<float>(value)); };
        const int cRows = (int)(sizeof(names) / sizeof(names[0]));
        // as OptionRows in src/WinTrek/optionrows.h gives them
        Values values = { { "Option rows", Plain((float)cRows) }, { "Option count", LiveValue((float)cRows) }, { "Option position", fnShared(0) } };
        Actions actions = { { "put back", Nothing }, { "close", Nothing } };
        for (int i = 0; i < cRows; ++i) {
            const std::string strRow = "Option " + std::to_string(i + 1) + " ";
            const bool bGray = i == 3;
            values[strRow + "kind"] = LiveValue(bGray ? 6.0f : 1.0f);
            values[strRow + "name"] = LiveText(names[i]);
            values[strRow + "description"] = LiveText("");
            values[strRow + "text"] = LiveText(i == 0 ? "Mixed" : bGray ? "Older look" : "100%");
            values[strRow + "on"] = LiveValue(0.0f);
            values[strRow + "fraction"] = fnShared(i / 10.0f);
            actions["press option " + std::to_string(i + 1)] = Nothing;
        }
        Drawer drawer;
        const std::vector<std::vector<PictureContext::Text>> all = drawer.Draw("transparency", "global/transparency.lua", actions, values, c_sizes);
        for (size_t i = 0; i < c_sizes.size(); ++i) {
            const WinPoint& size = c_sizes[i];
            const std::vector<PictureContext::Text>& texts = all[i];
            for (const char* sz : names) {
                CAPTURE(sz);
                const auto found = std::find_if(texts.begin(), texts.end(), [sz](const PictureContext::Text& text) { return text.str == sz; });
                REQUIRE(found != texts.end());      // whole, and not with "..."
                // The round bars and what stands beside them stay free: they start at 291 of 1024 in a narrow window, and at 429 of 1366 in a wide one
                CHECK(found->x + found->width < size.X() * 0.28f);
            }
            for (const PictureContext::Text& text : texts)
                CHECK(text.y + text.height < size.Y());
        }
    }

    // Each picture stays until Lua collects its garbage, and Lua doesn't know how large it is. With one for each link, as large as the map,
    // the game ended after about 90 maps (December 26).
    TEST_CASE("going through the maps in Game setup doesn't fill the memory")
    {
        const int c_maps = 200, c_links = 24, c_sectors = 12;
        const int c_mostMegabytes = 400;    // by calculation about 60 to 120, and over 1000 with one for each link
        TRef<ContainerList> psectors = new ContainerList({}), plinks = new ContainerList({});
        Values values = {
            { "Setup sectors", Items(psectors) }, { "Setup links", Items(plinks) },
            { "Setup checks", Items(new ContainerList({})) }, { "Setup presets", Items(new ContainerList({})) }, { "Setup settings", Items(new ContainerList({})) },
            { "Setup tab", LiveValue(0.0f) }, { "Setup live", LiveValue(1.0f) }, { "Setup typing", LiveValue(0.0f) },
        };
        for (const char* sz : { "Setup start", "Setup ready", "Setup save", "Setup back", "Setup name state", "Setup map steps" })
            values[sz] = LiveValue(2.0f);
        for (const char* sz : { "Setup title", "Setup subtitle", "Setup checks title", "Setup status", "Setup ready label", "Setup start label",
                "Setup differences", "Setup who", "Setup back label", "Setup name", "Setup password", "Setup map problem" })
            values[sz] = LiveText("Text");
        Actions actions;
        for (const char* sz : { "tab.0", "tab.1", "tab.2", "leave", "start", "ready", "map.previous", "map.next", "back", "name", "password", "save", "undo" })
            actions[std::string("setup.") + sz] = Nothing;

        Drawer drawer;
        drawer.pengine->psize->SetValue(WinPoint(2560, 1440));
        TRef<Image> pimage = drawer.pui->LoadImageFromLua(UiScreenConfiguration::Create("menubase/setuppanel.lua", actions, values));
        pimage->Update();
        REQUIRE(!pimage->GetBounds().GetRect().IsEmpty());

        const int freeAtStart = GetFreeMegabytes();
        int leastFree = freeAtStart;
        int most = 0;   // pictures for one map. Their number can also fall, when Lua collects its garbage
        for (int map = 0; map < c_maps; map++) {
            const int before = BackendDX9::Get()->GetTextureCount();
            psectors->RemoveAll();
            plinks->RemoveAll();
            for (int i = 0; i < c_sectors; i++)
                psectors->InsertAtEnd(new UiObjectContainer(WithColor({ { "X", Plain((float)i / c_sectors) }, { "Y", Plain((float)map / c_maps) },
                    { "Owned", Plain(i < 2 ? 1.0f : 0.0f) } }, 1, 0.8f, 0.4f)));
            // as NewSetupScreen::ReadMap does it
            Values lines = { { "Count", Plain((float)c_links) } };
            for (int i = 1; i <= c_links; i++) {
                const std::string strLink = std::to_string(i);
                lines["X1 " + strLink] = Plain(0.0f);
                lines["Y1 " + strLink] = Plain((float)i / c_links);
                lines["X2 " + strLink] = Plain(1.0f);
                lines["Y2 " + strLink] = Plain((float)map / c_maps);
            }
            plinks->InsertAtEnd(new UiObjectContainer(lines));
            pimage->Update();
            most = std::max(most, BackendDX9::Get()->GetTextureCount() - before);
            leastFree = std::min(leastFree, GetFreeMegabytes());
            if (freeAtStart - leastFree >= c_mostMegabytes)
                break;      // before this program ends too
        }
        MESSAGE("The most that the maps held: ", freeAtStart - leastFree, " MB");
        CHECK(most > c_sectors);    // the sectors and the links are there
        CHECK(most < c_sectors + c_links);
        CHECK(freeAtStart - leastFree < c_mostMegabytes);
    }
}
