#include "pch.h"
#include "screen.h"
#include "livebase.h"
#include "teamcolor.h"
#include "scriptvalue.h"
#include "mappvmaker.h"
#include "badwords.h"

#include <algorithm>
#include <chrono>

//////////////////////////////////////////////////////////////////////////////
//
// GameStarting Screen
//
// Shown while the server restarts the game we're in (FM_S_GAME_RESTART), until TrekWindow::OnEnterMission opens the
// flying screen again, and over that until the hangar is ready. It can show the briefing too, which the hangar's button
// opens. The window closes that at a key or a click (TrekWindow::OpenBriefing).
//
// This is the classic look, for players who chose the older screens at base. NewGameStartingScreen is the other one.
//
//////////////////////////////////////////////////////////////////////////////

class ClassicGameStartingScreen : public GameStartingScreen
{
private:
    TRef<Pane>       m_ppane;
    TRef<Pane>       m_ppaneBriefing;
    TRef<StringPane> m_ptext;
    TRef<StringPane> m_ptextSkip;

public:
    ClassicGameStartingScreen()
    {
        m_ptext = new StringPane("Match starting", TrekResources::HugeBoldFont(), WinPoint(800, 40), JustifyCenter());
        m_ptext->SetTextColor(Color::White());

        m_ptextSkip = new StringPane("Press any key or click to skip", TrekResources::LargeBoldFont(), WinPoint(800, 30), JustifyCenter());
        m_ptextSkip->SetTextColor(Color::White());
        m_ptextSkip->SetOffset(WinPoint(0, 525));

        m_ppane = new AnimatedImagePane(Image::GetEmpty(), Rect(0, 0, 800, 600));
        m_ppane->InsertAtBottom(m_ptext);
        m_ppane->InsertAtBottom(m_ptextSkip);
        ShowBriefing(NULL, false);
    }

    Pane* GetPane()
    {
        return m_ppane;
    }

