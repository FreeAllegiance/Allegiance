#include "pch.h"
#include "sectorsight.h"
#include "gamefeatures.h"

#include "drawshape.h"
#include "BackendDX9.h"
#include <softfog.h>

static const int    c_cLightCells = 50;     // on the way across the ground
static const float  c_lightAlpha = 0.16f;
static const float  c_secondsLight = 0.1f;      // between two looks at what moved

static bool ShowsSight()
{
    return GetWindow()->ShowsOtherSectors() && TrekWindow::CommandCamera(GetWindow()->GetCameraMode());
}

void GetSceneMarks(std::vector<SceneMark>& marks)
{
    marks.clear();
    if (!ShowsSight())
        return;
    const Time now = Time::Now();
    static std::vector<ShipMark> s_shown;   // keeps its memory
    trekClient.GetShownMarks(GetWindow()->GetSceneCluster(), now, s_shown);
    for (const ShipMark& mark : s_shown)
        marks.push_back({ mark, GetMarkAgeText(BaseClient::GetMarkAge(mark, now)) });
}

//////////////////////////////////////////////////////////////////////////////
//
// The light
//
//////////////////////////////////////////////////////////////////////////////

static ScanSwitch s_scan;
static bool s_bShadows = true;

bool ShowsScanShadows()
{
    return c_bFlatFog && c_bGroundShadows && s_bShadows && IsFeatureOn(Feature::RadarShadows);
}

void ToggleScanShadows()
{
    if (c_bFlatFog && c_bGroundShadows)
        s_bShadows = !s_bShadows;
}

bool ShowsScanZones()
{
    return c_bFlatFog && s_scan.zones && IsFeatureOn(Feature::Radar3D);
}

void ToggleScanZones()
{
    PressScanZones(s_scan);
}

void SectorLight::ReadEyes(IclusterIGC* pcluster)
{
    m_eyes.clear();
    m_sources.clear();
    auto fnCounts = [this](IsideIGC* pside) {
        return pside && (pside == m_psideRead || (m_bShares && pside->AlliedSides(pside, m_psideRead)));
    };
    auto fnAdd = [this](ImodelIGC* pmodel, float range, const Vector& vecBack) {
        if (!(range > 0.0f))
            return;
        m_sources.push_back(pmodel);
        const Vector& position = pmodel->GetPosition();
        m_eyes.push_back({ position.x, position.y, range + pmodel->GetRadius(), vecBack.x, vecBack.y, position.z, vecBack.z });
    };

    for (ShipLinkIGC* plink = pcluster->GetShips()->first(); plink != NULL; plink = plink->next()) {
        IshipIGC* pship = plink->data();
        if (!fnCounts(pship->GetSide()) || pship->GetParentShip())
            continue;
        const IhullTypeIGC* phull = pship->GetHullType();
        if (!phull)
            continue;
        fnAdd(pship, phull->GetScannerRange(), pship->GetOrientation().GetBackward());
    }
    for (StationLinkIGC* plink = pcluster->GetStations()->first(); plink != NULL; plink = plink->next()) {
        IstationIGC* pstation = plink->data();
        if (fnCounts(pstation->GetSide()))
            fnAdd(pstation, pstation->GetStationType()->GetScannerRange(), Vector::GetZero());
    }
    for (ProbeLinkIGC* plink = pcluster->GetProbes()->first(); plink != NULL; plink = plink->next()) {
        IprobeIGC* pprobe = plink->data();
        if (fnCounts(pprobe->GetSide()))
            fnAdd(pprobe, pprobe->GetProbeType()->GetScannerRange() * pprobe->GetSide()->GetGlobalAttributeSet().GetAttribute(c_gaScanRange), Vector::GetZero());
    }
}

