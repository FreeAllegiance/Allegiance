// How long the panels of the Modern flying screen take, each by itself and all together, without the game: the real scripts with made-up
// values, through the real UiEngine and the real drawing code. It is no test of right or wrong, so it only runs when asked:
//
//   set HELIUM_SPEED=memory     Direct3D 9 without a card (NULLREF): the time of our own code and little else
//   set HELIUM_SPEED=card       the graphics card, with a window that is never shown: also the driver's time and the card's own
//   EngineTests.exe -tc="speed of the flying panels"
//
// HELIUM_SPEED_PROFILE=1 also says in which functions the time goes. HELIUM_SPEED_SIZE is the size of the screen, 3840x2160 without it.
// HELIUM_SPEED_BATCH=0 draws everything when it is asked for, as before the DrawBatch. HELIUM_SPEED_OUT is a folder for what "card" drew,
// one .bmp for each step of the made-up flight: two versions of the code that draw the same leave the same files.
//
// With "card" the pictures are also drawn with the DrawBatch and without it, and compared, and so are made-up drawings with all kinds
// of settings (-tc="the DrawBatch draws the same").
#include "madeupimages.h"
#include "surfaceengine.h"
#include "enginedevice.h"

#include <BackendDX9.h>
#include <D3DDevice9.h>
#include <DrawBatch.h>
#include <VBIBManager.h>
#include <VRAMManager.h>
#include <VertexGenerator.h>
#include <context.h>
#include <image.h>
#include <surface.h>
#include <ui.h>
#include <FileLoader.h>
#include <aimshapes.h>
#include <radarsymbols.h>
#include <cockpitplaces.h>
#include "doctest/doctest.h"

#include <dbghelp.h>

#include <algorithm>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <regex>
#include <string>
#include <vector>

namespace {
    typedef std::map<std::string, std::shared_ptr<Exposer>> Values;
    template <typename T> using Changeable = TRef<SimpleModifiableValue<T>>;

    std::string GetVariable(const char* szName)
    {
        char sz[MAX_PATH] = {};
        GetEnvironmentVariableA(szName, sz, MAX_PATH);
        return sz;
    }

    std::string FindArtwork()
    {
        const std::string named = GetVariable("HELIUM_ARTWORK");
        if (!named.empty())
            return named;
        char sz[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, sz, MAX_PATH);
        std::string folder = sz;
        for (int i = 0; i < 5; i++)
            folder = folder.substr(0, folder.find_last_of('\\'));
        return folder + "\\Artwork";
    }

    class ArtworkLoader : public IFileLoader {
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

    double GetMicroseconds()
    {
        LARGE_INTEGER count, frequency;
        QueryPerformanceCounter(&count);
        QueryPerformanceFrequency(&frequency);
        return 1e6 * count.QuadPart / frequency.QuadPart;
    }

    template <typename T> std::shared_ptr<Exposer> Expose(const Changeable<T>& pvalue)
    {
        return TypeExposer<TRef<TStaticValue<T>>>::Create((TStaticValue<T>*)(SimpleModifiableValue<T>*)pvalue);
    }
    std::shared_ptr<Exposer> Plain(bool value) { return TypeExposer<bool>::Create(value); }
    std::shared_ptr<Exposer> Plain(float value) { return TypeExposer<float>::Create(value); }
    std::shared_ptr<Exposer> Plain(const char* value) { return StringExposer::CreateStatic(ZString(value)); }
    std::shared_ptr<Exposer> Items(ContainerList* plist) { return TypeExposer<TRef<ContainerList>>::Create(plist); }
    std::shared_ptr<Exposer> Source() { return TypeExposer<TRef<IEventSource>>::Create((IEventSource*)new EventSourceImpl()); }
    std::shared_ptr<Exposer> Sink() { return TypeExposer<TRef<IEventSink>>::Create((IEventSink*)new CallbackSink([] { return true; })); }

