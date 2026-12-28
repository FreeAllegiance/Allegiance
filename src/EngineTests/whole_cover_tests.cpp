#include "surfaceengine.h"
#include "enginedevice.h"
#include "picturecontext.h"

#include <BackendDX9.h>
#include <ui.h>
#include <FileLoader.h>
#include "../Inc/flighttarget.h"
#include "../UnitTests/doctest/doctest.h"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <string>

IDirect3DDevice9* GetTestDevice();

namespace {
    typedef std::map<std::string, std::shared_ptr<Exposer>> Values;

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

        std::shared_ptr<ArtworkLoader> loader = std::make_shared<ArtworkLoader>(FindArtwork());

        Drawer()
        {
            UseEngineDevice(GetTestDevice(), true);
            CVRAMManager::Get()->Initialise();
            UiEngine::SetGlobalFileLoader(loader);
            pengine = new SurfaceEngine();
            pui = UiEngine::Create(nullptr, pengine, nullptr, [](std::string) {});
        }
        ~Drawer()
        {
            pui = nullptr;
            pengine = nullptr;
            UiEngine::SetGlobalFileLoader(nullptr);
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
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

    const WinPoint c_sizes[] = { WinPoint(1920, 1080), WinPoint(2560, 1440), WinPoint(1366, 768) };

    float Scale(const WinPoint& size)
    {
        return std::min(size.X() / 1920.0f, size.Y() / 1080.0f);
    }

    Values Command()
    {
        return {
            { "In command", LiveValue(true) }, { "In base", LiveValue(true) },
            { "Modern places", LiveValue(false) }, { "Command map open", LiveValue(true) },
        };
    }

    float ReadNumber(Number* pnumber)
    {
        REQUIRE(pnumber != nullptr);
        pnumber->Update();
        return pnumber->GetValue();
    }

    struct Places {
        float warning, taken, margin, targetWidth;
    };

    Places ReadPlaces(Drawer& drawer, const Values& values)
    {
        const std::string path = "flying/places.lua";
        LuaScriptContext context(nullptr, drawer.pengine, nullptr, drawer.loader,
            UiScreenConfiguration::Create(path, {}, values), [](std::string) {});
        sol::function script = context.LoadScript(path);
        sol::function_result result = script.call();
        if (!result.valid()) {
            sol::error error = result;
            FAIL(error.what());
        }
        sol::table table = result;
        const auto read = [&](const char* name) {
            CAPTURE(name);
            sol::object value = table[name];
            REQUIRE(value.is<TRef<Number>>());
            return ReadNumber(value.as<TRef<Number>>());
        };
        return { read("look_line_y"), read("top_taken"), read("margin"), read("target_width") };
    }

    std::shared_ptr<Exposer> Rows(const char* name, int count = 1)
    {
        TRef<ContainerList> plist = new ContainerList({});
        for (int i = 0; i < count; ++i)
            plist->InsertAtEnd(new UiObjectContainer(Values({
                { "Key", LiveText("1") }, { "Icon", Plain(0.0f) }, { "Name", LiveText(name) }, { "Dim", Plain(false) },
                { "Text", LiveText("1") }, { "Bar", LiveValue(0.0f) }, { "Fraction", LiveValue(0.0f) },
                { "Picked", LiveValue(false) }, { "Out of ammo", LiveValue(false) }, { "Longer", LiveValue(false) },
            })));
        return Items(plist);
    }

    struct Part {
        TRef<Number> px, py, pwidth, pheight, pshown;
        TRef<Image> pimage;

        void Load(Drawer& drawer, const std::string& name, Values& values)
        {
            values["Part name"] = Plain(name.c_str());
            typedef std::function<void(std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> Pointer;
            values["Pointer place"] = TypeExposer<Pointer>::Create(
                [](std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>) {});
            typedef std::function<void(TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> PartBox;
            values["Part box"] = TypeExposer<PartBox>::Create(
                [&](TRef<Number> x, TRef<Number> y, TRef<Number> width, TRef<Number> height, TRef<Number> shown, TRef<Number>, TRef<Number>) {
                    px = x;
                    py = y;
                    pwidth = width;
                    pheight = height;
                    pshown = shown;
                });

            pimage = drawer.pui->LoadImageFromLua(UiScreenConfiguration::Create("flying/" + name + ".lua", {}, values));
            pimage->Update();
            REQUIRE(!pimage->GetBounds().GetRect().IsEmpty());
        }
    };

    struct Box {
        float y, height, shown;
    };

    Box ReadBox(Drawer& drawer, const std::string& name, float live, int weapons = 1, float mode = 0)
    {
        CAPTURE(name);
        CAPTURE(live);
        Values values = Command();
        values["Live taken"] = LiveValue(live);
        values["Row taken"] = LiveValue(0.0f);
        values["Row warning"] = LiveValue(0.0f);
        values["Weapons open"] = LiveValue(true);
        values["Ship type"] = LiveText("Scout");
        values["Weapon rows"] = Rows("Gat gun", weapons);
        values["Cargo rows"] = Rows("Fuel");
        values["Old target bottom"] = LiveValue(0.0f);
        values["New target shows"] = LiveValue(true);
        values["target bar mode"] = LiveValue(mode);
        values["map bar mode"] = LiveValue(mode);
        values["Map open"] = LiveValue(true);
        values["In turret"] = LiveValue(false);
        for (int i = 1; i <= 5; ++i)
            values["Has weapon icon " + std::to_string(i)] = Plain(false);

        Part part;
        part.Load(drawer, name, values);
        return { ReadNumber(part.py), ReadNumber(part.pheight), ReadNumber(part.pshown) };
    }

    Values TargetValues(const WinPoint& size, const char* signature)
    {
        const FlightBox first = GetTargetBox(size.X(), size.Y());
        Values values = Command();
        values["Part old size"] = LiveValue(0.0f);
        values["First target x"] = LiveValue((float)first.x);
        values["First target y"] = LiveValue((float)first.y);
        values["First target width"] = LiveValue((float)first.width);
        values["First target height"] = LiveValue((float)first.height);
        values["In turret"] = LiveValue(false);
        values["Has target"] = LiveValue(true);
        values["Target is ship"] = LiveValue(true);
        values["Target has armor"] = LiveValue(true);
        values["Target has shield"] = LiveValue(true);
        values["Target in range"] = LiveValue(true);
        values["Target name"] = LiveText("Scout");
        values["Target bonus"] = LiveText("14%");
        values["Target range"] = LiveText("Range: 0");
        values["Target speed"] = LiveText("Speed: 111");
        values["Target intercept"] = LiveText("18 s");
        values["Target kind"] = LiveText("Ship");
        values["Target armor"] = LiveValue(0.8f);
        values["Target shield"] = LiveValue(0.9f);
        values["Target red"] = LiveValue(1.0f);
        values["Target green"] = LiveValue(0.5f);
        values["Target blue"] = LiveValue(0.5f);
        values["Target icon"] = Items(new ContainerList({}));
        values["Target side"] = Items(new ContainerList({ new UiObjectContainer(Values({
            { "Red", Plain(1.0f) }, { "Green", Plain(0.5f) }, { "Blue", Plain(0.5f) },
            { "Signature", LiveText(signature) },
        })) }));
        return values;
    }

    void CheckTarget(Drawer& drawer, const WinPoint& size)
    {
        Values values = TargetValues(size, "Signature 304%");
        TRef<SimpleModifiableValue<ZString>> range = new SimpleModifiableValue<ZString>("Range: 0");
        TRef<SimpleModifiableValue<ZString>> speed = new SimpleModifiableValue<ZString>("Speed: 111");
        values["Target range"] = TypeExposer<TRef<TStaticValue<ZString>>>::Create(range);
        values["Target speed"] = TypeExposer<TRef<TStaticValue<ZString>>>::Create(speed);

        Part part;
        part.Load(drawer, "target", values);
        REQUIRE(ReadNumber(part.pshown) == 1);
        const auto width = [&](const char* distance) {
            CAPTURE(distance);
            range->SetValue(ZString(distance));
            part.pimage->Update();
            const float width = ReadNumber(part.pwidth);
            CHECK(width > 0);
            CHECK(part.pimage->GetBounds().GetRect().XMax() <= ReadNumber(part.px) + width);
            return width;
        };

        const float five = width("Range: 11111");
        for (const char* rate : { "Speed: 111", "Speed: 200", "Speed: 888" }) {
            CAPTURE(rate);
            speed->SetValue(ZString(rate));
            const float zero = width("Range: 0");
            const float three = width("Range: 888");
            for (const char* distance : { "Range: 11111", "Range: 20000", "Range: 88888", "Range: 47474" }) {
                CAPTURE(distance);
                const float current = width(distance);
                CHECK(current == five);
                CHECK(current >= three);
                CHECK(current >= zero);
            }
        }
    }

    FlightBox ReadFlightBox(Drawer& drawer, const char* name, Values values)
    {
        CAPTURE(name);
        Part part;
        part.Load(drawer, name, values);
        REQUIRE(ReadNumber(part.pshown) == 1);
        return { (int)ReadNumber(part.px), (int)ReadNumber(part.py),
            (int)ReadNumber(part.pwidth), (int)ReadNumber(part.pheight) };
    }

    FlightBox BesidePod(Drawer& drawer, const WinPoint& size, const Places& places, const char* name, Values values)
    {
        CAPTURE(name);
        const FlightBox middle = ReadFlightBox(drawer, name, values);
        CHECK(middle.x == (size.X() - middle.width + 1) / 2);
        values["Pod room"] = LiveValue(0.0f);
        const FlightBox off = ReadFlightBox(drawer, name, values);
        CHECK(off.x == middle.x);
        CHECK(off.y == middle.y);
        CHECK(off.width == middle.width);
        CHECK(off.height == middle.height);

        values["Pod room"] = LiveValue(1.0f);
        const FlightBox right = ReadFlightBox(drawer, name, values);
        CHECK(right.x + right.width == size.X() - places.margin);
        CHECK(right.y == middle.y);
        CHECK(right.width == middle.width);
        CHECK(right.height == middle.height);
        CHECK(right.width > 0);
        CHECK(right.height > 0);
        CHECK(right.x >= 0);
        CHECK(right.y >= 0);
        CHECK(right.x + right.width <= size.X());
        CHECK(right.y + right.height <= size.Y());

        // state.lua doesn't report the lower panel. Use its podpx and controls_x.
        const float scale = std::min(size.X() / 1366.0f, size.Y() / 768.0f);
        const auto podpx = [scale](int n) { return floorf(scale * n * 768 / 1080 + 0.5f); };
        const float width = podpx(800);
        const float x = std::min((size.X() - width) / 2, size.X() - places.margin * 2 - places.targetWidth - width);
        const float y = size.Y() - podpx(234);
        const bool clear = right.x > x + width || right.x + right.width < x ||
            right.y > y + podpx(220) || right.y + right.height < y;
        CHECK(clear);
        return right;
    }
}

TEST_SUITE("Scripts in the escape pod" * doctest::skip(GetFileAttributesA(FindArtwork().c_str()) == INVALID_FILE_ATTRIBUTES))
{
    TEST_CASE("target and messages move from the middle to the right and clear the pod")
    {
        Drawer drawer;
        for (const WinPoint& size : { WinPoint(1920, 1080), WinPoint(2560, 1440), WinPoint(1366, 768), WinPoint(1024, 768) }) {
            CAPTURE(size.X());
            CAPTURE(size.Y());
            drawer.pengine->psize->SetValue(size);
            Values values = TargetValues(size, "");
            for (const char* key : { "In command", "In base", "Command map open", "Old target shows", "Old typing shows",
                "New typing shows", "Old tips show", "New bar shows" })
                values[key] = LiveValue(false);
            for (const char* key : { "Modern places", "New target shows", "State box shows", "Pod cockpit" })
                values[key] = LiveValue(true);
            const Places places = ReadPlaces(drawer, values);
            const FlightBox target = BesidePod(drawer, size, places, "target", values);
            const FlightBox first = GetTipsBox(size.X(), size.Y());
            values["First tips x"] = LiveValue((float)first.x);
            values["First tips y"] = LiveValue((float)first.y);
            values["First tips width"] = LiveValue((float)first.width);
            values["First tips height"] = LiveValue((float)first.height);
            const int gap = FitFlightBox({0, 0, 6, 6}, size.X(), size.Y()).height;
            values["Target clearance"] = LiveValue((float)GetTipsBottom(size.Y(), target.y, gap, true));
            for (int count = 1; count <= 3; ++count) {
                CAPTURE(count);
                values["Tip 1"] = LiveText("Fly home");
                values["Tip 2"] = LiveText(count >= 2 ? "Help is coming" : "");
                values["Tip 3"] = LiveText(count >= 3 ? "Ship lost" : "");
                const FlightBox tips = BesidePod(drawer, size, places, "tips", values);
                CHECK(tips.y + tips.height < target.y);
            }
        }
    }

    TEST_CASE("state draws with and without the pod cockpit, help call and pickup notice")
    {
        Drawer drawer;
        drawer.pengine->psize->SetValue(WinPoint(1920, 1080));
        for (bool cockpit : { false, true })
        for (bool call : { false, true })
        for (bool pickup : { false, true }) {
            CAPTURE(cockpit);
            CAPTURE(call);
            CAPTURE(pickup);
            Values values = Command();
            values["In command"] = LiveValue(false);
            values["In base"] = LiveValue(false);
            values["Modern places"] = LiveValue(true);
            values["Command map open"] = LiveValue(false);
            values["State"] = LiveValue(2.0f);
            values["State text"] = LiveText("Escape pod");
            values["Endurance"] = LiveValue(0.5f);
            values["Pod cockpit"] = LiveValue(cockpit);
            values["Pod time"] = LiveText("1:30");
            values["Pod air"] = LiveValue(0.5f);
            values["Parts pointer"] = LiveValue(true);
            const auto sink = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([]() { return true; }));
            values["Watch pod map"] = sink;
            if (call) {
                values["Pod friend"] = LiveText("Scout");
                values["Pod trip"] = LiveText("10 seconds");
                values["Pod ready"] = LiveValue(true);
                values["Call pod help"] = sink;
            }
            if (pickup) {
                values["Pickup shows"] = LiveValue(true);
                values["Pickup title"] = LiveText("Pilot needs help");
                values["Pickup trip"] = LiveText("20 seconds");
                values["Pickup time"] = LiveText("1:20");
                values["Pickup hint"] = LiveText("Fly to the pod");
                values["Pickup air"] = LiveValue(0.4f);
                values["Take pickup"] = sink;
                values["Skip pickup"] = sink;
            }
            Part state;
            state.Load(drawer, "state", values);
            TRef<PictureContext> context = new PictureContext(1920, 1080, false);
            state.pimage->Render(context);
            const auto drawn = [&](const char* label) {
                for (const auto& text : context->GetTexts())
                    if (text.str == label)
                        return true;
                return false;
            };
            CHECK(drawn("Watch the map") == cockpit);
            CHECK(drawn("Escape pod") == (!cockpit || !call));
            CHECK(drawn("Call for help") == (cockpit && call));
            CHECK(drawn("Pilot needs help") == pickup);
        }
    }
}

TEST_SUITE("Scripts of the command view" * doctest::skip(GetFileAttributesA(FindArtwork().c_str()) == INVALID_FILE_ATTRIBUTES))
{
    TEST_CASE("the warning and news clear the row of views")
    {
        Drawer drawer;
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            CAPTURE(size.Y());
            drawer.pengine->psize->SetValue(size);
            Values values = Command();
            const Places older = ReadPlaces(drawer, values);
            values["Row taken"] = LiveValue(0.0f);
            values["Row warning"] = LiveValue(0.0f);
            values["Live taken"] = LiveValue(0.0f);
            const Places empty = ReadPlaces(drawer, values);
            CHECK(older.warning == empty.warning);
            CHECK(older.taken == empty.taken);

            const float taken = 78 * Scale(size), warning = 85 * Scale(size);
            values["Row taken"] = LiveValue(taken);
            values["Row warning"] = LiveValue(warning);
            const Places row = ReadPlaces(drawer, values);
            CHECK(row.warning >= warning);
            CHECK(row.taken > taken);
        }
    }

    TEST_CASE("weapons clear the live ship window and cargo returns when it leaves")
    {
        Drawer drawer;
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            CAPTURE(size.Y());
            drawer.pengine->psize->SetValue(size);
            const float live = 304 * Scale(size);
            const Box weapons = ReadBox(drawer, "weapons", live);
            CHECK(weapons.shown == 1);
            CHECK(weapons.height > 0);
            CHECK(weapons.y + weapons.height < size.Y() - live);
            CHECK(ReadBox(drawer, "cargo", live).shown == 0);
            CHECK(ReadBox(drawer, "cargo", 0).shown == 1);
        }
    }

    TEST_CASE("the target keeps its width as range and speed change and its texts fit")
    {
        Drawer drawer;
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            CAPTURE(size.Y());
            drawer.pengine->psize->SetValue(size);
            CheckTarget(drawer, size);
        }
    }

    TEST_CASE("five weapon rows have at least as much room after moving the target and map")
    {
        Drawer drawer;
        for (const WinPoint& size : c_sizes) {
            CAPTURE(size.X());
            CAPTURE(size.Y());
            drawer.pengine->psize->SetValue(size);
            const float live = 304 * Scale(size);
            const Box before = ReadBox(drawer, "weapons", live, 5, 0);
            const Box moved = ReadBox(drawer, "weapons", live, 5, 1);
            CHECK(before.shown == 1);
            CHECK(moved.shown == 1);
            CHECK(before.height > 0);
            CHECK(moved.height >= before.height);
            CHECK(before.y >= 0);
            CHECK(moved.y >= 0);
        }
    }
}