    void ShowBriefing(IPopup* pbriefing, bool bInHangar)
    {
        m_ptext->SetString(bInHangar ? "Briefing" : "Match starting");
        m_ptextSkip->SetString(bInHangar ? "Press any key or click to close" : "Press any key or click to skip");
        if (m_ppaneBriefing)
            m_ppane->RemoveChild(m_ppaneBriefing);
        m_ppaneBriefing = pbriefing ? pbriefing->GetPane() : NULL;
        if (m_ppaneBriefing)
        {
            m_ppaneBriefing->SetOffset(WinPoint(148, 98));  // the middle, as its picture is 503 x 403
            m_ppane->InsertAtBottom(m_ppaneBriefing);
        }
        m_ptext->SetOffset(WinPoint(0, m_ppaneBriefing ? 40 : 280));
        m_ptextSkip->SetHidden(!m_ppaneBriefing);
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// The map in the new look: where the bases are when the match begins, which is what the classic briefing's map shows too
//
//////////////////////////////////////////////////////////////////////////////

typedef std::map<std::string, std::shared_ptr<Exposer>> ScriptValues;

static std::shared_ptr<Exposer> Plain(float value) { return TypeExposer<float>::Create(value); }
static std::shared_ptr<Exposer> Plain(const ZString& value) { return TypeExposer<std::string>::Create(std::string((PCC)value)); }

// The side with the most bases in the sector, NA without any
static SideID GetOwner(CMapPVCluster* pcluster)
{
    const int* rgcStations = pcluster->GetStationsPerSide();
    const int* pcMost = std::max_element(rgcStations, rgcStations + c_cSidesMax);
    return *pcMost > 0 ? (SideID)(pcMost - rgcStations) : NA;
}

// -1 for nobody, 0 for us, 1 for the only other team and 2 for one of several. Those keep their colors, as on the hangar's map.
static void AddSide(ScriptValues& values, SideID sideID)
{
    IsideIGC* pside = sideID == NA ? NULL : trekClient.GetCore()->GetSide(sideID);
    const Color color = pside ? GetTeamColor(pside) : Color::White();
    values["Kind"] = Plain(!pside ? -1.0f : sideID == trekClient.GetSideID() ? 0.0f : trekClient.GetCore()->GetSides()->n() == 2 ? 1.0f : 2.0f);
    values["Red"] = Plain(color.R());
    values["Green"] = Plain(color.G());
    values["Blue"] = Plain(color.B());
}

static void AddMap(ScriptValues& map)
{
    TRef<ContainerList> plistSectors = new ContainerList({});
    TRef<ContainerList> plistLinks = new ContainerList({});
    TRef<ContainerList> plistTeams = new ContainerList({});
    float aspect = 1.0f;

    const MissionParams& params = trekClient.MyMission()->GetMissionParams();
    ImissionPV mission(GetModeler());
    const char* szProblem = ImapPVMaker::IsValid(&params);
    if (!szProblem)
        szProblem = ImapPVMaker::Create(&params, &mission);
    if (szProblem)
        debugf("Match starting: no map, %s\n", szProblem);

    bool rgbSides[c_cSidesMax] = {};
    if (!szProblem && mission.GetClusters()->n() > 0) {
        float xMin = FLT_MAX, xMax = -FLT_MAX, yMin = FLT_MAX, yMax = -FLT_MAX;
        for (ClusterPVLink* plink = mission.GetClusters()->first(); plink != NULL; plink = plink->next()) {
            xMin = std::min(xMin, plink->data()->GetScreenX());
            xMax = std::max(xMax, plink->data()->GetScreenX());
            yMin = std::min(yMin, plink->data()->GetScreenY());
            yMax = std::max(yMax, plink->data()->GetScreenY());
        }
        // a map can be a single line of sectors
        const float thinnest = std::max(0.001f, 0.1f * std::max(xMax - xMin, yMax - yMin));
        const float width = std::max(thinnest, xMax - xMin);
        const float height = std::max(thinnest, yMax - yMin);
        aspect = width / height;
        // from 0 to 1, with 0 at the top left
        auto fnX = [=](CMapPVCluster* pcluster) { return Plain(0.5f + (pcluster->GetScreenX() - (xMin + xMax) / 2) / width); };
        auto fnY = [=](CMapPVCluster* pcluster) { return Plain(0.5f - (pcluster->GetScreenY() - (yMin + yMax) / 2) / height); };

        for (ClusterPVLink* plink = mission.GetClusters()->first(); plink != NULL; plink = plink->next()) {
            const SideID sideID = GetOwner(plink->data());
            if (sideID != NA)
                rgbSides[sideID] = true;
            ScriptValues values;
            values["X"] = fnX(plink->data());
            values["Y"] = fnY(plink->data());
            AddSide(values, sideID);
            plistSectors->InsertAtEnd(new UiObjectContainer(values));
        }
        for (WarpPVLink* plink = mission.GetWarps()->first(); plink != NULL; plink = plink->next()) {
            CwarpPV* pwarp = plink->data();
            CwarpPV* pwarpTo = pwarp->GetDestination();
            if (!pwarpTo || pwarp->GetObjectID() <= pwarpTo->GetObjectID())
                continue; // each link has a warp at both ends
            ScriptValues values;
            values["X1"] = fnX(pwarp->GetCluster());
            values["Y1"] = fnY(pwarp->GetCluster());
            values["X2"] = fnX(pwarpTo->GetCluster());
            values["Y2"] = fnY(pwarpTo->GetCluster());
            plistLinks->InsertAtEnd(new UiObjectContainer(values));
        }
    }

    // what the colors mean, two on a line, with ours first
    std::vector<SideID> sides;
    for (SideID sideID = 0; sideID < c_cSidesMax; ++sideID) {
        if (rgbSides[sideID] && trekClient.GetCore()->GetSide(sideID))
            sides.insert(sideID == trekClient.GetSideID() ? sides.begin() : sides.end(), sideID);
    }
    for (size_t i = 0; i < sides.size(); ++i) {
        ScriptValues values;
        values["Name"] = Plain(sides[i] == trekClient.GetSideID() ? ZString("Your base") : ZString(CensorBadWords(trekClient.GetCore()->GetSide(sides[i])->GetName())));
        values["Row"] = Plain((float)(i / 2));
        values["Column"] = Plain((float)(i % 2));
        AddSide(values, sides[i]);
        plistTeams->InsertAtEnd(new UiObjectContainer(values));
    }

    map["Map aspect"] = Plain(aspect);
    map["Map sectors"] = TypeExposer<TRef<ContainerList>>::Create(plistSectors);
    map["Map links"] = TypeExposer<TRef<ContainerList>>::Create(plistLinks);
    map["Map teams"] = TypeExposer<TRef<ContainerList>>::Create(plistTeams);
    map["Team rows"] = Plain((float)((sides.size() + 1) / 2));
}

//////////////////////////////////////////////////////////////////////////////
//
// The same screen while the player uses the new ones at base. Its layout is Artwork/menubase/matchstarting.lua.
//
//////////////////////////////////////////////////////////////////////////////

class NewGameStartingScreen : public GameStartingScreen
{
private:
    UiEngine&                 m_uiEngine;
    TRef<Image>               m_pimageAlone;    // without a briefing
    TRef<WrapImage>           m_pwrap;
    TRef<GameStartingScreen>  m_pclassic;       // only if the script failed for the briefing

    // As large as the window. Null if the script failed, and then lua.log says why.
    static TRef<Image> Draw(UiEngine& uiEngine, IPopup* pbriefing, bool bInHangar)
    {
        const char* szScript = "menubase/matchstarting.lua";
        const auto start = std::chrono::steady_clock::now();

        ScriptValues map;
        map["Has briefing"] = TypeExposer<bool>::Create(pbriefing != NULL);
        if (pbriefing) {
            const MissionBriefingText text = GetMissionBriefingText(pbriefing);
            map["In hangar"] = TypeExposer<bool>::Create(bInHangar);
            map["Countdown"] = TypeExposer<TRef<Number>>::Create(text.pcountdown);
            map["Faction"] = Plain(text.strFaction);
            map["Team"] = Plain(ZString(CensorBadWords(trekClient.GetSide()->GetName())));
            map["Heading"] = Plain(text.strHeading);
            map["Body"] = Plain(text.strBody);
            map["Map name"] = Plain(text.strMap);
            map["Tip"] = Plain(text.strTip);
            AddMap(map);
        }

        TRef<Image> pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, {}, map));
        pimage->Update();
        const bool bEmpty = pimage->GetBounds().GetRect().IsEmpty();
        const auto elapsed = std::chrono::steady_clock::now() - start;
        debugf("Match starting: %s took %d ms%s\n", szScript,
            (int)std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), pbriefing ? " with the briefing" : "");
        if (bEmpty) {
            debugf("Match starting: %s failed, see lua.log. The old one shows.\n", szScript);
            return NULL;
        }
        return pimage;
    }

    NewGameStartingScreen(UiEngine& uiEngine, Image* pimageAlone) :
        m_uiEngine(uiEngine),
        m_pimageAlone(pimageAlone),
        m_pwrap(new WrapImage(pimageAlone))
    {
    }