    // As SetIfChanged in src/WinTrek/scriptvalue.h
    template <typename T> void Set(const Changeable<T>& pvalue, const T& value)
    {
        if (!(pvalue->GetValue() == value))
            pvalue->SetValue(value);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // What the game gives the scripts
    //
    //////////////////////////////////////////////////////////////////////////////

    // Every value by its name, made when it is first asked for. Some change as they do in flight.
    class Flight {
    public:
        std::map<std::string, Changeable<float>>   numbers;
        std::map<std::string, Changeable<bool>>    flags;
        std::map<std::string, Changeable<ZString>> texts;
        std::vector<Changeable<ZString>>           ammo;
        TRef<ContainerList> pweapons = new ContainerList({}), pchat = new ContainerList({}), psectors = new ContainerList({}),
                            plinks = new ContainerList({}), pside = new ContainerList({}), picon = new ContainerList({});

        std::shared_ptr<Exposer> Number(const char* sz, float value)
        {
            if (!numbers.count(sz))
                numbers[sz] = new SimpleModifiableValue<float>(value);
            return Expose<float>(numbers[sz]);
        }
        std::shared_ptr<Exposer> Flag(const char* sz, bool value)
        {
            if (!flags.count(sz))
                flags[sz] = new SimpleModifiableValue<bool>(value);
            return Expose<bool>(flags[sz]);
        }
        std::shared_ptr<Exposer> Text(const char* sz, const char* value)
        {
            if (!texts.count(sz))
                texts[sz] = new SimpleModifiableValue<ZString>(ZString(value));
            return Expose<ZString>(texts[sz]);
        }

        // As in a fight at 380 frames each second: the numbers that a player sees change, at about the rate they do
        void Step(int frame)
        {
            Set<ZString>(texts["Target range"], ZString(std::to_string(1800 - frame / 2 % 900).c_str()) + " m");
            Set<ZString>(texts["Target speed"], ZString(std::to_string(90 + frame / 40 % 30).c_str()) + " mps");
            Set<ZString>(texts["Target intercept"], ZString(std::to_string(18 - frame / 380 % 9).c_str()) + " s");
            Set<ZString>(texts["Speed"], ZString(std::to_string(120 + frame / 25 % 40).c_str()) + " mps");
            Set<ZString>(texts["Signature"], ZString(std::to_string(75 + frame / 190 % 20).c_str()) + "% signature");
            Set<float>(numbers["Energy"], (100 - frame / 12 % 60) / 100.0f);
            Set<float>(numbers["Thrust"], (40 + frame / 9 % 60) / 100.0f);
            Set<float>(numbers["Ammo"], (90 - frame / 60 % 50) / 100.0f);
            Set<float>(numbers["Fuel"], (90 - frame / 120 % 50) / 100.0f);
            Set<float>(numbers["Shield"], (100 - frame / 70 % 40) / 100.0f);
            Set<float>(numbers["Target shield"], (90 - frame / 50 % 40) / 100.0f);
            if (!ammo.empty())
                Set<ZString>(ammo[0], ZString(std::to_string(900 - frame / 20 % 800).c_str()));
            Set<bool>(flags["Map flash"], frame / 190 % 2 == 0);
        }

        // Not one of them, as in most frames
        void Rest() { Step(0); }
    };

    // The shared values of places.lua, for every script
    Values GetPlaces(Flight& flight)
    {
        typedef std::function<void(sol::this_state, std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> PlaceFunction;
        Values values = {
            { "Modern places", flight.Flag("Modern places", true) }, { "In command", flight.Flag("In command", false) },
            { "In base", flight.Flag("In base", false) }, { "Command map open", flight.Flag("Command map open", false) },
            { "Is looking", flight.Flag("Is looking", false) }, { "Has no radar", flight.Flag("Has no radar", false) },
            { "View buttons", flight.Flag("View buttons", false) },
            { "Pointer place", TypeExposer<PlaceFunction>::Create(PlaceFunction(
                [](sol::this_state, std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>) {})) },
            { "Chat typing", flight.Flag("Chat typing", false) },
            // what shows under the chat
            { "Has vote", flight.Flag("Has vote", false) }, { "Vote question", flight.Text("Vote question", "") }, { "Vote keys", flight.Text("Vote keys", "") },
            { "Old news shows", flight.Flag("Old news shows", false) }, { "Old vote shows", flight.Flag("Old vote shows", false) },
            { "Old room bottom", flight.Number("Old room bottom", 0) }, { "Room title", flight.Text("Room title", "") },
            { "Room countdown", flight.Text("Room countdown", "") }, { "Chat line height", flight.Number("Chat line height", 17) },
            { "New chat shows", flight.Flag("New chat shows", true) }, { "New chat bottom", flight.Number("New chat bottom", 0) },
            { "Old chat drop", flight.Number("Old chat drop", 0) },
            { "Messages drop", flight.Number("Messages drop", 0) }, { "Old target bottom", flight.Number("Old target bottom", 0) },
            // at the bottom
            { "New target shows", flight.Flag("New target shows", true) }, { "Old target shows", flight.Flag("Old target shows", false) },
            { "New typing shows", flight.Flag("New typing shows", false) }, { "Old typing shows", flight.Flag("Old typing shows", false) },
            { "Old tips show", flight.Flag("Old tips show", false) },
            { "New bar shows", flight.Flag("New bar shows", false) }, { "State box shows", flight.Flag("State box shows", false) },
            // at the left
            { "Has lives", flight.Flag("Has lives", false) }, { "Has kills", flight.Flag("Has kills", true) }, { "Has clock", flight.Flag("Has clock", false) },
            { "New orders show", flight.Flag("New orders show", true) }, { "Old orders show", flight.Flag("Old orders show", false) },
            { "New ship shows", flight.Flag("New ship shows", false) }, { "Is pod", flight.Flag("Is pod", false) },
            // at the top right
            { "Map open", flight.Flag("Map open", true) }, { "In turret", flight.Flag("In turret", false) },
        };
        for (int i = 1; i <= 8; ++i) {
            const std::string strNumber = std::to_string(i);
            values["Room line " + strNumber] = flight.Text(("Room line " + strNumber).c_str(), "");
            values["Room kind " + strNumber] = flight.Number(("Room kind " + strNumber).c_str(), 0);
            if (i <= 4)
                values["News " + strNumber] = flight.Text(("News " + strNumber).c_str(), "");
        }
        const char* const tips[] = { "Autopilot disengaged.", "Your ship was hit.", "Miner 3 has a full load of Helium 3." };
        for (int i = 0; i < 3; ++i)
            values["Tip " + std::to_string(i + 1)] = flight.Text(("Tip " + std::to_string(i + 1)).c_str(), tips[i]);
        return values;
    }

    // A picture as the game loads its symbols: 32 bits, white with soft edges
    TRef<Surface> MakePicture(Engine* pengine, int size)
    {
        TRef<Surface> psurface = pengine->CreateSurface(WinPoint(size, size), new PixelFormat(D3DFMT_A8R8G8B8), SurfaceType2D(), nullptr);
        PrivateSurface* pprivate;
        CastTo(pprivate, (Surface*)psurface);
        D3DLOCKED_RECT locked;
        if (CVRAMManager::Get()->LockTexture(pprivate->GetTexHandle(), &locked) == D3D_OK) {
            for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
                const int far_ = std::max(abs(x - size / 2), abs(y - size / 2));
                ((DWORD*)((BYTE*)locked.pBits + y * locked.Pitch))[x] = (DWORD)(255 * std::min(1.0f, (size / 2 - far_) / 4.0f)) << 24 | 0xFFFFFF;
            }
            CVRAMManager::Get()->UnlockTexture(pprivate->GetTexHandle());
        }
        return psurface;
    }

    void FillLists(Flight& flight, Engine* pengine)
    {
        static const struct { const char* szKey; int icon; const char* szName; const char* szText; bool bPicked; } rows[] = {
            { "1", 1, "Gat Gun 2", "900", true }, { "2", 1, "Gat Gun 2", "900", true }, { "3", 2, "Seeker 2", "8", false }, { "4", 3, "Counter 1", "12", false },
            { "", 3, "Small Shield 2", "", false }, { "", 3, "Booster 1", "", false }, { "5", 3, "Prox Mine 1", "4", false }, { "6", 5, "Seeker 2", "8", false },
            { "7", 5, "Ammo", "120", false }, { "8", 5, "Fuel", "50", false }, { "9", 5, "Counter 1", "12", false },
        };
        for (const auto& row : rows) {
            Changeable<ZString> ptext = new SimpleModifiableValue<ZString>(ZString(row.szText));
            flight.ammo.push_back(ptext);
            flight.pweapons->InsertAtEnd(new UiObjectContainer({
                { "Key", Plain(row.szKey) }, { "Icon", Plain((float)row.icon) }, { "Name", Plain(row.szName) }, { "Dim", Plain(false) },
                { "Text", Expose<ZString>(ptext) }, { "Bar", Expose<float>(Changeable<float>(new SimpleModifiableValue<float>(0.0f))) },
                { "Fraction", Expose<float>(Changeable<float>(new SimpleModifiableValue<float>(0.0f))) },
                { "Picked", Expose<bool>(Changeable<bool>(new SimpleModifiableValue<bool>(row.bPicked))) },
                { "Out of ammo", Expose<bool>(Changeable<bool>(new SimpleModifiableValue<bool>(false))) },
            }));
        }

        static const char* const said[] = { "Good luck, everyone.", "Miners first, then a scout to the north and one to the east please.",
            "Enemy bomber spotted in Jarvis!", "I need a pickup at the aleph.", "On my way." };
        for (int i = 0; i < 10; ++i)
            flight.pchat->InsertAtEnd(new UiObjectContainer({ { "Name", Plain(i % 3 ? "Kestrel (all):" : "Dunmore:") }, { "Text", Plain(said[i % 5]) },
                { "Own side", Plain(i % 2 == 0) }, { "Red", Plain(0.95f) }, { "Green", Plain(0.75f) }, { "Blue", Plain(0.3f) }, { "Leader", Plain(i % 4 == 0) } }));

        flight.pside->InsertAtEnd(new UiObjectContainer({ { "Red", Plain(1.0f) }, { "Green", Plain(0.4f) }, { "Blue", Plain(0.3f) } }));
        flight.picon->InsertAtEnd(new UiObjectContainer({ { "Picture", TypeExposer<TRef<ConstantImage>>::Create(new ConstantImage(MakePicture(pengine, 64), "icon")) } }));

        static const char* const names[] = { "Garrison", "Jarvis", "Copper", "Delta Reach", "Orion", "Tharsis", "Pallas", "Vesta" };
        const int cSectors = 8;
        for (int i = 0; i < cSectors; ++i) {
            const auto fnNumber = [](float value) { return Expose<float>(Changeable<float>(new SimpleModifiableValue<float>(value))); };
            const auto fnFlag = [](bool value) { return Expose<bool>(Changeable<bool>(new SimpleModifiableValue<bool>(value))); };
            const float x = 60.0f + i % 4 * 150, y = 40.0f + i / 4 * 90;
            Values values = {
                { "Name", Plain(names[i]) }, { "Show", fnFlag(true) }, { "X", fnNumber(x) }, { "Y", fnNumber(y) }, { "Show name", fnFlag(i < 5) },
                { "Name x", fnNumber(x + 25) }, { "Name y", fnNumber(y + 15) }, { "Name strength", fnNumber(1) }, { "Owner", fnNumber((float)(i % 3)) }, { "Second owner", fnNumber(0) },
                { "Here", fnNumber(i == 0 ? 1.0f : 0.0f) }, { "Order", fnNumber(i == 3 ? 1.0f : 0.0f) }, { "Highlight", fnNumber(0) }, { "Look here", fnNumber(0) },
                { "Pointed", fnFlag(false) },
                { "Ring", fnFlag(i == 0) }, { "Shown", fnFlag(false) }, { "Question", fnFlag(false) }, { "Warning", fnFlag(i == 5) }, { "Warning kind", fnNumber(0) }, { "Ripcord", fnNumber(0) }, { "Side count", Plain(2.0f) },
            };
            for (int side = 1; side <= 2; ++side) {
                const std::string strSide = "Side " + std::to_string(side) + " ";
                values[strSide + "ships"] = fnNumber((float)((i + side) % 4));
                values[strSide + "ships y"] = fnNumber(side == 1 ? -5.0f : 5.0f);
                values[strSide + "kind"] = Plain(side == 1 ? 0.0f : 1.0f);
                for (const char* sz : { "red", "green", "blue" })
                    values[strSide + sz] = Plain(0.8f);
            }
            flight.psectors->InsertAtEnd(new UiObjectContainer(values));
            if (i > 0)
                flight.plinks->InsertAtEnd(new UiObjectContainer({ { "X", fnNumber(x - 150) }, { "Y", fnNumber(y) }, { "Width", Plain(150.0f) },
                    { "Height", Plain(20.0f) }, { "Falls", Plain(i % 2 == 0) }, { "Line width", Plain(2.0f) } }));
        }
    }

    struct Panel { std::string strName; TRef<Image> pimage; };

    // The panels that show in flight
    // whole: also what the measurements leave out
    std::vector<Panel> LoadPanels(UiEngine* pui, Engine* pengine, Flight& flight, bool whole = false)
    {
        FillLists(flight, pengine);
        const Values places = GetPlaces(flight);
        std::vector<Panel> panels;
        const auto fnAdd = [&](const char* szName, const char* szScript, Values values) {
            values.insert(places.begin(), places.end());
            TRef<Image> pimage = pui->LoadImageFromLua(UiScreenConfiguration::Create(szScript, std::map<std::string, std::function<bool()>>(), values));
            pimage->Update();
            CAPTURE(szName);
            CHECK(!pimage->GetBounds().GetRect().IsEmpty());
            panels.push_back({ szName, pimage });
        };

        fnAdd("chat", "flying/chat.lua", { { "Chat lines", Items(flight.pchat) }, { "Chat rows", flight.Number("Chat rows", 6) },
            { "Chat text size", flight.Number("Chat text size", 1) }, { "Chat page up", Source() }, { "Chat page down", Source() }, { "Chat newest", Source() } });
        fnAdd("target", "flying/target.lua", {
            { "Has target", flight.Flag("Has target", true) }, { "Target is ship", flight.Flag("Target is ship", true) },
            { "Target has armor", flight.Flag("Target has armor", true) }, { "Target has shield", flight.Flag("Target has shield", true) },
            { "Target in range", flight.Flag("Target in range", true) }, { "Target name", flight.Text("Target name", "Halcyon: Enhanced Fighter") },
            { "Target bonus", flight.Text("Target bonus", "12") }, { "Target range", flight.Text("Target range", "1800 m") },
            { "Target speed", flight.Text("Target speed", "90 mps") }, { "Target intercept", flight.Text("Target intercept", "18 s") },
            { "Target kind", flight.Text("Target kind", "") }, { "Target armor", flight.Number("Target armor", 0.8f) },
            { "Target shield", flight.Number("Target shield", 0.9f) }, { "Target red", flight.Number("Target red", 1) },
            { "Target green", flight.Number("Target green", 0.4f) }, { "Target blue", flight.Number("Target blue", 0.3f) },
            { "Target side", Items(flight.pside) }, { "Target icon", Items(flight.picon) } });
        fnAdd("tips", "flying/tips.lua", {});
        Values valuesNews = { { "Chat lines", flight.Number("Chat rows", 6) } };
        fnAdd("news", "flying/news.lua", valuesNews);
        fnAdd("vote", "flying/vote.lua", valuesNews);
        fnAdd("waiting room", "flying/room.lua", valuesNews);
        fnAdd("orders", "flying/orders.lua", { { "Queued order", flight.Text("Queued order", "Attack Enemy Garrison") },
            { "Accepted order", flight.Text("Accepted order", "Escort Miner 3") }, { "Old pills show", flight.Flag("Old pills show", false) } });
        fnAdd("lives and kills", "flying/lives.lua", { { "Lives", flight.Text("Lives", "Lives: 3") }, { "Kills", flight.Text("Kills", "Kills: 2") },
            { "Clock", flight.Text("Clock", "12:10") } });

        Values valuesGauges = { { "Speed", flight.Text("Speed", "120 mps") }, { "Signature", flight.Text("Signature", "75% signature") },
            { "Bonus", flight.Text("Bonus", "14") }, { "Flash", flight.Flag("Flash", false) } };
        for (const char* sz : { "Thrust", "Fuel", "Ammo", "Energy", "Armor", "Shield" })
            valuesGauges[sz] = flight.Number(sz, 0.9f);
        for (const char* sz : { "Autopilot", "Artifact", "Cloaked", "Vector lock", "Flag", "Seen" })
            valuesGauges[sz] = flight.Flag(sz, sz == std::string("Seen"));
        fnAdd("gauges", "flying/gauges.lua", valuesGauges);
        if (whole) {
            // as AddFlightBox in flyingpanels.cpp
            const auto fnBox = [&](const std::string& strName, const FlightBox& box) {
                const std::pair<const char*, int> parts[] = { { " x", box.x }, { " y", box.y }, { " width", box.width }, { " height", box.height } };
                for (const auto& part : parts)
                    valuesGauges[strName + part.first] = flight.Number((strName + part.first).c_str(), (float)part.second);
            };
            const WinPoint size = pengine->GetFullscreenSize();
            fnBox("First status", GetCockpitStatusBox(size.X(), size.Y()));
            fnBox("First native status", GetStatusBox(size.X(), size.Y()));
            fnAdd("status bar", "flying/status.lua", valuesGauges);
        }

        Values valuesWeapons = { { "Weapons open", flight.Flag("Weapons open", true) }, { "Ship type", flight.Text("Ship type", "Enhanced Fighter") },
            { "Weapon rows", Items(flight.pweapons) } };
        for (int i = 1; i <= 5; ++i) {
            valuesWeapons["Has weapon icon " + std::to_string(i)] = Plain(true);
            valuesWeapons["Weapon icon " + std::to_string(i)] = TypeExposer<TRef<ConstantImage>>::Create(new ConstantImage(MakePicture(pengine, 64), "icon"));
        }
        fnAdd("weapons", "flying/weapons.lua", valuesWeapons);

        typedef std::function<void(sol::this_state, int, TRef<PointValue>, TRef<FontValue>, TRef<Number>)> MapFunction;
        Values valuesMap = {
            { "Map modern", flight.Flag("Map modern", true) }, { "Map flash", flight.Flag("Map flash", true) }, { "Map hint", flight.Text("Map hint", "") },
            { "Map name", flight.Text("Map name", "Garrison") }, { "Map note", flight.Text("Map note", "You are here") },
            { "Map note is warning", flight.Flag("Map note is warning", false) }, { "Map assets", flight.Text("Map assets", "2 bases, 5 ships, 1 miner") },
            { "Map rocks", flight.Text("Map rocks", "3 helium, 1 carbonaceous, 2 probes") }, { "Map sectors", Items(flight.psectors) },
            { "Map links", Items(flight.plinks) }, { "Map counts open", flight.Flag("Map counts open", true) }, { "Map toggle counts", Sink() }, { "Map leave", Sink() },
            { "Map has large", flight.Flag("Map has large", true) }, { "Map toggle large", Sink() },
            { "Map place", TypeExposer<MapFunction>::Create(MapFunction([](sol::this_state, int, TRef<PointValue>, TRef<FontValue>, TRef<Number>) {})) },
        };
        for (const char* sz : { "Map move", "Map press", "Map drag", "Map release", "Map right press" })
            valuesMap[sz] = TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([](Point) { return true; }));
        fnAdd("flight map", "flying/flight_map.lua", valuesMap);
        fnAdd("location", "flying/location.lua", { { "Location", flight.Text("Location", "Garrison") } });
        return panels;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // What radarimage.cpp draws in space
    //
    //////////////////////////////////////////////////////////////////////////////

    // As DrawShape in src/WinTrek/drawshape.h was on December 25, 2026
    void DrawOldShape(Context* pcontext, const AimShape& shape, const Point& point)
    {
        const std::vector<ShapePoint>& points = shape.GetPoints();
        std::vector<VertexL> vertices;
        std::vector<MeshIndex> indices;
        vertices.reserve(points.size());
        indices.reserve(points.size());
        for (const ShapePoint& each : points) {
            indices.push_back((MeshIndex)vertices.size());
            vertices.push_back(VertexL(Vector(point.X() + each.x, point.Y() + each.y, 0.0f),
                Color(each.color.red, each.color.green, each.color.blue, each.color.alpha)));
        }
        pcontext->PushState();
        pcontext->SetTexture(NULL);
        pcontext->SetShadeMode(ShadeModeGouraud);
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        pcontext->SetCullMode(CullModeNone);
        pcontext->DrawTriangles(vertices.data(), (int)vertices.size(), indices.data(), (int)indices.size());
        pcontext->PopState();
    }

    // As MakeReadyShape in src/WinTrek/drawshape.h
    std::vector<ShapeCorner> MakeReady(const AimShape& shape)
    {
        std::vector<ShapeCorner> corners;
        for (const ShapePoint& each : shape.GetPoints())
            corners.push_back({ each.x, each.y, MakeD3DCOLOR(Color(each.color.red, each.color.green, each.color.blue, each.color.alpha)) });
        return corners;
    }

    // The symbols of 60 rocks, ships and bases, as in a sector of a usual map
    class SymbolsInSpace : public Image {
        std::vector<AimShape> m_shapes;
        std::vector<std::vector<ShapeCorner>> m_ready;
        WinPoint              m_size;
        void CalcBounds() override { m_bounds.SetRect(Rect(0, 0, (float)m_size.X(), (float)m_size.Y())); }
    public:
        size_t cPoints = 0;
        SymbolsInSpace(const WinPoint& size) : m_size(size)
        {
            const RadarSymbol symbols[] = { RadarSymbol::Rock, RadarSymbol::Rock, RadarSymbol::Rock, RadarSymbol::Helium, RadarSymbol::Aleph, RadarSymbol::Fighter,
                RadarSymbol::Miner, RadarSymbol::Garrison, RadarSymbol::SpecialRock, RadarSymbol::Scout };
            for (int i = 0; i < 60; ++i) {
                m_shapes.push_back(RadarSymbolShape::Make({ symbols[i % 10] }, 40, { 0.6f, 0.7f, 0.5f, 1 }, { 0, 0, 0, 0.6f }));
                cPoints += m_shapes.back().GetPoints().size();
                m_ready.push_back(MakeReady(m_shapes.back()));
            }
        }
        void Render(Context* pcontext) override
        {
            pcontext->SetShadeMode(ShadeModeFlat);
            pcontext->Translate(Point(m_size.X() / 2.0f, m_size.Y() / 2.0f));
            for (size_t i = 0; i < m_shapes.size(); ++i) {
                pcontext->PushState();
                pcontext->Translate(Point(m_size.X() * (0.085f * (i % 10) - 0.4f), m_size.Y() * (0.13f * (i / 10) - 0.35f)));
                if (DrawBatch::IsOn())
                    pcontext->DrawShape(m_ready[i].data(), (int)m_ready[i].size(), Point(0, 0));
                else
                    DrawOldShape(pcontext, m_shapes[i], Point(0, 0));
                pcontext->PopState();
            }
        }
    };

    // The names and distances of 20 of them
    class NamesInSpace : public Image {
        WinPoint          m_size;
        TRef<IEngineFont> m_pfont;
        void CalcBounds() override { m_bounds.SetRect(Rect(0, 0, (float)m_size.X(), (float)m_size.Y())); }
    public:
        NamesInSpace(const WinPoint& size) : m_size(size), m_pfont(CreateEngineFont("Bahnschrift", 34, 0, false, false, false)) {}
        void Render(Context* pcontext) override
        {
            pcontext->SetShadeMode(ShadeModeFlat);
            pcontext->SetLinearFilter(false, true);
            pcontext->Translate(Point(m_size.X() / 2.0f, m_size.Y() / 2.0f));
            pcontext->PushState();
            pcontext->Translate(Point(0, 0));
            pcontext->SetBlendMode(BlendModeSourceAlpha);
            const char* const names[] = { "Helium 12", "Kestrel", "Miner 3", "Outpost" };
            for (int i = 0; i < 20; ++i) {
                const Point point(floorf(m_size.X() * (0.17f * (i % 5) - 0.4f)), floorf(m_size.Y() * (0.2f * (i / 5) - 0.35f)));
                for (const ZString& str : { ZString(names[i % 4]), ZString(1200 + i * 37) }) {
                    const Point line = str == ZString(names[i % 4]) ? point : point - Point(0, (float)m_pfont->GetHeight());
                    for (const Point& edge : { Point(-2, -2), Point(2, -2), Point(-2, 2), Point(2, 2) })
                        pcontext->DrawString(m_pfont, Color(0, 0, 0, 0.8f), line + edge, str);
                    pcontext->DrawString(m_pfont, Color(0.6f, 0.9f, 0.7f), line, str);
                }
            }
            pcontext->PopState();
        }
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    // Where the time goes
    //
    //////////////////////////////////////////////////////////////////////////////

    // Every millisecond, what the thread that made this is doing: the function, and all that called it. Nothing is installed.
    class Sampler {
        struct Sample { std::vector<DWORD> stack; };
        HANDLE              m_hthread = nullptr;
        std::vector<Sample> m_samples;
        volatile bool       m_bStop = false;
        HANDLE              m_hsampler;

        static DWORD WINAPI Run(void* p) { ((Sampler*)p)->Take(); return 0; }
        void Take()
        {
            timeBeginPeriod(1);
            while (!m_bStop) {
                Sleep(1);
                Sample sample;
                sample.stack.reserve(80);
                SuspendThread(m_hthread);
                CONTEXT context = {};
                context.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
                if (GetThreadContext(m_hthread, &context)) {
                    sample.stack.push_back(context.Eip);
                    DWORD frame = context.Ebp;
                    SIZE_T cb = 0;
                    DWORD link[2];
                    while (sample.stack.size() < 80 && ReadProcessMemory(GetCurrentProcess(), (void*)frame, link, sizeof(link), &cb) && link[1] > 0x10000 && link[0] > frame) {
                        sample.stack.push_back(link[1]);
                        frame = link[0];
                    }
                }
                ResumeThread(m_hthread);
                m_samples.push_back(sample);
            }
            timeEndPeriod(1);
        }

        static std::string GetName(DWORD address, bool bModuleOnly)
        {
            HMODULE hmodule = nullptr;
            char szModule[MAX_PATH] = "?";
            if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)address, &hmodule))
                GetModuleFileNameA(hmodule, szModule, MAX_PATH);
            const std::string strModule = strrchr(szModule, '\\') ? strrchr(szModule, '\\') + 1 : szModule;
            if (bModuleOnly || _stricmp(strModule.c_str(), "EngineTests.exe") != 0)
                return strModule;
            char buffer[sizeof(SYMBOL_INFO) + 300] = {};
            SYMBOL_INFO* psymbol = (SYMBOL_INFO*)buffer;
            psymbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            psymbol->MaxNameLen = 300;
            DWORD64 offset = 0;
            return SymFromAddr(GetCurrentProcess(), address, &offset, psymbol) ? psymbol->Name : "?";
        }

