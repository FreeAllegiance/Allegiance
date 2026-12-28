#include "pch.h"
#include <flyingtext.h>
#include <markercolors.h>
#include <steadynames.h>
#include <alephplate.h>
#include <alephroom.h>
#include <pointname.h>
#include <namelevels.h>
#include "panelareas.h"
#include "teamcolor.h"
#include "drawshape.h"
#include "sectorsight.h"
#include "symbolpictures.h"
#include <radarmarks.h>
#include <radarsymbols.h>
#include <shipmarks.h>

#include <chrono>
#include <map>
#include <tuple>
#include <doorplates.h>

const char* c_szRadarLODs[] = {
                               NameLevelText(0),
                               NameLevelText(1),
                               NameLevelText(2),
                               NameLevelText(3)
                              };
                              /*
                               "Radar mode: Ships",
                               "Radar mode: Stations",
                               "Radar mode: Treasure",
                               "Radar mode: Asteroids",
                               };
                               */


static const char*  c_pszEmpty = "";
const float rangeClipLabels = 1000.0f;
const float c_lostShipRing = 0.75f;     // how large the ring is around the mark of a ship that slipped out of sight, of the size of a symbol

const int   c_iNotUseful  = 0;
const int   c_iUsefulPart = 1;
const int   c_iUsefulTech = 2;

static const char* PointMaterial(ImodelIGC* pmodel)
{
    if (pmodel->GetObjectType() == OT_asteroid)
    {
        switch (((IasteroidIGC*)pmodel)->GetCapabilities())
        {
            case c_aabmSpecial:      return "uranium";
            case c_aabmSpecial << 1: return "silicon";
            case c_aabmSpecial << 2: return "carbon";
            case c_aabmMineHe3:      return "helium 3";
        }
    }
    return "";
}

static ImodelIGC* PointModel(IclusterIGC* pcluster, const Point& point, float minimum)
{
    IshipIGC* psource = trekClient.GetShip()->GetSourceShip();
    static std::vector<PointCandidate> items;
    static std::vector<ImodelIGC*> models;
    items.clear();
    models.clear();
    for (ModelLinkIGC* link = pcluster->GetPickableModels()->first(); link; link = link->next())
    {
        ImodelIGC* pmodel = link->data();
        if (!pmodel->GetVisibleF() || !psource->CanSee(pmodel))
            continue;
        ThingSite* site = pmodel->GetThingSite();
        if (!site || site->GetRadarState() == c_ucRadarOffScreen)
            continue;
        const Point& center = site->GetScreenPosition();
        items.push_back({ center.X(), center.Y(), site->GetScreenRadius(), true });
        models.push_back(pmodel);
    }
    const int index = PointNameIndex(items, point.X(), point.Y(), minimum);
    return index < 0 ? NULL : models[index];
}

struct AlephPlate
{
    ZString text;
    TRef<IEngineFont> font;
    PlateSize size;
    NameArea area;
    Point letters;
    float alpha;
};

static Viewport* s_plateViewport;
static IclusterIGC* s_plateScene;
static std::vector<AlephPlate> s_plates;
static std::vector<NameArea> s_plateAreas;    // window pixels for the pointer

static Point NameMiddle(const Rect& rect)
{
    const Point center = rect.Center();
    return Point(floorf(center.X()), floorf(center.Y()));
}

static AimShape MakePlateShape(const PlateSize& size, float alpha)
{
    const float r = size.corner;
    const float inset = size.stroke / 2;
    std::vector<std::pair<float, float>> corners;
    for (int i = 0; i < 4; ++i)
    {
        const float x = i == 0 || i == 3 ? size.width - inset - r : inset + r;
        const float y = i < 2 ? size.height - inset - r : inset + r;
        for (int j = 0; j <= 6; ++j)
        {
            const float angle = (i + j / 6.0f) * 1.57079633f;
            corners.push_back({ x + r * cosf(angle), y + r * sinf(angle) });
        }
    }
    AimShape shape;
    shape.AddFilled(size.width / 2, size.height / 2, corners, MakeShapeColor(c_plateFill, c_plateAlpha * alpha));
    const ShapeColor edge = MakeShapeColor(c_plateEdge, alpha);
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const auto& a = corners[i];
        const auto& b = corners[(i + 1) % corners.size()];
        shape.AddLine(a.first, a.second, b.first, b.second, size.stroke, edge);
    }
    return shape;
}

static void DrawPlate(Context* pcontext, const AlephPlate& plate)
{
    static ReadyShapes shapes;
    const PlateSize& size = plate.size;
    const Point start(plate.area.xMin, plate.area.yMin);
    DrawShape(pcontext, shapes.Get({ size.width, size.height, size.corner, size.stroke, plate.alpha },
        [&]() { return MakePlateShape(size, plate.alpha); }), start);
    pcontext->DrawString(plate.font, Color(1.0f, 1.0f, 1.0f, plate.alpha), start + plate.letters, plate.text);
}

void DrawAlephPlates(Context* pcontext, Viewport* viewport)
{
    if (s_plates.empty())
        return;
    if (viewport == s_plateViewport && s_plateScene && GetWindow()->GetSceneCluster() == s_plateScene &&
        viewport->GetCamera()->GetFocus() != 0.0f && GetWindow()->GetRadarMode() != -1)
    {
        const Rect& rect = viewport->GetViewRect()->GetValue();
        const Point middle = NameMiddle(rect);
        const float top = rect.YMax() - middle.Y();
        pcontext->PushState();
        pcontext->Translate(middle);
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        for (const AlephPlate& plate : s_plates)
        {
            DrawPlate(pcontext, plate);
            const NameArea& a = plate.area;
            s_plateAreas.push_back({ middle.X() + a.xMin, top - a.yMax, middle.X() + a.xMax, top - a.yMin });
        }
        pcontext->PopState();
    }
    s_plates.clear();
}

static IclusterIGC* s_pointScene;
static std::pair<ObjectType, ObjectID> s_pointed;

bool DrawPointName(Context* pcontext, const Point& mouse, bool active, bool covered)
{
    if (!c_bPointName)
        return false;

    // Keep only what was drawn. A model may be gone while its name fades.
    struct PointName
    {
        ZString text;
        Color color;
        Point center;
        NameMotion motion;
        float left = 0, top = 0, ring = 0;
    };
    static std::map<std::pair<ObjectType, ObjectID>, PointName> names;
    static IclusterIGC* lastScene = NULL;
    typedef std::chrono::steady_clock Clock;
    static auto last = Clock::now();
    const auto now = Clock::now();
    const float seconds = std::chrono::duration<float>(now - last).count();
    last = now;

    IclusterIGC* scene = GetWindow()->GetSceneCluster();
    const int level = GetWindow()->GetRadarMode();
    const bool clear = covered || !scene || level < 0 || level > 3;
    if (clear || scene != lastScene)
    {
        names.clear();
        s_pointScene = NULL;
    }
    lastScene = scene;
    if (clear)
        return true;

    const Rect rect = GetWindow()->GetViewport()->GetViewRect()->GetValue();
    const float width = rect.XSize(), height = rect.YSize();
    const float scale = GetAimScale(width, height);
    const auto& panels = PanelAreas::GetLast();
    PointName* current = NULL;
    if (active)
    {
        const float x = mouse.X(), y = rect.YMax() - mouse.Y();
        const bool onPanel = std::any_of(panels.begin(), panels.end(), [=](const NameArea& area) {
            return area.xMin <= x && x <= area.xMax && area.yMin <= y && y <= area.yMax;
        });
        if (!onPanel)
        {
            ImodelIGC* pmodel = PointModel(scene, mouse - rect.Center(), GetRadarSymbolSize(scale) / 2);
            if (pmodel)
            {
                s_pointScene = scene;
                s_pointed = { pmodel->GetObjectType(), pmodel->GetObjectID() };
                current = &names[s_pointed];
                current->text = PointNameText(GetModelName(pmodel), PointMaterial(pmodel)).c_str();
                current->color = pmodel->GetSide() ? GetTeamColor(pmodel->GetSide()) : Color::White();
                current->center = rect.Center() + pmodel->GetThingSite()->GetScreenPosition();
            }
        }
    }
    if (names.empty())
        return true;

    TRef<IEngineFont> pfont = TrekResources::SmallFont();
    if (GetWindow()->IsModernHUD())
        pfont = CreateEngineFont("Bahnschrift", GetMarkerNameHeight(width, height), 0, false, false, false);
    std::vector<NameArea> obstacles = panels;
    const bool plates = !s_plateAreas.empty() && s_plateScene == scene && s_plateViewport == GetWindow()->GetViewport();
    if (plates)
        obstacles.insert(obstacles.end(), s_plateAreas.begin(), s_plateAreas.end());

    const float h = (float)pfont->GetHeight();
    const float gap = floorf(h / 4);
    const float ratio = scale / GetAimScale(1920, 1080);
    const float radius = c_pointRing * ratio, stroke = std::max(1.0f, 2 * ratio);

    pcontext->PushState();
    pcontext->SetBlendMode(BlendModeSourceAlpha);
    for (auto it = names.begin(); it != names.end(); )
    {
        PointName& name = it->second;
        const bool picked = &name == current;
        name.ring = NameAlpha(name.ring, picked, seconds);
        const float w = (float)pfont->GetTextExtent(name.text).X();
        const auto freePlace = [&](float x, float y) {
            return x >= 0 && y >= 0 && x + w <= width && y + h <= height &&
                !IsOnArea({ x - gap, y - gap, x + w + gap, y + h + gap }, obstacles);
        };
        float left, top;
        bool placed = picked && PointNamePlace(mouse.X(), rect.YMax() - mouse.Y(), w, h, width, height, obstacles, gap, left, top);
        if (picked && !placed && plates && w <= width && h <= height)
        {
            // The pointer can be right on the plate, with neither usual spot free.
            left = KeepBetween(mouse.X() - w / 2, w, 0, width);
            top = KeepBetween(rect.YMax() - mouse.Y() + 8, h, 0, height);
            MarkerNameBox box = { left - gap, top - gap, left + w + gap, top + h + gap };
            placed = MoveOffAreas(box, obstacles, { -gap, -gap, width + gap, height + gap }, 0, 0, 0);
            left = box.xMin + gap;
            top = box.yMin + gap;
        }
        if (placed)
        {
            const float x = mouse.X(), y = rect.YMax() - mouse.Y();
            name.motion = StepName(name.motion, left - x, top - y, h, seconds, true);
            // A glide to the other side must not go through a panel.
            if (!freePlace(x + name.motion.x, y + name.motion.y))
            {
                name.motion.x = left - x;
                name.motion.y = top - y;
            }
            name.left = x + name.motion.x;
            name.top = y + name.motion.y;
        }
        else
            name.motion = StepName(name.motion, 0, 0, h, seconds, false);

        if (!picked && name.ring <= 0 && name.motion.alpha <= 0)
        {
            if (it->first == s_pointed)
                s_pointScene = NULL;
            it = names.erase(it);
            continue;
        }
        const float cx = name.center.X(), cy = rect.YMax() - name.center.Y();
        const float outer = radius + stroke / 2 + 0.5f;  // include the soft edge
        if (name.ring > 0 && !IsOnArea({ cx - outer, cy - outer, cx + outer, cy + outer }, panels))
        {
            AimShape ring;
            const ShapeColor color = MakeShapeColor(0xffffff, name.ring);
            if (!plates || !IsOnArea({ cx - outer, cy - outer, cx + outer, cy + outer }, s_plateAreas))
                ring.AddArc(radius, 0, 360, stroke, color);
            else
            {
                // Only leave out the segments covered by a plate.
                const float pad = stroke / 2 + 0.5f;
                const int count = std::max(48, int(ceilf(radius * 4)));
                float x = radius, y = 0;
                for (int i = 1; i <= count; ++i)
                {
                    const float angle = 6.28318531f * i / count;
                    const float xx = radius * cosf(angle), yy = radius * sinf(angle);
                    if (!IsOnArea({ cx + std::min(x, xx) - pad, cy - std::max(y, yy) - pad,
                                    cx + std::max(x, xx) + pad, cy - std::min(y, yy) + pad }, s_plateAreas))
                        ring.AddLine(x, y, xx, yy, stroke, color);
                    x = xx;
                    y = yy;
                }
            }
            if (!ring.GetPoints().empty())
                DrawShape(pcontext, ring, name.center);
        }
        if (name.motion.alpha > 0 && freePlace(name.left, name.top))
        {
            name.color.SetAlpha(name.motion.alpha);
            pcontext->DrawString(pfont, name.color, Point(name.left, rect.YMax() - name.top - h), name.text);
        }
        ++it;
    }
    pcontext->PopState();
    return true;
}

//////////////////////////////////////////////////////////////////////////////
//
// Peripheral Radar Image
//
//////////////////////////////////////////////////////////////////////////////

const int   c_maskOrder         = 0x01;
const int   c_maskTarget        = c_maskOrder << c_cmdCurrent;
const int   c_maskAccepted      = c_maskOrder << c_cmdAccepted;
const int   c_maskQueued        = c_maskOrder << c_cmdQueued;
const int   c_maskEnemy         = 0x08;
const int   c_maskThreat        = 0x10;
const int   c_maskFlash         = 0x20;
const int   c_maskRip           = 0x40; //Xynth #171 8/10
const int   c_maskMe            = 0x80;
const int   c_maskSubject       = 0x100;
const int   c_maskFlag          = 0x200;
const int   c_maskArtifact      = 0x400;
const int   c_maskHighlight     = 0x800;

