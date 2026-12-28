// Run the menu scripts and click the buttons where they drew their labels.
#include "surfaceengine.h"
#include "enginedevice.h"
#include "picturecontext.h"

#include <BackendDX9.h>
#include <ui.h>
#include <FileLoader.h>
#include "../UnitTests/doctest/doctest.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

IDirect3DDevice9* GetTestDevice();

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

    std::shared_ptr<Exposer> LiveText(const std::string& str)
    {
        return TypeExposer<TRef<TStaticValue<ZString>>>::Create((TStaticValue<ZString>*)new SimpleModifiableValue<ZString>(ZString(str.c_str())));
    }
    std::shared_ptr<Exposer> LiveValue(float value)
    {
        return TypeExposer<TRef<TStaticValue<float>>>::Create((TStaticValue<float>*)new SimpleModifiableValue<float>(value));
    }
    std::shared_ptr<Exposer> Plain(bool value) { return TypeExposer<bool>::Create(value); }
    std::shared_ptr<Exposer> Plain(float value) { return TypeExposer<float>::Create(value); }
    std::shared_ptr<Exposer> Plain(const char* value) { return TypeExposer<std::string>::Create(value); }

    std::shared_ptr<Exposer> Shared(float value)
    {
        return TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(new SimpleModifiableValue<float>(value));
    }

    const WinPoint c_sizes[] = { WinPoint(1024, 768), WinPoint(1366, 768), WinPoint(1920, 1080), WinPoint(3840, 2160) };

    typedef TRef<SimpleModifiableValue<float>> LiveNumber;

    LiveNumber AddNumber(Values& values, const std::string& name, float value = 0)
    {
        LiveNumber number = new SimpleModifiableValue<float>(value);
        values[name] = TypeExposer<TRef<Number>>::Create((Number*)number);
        return number;
    }

    class WindowTest {
        TRef<SurfaceEngine> m_pengine;
        TRef<UiEngine> m_pui;
        TRef<Image> m_pimage;
        std::vector<std::string> m_pressed;
        std::vector<PictureContext::Text> m_texts;
        Mouse m_mouse;
        int m_height = 0;

        void CheckLog()
        {
            std::ifstream file(UiEngine::m_stringLogPath);
            REQUIRE(file.good());
            const std::string log((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            REQUIRE_MESSAGE(log.find("Executed ") != std::string::npos, log);
            REQUIRE_MESSAGE(log.find("ERROR") == std::string::npos, log);
        }

    public:
        Values values;
        std::map<std::string, std::string> buttons;

        WindowTest()
        {
            UseEngineDevice(GetTestDevice(), true);
            CVRAMManager::Get()->Initialise();
            UiEngine::SetGlobalFileLoader(std::make_shared<ArtworkLoader>(FindArtwork()));
            m_pengine = new SurfaceEngine();
            m_pui = UiEngine::Create(nullptr, m_pengine, nullptr, [](std::string) {});
        }

        ~WindowTest()
        {
            m_pimage = nullptr;
            m_pui = nullptr;
            m_pengine = nullptr;
            UiEngine::SetGlobalFileLoader(nullptr);
            DeleteFileA(UiEngine::m_stringLogPath.c_str());
            UiEngine::m_stringLogPath = "";
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
        }

        void Open(const char* szScript)
        {
            CreateDirectoryA(".test-tmp", nullptr);
            char path[MAX_PATH] = {};
            REQUIRE(GetTempFileNameA(".test-tmp", "lua", 0, path) != 0);
            UiEngine::m_stringLogPath = path;
            Actions actions;
            for (const auto& button : buttons)
                actions[button.first] = [this, name = button.first]() {
                    m_pressed.push_back(name);
                    return true;
                };
            m_pengine->psize->SetValue(c_sizes[0]);
            m_pimage = m_pui->LoadImageFromLua(UiScreenConfiguration::Create(szScript, actions, values));
            CheckLog();
            REQUIRE(m_pimage != nullptr);
        }

        void Draw(const WinPoint& size)
        {
            CAPTURE(size.X());
            m_pengine->psize->SetValue(size);
            m_pimage->Update();
            CheckLog();
            REQUIRE(!m_pimage->GetBounds().GetRect().IsEmpty());
            m_height = size.Y();
            TRef<PictureContext> pcontext = new PictureContext(size.X(), size.Y(), false);
            m_pimage->Render(pcontext);
            CheckLog();
            m_texts = pcontext->GetTexts();
            REQUIRE(!m_texts.empty());
        }

        int CountText(const std::string& label) const
        {
            int count = 0;
            for (const auto& text : m_texts)
                if (text.str == label)
                    ++count;
            return count;
        }

        Point ButtonCenter(const std::string& action) const
        {
            const std::string& label = buttons.at(action);
            REQUIRE(CountText(label) == 1);
            for (const auto& text : m_texts)
                if (text.str == label)
                    return Point(text.x + text.width / 2, m_height - text.y - text.height / 2);
            return Point(0, 0);
        }

        void Click(const Point& point)
        {
            m_pressed.clear();
            if (m_pimage->HitTest(&m_mouse, point, false).Test(MouseResultHit())) {
                m_pimage->Button(&m_mouse, point, 0, false, true, true);
                m_pimage->Button(&m_mouse, point, 0, true, true, false);
                m_pimage->Update();
                CheckLog();
            }
        }

        int OptionRight(const std::string& action, const Point& center)
        {
            CAPTURE(action);
            Click(center);
            REQUIRE(m_pressed.size() == 1);
            REQUIRE(m_pressed.front() == action);
            // A short value has a 78 pixel button at 1920. Find where it stops taking clicks.
            for (int x = (int)center.X() + 35; x <= (int)center.X() + 45; ++x) {
                Click(Point((float)x, center.Y()));
                if (m_pressed.empty())
                    return x;
                REQUIRE(m_pressed.size() == 1);
                REQUIRE(m_pressed.front() == action);
            }
            FAIL("No gap after the value button");
            return 0;
        }

        void PressButtons(const std::string& only = "")
        {
            if (!only.empty())
                REQUIRE(buttons.count(only) == 1);
            for (const auto& button : buttons) {
                if (!only.empty() && button.first != only)
                    continue;
                CAPTURE(button.first);
                CAPTURE(button.second);
                // HUD style is also the title, to the right of the button.
                const PictureContext::Text* label = nullptr;
                for (const auto& text : m_texts)
                    if (text.str == button.second && (!label || text.x < label->x))
                        label = &text;
                REQUIRE(label != nullptr);
                const Point point(label->x + label->width / 2, m_height - label->y - label->height / 2);
                REQUIRE(m_pimage->HitTest(&m_mouse, point, false).Test(MouseResultHit()));
                m_pimage->Button(&m_mouse, point, 0, false, true, true);
                m_pimage->Button(&m_mouse, point, 0, true, true, false);
                m_pimage->Update();
                CheckLog();
                REQUIRE(m_pressed.size() == 1);
                CHECK(m_pressed.front() == button.first);
                m_pressed.clear();
            }
        }
    };
}

TEST_SUITE("Whole settings screens" * doctest::skip(GetFileAttributesA(FindArtwork().c_str()) == INVALID_FILE_ATTRIBUTES))
{
    TEST_CASE("gear card script with every row and with only size and pin")
    {
        for (bool full : { true, false }) {
            CAPTURE(full);
            WindowTest window;
            Values& values = window.values;
            values["Card version"] = Plain(1.0f);
            values["Title"] = Plain("Target");
            values["Card x"] = LiveValue(40.0f);
            values["Card y"] = LiveValue(40.0f);
            TRef<SimpleModifiableValue<float>> width = new SimpleModifiableValue<float>(0);
            TRef<SimpleModifiableValue<float>> height = new SimpleModifiableValue<float>(0);
            values["Card width"] = TypeExposer<TRef<Number>>::Create((Number*)width);
            values["Card height"] = TypeExposer<TRef<Number>>::Create((Number*)height);
            values["Size"] = LiveValue(1.0f);
            values["Percent"] = LiveText("100%");
            values["Pinned"] = LiveValue(1.0f);
            window.buttons = { { "size 0", "Small" }, { "size 1", "Medium" }, { "size 2", "Large" },
                { "pin", "Pinned" }, { "put back", "Put it back" }, { "all parts", "All parts" }, { "close", "X" } };
            if (full) {
                values["Has ground"] = Plain(true);
                values["Ground label"] = Plain("See-through");
                values["Ground fraction"] = Shared(0.5f);
                values["Ground percent"] = LiveText("50%");
                values["Has style"] = Plain(true);
                values["Style"] = LiveText("Modern");
                values["Has cockpit"] = Plain(true);
                values["Cockpit"] = LiveValue(1.0f);
                values["Fade"] = LiveValue(0.0f);
                window.buttons["style"] = "Modern";
                window.buttons["cockpit"] = "Cockpit";
                window.buttons["fade"] = "Fade when the pointer leaves";
            }
            for (const WinPoint& size : c_sizes) {
                const float scale = std::min(size.X() / 1920.0f, size.Y() / 1080.0f);
                width->SetValue(400 * scale);
                height->SetValue(520 * scale);
                if (size.X() == 1024)
                    window.Open("global/hudcard.lua");
                window.Draw(size);
                if (size.X() == 1920)
                    window.PressButtons();
            }
        }
    }

    TEST_CASE("Your screen script with and without starts and Mine")
    {
        for (bool mine : { true, false }) {
            CAPTURE(mine);
            WindowTest window;
            Values& values = window.values;
            values["Table version"] = Plain(1.0f);
            values["Rows"] = Plain(11.0f);
            values["Count"] = LiveValue(16.0f);
            values["Position"] = Shared(0);
            window.buttons["back"] = "Back";
            for (int i = 1; i <= 11; ++i) {
                const std::string number = std::to_string(i);
                const std::string key = "Row " + number + " ";
                window.buttons[key + "open"] = "Part " + number;
                window.buttons[key + "toggle"] = "On " + number;
                values[key + "name"] = LiveText(window.buttons[key + "open"]);
                values[key + "switch"] = LiveText(window.buttons[key + "toggle"]);
                for (const char* field : { "card", "cockpit", "on", "size present", "ground present" })
                    values[key + field] = LiveValue(1.0f);
                values[key + "size"] = Shared(0.5f);
                values[key + "ground"] = Shared(0.25f);
            }
            if (mine) {
                values["Mine version"] = Plain(1.0f);
                values["Has mine"] = LiveValue(1.0f);
                values["Save label"] = LiveText("Save as mine");
                window.buttons["save as mine"] = "Save as mine";
                window.buttons["mine"] = "Mine";
                window.buttons["put everything back"] = "Put everything back";
                values["Starts version"] = Plain(1.0f);
                const auto add = [&](const std::string& key, const char* title, const char* note) {
                    values[key + " title"] = Plain(title);
                    values[key + " note"] = Plain(note);
                    values[key + " selected"] = LiveValue(key == "pilot" ? 1.0f : 0.0f);
                    window.buttons[key] = title;
                };
                add("pilot", "Pilot", "A clear view");
                add("commander", "Commander", "All of it, small");
                add("classic", "Classic", "As in 2000");
            }
            window.Open("global/yourscreen.lua");
            for (const WinPoint& size : c_sizes) {
                window.Draw(size);
                if (size.X() == 1920)
                    window.PressButtons();
            }
        }
    }

    static const char* const groups[] = { "Flying", "Maps", "Hangar", "Labels", "See-through" };

    static LiveNumber EscapeMenu(WindowTest& window, bool& ready)
    {
        Values& values = window.values;
        values["Search"] = LiveText("");
        values["Title"] = LiveText("HUD style");
        values["Empty"] = LiveText("");
        values["Note"] = Plain("");
        values["Leave"] = Plain("Leave game");
        window.buttons = { { "leave", "Leave game" }, { "close", "Back to the game" }, { "quit", "Close Helium Run" } };
        values["Section"] = LiveValue(1.0f);
        values["Section count"] = Plain(3.0f);
        const char* sections[] = { "Graphics", "HUD style", "Controls" };
        for (int i = 0; i < 3; ++i) {
            values["Section " + std::to_string(i + 1)] = Plain(sections[i]);
            window.buttons["section " + std::to_string(i + 1)] = sections[i];
        }
        values["HUD groups"] = Plain(5.0f);
        for (int i = 0; i < 5; ++i) {
            values["HUD group " + std::to_string(i + 1)] = Plain(groups[i]);
            window.buttons["hud group " + std::to_string(i + 1)] = groups[i];
        }
        TRef<SimpleModifiableValue<float>> selected = new SimpleModifiableValue<float>(0);
        values["HUD selected"] = TypeExposer<TRef<Number>>::Create((Number*)selected);
        values["HUD tabs ready"] = TypeExposer<std::function<void(bool)>>::Create([&](bool value) { ready = value; });
        values["Option rows"] = Plain(9.0f);
        values["Option count"] = LiveValue(9.0f);
        values["Option position"] = Shared(0);
        for (int i = 1; i <= 9; ++i) {
            const std::string number = std::to_string(i);
            const std::string key = "Option " + number + " ";
            values[key + "name"] = LiveText("Setting " + number);
            values[key + "description"] = LiveText("Change this setting");
            values[key + "text"] = LiveText("Choice " + number);
            values[key + "kind"] = LiveValue(3.0f);
            values[key + "on"] = LiveValue(0.0f);
            values[key + "fraction"] = Shared(0.5f);
            window.buttons["press option " + number] = "Choice " + number;
        }
        return selected;
    }

    TEST_CASE("Escape menu script with each group of HUD style")
    {
        bool ready = false;
        WindowTest window;
        LiveNumber selected = EscapeMenu(window, ready);
        window.Open("global/escapemenu.lua");
        REQUIRE(ready);
        for (int i = 0; i < 5; ++i) {
            CAPTURE(groups[i]);
            selected->SetValue((float)i);
            window.Draw(c_sizes[0]);
            window.Draw(c_sizes[2]);
        }
        window.PressButtons();
    }

    TEST_CASE("the value button stays put and takes the same click when the back arrow appears")
    {
        bool ready = false;
        WindowTest window;
        EscapeMenu(window, ready);
        window.values["Page back"] = LiveValue(1);
        window.values["Can undo"] = LiveValue(0);
        for (const char* action : { "page back", "accept page", "cancel page", "undo reset" })
            window.buttons[action] = action;
        std::vector<TRef<SimpleModifiableValue<ZString>>> arrows;
        for (int i = 1; i <= 9; ++i) {
            const std::string number = std::to_string(i);
            const std::string key = "Option " + number + " ";
            window.values[key + "kind"] = LiveValue((float)(2 + (i - 1) % 3));
            window.values[key + "text"] = LiveText(number);
            window.buttons["press option " + number] = number;
            window.buttons["back " + number] = "Undo";
            arrows.push_back(new SimpleModifiableValue<ZString>(""));
            window.values["Back " + number] = TypeExposer<TRef<TStaticValue<ZString>>>::Create(arrows.back());
        }
        window.Open("global/escapemenu.lua");
        REQUIRE(ready);
        const WinPoint size(1920, 1080);
        window.Draw(size);
        REQUIRE(window.CountText("Undo") == 0);
        std::vector<Point> centers;
        std::vector<int> edges;
        for (int i = 1; i <= 9; ++i) {
            const std::string action = "press option " + std::to_string(i);
            centers.push_back(window.ButtonCenter(action));
            edges.push_back(window.OptionRight(action, centers.back()));
        }
        for (auto& arrow : arrows)
            arrow->SetValue(ZString("Undo"));
        window.Draw(size);
        REQUIRE(window.CountText("Undo") == 9);
        for (int i = 1; i <= 9; ++i) {
            CAPTURE(i);
            const std::string action = "press option " + std::to_string(i);
            const Point center = window.ButtonCenter(action);
            CHECK(center.X() == centers[i - 1].X());
            CHECK(center.Y() == centers[i - 1].Y());
            CHECK(window.OptionRight(action, centers[i - 1]) == edges[i - 1]);
        }
    }

    static const WinPoint sizes[] = { WinPoint(1024, 768), WinPoint(1280, 720), WinPoint(1366, 768),
        WinPoint(1920, 1080), WinPoint(3840, 2160) };

    TEST_CASE("gear card script with screen switches, both styles and the part frame")
    {
        WindowTest window;
        Values& values = window.values;
        values["Card version"] = Plain(1.0f);
        values["Title"] = Plain("Target");
        values["Card x"] = LiveValue(40);
        values["Card y"] = LiveValue(40);
        LiveNumber width = AddNumber(values, "Card width", 400);
        LiveNumber height = AddNumber(values, "Card height", 520);
        values["Size"] = LiveValue(1);
        values["Percent"] = LiveText("100%");
        values["Pinned"] = LiveValue(1);
        values["Has ground"] = Plain(true);
        values["Ground label"] = Plain("See-through");
        values["Ground fraction"] = Shared(0.5f);
        values["Ground percent"] = LiveText("50%");
        values["Has style"] = Plain(true);
        values["Style"] = LiveText("Modern");
        values["Fade"] = LiveValue(0);
        LiveNumber modern = AddNumber(values, "Modern");
        LiveNumber off = AddNumber(values, "Part off");
        LiveNumber left = AddNumber(values, "Part left");
        LiveNumber top = AddNumber(values, "Part top");
        LiveNumber wide = AddNumber(values, "Part width");
        LiveNumber high = AddNumber(values, "Part height");
        window.buttons = { { "size 0", "Small" }, { "size 1", "Medium" }, { "size 2", "Large" },
            { "pin", "Pinned" }, { "put back", "Put it back" }, { "all parts", "All parts" }, { "close", "X" },
            { "fade", "Fade when the pointer leaves" }, { "classic", "Classic" }, { "modern", "Modern" } };
        std::vector<LiveNumber> switches;
        for (const char* label : { "Cockpit", "F3", "In base" }) {
            const std::string key = std::string("Show ") + label;
            switches.push_back(AddNumber(values, key));
            window.buttons[key] = label;
        }
        window.Open("global/hudcard.lua");
        for (const WinPoint& size : sizes) {
            const float scale = std::min(size.X() / 1920.0f, size.Y() / 1080.0f);
            width->SetValue(400 * scale);
            height->SetValue(520 * scale);
            left->SetValue(size.X() / 2.0f);
            top->SetValue(size.Y() / 2.0f);
            wide->SetValue(120);
            high->SetValue(60);
            for (float on : { 0.0f, 1.0f }) {
                for (auto& place : switches)
                    place->SetValue(on);
                off->SetValue(1 - on);
                for (float style : { 0.0f, 1.0f }) {
                    modern->SetValue(style);
                    window.Draw(size);
                }
            }
            if (size.X() == 1920)
                window.PressButtons();
            wide->SetValue(0);
            window.Draw(size);
            wide->SetValue(120);
            left->SetValue(size.X() - 120.0f);
            window.Draw(size);
            left->SetValue(size.X() / 2.0f);
            high->SetValue(80);
            top->SetValue(size.Y() - 80.0f);
            window.Draw(size);
        }
    }

    TEST_CASE("Your screen script with F3, In base and back to how it was")
    {
        for (float before : { 0.0f, 1.0f }) {
            CAPTURE(before);
            WindowTest window;
            Values& values = window.values;
            values["Table version"] = Plain(1.0f);
            values["Rows"] = Plain(11.0f);
            values["Count"] = LiveValue(16);
            values["Position"] = Shared(0);
            values["Mine version"] = Plain(1.0f);
            values["Has mine"] = LiveValue(1);
            values["Save label"] = LiveText("Save as mine");
            values["Has before"] = Plain(before);
            window.buttons = { { "back", "Back" }, { "mine", "Mine" }, { "save as mine", "Save as mine" },
                { "put everything back", "Put sizes and see-through back" }, { "back to how it was", "Back to how it was" } };
            std::map<std::string, LiveNumber> switches;
            for (int i = 1; i <= 11; ++i) {
                const std::string number = std::to_string(i);
                const std::string key = "Row " + number + " ";
                window.buttons[key + "open"] = "Part " + number;
                window.buttons[key + "toggle"] = "On " + number;
                values[key + "name"] = LiveText(window.buttons[key + "open"]);
                values[key + "switch"] = LiveText(window.buttons[key + "toggle"]);
                for (const char* field : { "card", "cockpit", "on", "size present", "ground present" })
                    values[key + field] = LiveValue(1);
                values[key + "size"] = Shared(0.5f);
                values[key + "ground"] = Shared(0.25f);
                for (const char* field : { "f3", "base" }) {
                    switches[key + field] = AddNumber(values, key + field, -1);
                    window.buttons[key + field] = "On";
                }
            }
            window.Open("global/yourscreen.lua");
            for (const WinPoint& size : sizes) {
                for (float state : { -1.0f, 0.0f, 1.0f }) {
                    for (auto& place : switches)
                        place.second->SetValue(state);
                    window.Draw(size);
                    CHECK(window.CountText("Off") == (state == 0 ? 22 : 0));
                    CHECK(window.CountText("On") == (state == 1 ? 22 : 0));
                    CHECK(window.CountText("Back to how it was") == (int)before);
                }
                if (before == 1 && size.X() == 1920) {
                    window.PressButtons("back to how it was");
                    // Only the switch we want to click says On.
                    for (auto& place : switches)
                        place.second->SetValue(0);
                    for (auto& place : switches) {
                        place.second->SetValue(1);
                        window.Draw(size);
                        REQUIRE(window.CountText("On") == 1);
                        window.PressButtons(place.first);
                        place.second->SetValue(0);
                    }
                }
            }
        }
    }

    TEST_CASE("Escape menu script with Small menu on and off")
    {
        for (bool isSmall : { true, false }) {
            CAPTURE(isSmall);
            bool ready = false;
            WindowTest window;
            LiveNumber selected = EscapeMenu(window, ready);
            window.values["Small menu"] = Plain(isSmall);
            window.Open("global/escapemenu.lua");
            REQUIRE(ready);
            for (const WinPoint& size : sizes) {
                selected->SetValue(0);
                window.Draw(size);
                selected->SetValue(1);
                window.Draw(size);
                CHECK(window.CountText("HUD style") == (isSmall ? 1 : 2));
            }
        }
    }
}