        void PrintTop(const char* szTitle, const std::map<std::string, int>& counts, size_t cMost)
        {
            std::vector<std::pair<int, std::string>> sorted;
            for (const auto& each : counts)
                sorted.push_back({ each.second, each.first });
            std::sort(sorted.rbegin(), sorted.rend());
            printf("  %s\n", szTitle);
            for (size_t i = 0; i < sorted.size() && i < cMost; ++i)
                printf("    %5.1f%%  %s\n", 100.0 * sorted[i].first / m_samples.size(), sorted[i].second.substr(0, 110).c_str());
        }

    public:
        Sampler()
        {
            DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &m_hthread, 0, FALSE, DUPLICATE_SAME_ACCESS);
            m_hsampler = CreateThread(nullptr, 0, Run, this, 0, nullptr);
            SetThreadPriority(m_hsampler, THREAD_PRIORITY_TIME_CRITICAL);
        }
        void Finish()
        {
            m_bStop = true;
            WaitForSingleObject(m_hsampler, INFINITE);
            CloseHandle(m_hsampler);
            CloseHandle(m_hthread);
            SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
            char szFolder[MAX_PATH] = {};       // the program's .pdb is beside it
            GetModuleFileNameA(nullptr, szFolder, MAX_PATH);
            *strrchr(szFolder, '\\') = 0;
            SymInitialize(GetCurrentProcess(), szFolder, TRUE);
            std::map<std::string, int> modules, self, total;
            for (const Sample& sample : m_samples) {
                if (sample.stack.empty())
                    continue;
                ++modules[GetName(sample.stack[0], true)];
                ++self[GetName(sample.stack[0], false)];
                std::map<std::string, bool> seen;
                for (DWORD address : sample.stack)
                    seen[GetName(address, false)] = true;
                for (const auto& each : seen)
                    ++total[each.first];
            }
            printf("  %d samples\n", (int)m_samples.size());
            PrintTop("in which program or library", modules, 12);
            PrintTop("in which function", self, 40);
            PrintTop("in it and all that it called", total, 60);
            SymCleanup(GetCurrentProcess());
        }
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    // The device
    //
    //////////////////////////////////////////////////////////////////////////////