class RadarImageImpl : public RadarImage {
    //////////////////////////////////////////////////////////////////////////////
    //
    // Types
    //
    //////////////////////////////////////////////////////////////////////////////

    class TextData
    {
    public:
        const char* m_pszName;
        int         m_range;
        int         m_ripTime;
        float       m_shield;
        float       m_hull;
        float       m_fill;
        Command     m_cmd;
        CommandID   m_cid;
        Point       m_position;
        Point       m_direction;
        Color       m_color;
        bool        m_bEye;

        Color       m_colorName;
        MarkerNameRank m_rank;
        float       m_distance;
        size_t      m_id;
        ObjectType  m_type;
        ObjectID    m_objectID;
        bool        m_bPlate;
        RadarSymbol m_symbol;


        TextData(const char* pszName,
            int            range,
            float          ripTime,
            float          shield,
            float          hull,
            float          fill,
            Command        cmd,
            CommandID      cid,
            const Point& position,
            const Point& direction,
            const Color& color,
            bool           bEye,
            const Color& colorName,
            MarkerNameRank rank,
            float          distance,
            size_t         id,
            ObjectType     type = NA,
            ObjectID       objectID = NA,
            bool           bPlate = false,
            RadarSymbol    symbol = RadarSymbol::None)
            :
            m_pszName(pszName),
            m_range(range),
            m_shield(shield),
            m_hull(hull),
            m_fill(fill),
            m_ripTime(ripTime),
            m_cmd(cmd),
            m_cid(cid),
            m_position(position),
            m_direction(direction),
            m_color(color),
            m_bEye(bEye),
            m_colorName(colorName),
            m_rank(rank),
            m_distance(distance),
            m_id(id),
            m_type(type),
            m_objectID(objectID),
            m_bPlate(bPlate),
            m_symbol(symbol)
        {
        }

        TextData(const TextData& data)
        :
            m_pszName(data.m_pszName),
            m_range(data.m_range),
            m_shield(data.m_shield),
            m_hull(data.m_hull),
            m_fill(data.m_fill),
            m_ripTime(data.m_ripTime),
            m_cmd(data.m_cmd),
            m_cid(data.m_cid),
            m_position(data.m_position),
            m_direction(data.m_direction),
            m_color(data.m_color),
            m_bEye(data.m_bEye),
            m_colorName(data.m_colorName),
            m_rank(data.m_rank),
            m_distance(data.m_distance),
            m_id(data.m_id),
            m_type(data.m_type),
            m_objectID(data.m_objectID),
            m_bPlate(data.m_bPlate),
            m_symbol(data.m_symbol)
        {
        }
    };

    typedef TList<TextData> TextDataList;

    //////////////////////////////////////////////////////////////////////////////
    //
    // Members
    //
    //////////////////////////////////////////////////////////////////////////////

    TextDataList        m_listTextData;
    MarkerNameArranger  m_arranger;

    // The distance and the speed of the target, in the live hangar only
    bool                m_bTargetLine = false;
    int                 m_rangeTargetLine = -2;     // what the two texts say
    int                 m_speedTargetLine = -2;
    ZString             m_strTargetLine;
    ZString             m_strTargetLineSteady;

    TRef<Surface>       m_psurfaceLastFired;
    TRef<Surface>       m_psurfaceTargeted;
    TRef<Surface>       m_psurfaceLocked;
    TRef<Surface>       m_psurfacePartialLock;
    TRef<Surface>       m_psurfaceEnemy;
    TRef<Surface>       m_psurfaceMe;
    TRef<Surface>       m_psurfaceSubject;
    TRef<Surface>       m_psurfaceFlag;
    TRef<Surface>       m_psurfaceArtifact;
	TRef<Surface>       m_psurfaceRip;  //Xynth #171 8/10

    TRef<Surface>       m_psurfaceTechIcon;

    TRef<Surface>       m_psurfaceEye; //Student 7/2/2022 show if friendly eyed

    TRef<Surface>       m_psurfaceAccepted[c_cidMax];
    TRef<Surface>       m_psurfaceQueued[c_cidMax];

    RadarLOD            m_radarLOD;

    ReadyShapes         m_marks;

    // The marks of ships that slipped out of sight, by color and size
    std::vector<SceneMark> m_sceneMarks;
    std::map<std::tuple<RadarSymbolInfo, COLORREF, float>, ReadyShape> m_lostShips;
    std::map<std::string, TRef<Surface>> m_lostPictures;    // for a hull without a symbol, and for the Classic style

    TVector<VertexL>    m_vertices;
    TVector<WORD>       m_indices;
    float               m_fRoundRadarRadius;

    static Color s_colorNeutral;
    static Color s_colorCash;
    static Color s_colorFriend;
    static Color s_colorEnemy;

    friend Color GetPanelColor(ImodelIGC* pmodel, const Color& colorSide);

    //////////////////////////////////////////////////////////////////////////////
    //
    // Evaluate gets called when the view size changes
    //
    //////////////////////////////////////////////////////////////////////////////
    void        Evaluate (void)
    {
        Color   color (0.5f, 0.5f, 0.5f, 0.25f);

        Rect    rectImage = GetViewRect()->GetValue();
        {
            Point pointCenter = rectImage.Center();
            rectImage.Offset(-pointCenter);

            rectImage.Expand(-c_flBorderSide);
        }


        // establish the vertex and index array for the round radar circle, and set the indices
        const int   cCount = 60;
        const float fAngleStep = RadiansFromDegrees (360.0f / cCount);

        m_vertices.SetCount (cCount);
        m_indices.SetCount (cCount * 2);
        for (int j = 0; j < cCount; j++)
        {
            m_indices.Set (j * 2, j);
            m_indices.Set ((j * 2) + 1, (j + 1) % m_vertices.GetCount ());
        }

        {
            m_fRoundRadarRadius = ((rectImage.YMax () - rectImage.YMin ()) * 0.48f);

            // this recalculates the vertices of the round radar circle
            for (int i = 0; i < m_vertices.GetCount (); i++)
            {
                float   fTheta = fAngleStep * static_cast<float> (i),
                        fCosTheta = cosf (fTheta),
                        fSinTheta = sinf (fTheta);
                m_vertices.Set (i, VertexL (Vector (fCosTheta * m_fRoundRadarRadius, fSinTheta * m_fRoundRadarRadius, 0.0f), color));
            }
        }
        /*
        {
            m_vertices.Set (0, VertexL (Vector (rectImage.XMin(), rectImage.YMin(), 0.0f), color));
            m_vertices.Set (1, VertexL (Vector (rectImage.XMin(), rectImage.YMax(), 0.0f), color));
            m_vertices.Set (2, VertexL (Vector (rectImage.XMax(), rectImage.YMax(), 0.0f), color));
            m_vertices.Set (3, VertexL (Vector (rectImage.XMax(), rectImage.YMin(), 0.0f), color));
        }
        */
    }

public:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Constructor
    //
    //////////////////////////////////////////////////////////////////////////////

    RadarImageImpl(Modeler* pmodeler, Viewport* pviewport) :
        RadarImage(pviewport),
        m_radarLOD(c_rlDefault)
    {
        m_psurfaceEnemy       = pmodeler->LoadSurface(AWF_FLIGHT_ENEMY_ICON, true);
        m_psurfaceMe          = pmodeler->LoadSurface(AWF_FLIGHT_ME_ICON, true);
        m_psurfaceTargeted    = pmodeler->LoadSurface(AWF_FLIGHT_TARGETED_ICON, true);
        m_psurfaceLocked      = pmodeler->LoadSurface(AWF_FLIGHT_MISSILE_LOCKED_ICON, true);
        m_psurfacePartialLock = pmodeler->LoadSurface(AWF_FLIGHT_PARTIAL_MISSILE_LOCK_ICON, true);
        m_psurfaceSubject     = pmodeler->LoadSurface(AWF_FLIGHT_SUBJECT_ICON, true);
        m_psurfaceFlag        = pmodeler->LoadSurface(AWF_FLIGHT_FLAG_ICON, true);
        m_psurfaceArtifact    = pmodeler->LoadSurface(AWF_FLIGHT_ARTIFACT_ICON, true);
		m_psurfaceRip         = pmodeler->LoadSurface(AWF_FLIGHT_RIP_ICON, true);

        m_psurfaceTechIcon    = pmodeler->LoadSurface("icontechbmp", true);

        m_psurfaceEye         = pmodeler->LoadSurface(AWF_FLIGHT_EYE_ICON, false); //Student 7/2/2022 show if friendly eyed

        for (CommandID i = c_cidAttack; (i < c_cidMax); i++)
        {
            if (c_cdAllCommands[i].szAccepted[0] != '\0')
                m_psurfaceAccepted[i]     = pmodeler->LoadSurface(c_cdAllCommands[i].szAccepted, true);

            if (c_cdAllCommands[i].szQueued[0] != '\0')
                m_psurfaceQueued[i]     = pmodeler->LoadSurface(c_cdAllCommands[i].szQueued, true);
        }
        m_psurfaceLastFired   = pmodeler->LoadSurface(AWF_FLIGHT_LASTFIRED_ICON, true);
    }


    void SetRadarLOD(RadarLOD radarLOD)
    {
        if (c_bSteadyNames && radarLOD == c_rlNone)
            ClearNames();
        m_radarLOD = radarLOD;
    }
    RadarLOD    GetRadarLOD(void) const
    {
        return m_radarLOD;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw a blip expanded to fit around the object
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawExpandedBlip(Context* pcontext, float radius, Surface* psurface, const Color& color)
    {
        Point size  = Point::Cast(psurface->GetSize());
        float xsize = size.X();
        float ysize = size.Y();

        float xsizeMid = xsize / 2;
        float ysizeMid = ysize / 2;

        float delta = radius / sqrt2;
        {
            float   m = xsizeMid / 2;
            if (delta < m)
                delta = m;
        }

		pcontext->SetBlendMode(BlendModeSourceAlpha); //imago 7/15/09
        CD3DDevice9::Get()->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, FALSE );
        pcontext->DrawImage3D(psurface, Rect(       0,        0, xsizeMid, ysizeMid), color, true, Point(-delta, -delta));
        pcontext->DrawImage3D(psurface, Rect(xsizeMid,        0,    xsize, ysizeMid), color, true, Point( delta, -delta));
        pcontext->DrawImage3D(psurface, Rect(xsizeMid, ysizeMid,    xsize,    ysize), color, true, Point( delta,  delta));
        pcontext->DrawImage3D(psurface, Rect(       0, ysizeMid, xsizeMid,    ysize), color, true, Point(-delta,  delta));
        CD3DDevice9::Get()->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, TRUE );
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw one of the marks around an object: the old picture, or the shape of the Modern style in the same place
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawMark(Context* pcontext, RadarMark mark, float radius, Surface* psurface, const Color& color)
    {
        if (!UseShipMarks(GetWindow()->IsModernHUD()))
        {
            DrawExpandedBlip(pcontext, radius, psurface, color);
            return;
        }

        const bool bLock = (mark == RadarMark::LockBuilding) || (mark == RadarMark::Locked);
        const Rect& rect = GetViewRect()->GetValue();
        const float sizeOldPicture = float(psurface->GetSize().X());
        const float scale = GetAimScale(rect.XSize(), rect.YSize());
        const ShapeColor colorMark = bLock ? GetAlertShapeColor() : MakeShapeColor(color);
        DrawShape(pcontext,
                  m_marks.Get({ float(mark), radius, sizeOldPicture, scale, colorMark.red, colorMark.green, colorMark.blue, colorMark.alpha },
                              [&]() { return GetShipMark(mark, radius, sizeOldPicture, scale, colorMark); }),
                  Point(0.0f, 0.0f));
    }