static TRef<Surface> UpdateFog(Surface* pfog, const FogPicture& picture)
{
    const int size = picture.size;
    if (!size)
        return NULL;

    std::vector<DWORD> pixels;
    pixels.reserve(picture.alpha.size());
    for (unsigned char alpha : picture.alpha)
        pixels.push_back(0x00FFFFFF | (DWORD(alpha) << 24));

    const int row = size * 4;
    if (pfog) {
        void* pdata = NULL;
        int pitch = 0;
        if (BackendDX9::Get()->OpenTexture(pfog->GetTexHandle(), TextureAccess::Write, NULL, pdata, pitch)) {
            for (int y = 0; y < size; ++y)
                memcpy((BYTE*)pdata + y * pitch, pixels.data() + y * size, row);
            BackendDX9::Get()->CloseTexture(pfog->GetTexHandle());
            return pfog;
        }
    }

    // Like the UI drawings, this is a managed texture and survives a device reset.
    TRef<PixelFormat> ppf = new PixelFormat(32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    TRef<Surface> psurface = GetEngine()->CreateSurface(WinPoint(size, size), ppf, row, (BYTE*)pixels.data(), NULL, false, Color(0, 0, 0));
    if (!psurface || psurface->GetSize().X() != size || psurface->GetSize().Y() != size)
        return NULL;
    return psurface;
}

void SectorLight::Make(float radius, float zGround)
{
    if (c_bFogPicture && c_bFlatFog && c_bGroundShadows) {
        FogPicture picture = MakeFogPicture(ReadScanLights(m_groundEyes, m_scanRocks, radius, zGround, ShowsScanShadows()));
        if (c_bSoftFog)
            picture = SoftenFog(picture);
        m_pfog = UpdateFog(m_pfog, picture);
    }

    const RadarLightMesh mesh = m_pfog ? GetFogGround(radius, 16)
        : c_bFlatFog && c_bGroundShadows
        ? MakeScanGround(m_groundEyes, m_scanRocks, radius, zGround, ShowsScanShadows())
        : MakeRadarLight(m_groundEyes, radius, c_cLightCells);
    const ShapeColor color = GetSoftShapeColor(c_lightAlpha);
    m_vertices.clear();
    for (const LightPoint& point : mesh.points) {
        const FogSpot spot = m_pfog ? GetFogSpot(point.x, point.y, radius, c_fogCells) : FogSpot();
        m_vertices.push_back(VertexL(Vector(point.x, point.y, zGround),
            Color(color.red, color.green, color.blue, color.alpha * point.light), Point(spot.u, spot.v)));
    }
    m_indices.assign(mesh.corners.begin(), mesh.corners.end());
}

static RadarCamera GetRadarCamera(Context* pcontext, Camera* pcamera)
{
    const Vector& position = pcamera->GetPosition();
    const Vector& back = pcamera->GetOrientation().GetBackward();
    RadarCamera camera;
    camera.position = { position.x, position.y, position.z };
    camera.back = { back.x, back.y, back.z };
    camera.pixels = pcontext->GetImageRadius(position - back * 1000.0f, 1000.0f);
    camera.nearest = -pcamera->GetNear();
    camera.farthest = -pcamera->GetFar();
    return camera;
}

bool SectorLight::IsCovered(const Vector& position) const
{
    if (!m_bShapes || !m_pclusterRead || m_eyes.empty())
        return true;
    for (const RadarEye& eye : m_eyes) {
        if (GetRadarBorder(eye, { position.x, position.y, position.z }) <= 0.0f)
            return true;
    }
    return false;
}

void SectorLight::DrawMesh(Context* pcontext, int cVertices, int cIndices)
{
    DrawMesh(pcontext, cVertices, cIndices, m_vertices, m_indices, m_pfog);
}

void SectorLight::DrawMesh(Context* pcontext, int cVertices, int cIndices, std::vector<VertexL>& vertices, std::vector<MeshIndex>& indices, Surface* ptexture)
{
    if (cIndices == 0)
        return;
    pcontext->PushState();
    pcontext->SetTexture(ptexture);
    if (ptexture) {
        pcontext->SetWrapMode(WrapModeNone);
        pcontext->SetLinearFilter(true);
    }
    pcontext->SetShadeMode(ShadeModeGouraud);
    pcontext->SetBlendMode(BlendModeSourceAlpha);
    pcontext->SetCullMode(CullModeNone);
    pcontext->SetZWrite(false);
    pcontext->DrawTriangles(vertices.data(), cVertices, indices.data(), cIndices);
    pcontext->PopState();
}

void SectorLight::DrawShapes(Context* pcontext, Camera* pcamera, float zGround, bool bOther, Time now)
{
    // as wide on a large screen as the other lines there
    const Rect rect = GetWindow()->GetViewport()->GetViewRect()->GetValue();
    const float scale = std::max(1.0f, GetAimScale(rect.XSize(), rect.YSize()));
    RadarLook look;
    look.rimPixels *= scale;
    look.linePixels *= scale;

    if (bOther) {
        m_bodies.Forget();
        m_shapeVertices.clear();     // they have the color
    }
    if (c_bSkinShadows && ShowsScanShadows())
        m_bodies.SetScanRocks(m_scanRocks);
    else
        m_bodies.SetScanRocks({});
    m_bodies.Update(m_eyes, GetRadarCamera(pcontext, pcamera), zGround, look, bOther ? 0.0f : now - m_timeBodies);
    m_timeBodies = now;
    const ShapeColor color = GetSoftShapeColor(1.0f);
    m_bodies.GetPoints(m_shapeVertices, m_shapeIndices, VertexL(Vector(0.0f, 0.0f, 0.0f), Color(color.red, color.green, color.blue, 0.0f)), c_bFlatFog);
    DrawMesh(pcontext, m_bodies.cPoints, m_bodies.cCorners, m_shapeVertices, m_shapeIndices);
}

void SectorLight::Draw(Context* pcontext, IclusterIGC* pcluster, float radius, float zGround, Camera* pcamera)
{
    if (!pcluster || !trekClient.GetSide() || !trekClient.MyMission()) {
        m_scanRocks.clear();
        m_pclusterRead = NULL;
        return;
    }

    // What the player has switched on, as far as the rules of this match have it
    ScanLayers layers = GetScanLayers(TrekWindow::CommandCamera(GetWindow()->GetCameraMode()),
        GetWindow()->ShowsOtherSectors(), GetWindow()->ShowsRadarIn3D(), s_scan);
    layers.flat = layers.flat && IsFeatureOn(Feature::FogOnGround);
    layers.skins = layers.skins && IsFeatureOn(Feature::Radar3D);
    if (!layers.flat && !layers.skins) {
        m_scanRocks.clear();
        m_pclusterRead = NULL;
        return;
    }

    const Time now = Time::Now();
    const bool bOriginalColors = UiEngine::IsOriginalColors();
    IsideIGC* pside = trekClient.GetSide();
    const bool bShares = trekClient.MyMission()->GetMissionParams().bAllowAlliedViz;
    const bool bEntry = layers.skins != m_bShapes;
    const bool bOther = pcluster != m_pclusterRead || bOriginalColors != m_bOriginalColors
        || (c_bFlatFog ? pside != m_psideRead || bShares != m_bShares : bEntry);
    m_pclusterRead = pcluster;
    m_psideRead = pside;
    m_bShares = bShares;
    m_bOriginalColors = bOriginalColors;
    m_bShapes = layers.skins;

    const bool bDue = now - m_timeRead >= c_secondsLight;
    if (c_bFlatFog || layers.skins || bOther || bDue)
        ReadEyes(pcluster);

    // A scanner can be replaced by another with the same range.
    const bool bSources = c_bFlatFog && m_sources != m_groundSources;
    if (layers.flat || (c_bFlatFog && layers.skins)) {     // the zones need the rocks too
        const bool bShadows = ShowsScanShadows();
        bool bChanged = bOther || bSources || bShadows != m_bShadows || (c_bFlatFog && (radius != m_radius || zGround != m_zGround));
        if (c_bFlatFog && !bChanged && !bDue) {
            for (size_t i = 0; i < m_eyes.size(); ++i) {
                if (m_eyes[i].range != m_groundEyes[i].range) {
                    bChanged = true;
                    break;
                }
            }
        }
        if (bChanged || bDue) {
            m_timeRead = now;
            m_bShadows = bShadows;
            std::vector<ScanRock> rocks;
            if (bShadows && pcluster == GetWindow()->GetSceneCluster() && trekClient.GetShip()) {
                IshipIGC* psource = trekClient.GetShip()->GetSourceShip();
                if (psource) {
                    for (AsteroidLinkIGC* plink = pcluster->GetAsteroids()->first(); plink; plink = plink->next()) {
                        IasteroidIGC* prock = plink->data();
                        if (!prock->GetVisibleF() || !psource->CanSee(prock))
                            continue;
                        const Vector& position = prock->GetPosition();
                        rocks.push_back({ { position.x, position.y, position.z }, prock->GetRadius() });
                    }
                }
            }
            if (rocks != m_scanRocks) {
                m_scanRocks.swap(rocks);
                bChanged = true;
            }
            if (bChanged || m_eyes != m_groundEyes) {
                m_groundEyes = m_eyes;
                m_groundSources = m_sources;
                m_radius = radius;
                m_zGround = zGround;
                Make(radius, zGround);
            }
        }
        if (layers.flat)
            DrawMesh(pcontext, (int)m_vertices.size(), (int)m_indices.size());
    }
    if (layers.skins)
        DrawShapes(pcontext, pcamera, zGround, bOther || bEntry || bSources, now);
}

//////////////////////////////////////////////////////////////////////////////
//
// Without radar
//
//////////////////////////////////////////////////////////////////////////////

static Time g_timeProbeAsked;
static bool g_bProbeAsked = false;

static SectorSightFacts GetFacts(IclusterIGC* pcluster)
{
    SectorSightFacts facts;
    facts.bSetting = GetWindow()->ShowsOtherSectors();
    IshipIGC* pship = trekClient.GetShip();
    if (!facts.bSetting || !pcluster || !pship)
        return facts;
    // The news about all sectors comes together, when a match starts or we join it. A team has a base or a ship somewhere from the start.
    for (ClusterLinkIGC* plink = trekClient.m_pCoreIGC->GetClusters()->first(); plink != NULL && !facts.bKnown; plink = plink->next())
        facts.bKnown = trekClient.WasVisited(plink->data()) || trekClient.HasRadar(plink->data());
    pship = pship->GetSourceShip();
    facts.bOurs = pship->GetCluster() == pcluster || (pship->GetStation() && pship->GetStation()->GetCluster() == pcluster);
    facts.bRadar = trekClient.HasRadar(pcluster);
    facts.bVisited = trekClient.WasVisited(pcluster);
    return facts;
}

ZString GetSceneNoRadarLine()
{
    if (!ShowsSight() || trekClient.GetLookWanted())
        return ZString();
    IclusterIGC* pcluster = GetWindow()->GetSceneCluster();
    SectorSightFacts facts = GetFacts(pcluster);
    facts.bShows = pcluster != NULL;
    return GetNoRadarLine(facts).c_str();
}

bool HasQuestionMark(IclusterIGC* pcluster)
{
    return HasQuestionMark(GetFacts(pcluster));
}

void AskForProbeInScene()
{
    IclusterIGC* pcluster = GetWindow()->GetSceneCluster();
    if (!pcluster || WasProbeAsked() || GetSceneNoRadarLine().IsEmpty())
        return;
    if (!trekClient.AskForProbe(pcluster)) {
        trekClient.PlaySoundEffect(errorSound);
        return;
    }
    g_timeProbeAsked = Time::Now();
    g_bProbeAsked = true;
}

bool WasProbeAsked()
{
    if (g_bProbeAsked && Time::Now() - g_timeProbeAsked >= c_secondsProbeAsked)
        g_bProbeAsked = false;
    return g_bProbeAsked;
}