    class Screen {
    public:
        IDirect3DDevice9*    pdevice = nullptr;
        IDirect3DQuery9     *pdisjoint = nullptr, *pfrequency = nullptr, *pstart = nullptr, *pend = nullptr;
        HWND                 hwnd = nullptr;
        bool                 bCard;
        WinPoint             size;
        TRef<SurfaceEngine>  pengine;
        TRef<UiEngine>       pui;
        TRef<Surface>        pscreen;

        Screen(bool bCardArg, const WinPoint& sizeArg) : bCard(bCardArg), size(sizeArg)
        {
            {
                WNDCLASSA type = {};
                type.lpfnWndProc = DefWindowProcA;
                type.hInstance = GetModuleHandleA(nullptr);
                type.lpszClassName = "HeliumSpeed";
                RegisterClassA(&type);
                hwnd = CreateWindowA("HeliumSpeed", "", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, type.hInstance, nullptr);   // never shown
                IDirect3D9* pd3d = Direct3DCreate9(D3D_SDK_VERSION);
                REQUIRE(pd3d);
                D3DPRESENT_PARAMETERS params = {};
                params.BackBufferWidth = size.X();
                params.BackBufferHeight = size.Y();
                params.BackBufferFormat = D3DFMT_X8R8G8B8;
                params.BackBufferCount = 1;
                params.SwapEffect = D3DSWAPEFFECT_DISCARD;
                params.hDeviceWindow = hwnd;
                params.Windowed = TRUE;
                params.EnableAutoDepthStencil = TRUE;
                params.AutoDepthStencilFormat = D3DFMT_D24X8;
                params.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
                REQUIRE(pd3d->CreateDevice(0, bCard ? D3DDEVTYPE_HAL : D3DDEVTYPE_NULLREF, hwnd, bCard ? D3DCREATE_HARDWARE_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &pdevice) == D3D_OK);
                pd3d->Release();
            }
            if (bCard) {
                pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMPDISJOINT, &pdisjoint);
                pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMPFREQ, &pfrequency);
                pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &pstart);
                pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &pend);
            }
            UseEngineDevice(pdevice, true);
            StartEngineDrawing(false);
            CVBIBManager::Get()->Shutdown();
            CVRAMManager::Get()->Initialise();
            CVBIBManager::Get()->Initialise();
            CVertexGenerator::Get()->Initialise();
            UiEngine::SetGlobalFileLoader(std::make_shared<ArtworkLoader>(FindArtwork()));
            if (!GetVariable("HELIUM_SPEED_OUT").empty())
                UiEngine::m_stringLogPath = GetVariable("HELIUM_SPEED_OUT") + "\\lua.log";
            pengine = new SurfaceEngine();
            pengine->psize->SetValue(size);
            pui = UiEngine::Create(nullptr, pengine, nullptr, [](std::string) {});
            pscreen = pengine->CreateDummySurface(size, nullptr);
        }

        ~Screen()
        {
            pscreen = nullptr;
            pui = nullptr;
            pengine = nullptr;
            UiEngine::SetGlobalFileLoader(nullptr);
            UiEngine::m_stringLogPath = "";
            CVBIBManager::Get()->Shutdown();
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
            for (IDirect3DQuery9* pquery : { pdisjoint, pfrequency, pstart, pend }) if (pquery) pquery->Release();
            pdevice->Release();
            DestroyWindow(hwnd);
        }

        // As EngineWindow::RenderFrame. Gives how long the drawing took, in microseconds
        double Draw(const std::function<void(Context*)>& fnDraw)
        {
            // Direct3D clears no more than the drawing area, and the last one may have been a part of the screen.
            const DrawingArea all = { 0, 0, (uint32_t)size.X(), (uint32_t)size.Y(), 0.0f, 1.0f };
            BackendDX9::Get()->SetCutOff(nullptr);
            BackendDX9::Get()->SetDrawingArea(all);
            CD3DDevice9::Get()->ClearScreen();
            CD3DDevice9::Get()->BeginScene();
            TRef<Context> pcontext = pscreen->GetContext();
            pcontext->Clip(Rect(0, 0, (float)size.X(), (float)size.Y()));
            pcontext->SetBlendMode(BlendModeSourceAlpha);
            const double start = GetMicroseconds();
            fnDraw(pcontext);
            pscreen->ReleaseContext(pcontext);
            const double end = GetMicroseconds();
            CD3DDevice9::Get()->EndScene();
            return end - start;
        }

        // What was drawn, row by row
        std::vector<DWORD> Read()
        {
            IDirect3DSurface9 *pback = nullptr, *pcopy = nullptr;
            REQUIRE(pdevice->GetRenderTarget(0, &pback) == D3D_OK);
            REQUIRE(pdevice->CreateOffscreenPlainSurface(size.X(), size.Y(), D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &pcopy, nullptr) == D3D_OK);
            REQUIRE(pdevice->GetRenderTargetData(pback, pcopy) == D3D_OK);
            D3DLOCKED_RECT locked;
            REQUIRE(pcopy->LockRect(&locked, nullptr, D3DLOCK_READONLY) == D3D_OK);
            std::vector<DWORD> pixels((size_t)size.X() * size.Y());
            for (int y = 0; y < size.Y(); ++y) {
                const DWORD* prow = (const DWORD*)((const BYTE*)locked.pBits + y * locked.Pitch);
                for (int x = 0; x < size.X(); ++x)
                    pixels[(size_t)y * size.X() + x] = prow[x] | 0xFF000000;    // what is there isn't defined
            }
            pcopy->UnlockRect();
            pcopy->Release();
            pback->Release();
            return pixels;
        }

        // Until the card has done everything
        void Wait()
        {
            if (!bCard)
                return;
            IDirect3DQuery9* pevent = nullptr;
            pdevice->CreateQuery(D3DQUERYTYPE_EVENT, &pevent);
            pevent->Issue(D3DISSUE_END);
            while (pevent->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE) {}
            pevent->Release();
        }

        // The card's own time for one drawing, in microseconds
        double TimeCard(const std::function<void()>& fnDraw)
        {
            if (!bCard || !pdisjoint || !pfrequency || !pstart || !pend)
                return 0;
            pdisjoint->Issue(D3DISSUE_BEGIN);
            pfrequency->Issue(D3DISSUE_END);
            pstart->Issue(D3DISSUE_END);
            fnDraw();
            pend->Issue(D3DISSUE_END);
            pdisjoint->Issue(D3DISSUE_END);
            BOOL bDisjoint = TRUE;
            UINT64 frequency = 0, start = 0, end = 0;
            while (pdisjoint->GetData(&bDisjoint, sizeof(bDisjoint), D3DGETDATA_FLUSH) == S_FALSE) {}
            while (pfrequency->GetData(&frequency, sizeof(frequency), D3DGETDATA_FLUSH) == S_FALSE) {}
            while (pstart->GetData(&start, sizeof(start), D3DGETDATA_FLUSH) == S_FALSE) {}
            while (pend->GetData(&end, sizeof(end), D3DGETDATA_FLUSH) == S_FALSE) {}
            return bDisjoint || !frequency ? 0 : 1e6 * (double)(end - start) / frequency;
        }

        void Save(const std::string& strFile)
        {
            const std::vector<DWORD> pixels = Read();
            BITMAPFILEHEADER header = {};
            BITMAPINFOHEADER info = { sizeof(info), size.X(), -size.Y(), 1, 32, BI_RGB };
            header.bfType = 'MB';
            header.bfOffBits = sizeof(header) + sizeof(info);
            header.bfSize = header.bfOffBits + size.X() * size.Y() * 4;
            FILE* pfile = nullptr;
            fopen_s(&pfile, strFile.c_str(), "wb");
            REQUIRE(pfile);
            fwrite(&header, sizeof(header), 1, pfile);
            fwrite(&info, sizeof(info), 1, pfile);
            fwrite(pixels.data(), 4, pixels.size(), pfile);
            fclose(pfile);
        }
    };

    struct Difference { int cPixels = 0, most = 0; };

    Difference Compare(const std::vector<DWORD>& one, const std::vector<DWORD>& other)
    {
        Difference result;
        REQUIRE(one.size() == other.size());
        for (size_t i = 0; i < one.size(); ++i) {
            if (one[i] == other[i])
                continue;
            ++result.cPixels;
            for (int shift : { 0, 8, 16 })
                result.most = std::max(result.most, abs((int)(one[i] >> shift & 255) - (int)(other[i] >> shift & 255)));
        }
        return result;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Made-up drawings with all kinds of settings
    //
    //////////////////////////////////////////////////////////////////////////////

    // The same numbers every time
    class Dice {
        uint32_t m_state;
    public:
        Dice(uint32_t seed) : m_state(seed * 2654435761u + 1) {}
        uint32_t Next() { m_state = m_state * 1664525u + 1013904223u; return m_state >> 8; }
        int Below(int count) { return (int)(Next() % count); }
        bool Is(int percent) { return Below(100) < percent; }
        float Between(float from, float to) { return from + (to - from) * (Next() & 0xFFFF) / 65535.0f; }
        Color MakeColor() { return Color(Between(0, 1), Between(0, 1), Between(0, 1), Is(40) ? 1.0f : Between(0, 1)); }
    };

    struct Things {
        std::vector<TRef<Surface>>              pictures;
        std::vector<TRef<IEngineFont>>          fonts;
        std::vector<std::vector<ShapeCorner>>   shapes;
    };

    // To find out what makes a difference: each thing that is drawn and each setting has a number, and these are left out.
    std::vector<bool> g_leftOut;
    size_t g_cThings = 0;
    std::string* g_pstrThings = nullptr;    // for the names of the others

    bool With(bool b, const char* szFormat, ...)
    {
        if (!b)
            return false;
        const size_t i = g_cThings++;
        if (i < g_leftOut.size() && g_leftOut[i])
            return false;
        if (g_pstrThings) {
            char sz[200];
            va_list arguments;
            va_start(arguments, szFormat);
            _vsnprintf_s(sz, _TRUNCATE, szFormat, arguments);
            va_end(arguments);
            *g_pstrThings += std::string("    ") + sz + "\n";
        }
        return true;
    }

    void DrawAnything(Context* pcontext, Dice& dice, const Things& things, const WinPoint& size, int depth)
    {
        const int cItems = 3 + dice.Below(8);
        for (int i = 0; i < cItems; ++i) {
            const Point point(dice.Between(-40, size.X() * 0.8f), dice.Between(-40, size.Y() * 0.8f));
            const Point where = dice.Is(60) ? Point(floorf(point.X()), floorf(point.Y())) : point;
            switch (dice.Below(depth < 5 ? 9 : 5)) {
                case 0: {
                    const Rect rect(where, where + Point(dice.Between(1, 300), dice.Between(1, 120)));
                    const Color color = dice.MakeColor();
                    if (With(true, "area %g %g %g %g", rect.XMin(), rect.YMin(), rect.XMax(), rect.YMax()))
                        pcontext->FillRect(rect, color);
                    break;
                }
                case 1:
                case 2: {
                    Surface* psurface = things.pictures[dice.Below((int)things.pictures.size())];
                    const bool bWhole = dice.Is(70), bCentered = dice.Is(50);
                    const Color color = dice.MakeColor();
                    const Rect part = bWhole ? Rect(Point(0, 0), Point::Cast(psurface->GetSize())) :
                        Rect(3, 5, psurface->GetSize().X() * 0.7f, psurface->GetSize().Y() * 0.6f);
                    if (With(true, "picture %g %g, %g x %g%s", where.X(), where.Y(), part.XSize(), part.YSize(), bCentered ? ", centered" : ""))
                        pcontext->DrawImage3D(psurface, part, color, bCentered, where);
                    break;
                }
                case 3: {
                    const char* const texts[] = { "Kestrel 42", "i", "Take the garrison \x81 62e6e2ffnow\x82  please", "Bad \x81 code", "1,250 m  |  WiMpq", "  " };
                    IEngineFont* pfont = things.fonts[dice.Below((int)things.fonts.size())];
                    const Color color = dice.MakeColor();
                    const char* const szText = texts[dice.Below(6)];
                    if (With(true, "text %g %g: %s", where.X(), where.Y(), szText))
                        pcontext->DrawString(pfont, color, where, szText);
                    break;
                }
                case 4: {
                    const int iShape = dice.Below((int)things.shapes.size());
                    const std::vector<ShapeCorner>& shape = things.shapes[iShape];
                    if (With(true, "shape %d %g %g", iShape, where.X(), where.Y()))
                        pcontext->DrawShape(shape.data(), (int)shape.size(), where);
                    break;
                }
                default: {
                    pcontext->PushState();
                    const bool bMoves = dice.Is(60), bGrows = dice.Is(20), bTurns = dice.Is(10);
                    const Point grows(dice.Between(0.5f, 2), dice.Between(0.5f, 2));
                    const float turns = dice.Between(-1, 1);
                    if (With(bMoves, "%d: move %g %g", depth, where.X(), where.Y())) pcontext->Translate(where);
                    if (With(bGrows, "%d: grow %g %g", depth, grows.X(), grows.Y())) pcontext->Scale(grows);
                    if (With(bTurns, "%d: turn %g", depth, turns)) pcontext->Rotate(turns);
                    const int blend = dice.Below(4);
                    const bool bBlend = dice.Is(30), bBlendAll = dice.Is(20), bFilter = dice.Is(30), bSmooth = dice.Is(50), bFilterAll = dice.Is(20);
                    if (With(bBlend, "%d: blend %d%s", depth, blend, bBlendAll ? ", all" : "")) pcontext->SetBlendMode((BlendMode)blend, bBlendAll);
                    if (With(bFilter, "%d: filter %d%s", depth, bSmooth, bFilterAll ? ", all" : "")) pcontext->SetLinearFilter(bSmooth, bFilterAll);
                    const bool bShade = dice.Is(20), bFlat = dice.Is(50), bCull = dice.Is(10), bAround = dice.Is(50), bTest = dice.Is(8), bWrite = dice.Is(8);
                    if (With(bShade, "%d: shade, flat %d", depth, bFlat)) pcontext->SetShadeMode(bFlat ? ShadeModeFlat : ShadeModeGouraud);
                    if (With(bCull, "%d: cull %d", depth, bAround)) pcontext->SetCullMode(bAround ? CullModeCCW : CullModeNone);
                    if (With(bTest, "%d: depth test", depth)) pcontext->SetZTest(true);
                    if (With(bWrite, "%d: depth write", depth)) pcontext->SetZWrite(true);
                    const bool bBefore = pcontext->GetYAxisInversion(), bFlip = With(dice.Is(10), "%d: turn over", depth);
                    if (bFlip) pcontext->SetYAxisInversion(!bBefore);
                    const Rect any(Point(dice.Between(0, 200), dice.Between(0, 100)), Point(dice.Between(210, 900), dice.Between(110, 600)));
                    const bool bCut = dice.Is(30), bClip = dice.Is(10), bWholePixels = dice.Is(70);
                    const Rect area = bWholePixels ? Rect(floorf(any.XMin()), floorf(any.YMin()), floorf(any.XMax()), floorf(any.YMax())) : any;
                    if (With(bCut || bClip, "%d: clip %g %g %g %g", depth, area.XMin(), area.YMin(), area.XMax(), area.YMax())) pcontext->Clip(area);
                    const bool bCuts = With(bCut, "%d: cut off %g %g %g %g", depth, any.XMin(), any.YMin(), any.XMax(), any.YMax());
                    if (bCuts) pcontext->BeginScissor(any);
                    DrawAnything(pcontext, dice, things, size, depth + 1);
                    if (bCuts) pcontext->EndScissor();
                    if (bFlip) pcontext->SetYAxisInversion(bBefore);
                    pcontext->PopState();
                }
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Measuring
    //
    //////////////////////////////////////////////////////////////////////////////

    struct Cost { double update = 0, render = 0, end = 0, card = 0; int draws = 0, settings = 0, textures = 0, shapes = 0; };

    // The quickest of seven runs: whatever else the PC does only makes a run slower. Each frame of a run is one step of the flight, or none.
    Cost Measure(Screen& screen, Flight& flight, const std::vector<Panel>& panels, bool bMoving, int cFrames)
    {
        std::vector<Cost> runs;
    int step = 0;
        for (int run = -1; run < 7; ++run) {        // the first is to get warm
            Cost cost;
            step = 0;       // every run flies the same
            CD3DDevice9* pengine = CD3DDevice9::Get();
            pengine->ResetPerformanceCounters();
            for (int frame = 0; frame < cFrames; ++frame) {
                if (bMoving)
                    flight.Step(++step);
                const double start = GetMicroseconds();
                for (const Panel& panel : panels)
                    panel.pimage->Update();
                const double updated = GetMicroseconds();
                cost.render += screen.Draw([&](Context* pcontext) {
                    for (const Panel& panel : panels) {
                        pcontext->PushState();
                        panel.pimage->Render(pcontext);
                        pcontext->PopState();
                    }
                });
                cost.update += updated - start;
                if (frame % 3 == 2)
                    screen.Wait();              // so that it is never the card that we wait for
            }
            cost.update /= cFrames;
            cost.render /= cFrames;
            cost.draws = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumDrawPrims) / cFrames;
            cost.shapes = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumPrimsRendered) / cFrames;
            cost.settings = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumStateChanges) / cFrames;
            cost.textures = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumTextureChanges) / cFrames;
            if (run >= 0)
                runs.push_back(cost);
        }
        std::sort(runs.begin(), runs.end(), [](const Cost& a, const Cost& b) { return a.update + a.render < b.update + b.render; });
        Cost cost = runs[0];

        const auto fnPanels = [&](Context* pcontext) {
            for (const Panel& panel : panels) {
                pcontext->PushState();
                panel.pimage->Render(pcontext);
                pcontext->PopState();
            }
        };
        std::vector<double> times;
        for (int i = 0; i < 31 && screen.bCard; ++i) {
            const double nothing = screen.TimeCard([&] { screen.Draw([](Context*) {}); });
            times.push_back(screen.TimeCard([&] { screen.Draw(fnPanels); }) - nothing);
        }
        if (!times.empty()) {
            std::sort(times.begin(), times.end());
            cost.card = times[times.size() / 2];
        }
        return cost;
    }

    void Print(const std::string& strName, const Cost& cost)
    {
        printf("%-18s update %7.1f  render %7.1f  together %7.1f us | card %6.1f us | draws %3d  triangles %4d  settings %4d  textures %3d\n", strName.c_str(),
            cost.update, cost.render, cost.update + cost.render, cost.card, cost.draws, cost.shapes, cost.settings, cost.textures);
    }
}