public:
    // null if the script failed
    static TRef<GameStartingScreen> Create(UiEngine& uiEngine)
    {
        TRef<Image> pimage = Draw(uiEngine, NULL, false);
        return pimage ? (GameStartingScreen*)new NewGameStartingScreen(uiEngine, pimage) : NULL;
    }

    Image* GetImage()
    {
        return m_pwrap;
    }

    void ShowBriefing(IPopup* pbriefing, bool bInHangar)
    {
        m_pclassic = NULL;
        TRef<Image> pimage = pbriefing ? Draw(m_uiEngine, pbriefing, bInHangar) : m_pimageAlone;
        if (!pimage) {
            m_pclassic = new ClassicGameStartingScreen();
            m_pclassic->ShowBriefing(pbriefing, bInHangar);
            pimage = CreatePaneImage(GetEngine(), false, m_pclassic->GetPane());
        }
        m_pwrap->SetImage(pimage);
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// The last seconds before the match (MatchCount). The new look is Artwork/global/matchcount.lua.
//
//////////////////////////////////////////////////////////////////////////////

// Joining a match already under way gives us its start time too, but no start notification.
static bool s_bAtStart = false;
static DWORD s_cookieStart;
static Time s_timeStart;

void NoteHangarStart(MissionInfo* pmission)
{
    s_cookieStart = pmission->GetCookie();
    s_timeStart = pmission->GetMissionParams().timeStart;
    s_bAtStart = true;
}

class ClassicMatchCountImage : public Image
{
private:
    int m_count = 0;
    bool m_bInHangar;

    static void DrawCentered(Context* pcontext, IEngineFont* pfont, const Color& color, const Point& point, const ZString& str)
    {
        // whole pixels, or the letters blur
        const float x = floorf(point.X() - pfont->GetTextExtent(str).X() / 2.0f), y = floorf(point.Y());
        pcontext->DrawString(pfont, Color::Black(), Point(x + 2.0f, y - 2.0f), str);
        pcontext->DrawString(pfont, color, Point(x, y), str);
    }

public:
    ClassicMatchCountImage(RectValue* prectWindow, bool bInHangar) : Image(prectWindow), m_bInHangar(bInHangar) {}

    void SetCount(int count)
    {
        if (count != m_count) {
            m_count = count;
            Changed();
        }
    }

    void Render(Context* pcontext)
    {
        const Point middle = RectValue::Cast(GetChild(0))->GetValue().Center();
        DrawCentered(pcontext, TrekResources::LargeBoldFont(), Color::White(), Point(middle.X(), middle.Y() + (m_bInHangar ? -45.0f : 30.0f)),
            m_bInHangar ? "Everyone lands in the hangar together" : "The match starts in");
        DrawCentered(pcontext, TrekResources::HugeBoldFont(), Color(1.0f, 0.8f, 0.2f), Point(middle.X(), middle.Y() - 10.0f), ZString(m_count));
    }
};

class MatchCountImpl : public MatchCount
{
private:
    TRef<RectValue>                         m_prectWindow;
    TRef<WrapImage>                         m_pwrap;
    TRef<SimpleModifiableValue<float>>      m_pnumber;
    TRef<ClassicMatchCountImage>            m_pclassic;
    int                                     m_count = 0;
    bool                                    m_bInHangar = false;

    static TRef<Image> Draw(UiEngine& uiEngine, SimpleModifiableValue<float>* pnumber, bool bInHangar)
    {
        ScriptValues map;
        map["Count"] = Expose<float>(pnumber);
        map["In hangar"] = TypeExposer<bool>::Create(bInHangar);
        TRef<Image> pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create("global/matchcount.lua", {}, map));
        pimage->Update();
        if (pimage->GetBounds().GetRect().IsEmpty()) {
            debugf("Match countdown: global/matchcount.lua failed, see lua.log. The old one shows.\n");
            return NULL;
        }
        return pimage;
    }

public:
    MatchCountImpl(RectValue* prectWindow) :
        m_prectWindow(prectWindow),
        m_pwrap(new WrapImage(Image::GetEmpty())),
        m_pnumber(new SimpleModifiableValue<float>(0.0f))
    {
    }

    Image* GetImage() { return m_pwrap; }

    void Show(int count, UiEngine* puiEngine)
    {
        bool bInHangar = false;
        if (s_bAtStart) {
            MissionInfo* pmission = trekClient.MyMission();
            const float secondsLeft = HangarSecondsLeft();
            s_bAtStart = secondsLeft > 0.0f && pmission && pmission->GetCookie() == s_cookieStart
                && pmission->GetMissionParams().timeStart == s_timeStart && trekClient.GetSideID() >= 0;
            if (count <= 0) {
                IshipIGC* pship = trekClient.GetShip();
                const bool bDocked = GetWindow()->screen() == ScreenIDCombat && GetWindow()->GetViewMode() == TrekWindow::vmHangar
                    && pship && pship->GetStation();
                count = GetVisibleHangarNumber(secondsLeft, s_bAtStart, bDocked, GetWindow()->IsStartCovered());
                bInHangar = count > 0;
            }
        }
        if (count == m_count && bInHangar == m_bInHangar)
            return;
        debugf("Match countdown: %d on the screen\n", count);

        // the script is loaded for each countdown, as the colors can change in between
        const bool bBegins = m_count == 0 || bInHangar != m_bInHangar;
        m_bInHangar = bInHangar;
        m_count = count;
        m_pnumber->SetValue((float)count);
        if (count == 0) {
            m_pwrap->SetImage(Image::GetEmpty());
            m_pclassic = NULL;
            return;
        }
        if (bBegins) {
            m_pclassic = NULL;
            TRef<Image> pimage = puiEngine ? Draw(*puiEngine, m_pnumber, bInHangar) : TRef<Image>();
            if (!pimage)
                pimage = m_pclassic = new ClassicMatchCountImage(m_prectWindow, bInHangar);
            m_pwrap->SetImage(pimage);
        }
        if (m_pclassic)
            m_pclassic->SetCount(count);
    }
};

TRef<MatchCount> CreateMatchCount(RectValue* prectWindow)
{
    return new MatchCountImpl(prectWindow);
}

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<GameStartingScreen> CreateGameStartingScreen(UiEngine* puiEngine)
{
    if (puiEngine) {
        if (TRef<GameStartingScreen> pscreen = NewGameStartingScreen::Create(*puiEngine))
            return pscreen;
    }
    return new ClassicGameStartingScreen();
}