    void DrawSymbol(Context* pcontext, const RadarSymbolInfo& symbol, const Color& color)
    {
        const Rect& rect = GetViewRect()->GetValue();
        DrawRadarSymbol(pcontext, symbol, color, GetRadarSymbolSize(GetAimScale(rect.XSize(), rect.YSize())), Point(0.0f, 0.0f));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw where ships were seen last (sectorsight.h): in a broken ring, and with the time since then in place of a name and bars
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawLostShip(Context* pcontext, const IhullTypeIGC* phull, const Color& color, float size)
    {
        const bool bModern = GetWindow()->IsModernHUD();
        RadarSymbolInfo symbol = phull ? GetFleetSymbol(phull->GetIconName()) : RadarSymbolInfo{ RadarSymbol::None };
        if (symbol.symbol == RadarSymbol::None && bModern && phull)
            symbol = GetRadarSymbol(phull->GetIconName());
        const COLORREF rgb = RGB((int)(color.R() * 255.0f), (int)(color.G() * 255.0f), (int)(color.B() * 255.0f));
        if (m_lostShips.size() > 200)
            m_lostShips.clear();
        const auto key = std::make_tuple(symbol, rgb, size);
        auto found = m_lostShips.find(key);
        if (found == m_lostShips.end())
        {
            const ShapeColor colorMark = { color.R(), color.G(), color.B(), c_markStrength };
            const ShapeColor edge = { 0.0f, 0.0f, 0.0f, c_nameEdgeAlpha };
            AimShape shape;
            if (symbol.symbol != RadarSymbol::None)
                shape = RadarSymbolShape::Make(symbol, 0.85f * size, colorMark, edge);
            const float width = std::max(1.2f, 0.09f * size);
            const auto addRing = [&](float widthLine, const ShapeColor& colorLine) {
                for (int i = 0; i < 8; i++)
                    shape.AddArc(c_lostShipRing * size, 45.0f * i + 9.0f, 27.0f, widthLine, colorLine);
            };
            addRing(width + std::max(1.6f, 0.9f * width), edge);    // as wide as a symbol's
            addRing(width, colorMark);
            found = m_lostShips.emplace(key, MakeReadyShape(shape)).first;
        }
        DrawShape(pcontext, found->second, Point(0.0f, 0.0f));

        if (symbol.symbol == RadarSymbol::None && phull)
        {
            const std::string strIcon = phull->GetIconName();
            auto picture = m_lostPictures.find(strIcon);
            if (picture == m_lostPictures.end())
                picture = m_lostPictures.emplace(strIcon, (Surface*)trekClient.LoadRadarIcon(strIcon.c_str())).first;
            if (picture->second)
            {
                pcontext->SetBlendMode(BlendModeAdd);
                pcontext->DrawImage3D(picture->second, color, true);
            }
        }
    }

    void DrawLostShips(Context* pcontext, const Rect& rectImage)
    {
        GetSceneMarks(m_sceneMarks);
        if (m_sceneMarks.empty() || m_radarLOD == c_rlMinimal)
            return;

        Rect rect = rectImage;
        rect.Offset(-rect.Center());
        rect.Expand(-c_flBorderSide);   // as for ships (WinTrek.cpp)
        const Vector vecPositionCamera = GetCamera()->GetPosition();
        const float size = GetRadarSymbolSize(GetAimScale(rectImage.XSize(), rectImage.YSize()));
        IsideIGC* const psideMine = trekClient.GetSide();
        const bool bFriendAndEnemy = GetWindow()->IsModernMarkerColors();

        for (size_t i = 0; i < m_sceneMarks.size(); i++)
        {
            const SceneMark& each = m_sceneMarks[i];
            Point point;
            if (!GetCamera()->TransformLocalToImage(each.mark.position, point))
                continue;   // behind the camera
            point = rect.TransformNDCToImage(point);
            if (!rect.Inside(point))
                continue;

            IsideIGC* const pside = trekClient.m_pCoreIGC->GetSide(each.mark.sideID);
            Color color = s_colorNeutral;
            switch (GetMarkerColor(bFriendAndEnemy, pside != NULL, pside == psideMine, pside && psideMine && pside->AlliedSides(pside, psideMine), false))
            {
                case MarkerColor::Team:     color = GetTeamColor(pside);  break;
                case MarkerColor::Friend:   color = s_colorFriend;      break;
                case MarkerColor::Enemy:    color = s_colorEnemy;       break;
                default:                                                break;
            }

            pcontext->PushState();
            pcontext->Translate(point);
            DrawLostShip(pcontext, trekClient.m_pCoreIGC->GetHullType(each.mark.hullID), color, size);
            pcontext->PopState();
            DrawTeamLetter(pcontext, point, pside, size);

            // the time goes beside the ring, on the side of the middle of the screen, as a ship's name does
            Point direction(-point.X(), rectImage.YSize() / 5.0f - point.Y());
            const float length = sqrtf(direction.X() * direction.X() + direction.Y() * direction.Y());
            direction = length < 1.0f ? Point(0.0f, -1.0f) : Point(direction.X() / length, direction.Y() / length);
            const float more = (c_lostShipRing - 0.5f) * size;
            const Color colorText(c_markAgeGray, c_markAgeGray, c_markAgeGray);
            m_listTextData.PushFront(TextData(each.strAge.c_str(), 0, -1, 2.0f, 2.0f, 2.0f, c_cmdCurrent, c_cidNone,
                                              Point(point.X() + direction.X() * more, point.Y() + direction.Y() * more), direction, colorText, false,
                                              colorText, nameOfAge, (each.mark.position - vecPositionCamera).Length(), GetMarkNumber(each.mark, i)));
        }
    }

    // For the arrangement of the names, which knows each from the last frame by it. Odd, as those of the ships are places in memory.
    static size_t GetMarkNumber(const ShipMark& mark, size_t i)
    {
        return 2 * (mark.shipID != NA ? size_t(mark.shipID) : 100000 + i) + 1;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw the mark that only cash has: a dollar sign in a diamond
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawCashMark(Context* pcontext, const Color& color)
    {
        static const float s_points[][2] =
        {
            {  0.0f, 11.0f }, { 11.0f,  0.0f }, { 0.0f, -11.0f }, { -11.0f, 0.0f },    // the diamond
            {  3.0f,  3.0f }, { -3.0f,  3.0f }, { -3.0f, 0.0f }, { 3.0f,  0.0f }, { 3.0f, -3.0f }, { -3.0f, -3.0f },   // the S
            {  0.0f,  5.0f }, {  0.0f, -5.0f }  // the stroke through it
        };
        static const MeshIndex s_indices[] = { 0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 10, 11 };

        VertexL vertices[_countof(s_points)];
        for (int i = 0; i < _countof(s_points); i++)
            vertices[i] = VertexL(Vector(s_points[i][0], s_points[i][1], 0.0f), color);

        pcontext->SetTexture(NULL);
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        pcontext->DrawLines(vertices, _countof(vertices), s_indices, _countof(s_indices));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw a blip based on passed parameters
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawBlip(Context*      pcontext,
                  const Rect&   rectImage,
                  const Color&  colorIcon,
                  const Color&  colorOther,
                  unsigned char ucRadarState,
                  ThingSite*    pts,
                  Surface*      psurfaceIcon,
                  const char*   pszName,
                  int           range,
                  int           ripTime,
                  float         shield,
                  float         hull,
                  float         fill,
                  Command       cmd,
                  CommandID     cid,
                  int           maskBrackets,
                  float         lock,
                  bool          bCash,
                  bool          bIcon,
                  bool          bStats,
                  bool          bEye,
                  bool          bPlate,
                  float         distance,
                  ObjectType    type,
                  ObjectID      objectID,
                  MarkerNameRank rankName,
                  const RadarSymbolInfo& symbol)
    {
        float               radiusObject = pts->GetScreenRadius();
        {
            static const float maxRadius = sqrt2 * 80.0f;
            if (radiusObject > maxRadius)
                radiusObject = maxRadius;
        }

        float radiusBracket = 1.05f * radiusObject;
        float distanceToEdge = pts->GetDistanceToEdge();

        //Clip the brackets so that they are always entirely on screen
        if (radiusBracket > distanceToEdge + c_flBorderSide)
            radiusBracket = distanceToEdge + c_flBorderSide;

        const Point&    positionObject = pts->GetScreenPosition();

        {

            //Draw the brackets around the "object"
            pcontext->Translate(positionObject);
            if (lock != 0.0f)
            {
                if (lock == 1.0f)
                    DrawMark(pcontext, RadarMark::Locked, radiusBracket, m_psurfaceLocked, Color::White());
                else
                    DrawMark(pcontext, RadarMark::LockBuilding, radiusBracket + 40.0f * (1.0f - lock), m_psurfacePartialLock, Color::White());
            }

            if (maskBrackets & c_maskEnemy)
                DrawMark(pcontext, RadarMark::NearestEnemy, radiusBracket, m_psurfaceEnemy, colorOther);

            if (maskBrackets & c_maskMe)
                DrawMark(pcontext, RadarMark::Me, radiusBracket, m_psurfaceMe, colorOther);

            if (maskBrackets & c_maskSubject)
                DrawMark(pcontext, RadarMark::Picked, radiusBracket, m_psurfaceSubject, colorOther);

            if (maskBrackets & c_maskFlag)
                DrawMark(pcontext, RadarMark::Flag, radiusBracket, m_psurfaceFlag, colorOther);
            else if (maskBrackets & c_maskArtifact)
                DrawMark(pcontext, RadarMark::Artifact, radiusBracket, m_psurfaceArtifact, colorOther);

			if (maskBrackets & c_maskRip)  //Xynth #171 8/10
                DrawMark(pcontext, RadarMark::Ripcord, radiusBracket, m_psurfaceRip, colorIcon);

			if (maskBrackets & c_maskTarget) {
                DrawMark(pcontext, RadarMark::Target, radiusBracket, m_psurfaceTargeted, colorOther);
			}

            if (maskBrackets & c_maskThreat)
                DrawMark(pcontext, RadarMark::Hit, radiusBracket, m_psurfaceLastFired, colorOther);
        }

        Point   directionCenter;
        {
            directionCenter.SetX(positionObject.X());
            directionCenter.SetY(GetWindow ()->GetRoundRadarMode()
                                   ? positionObject.Y()
                                   : (positionObject.Y() - rectImage.Size().Y() / 5.0f));

            float fLengthSquared = directionCenter.X() * directionCenter.X() + directionCenter.Y() * directionCenter.Y();

            if (fLengthSquared < 1.0f)
            {
                directionCenter.SetX(0.0f);
                directionCenter.SetY(-1.0f);
            }
            else
            {
                float   f = float(-1.0 / sqrt(fLengthSquared));
                directionCenter.SetX(directionCenter.X() * f);
                directionCenter.SetY(directionCenter.Y() * f);
            }
        }

        Point   positionIcon;
        Point   positionEye;

        if (ucRadarState != c_ucRadarOnScreenLarge)
        {
            positionIcon.SetX(0.0f);
            positionIcon.SetY(0.0f);
        }
        else
        {
            // the radius bracket is big, and the icon should appear near
            // the object instead of off it. Shrinking the radius bracket
            // accomplishes this.
            // XXX difficult to assess for now, Rob is inclined to leave the icon
            // XXX further away to avoid obscuring ships, so we agreed that I could
            // XXX check it in commented out.
            // radiusBracket *= 0.5f;

            //Get the vector from the object to the center of the screen
            //where this direction for something close to the center of the
            //screen is always straight down.
            {
                float   f = (distanceToEdge < radiusBracket) ? distanceToEdge : radiusBracket;

                positionIcon.SetX(directionCenter.X() * f);
                positionIcon.SetY(directionCenter.Y() * f);
            }
        }

        if (bIcon)
        {
            pcontext->Translate(positionIcon);
            if (symbol.symbol != RadarSymbol::None)
                DrawSymbol(pcontext, symbol, colorIcon);
            else if (bCash)
                DrawCashMark(pcontext, colorIcon);
            else
            {
                pcontext->SetBlendMode(BlendModeAdd); //Imago 7/10 upgraded #181
                pcontext->DrawImage3D(psurfaceIcon, colorIcon, true);
            }
        }

        if ((pszName[0] != '\0') || (range > 0) || bStats)
        {
            Point   positionLabel = positionObject + positionIcon;
            Color   colorName((colorIcon.R() + colorOther.R()) / 2, (colorIcon.G() + colorOther.G()) / 2, (colorIcon.B() + colorOther.B()) / 2);
            if (c_bSteadyNames && !GetWindow()->IsModernHUD())
                colorName = colorOther;
            if (maskBrackets & (c_maskTarget | c_maskAccepted | c_maskThreat))
                m_listTextData.PushEnd(TextData(pszName, range, ripTime, shield, hull, fill, cmd, cid, positionLabel, directionCenter, colorOther, bEye,
                                                colorName, (maskBrackets & c_maskTarget) ? nameOfTarget : nameOfOrder, distance, size_t(pts), type, objectID, bPlate, symbol.symbol));
            else
            {
                if (c_bSteadyNames && (maskBrackets & c_maskSubject) && TrekWindow::CommandCamera(GetWindow()->GetCameraMode()))
                    rankName = nameOfMarked;
                m_listTextData.PushFront(TextData(pszName, range, ripTime, shield, hull, fill, cmd, cid, positionLabel, directionCenter, colorOther, bEye,
                                                  colorName, (maskBrackets & (c_maskFlag | c_maskArtifact | c_maskQueued | c_maskHighlight)) ? nameOfMarked : rankName,
                                                  distance, size_t(pts), type, objectID, bPlate, symbol.symbol));
            }
        }
    }


    //////////////////////////////////////////////////////////////////////////////
    //
    // Render one blip for each object in the cluster
    //
    //////////////////////////////////////////////////////////////////////////////
    static int UsefulTreasure(IshipIGC*    pship, ItreasureIGC* pt)
    {
        TreasureCode    tc = pt->GetTreasureCode();
        switch (tc)
        {
            case c_tcPowerup:
            {
                if (!pship->GetCluster())
                    return c_iNotUseful;
            }
            //no break

            case c_tcCash:
            case c_tcFlag:
            {
                return c_iUsefulPart;
            }
            break;

            case c_tcDevelopment:
            {
                IdevelopmentIGC*    pd = trekClient.m_pCoreIGC->GetDevelopment(pt->GetTreasureID());
                assert (pd);
                return pd->IsObsolete(trekClient.GetSide()->GetDevelopmentTechs())
                       ? c_iNotUseful
                       : c_iUsefulPart;     //It really is a tech, but use its icon instead of the special icon
            }
            break;

            default:
            {
                assert (tc == c_tcPart);

                IpartTypeIGC*       ppt = trekClient.m_pCoreIGC->GetPartType(pt->GetTreasureID());
                assert (ppt);
                EquipmentType       et  = ppt->GetEquipmentType();
                if (et == ET_Pack)
                {
                    if (pship->GetCluster() != NULL)
                    {
                        const DataPackTypeIGC*  pdata = (const DataPackTypeIGC*)(ppt->GetData());
                        if (pdata->packType == c_packFuel)
                        {
                            //Fuel is useful only if we have an afterburner
                            return (pship->GetMountedPart(ET_Afterburner, 0) != NULL)
                                   ? c_iUsefulPart
                                   : c_iNotUseful;
                        }
                        else
                        {
                            assert (pdata->packType == c_packAmmo);
                            Mount   m = pship->GetHullType()->GetMaxWeapons();

                            for (Mount i = 0; (i < m); i++)
                            {
                                IweaponIGC* pw = (IweaponIGC*)(pship->GetMountedPart(ET_Weapon, i));
                                if (pw && (pw->GetAmmoPerShot() != 0))
                                    return c_iUsefulPart;
                            }

                        }
                    }

                    return c_iNotUseful;
                }
                else
                {
                    if (!(ppt->GetEffectTechs() <= trekClient.GetSide()->GetDevelopmentTechs()))
                        return c_iUsefulTech;

                    if (IlauncherTypeIGC::IsLauncherType(et) && pship->GetCluster() && pship->GetHullType()->CanMount(ppt, 0))
                        return c_iUsefulPart;

                    return c_iNotUseful;
                }
            }
            break;
        }
    }

    // Only for the target, and not for the base that the player is in: its distance would always be 0.
    void ReadTargetLine(IstationIGC* pstation, ImodelIGC* pmodel)
    {
        m_bTargetLine = pstation != NULL && pmodel != pstation;
        if (!m_bTargetLine)
            return;

        const bool bSameSector = pstation->GetCluster() == pmodel->GetCluster();
        const float range = bSameSector ? (pmodel->GetPosition() - pstation->GetPosition()).Length() : -1.0f;
        const float speed = (pmodel->GetAttributes() & c_mtStatic) == 0 ? pmodel->GetVelocity().Length() : 0.0f;    // as ModelData::GetSpeed
        const int   rangeShown = bSameSector ? RoundFlyingNumber(range) : -1;
        const int   speedShown = RoundFlyingNumber(speed);
        if (rangeShown == m_rangeTargetLine && speedShown == m_speedTargetLine)
            return;

        m_rangeTargetLine = rangeShown;
        m_speedTargetLine = speedShown;
        const std::string str = GetTargetLine(range, speed);
        m_strTargetLine = str.c_str();
        m_strTargetLineSteady = GetSteadyText(str).c_str();
    }

    // The line under the name: the distance from the ship in flight, or the line of the target in the live hangar
    ZString GetNumberLine(const TextData& data) const
    {
        if (m_bTargetLine && data.m_rank == nameOfTarget)
            return m_strTargetLine;
        return data.m_range > 0 ? ZString(data.m_range) : ZString();
    }

    float GetNumberLineWidth(IEngineFont* pfont, const TextData& data, const ZString& strLine) const
    {
        const bool bSteady = m_bTargetLine && data.m_rank == nameOfTarget;
        return float(pfont->GetTextExtent(bSteady ? m_strTargetLineSteady : strLine).X());
    }

    void RenderBlips(Context* pcontext, const Rect& rectImage)
    {
        m_bTargetLine = false;
        IclusterIGC* const pclusterScene = GetWindow()->GetSceneCluster();
        IclusterIGC*    pcluster = pclusterScene;
        if (pcluster == NULL)
            return;

        const ModelListIGC* models = pcluster->GetPickableModels();
        ZAssert(models != NULL);

        bool    bRangeLabels = !TrekWindow::CommandCamera(GetWindow()->GetCameraMode());
        assert (trekClient.GetShip()->GetCluster() || !bRangeLabels);

        //
        // Draw a blip for every model in the cluster
        //

        IshipIGC*       pshipSource = trekClient.GetShip()->GetSourceShip();
        const Vector&   vecPositionPlayer = pshipSource->GetPosition();
        const Vector    vecPositionCamera = GetCamera()->GetPosition();
        float           radiusSource = pshipSource->GetRadius();

        ImodelIGC* pmodelOrders[c_cmdMax];

        {
            // For command targets not in the current sector ... show the user how to get there.

            for (Command i = 0; (i <= c_cmdCurrent); i++)       //Explicitly do not handle the case of planned
            {
                pmodelOrders[i] = trekClient.GetShip()->GetCommandTarget(i);
                if (pmodelOrders[i])
                {
                    IclusterIGC*    c = pmodelOrders[i]->GetCluster();

                    if (pmodelOrders[i]->GetObjectType() == OT_ship)
                    {
                        pmodelOrders[i] = ((IshipIGC*)pmodelOrders[i])->GetSourceShip();
                        if (c == NULL)
                            c = trekClient.GetCluster(trekClient.GetShip(), pmodelOrders[i]);
                    }

                    if (c == NULL)
                        pmodelOrders[i] = NULL;
                    else
                    {
                        IclusterIGC*    pcluster = trekClient.GetShip()->GetCluster();

                        if (pcluster && (c != pcluster) && (c != pclusterScene))
                        {
                            // The target is not in the sector ... find out how to get to the target
                            pmodelOrders[i] = FindPath(trekClient.GetShip(), pmodelOrders[i], false);
                        }
                    }
                }
            }
        }

        const ShipListIGC*  psubjects;
        if (bRangeLabels)
            psubjects = NULL;
        else
            psubjects = GetWindow()->GetConsoleImage()->GetSubjects();

        // F3 has a box for the target, and the live hangar has none
        IstationIGC* const pstationHangar = GetWindow()->IsShowingLiveBase() ? trekClient.GetShip()->GetStation() : NULL;

        IsideIGC*   psideMine = trekClient.GetShip()->GetSide();
        float       capacity = trekClient.m_pCoreIGC->GetFloatConstant(c_fcidCapacityHe3) *
                               psideMine->GetGlobalAttributeSet().GetAttribute(c_gaMiningCapacity);

        Time        now = Time::Now();
        const bool  bFriendAndEnemy = GetWindow()->IsModernMarkerColors();

        ImodelIGC*  pmodelEnemy = bRangeLabels
                                     ? FindTarget(pshipSource, c_ttShip | c_ttEnemy | c_ttNearest)
                                     : NULL;
        for (ModelLinkIGC* l = models->first();
             (l != NULL); l = l->next())
        {
            ImodelIGC* pmodel = l->data();

            if (pmodel->GetVisibleF() && pshipSource->CanSee(pmodel))
            {
                ObjectType      type = pmodel->GetObjectType();
                Surface*        psurfaceIcon = (Surface*)(pmodel->GetIcon());
                if (psurfaceIcon)
                {
                    int   maskBrackets = 0x00;

                    const char*     pszName = pmodel->GetName();
                    Command         cmd;
                    CommandID       cidOrder = c_cidNone;
                    {
                        for (Command i = 0; (i < c_cmdMax); i++)
                        {
                            if (pmodel == pmodelOrders[i])
                            {
                                maskBrackets |= (c_maskOrder << i);
                                CommandID   cid = trekClient.GetShip()->GetCommandID(i);
                                if (cid != c_cidNone)
                                {
                                    cmd = i;
                                    cidOrder = cid;
                                }
                            }
                        }
                    }

                    float lock    = 0.0f;
                    if (maskBrackets & c_maskTarget)
                    {
                        ImagazineIGC* magazine = (ImagazineIGC*)(trekClient.GetShip()->GetMountedPart(ET_Magazine, 0));
                        if (magazine)
                            lock = magazine->GetLock();
                        ReadTargetLine(pstationHangar, pmodel);
                    }

                    float           separation = (pmodel->GetPosition() - vecPositionPlayer).Length();

                    int             range;
                    {
                        if ((pmodel == pshipSource) || !bRangeLabels)
                            range = 0;
                        else
                            range = int(separation + 0.5f);
                    }
                    separation -= radiusSource + pmodel->GetRadius();

                    const bool bCash = (type == OT_treasure) && (((ItreasureIGC*)pmodel)->GetTreasureCode() == c_tcCash);

                    if (type == OT_treasure)
                    {
                        if (((ItreasureIGC*)pmodel)->GetTreasureCode() == c_tcFlag)
                            maskBrackets |= c_maskHighlight;
                    }
                    else
                    {
                        SideID  sidFlag = pmodel->GetFlag();
                        if (sidFlag != NA)
                            maskBrackets |= (sidFlag == SIDE_TEAMLOBBY) ? c_maskArtifact : c_maskFlag;
                    }

                    ThingSite*  pts = pmodel->GetThingSite();
                    unsigned char ucRadarState = pts->GetRadarState();

                    if (psubjects && (type == OT_ship) && psubjects->find((IshipIGC*)pmodel))
                        maskBrackets |= c_maskSubject;

					IsideIGC* sthis = pmodel->GetSide();
                    
					if (pmodelEnemy) {
						IsideIGC* sthat = pmodelEnemy->GetSide();
                    	if (pmodel == pmodelEnemy && !sthis->AlliedSides(sthis,sthat))  //ALLY - imago 7/3/09
                        	maskBrackets |= c_maskEnemy;
					}

                    {
                        const DamageBucketList* b = pmodel->GetDamageBuckets();
                        if (b->n() != 0)
                        {
                            assert (b->n() == 1);
                            DamageBucket*  db = b->first()->data();

                            maskBrackets |= (db->flash(now))
                                            ? (c_maskThreat | c_maskFlash)
                                            : c_maskThreat;
                        }
                    }

                    //
                    // Color for the side
                    //
                    IsideIGC*       pside = pmodel->GetSide();
                    if (pmodel == pshipSource)
                        maskBrackets |= c_maskMe;

                    Color color;
                    switch (GetMarkerColor(bFriendAndEnemy,
                                           pside != NULL,
                                           pside == psideMine,
                                           pside && pside->AlliedSides(pside, psideMine),
                                           (maskBrackets & c_maskFlash) != 0))
                    {
                        case MarkerColor::Flash:    color = Color::Red();                           break;
                        case MarkerColor::Team:     color = GetTeamColor(pside);                      break;
                        case MarkerColor::Friend:   color = s_colorFriend;                          break;
                        case MarkerColor::Enemy:    color = s_colorEnemy;                           break;
                        default:                    color = bCash ? s_colorCash : s_colorNeutral;   break;
                    }



                    /*
                    static const int    closeRange = 100;
                    static const int    farRange = 1000;
                    static const float  closeAlpha = 0.75f;
                    static const float  farAlpha = 0.25f;


                    color.SetAlpha((range < closeRange)
                                   ? closeAlpha
                                   : ((range > farRange)
                                      ? farAlpha
                                      : (farAlpha +
                                         (float(range - farRange) * (closeAlpha - farAlpha) / float(closeRange - farRange)))));
                    */

                    bool    bIcon = true;
                    bool    bLabel = ((maskBrackets & (c_maskTarget |
                                                       c_maskAccepted |
                                                       c_maskQueued |
                                                       c_maskHighlight |
                                                       c_maskThreat |
                                                       c_maskFlag |
                                                       c_maskArtifact)) != 0);
                    const bool bImportant = bLabel;
                    bool    bStats = bLabel;
                    bool    bEye = false;

                    if (bLabel)
                    {
                        if ((type == OT_treasure) &&
                            (UsefulTreasure(pshipSource, (ItreasureIGC*)pmodel) == c_iUsefulTech))
                        {
                            psurfaceIcon = m_psurfaceTechIcon;
                        }
                    }
                    else
                    {
                        if (m_radarLOD == c_rlMinimal)
                        {
                            if (pmodel != pshipSource)
                            {
                                bIcon = false;
                                range = 0;
                            }
                        }
                        else
                        {
                            switch (type)
                            {
                                case    OT_ship:
                                {
                                    switch (m_radarLOD)
                                    {
                                        case c_rlAll:
                                        {
                                            bLabel = bStats = true;
                                            if ((ucRadarState == c_ucRadarOffScreen) && (pside == psideMine))
                                                range = 0;
                                        }
                                        break;
                                        case c_rlDefault:
                                        {
                                            if ((ucRadarState != c_ucRadarOffScreen) || (separation < rangeClipLabels))
                                                bLabel = true;

                                            if (pside == psideMine)
                                                range = 0;
                                            else
                                                bStats = true;
                                        }
                                        break;
                                        case c_rlTarget:
                                        {
                                            if ( (pside == psideMine) || pside->AlliedSides(pside,psideMine) ) //ALLY - Imago 7/3/09
                                            {
                                                if (pmodel != pshipSource)
                                                {
                                                    bIcon = false;
                                                    range = 0;
                                                }
                                            }
                                            else
                                            {
                                                if (ucRadarState != c_ucRadarOffScreen)
                                                    bStats = true;

                                                if (separation < rangeClipLabels)
                                                    bLabel = true;
                                            }
                                        }
                                        break;
                                    }
                                }
                                break;

                                case    OT_station:
                                {
                                    if (((IstationIGC*)pmodel)->GetBaseStationType()->HasCapability(c_sabmPedestal))
                                    {
                                        if (separation >= rangeClipLabels)
                                        {
                                            bIcon = bLabel = bStats = false;
                                            range = 0;
                                        }
                                    }
                                    else
                                    {
                                        switch (m_radarLOD)
                                        {
                                            case c_rlAll:
                                            {
                                                bLabel = bStats = true;
                                            }
                                            break;
                                            case c_rlDefault:
                                            {
                                                if ((separation >= rangeClipLabels) || (ucRadarState == c_ucRadarOffScreen))
                                                    range = 0;
                                            }
                                            break;
                                            case c_rlTarget:
                                            {
                                                range = 0;
                                                if ( ((pside == psideMine) || pside->AlliedSides(pside,psideMine)) && (ucRadarState == c_ucRadarOffScreen) ) //ALLY imag0 7/3/09
                                                    bIcon = false;
                                            }
                                            break;
                                        }
                                        if (bIcon && ucRadarState != c_ucRadarOffScreen)
                                        {
                                            const bool friendly = pside && psideMine && (pside == psideMine || pside->AlliedSides(pside, psideMine));
                                            bLabel = ShowLevelBase(m_radarLOD, friendly, bLabel);
                                            bStats = ShowLevelBase(m_radarLOD, friendly, bStats);
                                        }
                                    }
                                }
                                break;

                                case    OT_missile:
                                {
                                    if (m_radarLOD != c_rlAll)
                                    {
                                        ImodelIGC*  pmodelTarget = ((ImissileIGC*)pmodel)->GetTarget();

                                        if ((pmodelTarget == NULL) || (pmodelTarget->GetSide() != psideMine)) //ALLYTD?
                                        {
                                            bIcon = false;
                                            range = 0;
                                        }
                                    }
                                }
                                break;

                                case    OT_probe:
                                case    OT_mine:
                                {
                                    switch (m_radarLOD)
                                    {
                                        case c_rlAll:
                                        {
                                            if ((pside == psideMine) || pside->AlliedSides(pside,psideMine) ) //ALLY imago 7/3/09
                                            {
                                                if ((ucRadarState == c_ucRadarOffScreen) && (separation >= rangeClipLabels))
                                                    range = 0;
                                            }
                                            else
                                            {
                                                if (ucRadarState != c_ucRadarOffScreen)
                                                    bLabel = true;
                                            }

                                            bStats = true;
                                        }
                                        break;
                                        case c_rlDefault:
                                        {
                                            if ((pside == psideMine) || pside->AlliedSides(pside,psideMine) ) //ALLY imago 7/3/09
                                            {
                                                if (separation >= rangeClipLabels)
                                                    range = 0;
                                            }
                                        }
                                        break;
                                        case c_rlTarget:
                                        {
                                            if ((pside == psideMine) || (separation >= rangeClipLabels) || (pside->AlliedSides(pside,psideMine))) //ALLY imago 7/3/09
                                            {
                                                bIcon = false;
                                                range = 0;
                                            }
                                        }
                                        break;
                                    }
                                }
                                break;

                                case    OT_treasure:
                                {
                                    int iUseful = UsefulTreasure(pshipSource, (ItreasureIGC*)pmodel);
                                    if (iUseful != c_iNotUseful)
                                    {
                                        bLabel = (m_radarLOD == c_rlAll);
                                        if ((m_radarLOD == c_rlTarget) && (separation >= rangeClipLabels))
                                        {
                                            bIcon = false;
                                            range = 0;
                                        }
                                        else if (iUseful == c_iUsefulTech)
                                        {
                                            psurfaceIcon = m_psurfaceTechIcon;
                                        }
                                    }
                                    else if (m_radarLOD != c_rlAll)
                                    {
                                        bIcon = false;
                                        range = 0;
                                    }
                                }
                                break;

                                case    OT_asteroid:
                                {
                                    switch (m_radarLOD)
                                    {
                                        case c_rlAll:
                                        {
                                            if ((pszName[0] == '\0') || (pszName[0] == 'A'))
                                            {
                                                if (separation >= rangeClipLabels)
                                                {
                                                    bIcon = false;
                                                    range = 0;
                                                }
                                                else if (range == 0)
                                                    bIcon = false;
                                            }
                                            else
                                                bLabel = bStats = true;
                                        }
                                        break;

                                        case c_rlDefault:
                                        {
                                            if ((pszName[0] == '\0') || (pszName[0] == 'A'))
                                            {
                                                if (separation >= rangeClipLabels)
                                                {
                                                    bIcon = false;
                                                    range = 0;
                                                }
                                                else if (range == 0)
                                                    bIcon = false;
                                            }
                                        }
                                        break;

                                        case c_rlTarget:
                                        {
                                            if (separation >= rangeClipLabels)
                                            {
                                                bIcon = false;
                                                range = 0;
                                            }
                                            else if (range == 0)
                                                bIcon = false;
                                        }
                                        break;
                                    }
                                }
                                break;

                                case    OT_warp:
                                {
                                    bLabel = (m_radarLOD <= c_rlDefault);
                                    if ((m_radarLOD == c_rlTarget) && (separation >= rangeClipLabels))
                                        range = 0;
                                }
                                break;
                            }
                        }
                    }

                    float   shield = 2.0f;
                    float   hull = 2.0f;
                    float   fill = 2.0f;
                    int     ripTime = -1;
                    bLabel = ShowLevelName(m_radarLOD, { bImportant, type == OT_ship,
                        pside && psideMine && (pside == psideMine || pside->AlliedSides(pside, psideMine)),
                        ucRadarState != c_ucRadarOffScreen, separation < rangeClipLabels, bLabel });
                    const bool bPlate = HasAlephPlate(m_radarLOD, type == OT_warp);
                    if (!bLabel && !bPlate)
                    {
                        pszName = c_pszEmpty;
                    }
                    else if (pszName[0] == '\0')
                    {
                        pszName = GetModelName(pmodel);
                    }


                    if (bStats)
                    {
                        switch(type)
                        {
                            case OT_ship:
                            {
                                IshipIGC*   pship = static_cast<IshipIGC*> (pmodel);
                                IshieldIGC* pshield = static_cast<IshieldIGC*> (pship->GetMountedPart(ET_Shield, 0));
                                shield = pshield ? pshield->GetFraction() : 2.0f;
                                hull = ((IdamageIGC*)pmodel)->GetFraction();
                                // this really only works if the server updates the client with
                                // the information. We would have to add a new message type
                                // for that to happen, so for now I'm just commenting it out and
                                // moving on.
                                //Xynth #156 7/2010 Uncomment and add condition for only own team to see
								if ((pship->GetPilotType () == c_ptMiner) && (pship->GetSide() == psideMine))
                                {
                                    fill = pship->GetOre () / capacity;
                                    if (fill > 1.0f)
                                        fill = 1.0f;
                                }

								//Xynth #47 7/2010
								if (((pship->GetStateM() & droneRipMaskIGC) != 0) &&
									 (pship->GetSide() == psideMine) && 
                                     (pship->GetPilotType() < c_ptPlayer))  //Xynth #175 7/2010 
                                
								{
									maskBrackets |= c_maskRip; //Xynth #171 8/10
								}

                                //Student 7/1/2022 if friendly is spotted, pass the information to drawBlip
                                if (pship != pshipSource && //if ship is not me (we already know when we are eyed)
                                    pship->GetPilotType() >= c_ptPlayer && //if ship is a player
                                    pship->GetSide() == psideMine) //if player is on our team
                                { 
                                    PlayerInfo* ppi = (PlayerInfo*)(pship->GetPrivateData());
                                    if (ppi) {
                                        ShipStatus ss = ppi->GetShipStatus();
                                        bEye = ss.GetDetected();
                                    }

                                }
                                //Student 7/4/2022
                                if (pship != pshipSource && //if ship is not me (we already know when we are ripcording)
                                    pship->GetSide() == psideMine && //if player is on our team
                                    //pship->GetPilotType() >= c_ptPlayer && //if ship is a player
                                    pship->GetRipcordTimeLeft() >= 0 && //probably don't need this
                                    pship->fRipcordActive())
                                {
                                    
                                    ripTime = (int) pship->GetRipcordTimeLeft() + 1; //cast to int, we don't care about the decimal (for now)
                                    if (ripTime > 99999)
                                    {
                                        //if somehow we have a riptime over 1 day and change, just show the 1 day and change on countdown.
                                        debugf("Ridiculous ripcord time of %i.", ripTime);
                                        ripTime = int(99999);
                                    }
                                }
                            }
                            break;

                            case OT_station:
                            {
                                shield = ((IstationIGC*)pmodel)->GetShieldFraction();
                                hull = ((IdamageIGC*)pmodel)->GetFraction();
                            }
                            break;

                            case OT_asteroid:
                            {
                                hull = ((IdamageIGC*)pmodel)->GetFraction();
                                //Xynth #100 2010
								//float   ore = ((IasteroidIGC*)pmodel)->GetOre();
								float   ore = ((IasteroidIGC*)pmodel)->GetOreSeenBySide(psideMine);
                                if (ore != 0.0f)
                                {
                                    // this is displaying how many shiploads of ore are on the asteroid.
                                    // more than two is shown as full.
                                    fill = ore / (2.0f * capacity);
                                    if (fill > 1.0f)
                                        fill = 1.0f;

									//Xynth #104 Color asteroids white/gray to match minimap
									//This function not reliable for client graphics
									//if (((IasteroidIGC*)pmodel)->GetAsteroidCurrentEye(psideMine))
										color = Color::White();
									//else
									//	color = Color::Gray();

                                }
                            }
                            break;

                            case OT_mine:
                            {
                                fill    = ((ImineIGC*)pmodel)->GetTimeFraction();
                            }
                            break;

                            case OT_probe:
                            {
                                fill    = ((IprobeIGC*)pmodel)->GetTimeFraction();
                                hull    = ((IprobeIGC*)pmodel)->GetFraction();
                            }
                            break;
                        }
                    }

                    //
                    // Draw the Blip
                    //


					Color   colorOther;
						colorOther = color;

                    if ((maskBrackets & (c_maskTarget | c_maskAccepted | c_maskThreat | c_maskHighlight | c_maskFlag | c_maskArtifact)) == 0)
                        colorOther = (maskBrackets & c_maskQueued)
                                     ? (colorOther * 0.75f)
                                     : (colorOther * 0.5f);

                    pcontext->PushState();

                    DrawBlip(pcontext,
                             rectImage,
                             color,
                             colorOther,
                             ucRadarState,
                             pts,
                             psurfaceIcon,
                             pszName,
                             range,
                             ripTime,
                             shield,
                             hull,
                             fill,
                             cmd,
                             cidOrder,
                             maskBrackets,
                             lock,
                             bCash,
                             bIcon,
                             bStats,
                             bEye,
                             bPlate,
                             (pmodel->GetPosition() - vecPositionCamera).Length(),
                             type,
                             pmodel->GetObjectID(),
                             type == OT_asteroid ? nameOfRock : pmodel->GetSide() == psideMine ? nameOfOurs : nameOfOther,
                             GetThingSymbol(psurfaceIcon,
                                            !GetWindow()->IsModernHUD() && (type == OT_ship || type == OT_station)
                                                ? RadarSymbolInfo{ RadarSymbol::None } : GetModelSymbol(pmodel),
                                            GetWindow()->IsModernHUD()));

                    pcontext->PopState();
                    if (bIcon && ucRadarState != c_ucRadarOffScreen)
                        DrawTeamLetter(pcontext, pts->GetScreenPosition(), pside, GetRadarSymbolSize(GetAimScale(rectImage.XSize(), rectImage.YSize())));
                    if (type == OT_station && ucRadarState != c_ucRadarOffScreen)
                        DrawDoorPlates(pcontext, GetCamera(), rectImage, pmodel);
                }
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw a circle bordering the round radar
    //
    //////////////////////////////////////////////////////////////////////////////

	void RenderRoundBorder (Context* pcontext, const Rect& rectImage)
    {
        const ShapeColor soft = GetSoftShapeColor(0.3f);
        const Color color = GetWindow()->IsModernHUD() ? Color(soft.red, soft.green, soft.blue, soft.alpha) : Color(0.5f, 0.5f, 0.5f, 0.25f);
        for (int i = 0; i < m_vertices.GetCount (); i++)
            m_vertices.Set (i, VertexL (m_vertices[i].GetPosition (), color));

        pcontext->PushState ();
        pcontext->SetClipping (false);
        pcontext->SetBlendMode (BlendModeSourceAlpha);
        pcontext->DrawLines(m_vertices, m_indices);
        pcontext->PopState ();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Measure the whole block at a marker so that the text, bars and icons move together.
    //
    //////////////////////////////////////////////////////////////////////////////

    struct NameLayout
    {
        const TextData* pdata;
        ZString         strRange;
        ZString         strRipTime;
        float           sizeIcon;   // of the order and the eye
        float           left;       // all in whole pixels, so that the text is sharp
        float           top;
        float           xText;      // what is next to the icons starts here
        bool            plateOnly;
    };

    // These are filled in every frame, so they keep their memory.
    std::vector<NameLayout>     m_names;
    std::vector<MarkerNameBox>  m_boxes;
    std::vector<MarkerNameBox>  m_boxesBefore;
    std::vector<NameArea>       m_panels;
    std::chrono::steady_clock::time_point m_timeNames;  // when they were drawn last. The game's own clock stands still in a paused lesson.

    struct NameLine
    {
        Point marker, start, end;
        float strength = 0;
        bool aleph = false;
    };

    struct SteadyName
    {
        ObjectType type = NA;
        ObjectID objectID = NA;
        bool present = false;
        bool letters = false;
        NameMotion motion;
        float xWay = 0, yWay = 0;
        float xPlate = 0, yPlate = 0;
        MapNameShift shift;
        NameArea lettersArea = {};
        float xHome = 0, yHome = 0;
        NameLine plateLine;
        float alpha = 0;

        // Only the letters and their line can outlive the row.
        ZString text;
        Point position;
        Color color;
        TRef<IEngineFont> font;
        float edge = 0;
        NameLine line;
    };

    std::map<size_t, SteadyName> m_steadyNames;
    std::vector<MarkerNameLook> m_steadyLooks;
    std::tuple<size_t, TrekWindow::ViewMode, TrekWindow::CameraMode, bool, float, float> m_nameView;

    void ClearNames()
    {
        m_steadyNames.clear();
        m_plates.clear();
        m_arranger = MarkerNameArranger();
        m_timeNames = std::chrono::steady_clock::time_point();
    }

    const std::vector<MarkerNameLook>& PlaceSteadyNames(const NameArea& window, const MarkerNameRoom& room, float edge, float rest, bool flight)
    {
        for (auto& each : m_steadyNames)
            each.second.present = each.second.letters = false;

        std::vector<size_t> ages;
        std::vector<MarkerNameBox> ageBoxes;
        std::vector<NameArea> taken = m_panels;
        std::vector<MapName> rows;
        const bool modernMap = !room.bFlying && GetWindow()->IsModernHUD();
        std::vector<NameArea> plateIcons;
        if (modernMap)
        {
            // An aleph with a plate may have no ordinary row.
            for (TextDataList::Iterator iter(m_listTextData); !iter.End(); iter.Next())
            {
                const TextData& data = iter.Value();
                if (data.m_bPlate)
                    plateIcons.push_back(MapIconArea(data.m_position.X(), data.m_position.Y(), room.symbol));
            }
        }
        std::vector<NameArea> plates;
        if (c_bAlephRoom)
        {
            for (const AlephPlate& plate : s_plates)
            {
                plates.push_back(plate.area);
                taken.push_back(plate.area);
            }
        }
        m_steadyLooks.assign(m_names.size(), MarkerNameLook{});
        for (size_t i = 0; i < m_names.size(); i++)
        {
            const TextData& data = *m_names[i].pdata;
            const MarkerNameBox& own = m_boxesBefore[i];
            if (!flight && data.m_rank == nameOfAge)
            {
                ages.push_back(i);
                ageBoxes.push_back(own);
                continue;
            }

            SteadyName& name = m_steadyNames[data.m_id];
            if (name.present)
                continue;
            if (name.type != data.m_type || name.objectID != data.m_objectID)
            {
                name = SteadyName();
                name.type = data.m_type;
                name.objectID = data.m_objectID;
            }
            name.present = true;
            name.letters = data.m_pszName[0] != '\0';

            MarkerNameBox place = own;
            if (m_names[i].plateOnly)
            {
                const MovingPlate& saved = m_plates.at(data.m_objectID);
                name.motion = saved.motion;
                m_steadyLooks[i] = { true, 0, 0, saved.motion.alpha, 0 };
                rows.push_back({ own, &name.shift, i, false, m_steadyLooks[i] });
                continue;
            }
            if (data.m_bPlate)
            {
                const NameArea& plate = m_plates.at(data.m_objectID).plate.area;
                m_panels.push_back({ plate.xMin - room.gap, plate.yMin - room.gap, plate.xMax + room.gap, plate.yMax + room.gap });
            }
            MoveOffAreas(place, m_panels, window, name.xWay, name.yWay, 2.0f * room.gap);
            name.xWay = place.xMin - own.xMin;
            name.yWay = place.yMin - own.yMin;
            MarkerNameBox home = GetWider(place, edge);
            home.yMin -= rest;
            home.yMax += rest;
            name.plateLine = {};
            if (!flight && c_bAlephRoom && !data.m_bPlate)
            {
                MarkerNameBox away = home;
                MakeAlephRoom(away, plates, m_panels, window, room.gap, name.xPlate, name.yPlate);
                name.xPlate = away.xMin - home.xMin;
                name.yPlate = away.yMin - home.yMin;

                // Where the same glide would be with panels alone, relative to the marker.
                const float step = room.line * room.seconds / c_secondsNameGlide;
                const float x = place.xMin - own.xMarker, y = place.yMin - own.yMarker;
                name.xHome = name.motion.started ? KeepBetween(x, 0, name.xHome - step, name.xHome + step) : x;
                name.yHome = name.motion.started ? KeepBetween(y, 0, name.yHome - step, name.yHome + step) : y;
                place.xMin += name.xPlate;
                place.yMin += name.yPlate;
            }
            name.motion = StepName(name.motion, place.xMin - own.xMarker, place.yMin - own.yMarker, room.line, room.seconds, true);

            // Glide relative to the marker. Only the drawn position is in whole pixels.
            const float width = own.xMax - own.xMin;
            const float height = own.yMax - own.yMin;
            place.xMin = KeepBetween(std::floor(own.xMarker + name.motion.x + 0.5f), width, window.xMin, window.xMax);
            place.yMin = KeepBetween(std::floor(own.yMarker + name.motion.y + 0.5f), height, window.yMin, window.yMax);
            place.xMax = place.xMin + width;
            place.yMax = place.yMin + height;
            if (data.m_bPlate)
            {
                // Keep the number clear even while it changes sides.
                if (IsOnArea(place, m_panels))
                {
                    place.xMin = own.xMin + name.xWay;
                    place.yMin = own.yMin + name.yWay;
                    place.xMax = place.xMin + width;
                    place.yMax = place.yMin + height;
                }
                m_panels.pop_back();
            }
            else if (!flight && c_bAlephRoom)
            {
                const float x = KeepBetween(std::floor(own.xMarker + name.xHome + 0.5f), width, window.xMin, window.xMax);
                const float y = KeepBetween(std::floor(own.yMarker + name.yHome + 0.5f), height, window.yMin, window.yMax);
                home.xMin = x - edge;
                home.yMin = y - rest - edge;
                home.xMax = x + width + edge;
                home.yMax = y + height + rest + edge;
                const float dx = place.xMin - x, dy = place.yMin - y;
                const float strength = AlephLineAlpha(dx, dy, 1.0f);
                if (strength > 0)
                    name.plateLine = GetNameLine(home, { true, dx, dy, name.motion.alpha, strength }, 0.5f * room.symbol + 2 * edge, true);
            }
            const float farther = GetWayToMarker(place) - GetWayToMarker(own);
            const float line = KeepBetween((farther - room.line) / (0.5f * room.line), 0.0f, 0.0f, 1.0f);
            m_steadyLooks[i] = { true, place.xMin - own.xMin, place.yMin - own.yMin, name.motion.alpha, line };
            if (!flight && (room.bFlying || data.m_bPlate))
                taken.push_back({ place.xMin, place.yMin, place.xMax, place.yMax });
            else
            {
                MarkerNameBox row = GetWider(place, edge);
                row.yMin -= rest;
                row.yMax += rest;
                if (flight && data.m_bPlate)
                {
                    // The plate and its number move and fade as one.
                    const NameArea& a = m_plates.at(data.m_objectID).plate.area;
                    row.xMin = std::min(row.xMin, std::floor(a.xMin));
                    row.yMin = std::min(row.yMin, std::floor(a.yMin));
                    row.xMax = std::max(row.xMax, std::ceil(a.xMax));
                    row.yMax = std::max(row.yMax, std::ceil(a.yMax));
                }
                const bool pointed = s_pointScene == GetWindow()->GetSceneCluster() &&
                    s_pointed.first == data.m_type && s_pointed.second == data.m_objectID;
                const bool keep = modernMap && (data.m_type == OT_station || data.m_type == OT_warp ||
                    data.m_symbol == RadarSymbol::Miner || data.m_symbol == RadarSymbol::Constructor || data.m_symbol == RadarSymbol::SpecialRock);
                rows.push_back({ row, &name.shift, i, pointed, m_steadyLooks[i], keep });
            }
        }

        const size_t firstName = taken.size();
        for (auto it = m_steadyNames.begin(); it != m_steadyNames.end(); )
        {
            SteadyName& name = it->second;
            name.alpha = NameAlpha(name.alpha, name.letters, room.seconds);
            if (!room.bFlying && !name.letters && name.alpha > 0)
                taken.push_back(name.lettersArea);
            if (!name.present)
                name.motion = StepName(name.motion, 0, 0, room.line, room.seconds, false);
            if (!name.present && !name.motion.started && name.alpha <= 0.0f)
                it = m_steadyNames.erase(it);
            else
                ++it;
        }

        if (!rows.empty())
        {
            const NameArea screen = { window.xMin - edge, window.yMin - rest - edge,
                                      window.xMax + edge, window.yMax + rest + edge };
            if (flight)
                SeparateFlightNames(rows, taken, screen, room);
            else
                SeparateMapNames(rows, taken, firstName, screen, room, plateIcons);
            for (const MapName& row : rows)
            {
                MarkerNameLook& look = m_steadyLooks[row.index];
                const TextData& data = *m_names[row.index].pdata;
                if (flight && data.m_bPlate && row.look.alpha > 0)
                {
                    AlephPlate plate = m_plates.at(data.m_objectID).plate;
                    const float dx = row.look.x - look.x, dy = row.look.y - look.y;
                    plate.area.xMin += dx;
                    plate.area.xMax += dx;
                    plate.area.yMin += dy;
                    plate.area.yMax += dy;
                    plate.alpha = row.look.alpha;
                    s_plates.push_back(plate);
                }
                if (look.x != row.look.x || look.y != row.look.y)
                    m_steadyNames[row.box.id].plateLine = {};
                look = row.look;
            }
        }

        const auto& looks = m_arranger.Arrange(ageBoxes, taken, window, room);
        for (size_t i = 0; i < ages.size(); i++)
            m_steadyLooks[ages[i]] = looks[i];
        return m_steadyLooks;
    }

    // A bar has two parts if it isn't full.
    static void DrawNameBar(Context* pcontext, float x, float y, float unit, float fraction, const Color& color, const Color& colorEmpty)
    {
        const float width = 16.0f * unit;
        const float height = 2.0f * unit;
        pcontext->FillRect(Rect(x - 1.0f, y - 1.0f, x + width + 1.0f, y + height + 1.0f), Color(0.0f, 0.0f, 0.0f, 0.8f * color.A()));
        pcontext->FillRect(Rect(x, y, x + width * fraction, y + height), color);
        if (fraction < 1.0f)
            pcontext->FillRect(Rect(x + width * fraction, y, x + width, y + height), colorEmpty);
    }

    // From the marker towards the middle of the screen, leaving room for the symbol.
    static Point NameCenter(const TextData& data, float width, float height, float symbol)
    {
        const float x = data.m_direction.X(), y = data.m_direction.Y();
        const float room = std::max(15.0f, symbol);
        const float tX = x == 0.0f ? FLT_MAX : (width + room) / fabsf(x);
        const float tY = y == 0.0f ? FLT_MAX : (height + room) / fabsf(y);
        const float t = std::min(tX, tY);
        return Point(data.m_position.X() + x * t * 0.5f, data.m_position.Y() + y * t * 0.5f);
    }

    struct MovingPlate
    {
        AlephPlate plate;
        NameMotion motion;
        float xWay = 0, yWay = 0;
        bool present = false;
    };
    std::map<ObjectID, MovingPlate> m_plates;

    void PlaceAlephPlates(const Point& image, const NameArea& window, const MarkerNameRoom& room, bool flight)
    {
        for (auto& each : m_plates)
            each.second.present = false;

        const float scale = GetAimScale(image.X(), image.Y()) / GetAimScale(1920, 1080);
        const int height = std::max(1, int(GetPlateSize(0, 0, scale).font + 0.5f));
        TRef<IEngineFont> font;
        for (TextDataList::Iterator iter(m_listTextData); !iter.End(); iter.Next())
        {
            TextData& data = iter.Value();
            if (!data.m_bPlate)
                continue;
            if (!data.m_pszName[0])
            {
                data.m_bPlate = false;
                continue;
            }
            if (!font)
                font = CreateEngineFont("Bahnschrift", height, 0, false, false, false);

            MovingPlate& saved = m_plates[data.m_objectID];
            saved.present = true;
            AlephPlate& plate = saved.plate;
            plate.text = data.m_pszName;
            data.m_pszName = c_pszEmpty;    // only the number and icons stay in the ordinary row
            plate.font = font;
            const auto extent = font->GetTextExtent(plate.text);
            const PlateSize size = GetPlateSize(float(extent.X()), float(extent.Y()), scale);
            plate.size = size;
            plate.letters = Point((size.width - extent.X()) / 2, (size.height - extent.Y()) / 2);

            const Point center = NameCenter(data, size.width, size.height, room.symbol);
            const NameArea own = PlacePlate(center.X() - size.width / 2, center.Y() - size.height / 2, size, window);
            MarkerNameBox place = { own.xMin, own.yMin, own.xMax, own.yMax };
            MoveOffAreas(place, m_panels, window, saved.xWay, saved.yWay, 2 * room.gap);
            saved.xWay = place.xMin - own.xMin;
            saved.yWay = place.yMin - own.yMin;
            const Point& marker = data.m_position;
            saved.motion = StepName(saved.motion, place.xMin - marker.X(), place.yMin - marker.Y(), room.line, room.seconds, true);
            plate.area = PlacePlate(floorf(marker.X() + saved.motion.x + 0.5f), floorf(marker.Y() + saved.motion.y + 0.5f), size, window);
            const NameArea& a = plate.area;
            if (IsOnArea({ a.xMin, a.yMin, a.xMax, a.yMax }, m_panels))
                plate.area = { place.xMin, place.yMin, place.xMax, place.yMax };
        }

        for (auto it = m_plates.begin(); it != m_plates.end(); )
        {
            MovingPlate& saved = it->second;
            if (!saved.present)
                saved.motion = StepName(saved.motion, 0, 0, room.line, room.seconds, false);
            if (!saved.motion.started)
            {
                it = m_plates.erase(it);
                continue;
            }
            saved.plate.alpha = saved.motion.alpha;
            if (!flight && saved.plate.alpha > 0)
                s_plates.push_back(saved.plate);
            ++it;
        }
    }

    void DrawModernNames(Context* pcontext, const Rect& rectImage)
    {
        const Point sizeImage = rectImage.Size();
        const bool bModern = GetWindow()->IsModernHUD();
        if (c_bSteadyNames)
        {
            const auto view = std::make_tuple(size_t(GetWindow()->GetSceneCluster()), GetWindow()->GetViewMode(),
                                              GetWindow()->GetCameraMode(), bModern, sizeImage.X(), sizeImage.Y());
            if (view != m_nameView)
            {
                ClearNames();
                m_nameView = view;
            }
        }

        TRef<IEngineFont> pfont;
        int heightFont;
        if (bModern)
        {
            heightFont = GetMarkerNameHeight(sizeImage.X(), sizeImage.Y());
            pfont = CreateEngineFont("Bahnschrift", heightFont, 0, false, false, false);
        }
        else
        {
            pfont = TrekResources::SmallFont();
            heightFont = pfont->GetHeight();
        }

        const float heightLine = float(pfont->GetHeight());
        const float unit = std::max(1.0f, float(floor(heightFont / 17.0f + 0.5f)));     // for the bars
        const float edge = std::max(1.0f, float(floor(heightFont / 20.0f + 0.5f)));
        const float rest = float(floor(heightLine / 8.0f));     // the letters don't fill a line up to its top and bottom
        const float xHalf = float(floor(sizeImage.X() * 0.5f - edge));
        const float yHalf = float(floor(sizeImage.Y() * 0.5f - edge));

        // The middle of a window with an odd size is between two pixels.
        const Point pointCenter = rectImage.Center();
        const Point pointMiddle = NameMiddle(rectImage);

        // away from the panels and from each other
        const float gap = float(floor(heightLine / 4.0f));
        m_panels.clear();
        for (const NameArea& area : PanelAreas::GetLast())
            m_panels.push_back(GetAreaFromMiddle(area, pointMiddle.X(), pointMiddle.Y(), rectImage.YMax(), gap));
        const auto now = std::chrono::steady_clock::now();
        const float seconds = c_bSteadyNames && m_timeNames == std::chrono::steady_clock::time_point() ? 0.0f :
            std::min(std::chrono::duration<float>(now - m_timeNames).count(), 1.0f);
        m_timeNames = now;
        const float sizeSymbol = GetRadarSymbolSize(GetAimScale(sizeImage.X(), sizeImage.Y()));
        const NameArea window = { -xHalf, rest - yHalf, xHalf, yHalf - rest };
        const MarkerNameRoom room = { gap, heightLine, sizeSymbol, seconds, !TrekWindow::CommandCamera(GetWindow()->GetCameraMode()) };
        const bool flight = c_bSteadyNames && bModern && room.bFlying && !GetWindow()->IsShowingLiveBase();
        if (c_bAlephPlate)
            PlaceAlephPlates(sizeImage, window, room, flight);

        std::vector<NameLayout>& names = m_names;
        std::vector<MarkerNameBox>& boxes = m_boxes;
        names.clear();
        boxes.clear();

        for (TextDataList::Iterator iter(m_listTextData); !iter.End(); iter.Next())
        {
            const TextData& data = iter.Value();
            NameLayout name;
            name.pdata = &data;

            // the name, the range and the bars
            float   widthText = 0.0f;
            float   heightText = 0.0f;
            if (data.m_pszName[0] != '\0')
            {
                widthText = float(pfont->GetTextExtent(data.m_pszName).X());
                heightText += heightLine;
            }
            name.strRange = GetNumberLine(data);
            if (!name.strRange.IsEmpty())
            {
                widthText = std::max(widthText, GetNumberLineWidth(pfont, data, name.strRange));
                heightText += heightLine;
            }
            if (HasNameBars(data))
            {
                const int cBars = (data.m_fill <= 1.0f ? 1 : 0) + (data.m_shield <= 1.0f ? 1 : 0) + (data.m_hull <= 1.0f ? 1 : 0);
                widthText = std::max(widthText, 16.0f * unit);
                heightText += cBars * 4.0f * unit;
            }

            // on the left, under each other: the icon of an order, the eye, and the time until a ship rips
            float   widthLeft = 0.0f;
            float   heightLeft = 0.0f;
            name.sizeIcon = std::ceil(1.1f * heightLine);
            const int cIcons = (GetOrderSymbol(data.m_cid) != RadarSymbol::None ? 1 : 0) + (data.m_bEye ? 1 : 0);
            if (cIcons > 0)
            {
                widthLeft = name.sizeIcon + 2.0f * unit;
                heightLeft = cIcons * name.sizeIcon;
            }
            if (data.m_ripTime > 0)
            {
                name.strRipTime = ZString(data.m_ripTime);
                widthLeft = std::max(widthLeft, float(pfont->GetTextExtent(name.strRipTime).X()) + 4.0f);
                heightLeft += heightLine;
            }

            const float width = widthLeft + widthText;
            const float height = std::max(heightLeft, heightText);
            name.plateOnly = data.m_bPlate && height == 0;
            if (!flight && name.plateOnly)
                continue;

            Point center = NameCenter(data, width, height, sizeSymbol);
            if (data.m_bPlate)
            {
                const NameArea& plate = m_plates.at(data.m_objectID).plate.area;
                center = Point((plate.xMin + plate.xMax) / 2, plate.yMin - gap - height / 2);
            }
            const float x = center.X(), y = center.Y();
            const bool bSteady = c_bSteadyNames && data.m_rank != nameOfAge;
            const float left = KeepBetween(x - width * 0.5f, width, -xHalf, xHalf);
            const float bottom = KeepBetween(y - height * 0.5f, height, -yHalf, yHalf);
            name.left = bSteady ? left : std::floor(left);
            name.top = (bSteady ? bottom : std::floor(bottom)) + height;
            name.xText = name.left + widthLeft;
            names.push_back(name);

            MarkerNameRank rank = data.m_rank;
            if (flight && rank < nameOfMarked)
            {
                if (data.m_type == OT_warp)
                    rank = nameOfAleph;
                else if (rank == nameOfOurs && data.m_type != OT_ship && data.m_type != OT_station)
                    rank = nameOfOther;
            }
            if (!c_bSteadyNames && c_bNameLevels && rank != nameOfAge && data.m_pszName[0] != '\0')
                rank = std::max(rank, nameOfOrder);
            boxes.push_back({ name.left, name.top - height + rest, name.left + width, name.top - rest, rank, data.m_distance, data.m_id,
                              data.m_position.X(), data.m_position.Y() });
            if (name.plateOnly)
            {
                const NameArea& a = m_plates.at(data.m_objectID).plate.area;
                MarkerNameBox& box = boxes.back();
                box.xMin = std::floor(a.xMin);
                box.yMin = std::floor(a.yMin);
                box.xMax = std::ceil(a.xMax);
                box.yMax = std::ceil(a.yMax);
            }
        }

        m_boxesBefore = boxes;
        const std::vector<MarkerNameLook>& looks = c_bSteadyNames ? PlaceSteadyNames(window, room, edge, rest, flight) :
            m_arranger.Arrange(boxes, m_panels, window, room);

        pcontext->PushState();
        pcontext->Translate(pointMiddle - pointCenter);

        const float plateWidth = std::max(1.0f, c_alephLine * GetAimScale(sizeImage.X(), sizeImage.Y()) / GetAimScale(1920, 1080));
        for (size_t i = 0; i < names.size(); i++)   // under all of the names
        {
            const TextData& data = *names[i].pdata;
            NameLine line = GetNameLine(m_boxesBefore[i], looks[i], 0.5f * sizeSymbol + 2.0f * edge);
            float alpha = flight ? looks[i].alpha : 1.0f;   // the arranger already faded its lines
            if (!flight && c_bSteadyNames && data.m_rank != nameOfAge)
            {
                SteadyName& saved = m_steadyNames[data.m_id];
                alpha = looks[i].alpha;
                if (saved.plateLine.aleph && looks[i].bPlace)
                    line = saved.plateLine;
                if (saved.letters && looks[i].bPlace)
                {
                    saved.line = line;
                    alpha = saved.alpha;
                }
            }
            DrawNameLine(pcontext, line, line.aleph ? plateWidth : edge, data.m_colorName, alpha);
        }
        if (!flight && c_bSteadyNames)
        {
            // Fading plate lines also go under all the letters.
            if (c_bAlephRoom)
            {
                for (const auto& each : m_steadyNames)
                {
                    const SteadyName& saved = each.second;
                    if (!saved.letters && saved.alpha > 0.0f && saved.line.aleph)
                        DrawNameLine(pcontext, saved.line, plateWidth, saved.color, saved.alpha);
                }
            }
            for (const auto& each : m_steadyNames)
            {
                const SteadyName& saved = each.second;
                if (!saved.letters && saved.alpha > 0.0f)
                {
                    if (!saved.line.aleph)
                        DrawNameLine(pcontext, saved.line, saved.edge, saved.color, saved.alpha);
                    pcontext->SetBlendMode(BlendModeSourceAlpha);
                    const Color color(saved.color.R(), saved.color.G(), saved.color.B(), saved.alpha);
                    DrawNameText(pcontext, saved.font, color, saved.position, saved.text, saved.edge);
                }
            }
        }
        for (size_t i = 0; i < names.size(); i++)
        {
            if (looks[i].alpha <= 0.0f)
                continue;
            NameLayout name = names[i];
            name.left += looks[i].x;
            name.xText += looks[i].x;
            name.top += looks[i].y;
            float letters = looks[i].alpha;
            const TextData& data = *name.pdata;
            if (!flight && c_bSteadyNames && data.m_rank != nameOfAge && data.m_pszName[0] != '\0')
            {
                SteadyName& saved = m_steadyNames[data.m_id];
                if (saved.text != data.m_pszName)
                    saved.text = ZString(data.m_pszName);
                saved.position = Point(name.xText, name.top - heightLine);
                if (!room.bFlying)
                    saved.lettersArea = { name.xText - edge, name.top - heightLine - edge,
                                          m_boxesBefore[i].xMax + looks[i].x + edge, name.top + edge };
                saved.color = data.m_colorName;
                saved.font = pfont;
                saved.edge = edge;
                letters = saved.alpha;
            }
            DrawModernName(pcontext, pfont, name, unit, edge, looks[i].alpha, letters);
        }

        pcontext->PopState();
        names.clear();
        m_listTextData.SetEmpty();
    }

    // From a name that had to move to its marker. radius is where it ends, from the marker's middle.
    static NameLine GetNameLine(const MarkerNameBox& box, const MarkerNameLook& look, float radius, bool aleph = false)
    {
        if (look.line <= 0.0f)
            return {};
        const float x = KeepBetween(box.xMarker, 0.0f, box.xMin + look.x, box.xMax + look.x) - box.xMarker;
        const float y = KeepBetween(box.yMarker, 0.0f, box.yMin + look.y, box.yMax + look.y) - box.yMarker;
        const float length = sqrtf(x * x + y * y);
        if (!aleph && length <= radius)
            return {};
        if (length <= 0)
            return { {}, {}, {}, 0, aleph };
        if (length <= radius)
            radius = length / 2;
        return { Point(box.xMarker, box.yMarker), Point(x * radius / length, y * radius / length), Point(x, y), look.line, aleph };
    }

    static void DrawNameLine(Context* pcontext, const NameLine& line, float width, const Color& color, float alpha)
    {
        const float strength = line.strength * alpha;
        if (strength <= 0.0f)
            return;
        AimShape shape;
        shape.AddLine(line.start.X(), line.start.Y(), line.end.X(), line.end.Y(), 3.0f * width, { 0.0f, 0.0f, 0.0f, 0.5f * strength });
        shape.AddLine(line.start.X(), line.start.Y(), line.end.X(), line.end.Y(), width, { color.R(), color.G(), color.B(), 0.8f * strength });
        DrawShape(pcontext, shape, line.marker);
    }

    static bool HasNameBars(const TextData& data)
    {
        return (data.m_hull <= 1.0f) || (data.m_fill <= 1.0f);
    }

    // alpha is less than 1 while the name comes or goes.
    void DrawModernName(Context* pcontext, IEngineFont* pfont, const NameLayout& name, float unit, float edge, float alpha, float letters)
    {
        const TextData& data = *name.pdata;
        const float heightLine = float(pfont->GetHeight());
        const Color color(data.m_colorName.R(), data.m_colorName.G(), data.m_colorName.B(), alpha);

        float   y = name.top;
        // an order that nobody took yet is darker
        const float brightness = data.m_cmd == c_cmdQueued ? 0.6f : 1.0f;
        const struct { RadarSymbol symbol; Color color; } icons[] =
        {
            { GetOrderSymbol(data.m_cid), Color(brightness * color.R(), brightness * color.G(), brightness * color.B()) },
            { data.m_bEye ? RadarSymbol::Eye : RadarSymbol::None, color }
        };
        for (const auto& icon : icons)
        {
            if (icon.symbol != RadarSymbol::None && alpha > 0.5f)
            {
                DrawRadarSymbol(pcontext, { icon.symbol }, icon.color, name.sizeIcon, Point(name.left + name.sizeIcon / 2.0f, y - name.sizeIcon / 2.0f));
                y -= name.sizeIcon;
            }
        }

        pcontext->SetBlendMode(BlendModeSourceAlpha);
        if (data.m_ripTime > 0)
            DrawNameText(pcontext, pfont, color, Point(name.left, y - heightLine), name.strRipTime, edge);

        y = name.top;
        if (data.m_pszName[0] != '\0')
        {
            y -= heightLine;
            const Color colorText(color.R(), color.G(), color.B(), letters);
            DrawNameText(pcontext, pfont, colorText, Point(name.xText, y), ZString(data.m_pszName), edge);
        }
        if (!name.strRange.IsEmpty())
        {
            y -= heightLine;
            DrawNameText(pcontext, pfont, color, Point(name.xText, y), name.strRange, edge);
        }

        if (HasNameBars(data))
        {
            CD3DDevice9::Get()->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
            const struct { float fraction; Color colorEmpty; } bars[] =
            {
                { data.m_fill,   Color(0.333f, 0.0f, 0.0f, alpha) },
                { data.m_shield, Color(1.0f,   0.0f, 0.0f, alpha) },
                { data.m_hull,   Color(1.0f,   0.0f, 0.0f, alpha) }
            };
            for (const auto& bar : bars)
            {
                if (bar.fraction <= 1.0f)
                {
                    y -= 4.0f * unit;
                    DrawNameBar(pcontext, name.xText, y, unit, bar.fraction, color, bar.colorEmpty);
                }
            }
            CD3DDevice9::Get()->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Render the image
    //
    //////////////////////////////////////////////////////////////////////////////

    void Render(Context* pcontext)
    {
        if (c_bAlephPlate)
        {
            s_plates.clear();
            s_plateAreas.clear();
            s_plateViewport = GetViewport();
            s_plateScene = GetWindow()->GetSceneCluster();
        }

		if (m_radarLOD != c_rlNone)
        {
            //
            // Use flat shading
            //
            pcontext->SetShadeMode(ShadeModeFlat);
            pcontext->SetLinearFilter(false, true);
            CD3DDevice9::Get()->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP );
            CD3DDevice9::Get()->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP );
            CD3DDevice9::Get()->SetSamplerState(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP );

			//
			// Shrink the rect size by half the size of the gauge bitmap
			// and center the rect around the origin
			//
            Rect  rectImage   = GetViewRect()->GetValue();
            {
			    Point pointCenter = rectImage.Center();

			    pcontext->Translate(pointCenter);
            }

			//
			// Draw the round border if appropriate
            //
            if (GetWindow ()->GetRoundRadarMode ())
			    RenderRoundBorder (pcontext, rectImage);

			//
			// Draw some Blips
            //

			DrawLostShips(pcontext, rectImage);     // under the ships that we see
			RenderBlips(pcontext, rectImage);

            //
            // Draw the text
            //

            if (c_bSteadyNames || GetWindow()->IsModernHUD())
                DrawModernNames(pcontext, rectImage);   // this leaves nothing for the loop below

            TRef<IEngineFont> pfont = TrekResources::SmallFont();

            float heightFont = float(pfont->GetHeight());

            TextDataList::Iterator iter(m_listTextData);
            while (!iter.End())
            {
                const TextData& data = iter.Value();

                float   lines = 0.0f;
                float   width = 0.0f;
                if (data.m_pszName[0] != '\0')
                {
                    float   w = (float)(pfont->GetTextExtent(data.m_pszName).X());
                    if (w > width)
                        width = w;

                    lines += 1.0f;
                }

                const ZString strRange = GetNumberLine(data);
                if (!strRange.IsEmpty())
                {
                    float   w = GetNumberLineWidth(pfont, data, strRange);
                    if (w > width)
                        width = w;

                    lines += 1.0f;
                }

                if (data.m_shield <= 1.0f)
                {
                    lines += 0.5f;
                }
                if (data.m_hull <= 1.0f)
                {
                    lines += 0.5f;
                }
                if (data.m_fill <= 1.0f)
                {
                    lines += 0.5f;
                }

                Surface*    psurfaceIcon = NULL;
                float       xshift = 0;
                float       ripShiftConstant = 4.0f;
                float       ripShift = 0;
                Point       size;
                char        szRipTime[5];

                //go through the possible left-side information:
                //CMD icon, Eye Icon, and/or rip time
                //Take greatest x component and add it to width
                
                if (data.m_cid != c_cidNone)
                {
                    assert (data.m_cid >= 0);
                    assert (data.m_cid < c_cidMax);
                    psurfaceIcon = (data.m_cmd != c_cmdQueued) ? m_psurfaceAccepted[data.m_cid] : m_psurfaceQueued[data.m_cid];
                    if (psurfaceIcon)
                    {
                        size   = Point::Cast(psurfaceIcon->GetSize());
                        xshift = size.X();
                        width += xshift;
                    }
                }

                if (data.m_bEye)
                {
                    size = Point::Cast(m_psurfaceEye->GetSize());
                    float w = size.X();
                    if (w > xshift)
                    {
                        width -= xshift;
                        xshift = w;
                        width += xshift;
                    }
                }

                if (data.m_ripTime > 0)
                {
                    _itoa(data.m_ripTime, szRipTime, 10);
                    ripShift = (float)(pfont->GetTextExtent(szRipTime).X()) + ripShiftConstant;
                    if (ripShift > xshift)
                    {
                        width -= xshift;
                        xshift = ripShift;
                        width += xshift;
                    }
                }

                if (psurfaceIcon || data.m_bEye || (data.m_ripTime > 0))
                    lines += 1.0f;

                //Find the offset to center the text at position + offset
                Point   offset(data.m_position.X() - 0.5f * width, data.m_position.Y() + heightFont * 0.5f * (lines - 2.0f));

                //Adjust the offset by the amount required to move a point from the center to the edge
                //in the specified direction
                {
                    float   w = width + 15.0f;
                    float   h = heightFont * lines + 15.0f;

                    float   x = data.m_direction.X();
                    float   y = data.m_direction.Y();

                    if (x == 0.0f)
                        y = (y < 0.0f) ? -h : h;
                    else if (y == 0.0f)
                        x = (x <= 0.0f) ? -w : w;
                    else
                    {
                        float   tX = w / float(fabs(x));
                        float   tY = h / float(fabs(y));
                        float   tMin = (tX < tY) ? tX : tY;

                        x *= tMin;
                        y *= tMin;
                    }

                    offset.SetX(offset.X() + x * 0.5f);
                    offset.SetY(offset.Y() + y * 0.5f);

                    if (psurfaceIcon || data.m_bEye || (data.m_ripTime > 0)) { //if we are drawing things to the left of name, hull, shield, do the x and y offsets together
                        //Student TODO: Fix x centering on ripTime //Student Note 9/20/2022 I might have fixed this?
                        BlendMode previousBlendMode = pcontext->GetBlendMode(); //blend mode might already be this, but being explicit and allowing other things to exist
                        pcontext->SetBlendMode(BlendModeAdd);
                        
                        float maxy = 0.0f; //this keeps the left-side icons from being too low. Also handy to use to check if there are other icons.
                        float yshift = 0.0f;
                        
                        offset.SetX(offset.X() + xshift * 0.5f); //move halfway in. 
                        
                        if (psurfaceIcon)
                        {
                            pcontext->DrawImage3D(psurfaceIcon, data.m_color, true, offset);
                            float height = psurfaceIcon->GetSize().Y();
                            offset.SetY(offset.Y() - height);
                            yshift += height;
                            if (height > maxy)
                                maxy = height;
                        }

                        if (data.m_bEye) //Student 7/3/2022 moving eye drawing here, want to draw below psurfaceIcon if it exists 7/4/2022 altering
                        {
                            /*float shiftx = m_psurfaceEye->GetSize().X() * 0.5f;
                            float shifty = 0.0f;
                            offset.SetX(offset.X() - shiftx);
                            if (psurfaceIcon)
                            {
                                //offset.SetX(offset.X() - shiftx);
                                //shifty = psurfaceIcon->GetSize().Y();
                            }
                            else
                            {
                                //offset.SetX(offset.X() + shiftx);
                            }*/
                             //shift down if there is a command icon
                            pcontext->DrawImage3D(m_psurfaceEye, data.m_color, true, offset);
                            float height = m_psurfaceEye->GetSize().Y();
                            offset.SetY(offset.Y() - height);
                            yshift += height;
                            if (height > maxy)
                                maxy = height;
                            //offset.SetX(offset.X() + shiftx);
                            //offset.SetY(offset.Y() + shifty); //reset to before
                        }

                        if (data.m_ripTime > 0)
                        {
                            float shift = 0;
                            float yoffset = 0;
                            //offset.SetY(offset.Y() - yshift * 0.5f);
                            if (maxy == 0.0f) //if we are only showing rip time, move it down so it does not collide with name
                            {
                                offset.SetY(offset.Y() - heightFont * 0.5f);
                                yshift += heightFont * 0.5f;
                            }
                            else
                            {
                                if (data.m_ripTime < 10) //if ripTime is in single digits, center it (2 digits is fine,
                                {                        //3 digits is greater than the x length of other icons 
                                                         //(and also should rarely if ever come up)). Also, if only one, don't screw with it.
                                    shift = (ripShift - ripShiftConstant) * 0.5f;
                                }

                                offset.SetY(offset.Y() - yoffset); //help reduce collisions with cmd icon.
                                yshift += yoffset;
                            }
                            offset.SetX(offset.X() - xshift * 0.5f + shift); //Draw String draws from the left side, not the center,
                                                                             //unlike the other left-side icons. So we move it back.

                            pcontext->DrawString(pfont, data.m_color, offset, ZString(szRipTime));
                            //yshift += heightFont;
                            offset.SetX(offset.X() + xshift * 0.5f - shift);
                        }

                        offset.SetY(offset.Y() + yshift - maxy * 0.5f);
                        offset.SetX(offset.X() + xshift * 0.5f);
                        pcontext->SetBlendMode(previousBlendMode);
                    }
                }

                
                if (data.m_pszName[0] != '\0')
                {
                    pcontext->DrawString(pfont, data.m_color, offset, ZString(data.m_pszName));
                    offset.SetY(offset.Y() - heightFont);
                }

                if (!strRange.IsEmpty())
                {
                    pcontext->DrawString(pfont, data.m_color, offset, strRange);
                    offset.SetY(offset.Y() - heightFont);
                }

                if ((data.m_hull <= 1.0f) || (data.m_fill <= 1.0f))
                {
                    CD3DDevice9::Get()->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, FALSE ); //8/8/09 Imago
                    const float c_width = 16.0f;

                    float   xOffset = float(floor(offset.X()));
                    float   yOffset = float(floor(offset.Y() + heightFont - 4.0f));

                    // draw the ore fill state if needed
                    if (data.m_fill <= 1.0f)
                    {
                        Rect    rectFill  (xOffset, yOffset, xOffset + (c_width * data.m_fill), yOffset + 2.0f);
                        pcontext->FillRect (rectFill, data.m_color);
                        // if the value isn't 1.0f, the bar has two parts, here we draw the "empty" part
                        if (data.m_fill < 1.0f)
                        {
                            rectFill.SetXMin(rectFill.XMax());
                            rectFill.SetXMax(xOffset + c_width);
                            pcontext->FillRect(rectFill, Color(0.333f, 0.0f, 0.0f));
                        }
                        yOffset -= 4.0f;
                    }

                    // if shield is valid, draw it and update the hull bar location
                    if (data.m_shield <= 1.0f)
                    {
                        Rect    rectShield (xOffset, yOffset, xOffset + c_width * data.m_shield, yOffset + 2.0f);
                        pcontext->FillRect (rectShield, data.m_color);
                        // if the value isn't 1.0f, the bar has two parts, here we draw the "empty" part
                        if (data.m_shield < 1.0f)
                        {
                            rectShield.SetXMin(rectShield.XMax());
                            rectShield.SetXMax(xOffset + c_width);
                            pcontext->FillRect(rectShield, Color(1.0f, 0.0f, 0.0f));
                        }
                        yOffset -= 4.0f;
                    }

                    // if hull is valid, so draw it and update the hull bar location
                    if (data.m_hull <= 1.0f)
                    {
                        Rect    rectHull  (xOffset, yOffset, xOffset + c_width * data.m_hull,   yOffset + 2.0f);
                        pcontext->FillRect(rectHull, data.m_color);
                        // if the value isn't 1.0f, the bar has two parts, here we draw the "empty" part
                        if (data.m_hull < 1.0f)
                        {
                            rectHull.SetXMin(rectHull.XMax());
                            rectHull.SetXMax(xOffset + c_width);
                            pcontext->FillRect(rectHull, Color(1.0f, 0.0f, 0.0f));
                        }
                    }
                    CD3DDevice9::Get()->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, TRUE ); //8/8/09 Imago
                }

                iter.Next();
            }

            m_listTextData.SetEmpty();
            CD3DDevice9::Get()->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP );
            CD3DDevice9::Get()->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP );
            CD3DDevice9::Get()->SetSamplerState(0, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP );
        }
    }
};

Color RadarImageImpl::s_colorNeutral(1, 1, 1);
Color RadarImageImpl::s_colorCash(1.0f, 0.8f, 0.2f);
// "accent" and "alert" in ../Artwork/global/colors.lua
Color RadarImageImpl::s_colorFriend(0x62 / 255.0f, 0xe6 / 255.0f, 0xe2 / 255.0f);
Color RadarImageImpl::s_colorEnemy(0xff / 255.0f, 0x7d / 255.0f, 0x8c / 255.0f);

//////////////////////////////////////////////////////////////////////////////
//
// RadarImage Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<RadarImage> RadarImage::Create(Modeler* pmodeler, Viewport* pviewport)
{
    return new RadarImageImpl(pmodeler, pviewport);
}

Color GetPanelColor(ImodelIGC* pmodel, const Color& colorSide)
{
    IsideIGC* const pside = pmodel ? pmodel->GetSide() : NULL;
    IsideIGC* const psideMine = trekClient.GetSide();
    switch (GetMarkerColor(GetWindow()->IsModernMarkerColors(), pside != NULL, pside == psideMine,
                           pside && psideMine && pside->AlliedSides(pside, psideMine), false))
    {
        case MarkerColor::Friend:   return RadarImageImpl::s_colorFriend;
        case MarkerColor::Enemy:    return RadarImageImpl::s_colorEnemy;
        default:                    return colorSide;
    }
}