TEST_SUITE("Scripts of the flying screen" * doctest::skip(GetFileAttributesA(FindArtwork().c_str()) == INVALID_FILE_ATTRIBUTES))
{
    TEST_CASE("every panel loads and is never empty")
    {
        for (const WinPoint& size : { WinPoint(1024, 768), WinPoint(2560, 1440) }) {
            CAPTURE(size.X());
            Screen screen(false, size);
            if (!GetVariable("HELIUM_PICTURES_OUT").empty())
                UiEngine::m_stringLogPath = GetVariable("HELIUM_PICTURES_OUT") + "\\lua.log"; // says why a script failed
            Flight flight;
            CHECK(LoadPanels(screen.pui, screen.pengine, flight, true).size() > 10);
        }
    }

    // Each file has its own names, so what another file has loaded doesn't count
    TEST_CASE("a script loads each list that it uses")
    {
        const std::string strFolder = FindArtwork() + "\\flying\\";
        WIN32_FIND_DATAA found;
        HANDLE hfind = FindFirstFileA((strFolder + "*.lua").c_str(), &found);
        REQUIRE(hfind != INVALID_HANDLE_VALUE);
        int files = 0;
        do {
            std::ifstream file(strFolder + found.cFileName);
            std::string strLine;
            std::map<std::string, bool> loaded;
            for (int line = 1; std::getline(file, strLine); ++line) {
                strLine = strLine.substr(0, strLine.find("--"));
                for (const char* szList : { "Global", "Colors", "Fonts", "Handles" }) {
                    const std::string strList = szList;
                    if (std::regex_search(strLine, std::regex("\\b" + strList + "\\s*=\\s*File\\.LoadLua")))
                        loaded[strList] = true;
                    else if (!loaded[strList] && std::regex_search(strLine, std::regex("(^|[^\\w.])" + strList + "\\."))) {
                        INFO(found.cFileName, " line ", line, " uses ", strList);
                        CHECK(loaded[strList]);
                    }
                }
            }
            ++files;
        } while (FindNextFileA(hfind, &found));
        FindClose(hfind);
        CHECK(files > 20);
    }
}

TEST_CASE("speed of the flying panels" * doctest::skip(GetVariable("HELIUM_SPEED").empty()))
{
    const std::string strKind = GetVariable("HELIUM_SPEED"), strSize = GetVariable("HELIUM_SPEED_SIZE"), strOut = GetVariable("HELIUM_SPEED_OUT");
    int width = 3840, height = 2160;
    if (!strSize.empty())
        REQUIRE(sscanf_s(strSize.c_str(), "%dx%d", &width, &height) == 2);
    Screen screen(strKind == "card", WinPoint(width, height));
    DrawBatch::SetOn(GetVariable("HELIUM_SPEED_BATCH") != "0");
    Flight flight;
    std::vector<Panel> panels = LoadPanels(screen.pui, screen.pengine, flight);
    TRef<SymbolsInSpace> psymbols = new SymbolsInSpace(WinPoint(width, height));
    const std::vector<Panel> space = { { "60 symbols", (Image*)psymbols }, { "20 names", (Image*)new NamesInSpace(WinPoint(width, height)) } };
    const int cFrames = 400;

    printf("%s, %d x %d, the quickest of 7 runs of %d frames\n", strKind.c_str(), width, height, cFrames);
    for (bool bMoving : { false, true }) {
        printf(bMoving ? "\nwith values that change as in a fight\n" : "\nnothing changes\n");
        flight.Rest();
        for (const Panel& panel : panels)
            Print(panel.strName, Measure(screen, flight, { panel }, bMoving, cFrames));
        Print("ALL PANELS", Measure(screen, flight, panels, bMoving, cFrames));
    }
    printf("\nin space (%d points in the symbols)\n", (int)psymbols->cPoints);
    for (const Panel& each : space)
        Print(each.strName, Measure(screen, flight, { each }, false, cFrames));
    fflush(stdout);

    if (!GetVariable("HELIUM_SPEED_PROFILE").empty()) {
        const std::pair<const char*, const std::vector<Panel>*> parts[] = { { "the panels at rest", &panels }, { "the panels in a fight", &panels }, { "in space", &space } };
        for (const auto& part : parts) {
            printf("\nwhere the time goes: %s\n", part.first);
            Sampler sampler;
            Measure(screen, flight, *part.second, part.first == std::string("the panels in a fight"), 500);
            sampler.Finish();
        }
        fflush(stdout);
    }

    if (screen.bCard && !strOut.empty()) {
        for (int step : { 0, 1, 25, 190, 400, 777, 1500 }) {
            flight.Step(step);
            for (const Panel& panel : panels)
                panel.pimage->Update();
            const auto fnDraw = [&](Context* pcontext) {
                pcontext->FillRect(Rect(0, 0, (float)width, (float)height), Color(0.2f, 0.25f, 0.35f));     // so that see-through parts count
                for (const std::vector<Panel>* plist : { &space, (const std::vector<Panel>*)&panels }) {
                    for (const Panel& panel : *plist) {
                        pcontext->PushState();
                        panel.pimage->Render(pcontext);
                        pcontext->PopState();
                    }
                }
            };
            const bool bOn = DrawBatch::IsOn();
            DrawBatch::SetOn(!bOn);
            screen.Draw(fnDraw);
            const std::vector<DWORD> other = screen.Read();
            DrawBatch::SetOn(bOn);
            screen.Draw(fnDraw);
            const Difference difference = Compare(screen.Read(), other);
            printf("step %d with the batch and without: %d pixels differ, by up to %d of 255\n", step, difference.cPixels, difference.most);
            screen.Save(strOut + "\\panels-" + std::to_string(step) + ".bmp");
        }
    }
    DrawBatch::SetOn(true);
    panels.clear();
}

TEST_CASE("the DrawBatch draws the same" * doctest::skip(GetVariable("HELIUM_SPEED") != "card"))
{
    const WinPoint size(1280, 720);
    Screen screen(true, size);
    Things things;
    for (int i = 0; i < 6; ++i) {
        TRef<Surface> psurface = screen.pengine->CreateSurface(WinPoint(24 + 37 * i, 90 - 11 * i), i % 2 ? SurfaceType(SurfaceType3D()) : SurfaceType(SurfaceType2D()), nullptr);
        for (int y = 0; y < psurface->GetSize().Y(); y += 8)
            for (int x = 0; x < psurface->GetSize().X(); x += 8)
                psurface->FillRect(WinRect(x, y, std::min(x + 8, (int)psurface->GetSize().X()), std::min(y + 8, (int)psurface->GetSize().Y())),
                    Color((x + i * 40) % 256 / 255.0f, y * 2 % 256 / 255.0f, (x / 8 + y / 8) % 2 * 0.8f));
        things.pictures.push_back(psurface);
    }
    things.fonts.push_back(CreateEngineFont("Bahnschrift", 34, 0, false, false, false));
    things.fonts.push_back(CreateEngineFont("Bahnschrift SemiBold", 17, 0, false, false, false));
    things.fonts.push_back(CreateEngineFont("Verdana", 12, 0, true, false, false));
    for (const RadarSymbol symbol : { RadarSymbol::Rock, RadarSymbol::Fighter, RadarSymbol::Garrison })
        things.shapes.push_back(MakeReady(RadarSymbolShape::Make({ symbol }, 40, { 0.6f, 0.7f, 0.5f, 1 }, { 0, 0, 0, 0.6f })));
    things.shapes.push_back(MakeReady(GetCrosshair(2.8f, { 1, 1, 1, 0.6f }, { 0.4f, 0.9f, 0.9f, 1 }, { 1, 1, 1, 1 })));

    const std::string strOut = GetVariable("HELIUM_SPEED_OUT");
    const auto fnCompare = [&](int seed, const std::string& strFile) {
        std::vector<DWORD> pixels[2];
        for (bool bOn : { false, true }) {
            DrawBatch::SetOn(bOn);
            screen.Draw([&](Context* pcontext) {
                g_cThings = 0;
                Dice dice(seed);
                DrawAnything(pcontext, dice, things, size, 0);
            });
            pixels[bOn] = screen.Read();
            if (!strFile.empty())
                screen.Save(strFile + (bOn ? "-batch.bmp" : "-each.bmp"));
        }
        DrawBatch::SetOn(true);
        return Compare(pixels[0], pixels[1]);
    };

    int cSame = 0, most = 0, cPixels = 0, cShown = 0;
    const int cDrawings = GetVariable("HELIUM_SPEED_COUNT").empty() ? 200 : atoi(GetVariable("HELIUM_SPEED_COUNT").c_str());
    for (int i = 0; i < cDrawings; ++i) {
        g_cThings = 0;
        const Difference difference = fnCompare(i + 1, "");
        cSame += difference.cPixels == 0;
        cPixels += difference.cPixels;
        most = std::max(most, difference.most);
        CHECK(difference.most <= 2);
        if (difference.most <= 2 || cShown == 8)
            continue;

        // The fewest things that still make a difference
        ++cShown;
        printf("drawing %d: %d pixels differ, by up to %d of 255\n", i, difference.cPixels, difference.most);
        g_leftOut.assign(g_cThings, false);
        for (size_t cPiece = g_leftOut.size(); cPiece > 0; cPiece /= 2) {
            for (size_t first = 0; first < g_leftOut.size(); first += cPiece) {
                const std::vector<bool> before = g_leftOut;
                for (size_t j = first; j < std::min(first + cPiece, g_leftOut.size()); ++j)
                    g_leftOut[j] = true;
                if (g_leftOut != before && fnCompare(i + 1, "").most <= 2)
                    g_leftOut = before;
            }
        }
        const Difference least = fnCompare(i + 1, strOut.empty() ? "" : strOut + "\\anything-" + std::to_string(i));
        std::string strThings;
        g_pstrThings = &strThings;
        g_cThings = 0;
        screen.Draw([&](Context* pcontext) {
            Dice dice(i + 1);
            DrawAnything(pcontext, dice, things, size, 0);
        });
        g_pstrThings = nullptr;
        g_leftOut.clear();
        printf("  with only these, %d pixels by up to %d\n%s", least.cPixels, least.most, strThings.c_str());
    }
    printf("%d of %d drawings are the same in every pixel. In all of them %d pixels differ, by up to %d of 255\n", cSame, cDrawings, cPixels, most);
}

// Parts of the screen that didn't change are drawn again from what they gave the last time (Image::RenderKept). whole_kept_drawings_tests.cpp
// compares what Direct3D gets then; this one compares the pixels, with everything on: the same images each frame with new ones that are
// drawn one thing at a time.
TEST_CASE("kept drawings look the same" * doctest::skip(GetVariable("HELIUM_SPEED") != "card"))
{
    const WinPoint size(1280, 720);
    Screen screen(true, size);
    std::vector<TRef<Surface>> pictures;
    for (int i = 0; i < 3; ++i) {
        TRef<Surface> psurface = screen.pengine->CreateSurface(WinPoint(16 + 8 * i, 32), SurfaceType2D(), nullptr);
        for (int y = 0; y < 32; y += 8)
            for (int x = 0; x < psurface->GetSize().X(); x += 8)
                psurface->FillRect(WinRect(x, y, x + 8, y + 8), Color(x * 5 / 255.0f, y * 7 / 255.0f, (x / 8 + y / 8) % 2 * 0.8f));
        pictures.push_back(psurface);
    }
    std::vector<TRef<IEngineFont>> fonts = {
        CreateEngineFont("Bahnschrift", 34, 0, false, false, false), CreateEngineFont("Verdana", 12, 0, true, false, false)
    };

    int cSame = 0, cFrames = 0, cPixels = 0, most = 0;
    const uint32_t cKeptBefore = DrawBatch::Get().GetKeptCount();
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        MadeUp::Dice dice(seed + 1000);
        std::vector<float> values(200);
        std::vector<TRef<ModifiableNumber>> numbers;
        for (float& value : values) {
            value = (float)dice.Below(100);
            numbers.push_back(new ModifiableNumber(value));
        }
        TRef<Image> pkept = MadeUp::Maker(pictures, fonts, seed, [&](int i) { return (TRef<Number>)(Number*)numbers[i]; }).MakeAll();
        for (int frame = 0; frame < 12; ++frame) {
            for (int i = dice.Below(3); i > 0; --i) {
                const int which = dice.Below((int)values.size());
                values[which] = (float)dice.Below(100);
                numbers[which]->SetValue(values[which]);
            }
            pkept->Update();
            screen.Draw([&](Context* pcontext) { pkept->Render(pcontext); });
            const std::vector<DWORD> with = screen.Read();

            TRef<Image> pnew = MadeUp::Maker(pictures, fonts, seed, [&](int i) { return new Number(values[i]); }).MakeAll();
            pnew->Update();
            DrawBatch::SetOn(false);
            screen.Draw([&](Context* pcontext) { pnew->Render(pcontext); });
            DrawBatch::SetOn(true);
            const Difference difference = Compare(with, screen.Read());
            ++cFrames;
            cSame += difference.cPixels == 0;
            cPixels += difference.cPixels;
            most = std::max(most, difference.most);
            CAPTURE(seed);
            CAPTURE(frame);
            CHECK(difference.most <= 2);
        }
    }
    const uint32_t cKept = DrawBatch::Get().GetKeptCount() - cKeptBefore;
    CHECK(cKept > 1000);
    printf("%d of %d frames with drawings that were kept (%u of them) are the same in every pixel. In all of them %d pixels differ, by up to %d of 255\n",
        cSame, cFrames, cKept, cPixels, most);
}
