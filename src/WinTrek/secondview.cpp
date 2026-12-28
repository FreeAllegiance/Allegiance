#include "pch.h"
#include "cmdview.h"
#include "teamcolor.h"
#include "drawshape.h"
#include "lookhere.h"
#include "radarimage.h"
#include "secondview.h"
#include "symbolpictures.h"
#include <flyingtext.h>
#include <markernames.h>
#include <radarmarks.h>
#include <shipviews.h>

namespace {

const float c_radiusGrid = 7500.0f;             // of the map, as the large one has it
const float c_radiusShipTrail = 1.0f;           // in pixels: below this only the trail of a ship is drawn
const float c_plainRockRadius = 1.5f;
const float c_sizeTargetMark = 28.0f;

// The sector's own pictures of planets, from our camera
class SecondPosters : public Image
{
private:
    bool                m_darken = false;
    TRef<PosterImage>   m_pposters;
    TRef<Viewport>      m_pviewport;

public:
    SecondPosters(Viewport* pviewport) :
        m_pviewport(pviewport)
    {
    }

    void Darken(bool darken) { m_darken = darken; }
    void SetPosters(PosterImage* pposters) { m_pposters = pposters; }

    void Render(Context* pcontext) override
    {
        if (m_pposters) {
            pcontext->PushState();      // it leaves its own scale behind, and the shade below needs ours
            m_pposters->RenderFor(pcontext, m_pviewport);
            pcontext->PopState();
        }
        if (m_darken) {
            pcontext->PushState();
            pcontext->SetBlendMode(BlendModeSourceAlpha);
            pcontext->FillRect(m_pviewport->GetViewRect()->GetValue(), Color(0.0f, 0.0f, 0.0f, 0.45f));
            pcontext->PopState();
        }
    }

    ZString GetFunctionName() override { return "SecondPosters"; }
};

// What is over the picture: where the pilot's guns point and the target, or a mark for each thing on the map
class SecondMarks : public Image
{
private:
    LivePicture         m_picture;
    TRef<IclusterIGC>   m_pcluster;
    TRef<Camera>        m_pcamera;
    TRef<RectValue>     m_prect;
    ReadyShapes         m_shapes;
    std::vector<SmallMapMark> m_marks;
    TRef<IEngineFont>   m_pfont;
    int                 m_heightFont = 0;
    Point               m_nameMoved = Point(0.0f, 0.0f);    // how far the target's name was moved off the gauges in the last frame

    float GetScale() const
    {
        const Rect& rect = GetWindow()->GetScreenRectValue()->GetValue();
        return GetAimScale(rect.XSize(), rect.YSize()) * m_picture.marks;
    }

    // False if it is behind the camera
    bool GetPoint(const Vector& position, Point& point)
    {
        if (!m_pcamera->TransformLocalToImage(position, point))
            return false;
        point = m_prect->GetValue().TransformNDCToImage(point);
        return true;
    }

    float GetRadius(ImodelIGC* pmodel)
    {
        const float distance = (pmodel->GetPosition() - m_pcamera->GetPosition()).Length();
        return distance <= pmodel->GetRadius() ? m_prect->GetValue().XSize()
            : m_prect->GetValue().XSize() / m_picture.fov * asinf(pmodel->GetRadius() / distance);
    }

    // Under the mark, which reaches this far from the point
    void DrawName(Context* pcontext, const Point& point, float reachMark, const ShapeColor& color, const ZString& str)
    {
        const Rect& rectScreen = GetWindow()->GetScreenRectValue()->GetValue();
        const int height = GetMarkerNameHeight(rectScreen.XSize(), rectScreen.YSize());
        if (!m_pfont || m_heightFont != height) {
            m_heightFont = height;
            m_pfont = CreateEngineFont("Bahnschrift", height, 0, false, false, false);
        }
        const Rect& rect = m_prect->GetValue();
        const float width = float(m_pfont->GetTextExtent(str).X()), heightLine = float(m_pfont->GetHeight());
        const float xStart = std::max(rect.XMin() + 4.0f, std::min(rect.XMax() - 4.0f - width, point.X() - width / 2.0f));
        const float yStart = std::max(rect.YMin() + 4.0f, point.Y() - reachMark - heightLine);

        const Point middle = rect.Center(), from = point - middle;
        const float half = reachMark - 1.0f;    // the name touches it
        MarkerNameBox name = { xStart - middle.X(), yStart - middle.Y(), xStart - middle.X() + width, yStart - middle.Y() + heightLine, nameOfTarget, 0.0f, 0 };
        MoveOffViewGauges(name, { from.X() - half, from.Y() - half, from.X() + half, from.Y() + half },
            GetViewGaugesReach(m_picture.gauges, rectScreen.XSize(), rectScreen.YSize()), std::max(2.0f, 4.0f * GetScale()),
            { rect.XMin() + 4.0f - middle.X(), rect.YMin() + 4.0f - middle.Y(), rect.XMax() - 4.0f - middle.X(), rect.YMax() - 4.0f - middle.Y() },
            m_nameMoved.X(), m_nameMoved.Y());
        const float x = name.xMin + middle.X(), y = name.yMin + middle.Y();
        m_nameMoved = Point(x - xStart, y - yStart);
        pcontext->PushState();
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        pcontext->DrawString(m_pfont, Color(color.red, color.green, color.blue), Point(floorf(x), floorf(y)), str);
        pcontext->PopState();
    }

    // Around the target, or an arrow at the edge if it is outside the picture
    void DrawTarget(Context* pcontext, ImodelIGC* ptarget, const Vector& positionFrom)
    {
        const float scale = GetScale();
        const Rect& rect = m_prect->GetValue();
        IsideIGC* pside = ptarget->GetSide();
        const ShapeColor color = MakeShapeColor(GetPanelColor(ptarget, pside ? GetTeamColor(pside) : Color::White()));
        Point point;
        if (GetPoint(ptarget->GetPosition(), point) && rect.Inside(point)) {
            const float radius = std::min(GetRadius(ptarget), 0.4f * std::min(rect.XSize(), rect.YSize()));
            DrawShape(pcontext, GetRadarMark(RadarMark::Target, radius, c_sizeTargetMark * m_picture.marks, scale, color), point);
            const float range = (ptarget->GetPosition() - positionFrom).Length();
            const float below = GetMarkDistance(radius, c_sizeTargetMark * m_picture.marks, scale) + 8.0f * scale;
            if (m_picture.bDocked && GetWindow()->IsModernHUD()) {
                const float reach = GetMarkDistance(radius, c_sizeTargetMark * m_picture.marks, scale)
                    + GetMarkDistance(0.0f, c_sizeTargetMark * m_picture.marks, scale);
                m_marks.push_back({ point, reach, Color::White(), ZString(), 0 });
                return;     // the frame is enough: its name would lie on those that DockedMap places
            }
            DrawName(pcontext, point, below, color,
                ZString(GetModelName(ptarget)) + "  " + ZString(RoundFlyingNumber(range)));
            return;
        }
        Vector direction = m_pcamera->TransformLocalToEye(ptarget->GetPosition());
        const float length = sqrtf(direction.x * direction.x + direction.y * direction.y);
        if (length > 0.0f) {
            const Point way(direction.x / length, direction.y / length);
            const float reach = 0.38f * std::min(rect.XSize(), rect.YSize());
            if (m_picture.bDocked && GetWindow()->IsModernHUD())
                m_marks.push_back({ rect.Center() + reach * way, 20.0f * scale, Color::White(), ZString(), 0 });
            DrawShape(pcontext, GetArrow(way.X(), way.Y(), 20.0f * scale, color, GetSeaShapeColor(0.85f)), rect.Center() + reach * way);
        }
    }

    // The same marks as in the cockpit, see indicator.cpp
    void DrawPilot(Context* pcontext, IshipIGC* pshipSource, ImodelIGC* ptarget)
    {
        const float scale = GetScale();
        const Rect& rect = m_prect->GetValue();
        Point point;

        const Vector& velocity = pshipSource->GetVelocity();
        if (velocity.LengthSquared() > 0.25f && m_pcamera->TransformDirectionToImage(velocity, point)) {
            point = rect.TransformNDCToImage(point);
            if (rect.Inside(point))
                DrawShape(pcontext, m_shapes.Get({ 1.0f, scale }, [&]() { return GetMotionMark(scale, MakeShapeColor(0xffffff)); }), point);
        }

        if (ptarget) {
            DrawTarget(pcontext, ptarget, pshipSource->GetPosition());

            IshipIGC* pshipParent = trekClient.GetShip()->GetParentShip();
            const Mount turret = trekClient.GetShip()->GetTurretID();
            IweaponIGC* pweapon = !pshipParent ? trekClient.GetWeapon()
                : turret != NA ? (IweaponIGC*)pshipParent->GetMountedPart(ET_Weapon, turret) : NULL;
            IsideIGC* const pside = trekClient.GetSide();
            const bool bFriend = ptarget->GetSide() == pside || IsideIGC::AlliedSides(ptarget->GetSide(), pside);
            if (pweapon && bFriend == (pweapon->GetProjectileType()->GetPower() < 0.0f)) {
                Vector lead;
                const float seconds = solveForLead(pshipSource, ptarget, pweapon, &lead);
                if (m_pcamera->TransformDirectionToImage(lead, point) && HasLeadIndicator(pshipSource, ptarget)) {
                    point = rect.TransformNDCToImage(point);
                    // green and red, as in the cockpit (indicator.cpp)
                    const ShapeColor color = seconds <= pweapon->GetLifespan() ? ShapeColor{ 131.0f / 255.0f, 230.0f / 255.0f, 0.0f, 1.0f }
                                                                               : ShapeColor{ 1.0f, 0.0f, 0.0f, 1.0f };
                    if (rect.Inside(point))
                        DrawShape(pcontext, m_shapes.Get({ 2.0f, scale, color.red, color.green }, [&]() { return GetLeadMark(scale, color); }), point);
                }
            }
        }

        DrawShape(pcontext, m_shapes.Get({ 3.0f, scale },
            [&]() { return GetCrosshair(scale, GetSoftShapeColor(0.6f), GetSoftShapeColor(1.0f), MakeShapeColor(0xffffff)); }), rect.Center());
    }

    int NameWeight(ImodelIGC* model)
    {
        switch (model->GetObjectType()) {
            case OT_station: return model->GetSide() == trekClient.GetSide() ? 5 : 4;
            case OT_warp: return 3;
            case OT_ship: {
                const auto pilot = ((IshipIGC*)model)->GetPilotType();
                return pilot == c_ptMiner || pilot == c_ptBuilder ? 2 : 0;
            }
            case OT_asteroid: return 1;   // plain rocks have no symbol
            default: return 0;
        }
    }

    void DrawMapSymbols(Context* pcontext, IshipIGC* source)
    {
        const Rect& view = GetWindow()->GetViewport()->GetViewRect()->GetValue();
        const float size = std::max(11.0f, 0.65f * GetRadarSymbolSize(GetAimScale(view.XSize(), view.YSize())));
        for (ModelLinkIGC* link = m_pcluster->GetPickableModels()->first(); link; link = link->next()) {
            ImodelIGC* model = link->data();
            const ObjectType type = model->GetObjectType();
            if (type != OT_ship && type != OT_station && type != OT_warp && type != OT_asteroid && type != OT_probe)
                continue;
            Point point;
            if (model == source || !model->GetVisibleF() || (type == OT_ship && ((IshipIGC*)model)->GetParentShip())
                || !GetPoint(model->GetPosition(), point) || !m_prect->GetValue().Inside(point))
                continue;

            const RadarSymbolInfo current = GetModelSymbol(model);
            if (current.symbol == RadarSymbol::Rock) {
                const float radius = GetRadius(model);
                if (radius < c_plainRockRadius)
                    DrawShape(pcontext, m_shapes.Get({ 8.0f }, []() {
                        AimShape shape;
                        shape.AddDot(c_plainRockRadius, MakeShapeColor(0xffffff, 0.4f));
                        return shape;
                    }), point);
                continue;               // a name may lie on a plain rock, or there is no room for any
            }

            Surface* icon = (Surface*)model->GetIcon();
            const RadarSymbolInfo symbol = GetThingSymbol(icon, current, true);
            IsideIGC* side = model->GetSide();
            const Color color = GetPanelColor(model, side ? GetTeamColor(side) : Color::White());
            float half;
            if (symbol.symbol != RadarSymbol::None) {
                const float width = symbol.bSmall ? std::max(size, 11.0f / 0.8f) : size;
                half = DrawRadarSymbol(pcontext, symbol, color, width, point);
            } else if (icon) {
                // F3 keeps the old picture when there is no drawing for it.
                const float scale = size / float(std::max(1, std::max(icon->GetSize().X(), icon->GetSize().Y())));
                pcontext->PushState();
                pcontext->SetBlendMode(BlendModeAdd);
                pcontext->Translate(point);
                pcontext->Scale(Point(scale, scale));
                pcontext->DrawImage3D(icon, color, true);
                pcontext->PopState();
                half = size / 2;
            } else if (current.symbol != RadarSymbol::None)
                half = DrawRadarSymbol(pcontext, current, color, size, point);
            else
                continue;
            if (m_picture.bDocked) {
                const int weight = NameWeight(model);
                m_marks.push_back({ point, half, color, weight ? ZString(GetModelName(model)) : ZString(), weight });
            }
        }
    }

    void DrawClassicMap(Context* pcontext, IshipIGC* pshipSource, float unit)
    {
        const Rect& rect = m_prect->GetValue();
        Point point;
        for (ModelLinkIGC* l = m_pcluster->GetPickableModels()->first(); l != NULL; l = l->next()) {
            ImodelIGC* pmodel = l->data();
            const ObjectType type = pmodel->GetObjectType();
            if (c_bSmallPick && m_picture.bPickRocks && type == OT_asteroid) {
                float radius;
                if (SectorMark(pmodel, point, radius) && radius < CmdViewMaxIconScreenSize) {
                    const ShapeColor color = GetSoftShapeColor(1.0f);
                    DrawShape(pcontext, m_shapes.Get({ 7.0f, unit, color.red, color.green, color.blue }, [&]() {
                        AimShape shape;
                        const float half = 5.0f * unit;
                        shape.AddLine(0, half, half, 0, 1.6f * unit, color);
                        shape.AddLine(half, 0, 0, -half, 1.6f * unit, color);
                        shape.AddLine(0, -half, -half, 0, 1.6f * unit, color);
                        shape.AddLine(-half, 0, 0, half, 1.6f * unit, color);
                        return shape;
                    }), point);
                }
                continue;
            }
            if ((type != OT_ship && type != OT_station && type != OT_warp) || pmodel == pshipSource || !pmodel->GetVisibleF()
                || (type == OT_ship && ((IshipIGC*)pmodel)->GetParentShip() != NULL)
                || !GetPoint(pmodel->GetPosition(), point) || !rect.Inside(point))
                continue;
            IsideIGC* pside = pmodel->GetSide();
            const ShapeColor color = type == OT_warp || !pside ? GetSoftShapeColor(1.0f) : MakeShapeColor(GetPanelColor(pmodel, GetTeamColor(pside)));
            const float kind = type == OT_ship ? 4.0f : type == OT_station ? 5.0f : 6.0f;
            DrawShape(pcontext, m_shapes.Get({ kind, unit, color.red, color.green, color.blue }, [&]() {
                AimShape shape;
                const float half = 5.0f * unit;
                if (type == OT_ship)
                    shape.AddDot(2.8f * unit, color);
                else if (type == OT_station)
                    shape.AddFilled(0.0f, 0.0f, { { -half, -half }, { half, -half }, { half, half }, { -half, half } }, color);
                else
                    shape.AddArc(half, 0.0f, 360.0f, 1.6f * unit, color);
                return shape;
            }), point);
        }
    }

    void DrawMap(Context* pcontext, IshipIGC* pshipSource, ImodelIGC* ptarget)
    {
        const float unit = std::max(GetScale(), 0.6f);
        const Rect& rect = m_prect->GetValue();
        Point point;
        m_marks.clear();
        if (GetWindow()->IsModernHUD())
            DrawMapSymbols(pcontext, pshipSource);
        else
            DrawClassicMap(pcontext, pshipSource, unit);

        if (pshipSource->GetCluster() == m_pcluster) {
            Vector way = m_pcamera->GetOrientation().TimesInverse(pshipSource->GetOrientation().GetForward());
            const float length = sqrtf(way.x * way.x + way.y * way.y);
            if (GetPoint(pshipSource->GetPosition(), point) && rect.Inside(point)) {
                if (m_picture.bDocked && GetWindow()->IsModernHUD())
                    m_marks.push_back({ point, 15.0f * unit, Color::White(), ZString(), 0 });
                DrawShape(pcontext, GetArrow(length > 0.01f ? way.x / length : 0.0f, length > 0.01f ? way.y / length : 1.0f, 15.0f * unit,
                    GetAccentShapeColor(), GetSeaShapeColor(0.85f)), point);
            }
        }
        if (ptarget)
            DrawTarget(pcontext, ptarget, pshipSource->GetCluster() == m_pcluster ? pshipSource->GetPosition() : m_pcamera->GetPosition());
    }

public:
    SecondMarks(Camera* pcamera, RectValue* prect) :
        m_pcamera(pcamera),
        m_prect(prect)
    {
    }

    const std::vector<SmallMapMark>& MapMarks() const { return m_marks; }

    bool SectorMark(ImodelIGC* model, Point& center, float& radius)
    {
        if (!c_bSmallPick || !m_picture.bMap || !m_pcluster || !trekClient.GetShip() || !model
            || !model->GetMission() || model->GetCluster() != m_pcluster)
            return false;
        const ObjectType type = model->GetObjectType();
        if (type != OT_ship && type != OT_station && type != OT_warp && !(type == OT_asteroid && m_picture.bPickRocks))
            return false;
        if (type == OT_ship && ((IshipIGC*)model)->GetParentShip())
            return false;

        // The pilot's arrow stays on the map when the cockpit hides the ship.
        IshipIGC* source = trekClient.GetShip()->GetSourceShip();
        if (model != source && (!model->GetVisibleF()
            || !(source->GetCluster() == m_pcluster ? source->CanSee(model) : model->SeenBySide(trekClient.GetSide()))))
            return false;
        if (!GetPoint(model->GetPosition(), center) || !m_prect->GetValue().Inside(center))
            return false;
        radius = GetRadius(model);
        return true;
    }

    void SetPicture(const LivePicture& picture)
    {
        m_picture = picture;
        m_pcluster = picture.pcluster;
    }

    void Render(Context* pcontext) override
    {
        if (!m_pcluster || !trekClient.GetShip())
            return;
        IshipIGC* pshipSource = trekClient.GetShip()->GetSourceShip();
        ImodelIGC* ptarget = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);
        if (ptarget && (ptarget == pshipSource || ptarget->GetCluster() != m_pcluster
            || !(pshipSource->GetCluster() == m_pcluster ? pshipSource->CanSee(ptarget) : ptarget->SeenBySide(trekClient.GetSide()))))
            ptarget = NULL;
        if (m_picture.bThumbnail)
            ptarget = NULL;
        if (m_picture.bMap)
            DrawMap(pcontext, pshipSource, ptarget);
        else if (!m_picture.bThumbnail)
            DrawPilot(pcontext, pshipSource, ptarget);
    }

    ZString GetFunctionName() override { return "SecondMarks"; }
};

// The engine's flames and the miner's beam, which EvaluateFrame in WinTrek.cpp sets for the ships in the large picture
void UpdateEngines(IclusterIGC* pcluster)
{
    for (ShipLinkIGC* l = pcluster->GetShips()->first(); l != NULL; l = l->next()) {
        IshipIGC* pship = l->data();
        ThingSitePrivate* psite; CastTo(psite, pship->GetThingSite());
        TRef<ThingGeo> pthing = psite ? psite->GetThingGeo() : NULL;
        if (!pthing || pship->GetParentShip())
            continue;
        IafterburnerIGC* pafterburner = (IafterburnerIGC*)pship->GetMountedPart(ET_Afterburner, 0);
        pthing->SetAfterburnerThrust(pafterburner ? pship->GetOrientation().GetBackward() : Vector::GetZero(), pafterburner ? pafterburner->GetPower() : 0.0f);
        pthing->SetThrust(0.5f * (pship->GetControls().jsValues[3] + 1));
        if ((pship->GetStateM() & miningMaskIGC) && trekClient.GetShip()->CanSee(pship))
            psite->ActivateBolt();
        else
            psite->DeactivateBolt();
    }
}

// While it draws, each model is as this camera needs it
class SecondScene : public WrapImage
{
private:
    LivePicture         m_picture;
    TRef<IclusterIGC>   m_pcluster;
    float               m_width = 0.0f;

public:
    SecondScene(Image* pimage) : WrapImage(pimage) {}

    void SetPicture(const LivePicture& picture, float width)
    {
        m_picture = picture;
        m_pcluster = picture.pcluster;
        m_width = width;
    }

    void Render(Context* pcontext) override
    {
        if (!m_pcluster || !trekClient.GetShip())
            return;
        IshipIGC* pshipSource = trekClient.GetShip()->GetSourceShip();
        const bool bOwnSector = pshipSource->GetCluster() == m_pcluster;
        const bool bOwnShipShown = pshipSource->GetVisibleF();

        // The large picture sets this for its own camera in every frame before anything is drawn, so only our own ship has to go back
        const float pixels = m_width / m_picture.fov;
        for (ModelLinkIGC* l = m_pcluster->GetPickableModels()->first(); l != NULL; l = l->next()) {
            ImodelIGC* pmodel = l->data();
            if (pmodel->GetObjectType() == OT_ship && ((IshipIGC*)pmodel)->GetParentShip() != NULL)
                continue;
            if (!m_picture.bInLarge && pmodel != pshipSource && pmodel != trekClient.GetShip())
                pmodel->SetVisibleF(bOwnSector ? pshipSource->CanSee(pmodel) : pmodel->SeenBySide(trekClient.GetSide()));
            const float distance = (pmodel->GetPosition() - m_picture.position).Length(), radius = pmodel->GetRadius();
            float least = m_picture.bMap ? CmdViewMaxIconScreenSize : c_radiusShipTrail;
            if (m_picture.bMap && GetWindow()->IsModernHUD() && pmodel->GetObjectType() == OT_asteroid
                && GetModelSymbol(pmodel).symbol == RadarSymbol::Rock)
                least = c_plainRockRadius;
            pmodel->SetRender(distance > radius && pixels * asinf(radius / distance) < least ? c_ucRenderTrail : c_ucRenderAll);
        }
        if (bOwnSector)
            pshipSource->SetVisibleF(m_picture.bMap);

        WrapImage::Render(pcontext);

        if (bOwnSector)
            pshipSource->SetVisibleF(bOwnShipShown);
    }

    ZString GetFunctionName() override { return "SecondScene"; }
};

class SecondViewImpl : public SecondView
{
private:
    TRef<Modeler>           m_pmodeler;
    TRef<Number>            m_ptime;
    TRef<ModifiableNumber>  m_pdebris;
    TRef<WrapImage>         m_pwrap;            // empty while it's hidden
    TRef<WrapImage>         m_pwrapFront;
    bool                    m_bFront = false;
    bool                    m_bShown = false;
    bool                    m_bMap = false;

    // All of this is made when it shows for the first time
    TRef<ModifiableRectValue> m_prect;
    TRef<ModifiableRectValue> m_prectStars;     // the same, down from the top as StarImage counts
    TRef<Camera>            m_pcamera;
    TRef<Camera>            m_pcameraPosters;
    TRef<Viewport>          m_pviewport;
    TRef<WrapGeo>           m_pgeoScene;
    TRef<WrapGeo>           m_pgeoExtra;        // the grid of the map, or the dust that shows the pilot how they move
    TRef<CommandGeo>        m_pgeoMap;
    TRef<Geo>               m_pgeoDust;         // made once the player has it on
    TRef<GeoImage>          m_pimageModels;
    TRef<GeoImage>          m_pimageEnvironment;
    TRef<StarImage>         m_pimageStars;
    TRef<SecondPosters>     m_pimagePosters;
    TRef<SecondMarks>       m_pimageMarks;
    TRef<SecondScene>       m_pimageScene;
    TRef<IclusterIGC>       m_pcluster;

    void Make(bool thumbnail)
    {
        m_prect = new ModifiableRectValue(Rect(0.0f, 0.0f, 1.0f, 1.0f));
        m_prectStars = new ModifiableRectValue(Rect(0.0f, 0.0f, 1.0f, 1.0f));
        m_pcamera = new Camera();
        m_pcameraPosters = new Camera();
        m_pviewport = new Viewport(m_pcamera, m_prect);
        TRef<Viewport> pviewportPosters = new Viewport(m_pcameraPosters, m_prect);

        m_pgeoMap = new CommandGeo(c_radiusGrid, 0.0f, 40);
        m_pgeoMap->SetCamera(m_pcamera);
        m_pgeoScene = new WrapGeo(Geo::GetEmpty());
        m_pgeoExtra = new WrapGeo(Geo::GetEmpty());
        m_pimageModels = new GeoImage(GroupGeo::Create(m_pgeoExtra, m_pgeoScene), m_pviewport, true);
        m_pimageEnvironment = new GeoImage(Geo::GetEmpty(), pviewportPosters, false);
        m_pimageStars = StarImage::Create(new Viewport(m_pcameraPosters, m_prectStars), 500);
        m_pimagePosters = new SecondPosters(pviewportPosters);
        m_pimageMarks = new SecondMarks(m_pcamera, m_prect);

        // from the front to the back, as m_pgroupImage3D in WinTrek.cpp
        TRef<GroupImage> pgroup = new GroupImage();
        if (!thumbnail)
            pgroup->AddImage(CreateLookHereImage(m_pviewport, [this]() { return (IclusterIGC*)m_pcluster; }));
        pgroup->AddImage(m_pimageMarks);
        pgroup->AddImage(m_pimageModels);
        pgroup->AddImage(m_pimagePosters);
        pgroup->AddImage(m_pimageStars);
        pgroup->AddImage(m_pimageEnvironment);
        pgroup->AddImage(CreateExtentImage(m_prect, new ColorValue(Color::Black())));    // over the large picture. A black CreateColorImage draws nothing
        m_pimageScene = new SecondScene(CreateClipImage(pgroup, m_prect));
    }

    // The player can turn the dust on and off meanwhile
    Geo* GetExtra(bool bMap)
    {
        if (bMap)
            return m_pgeoMap;
        if (m_pdebris->GetValue() <= 0.0f)
            return Geo::GetEmpty();
        if (!m_pgeoDust)
            m_pgeoDust = CreateDebrisGeo(m_pmodeler, m_ptime, m_pviewport, m_pdebris);
        return m_pgeoDust;
    }

    void SetCluster(IclusterIGC* pcluster)
    {
        m_pcluster = pcluster;
        ClusterSite* psite = pcluster->GetClusterSite();
        m_pgeoMap->SetCluster(pcluster);
        m_pgeoScene->SetGeo(psite->GetGroupScene());
        m_pimagePosters->SetPosters(psite->GetPosterImage());
        m_pimageEnvironment->SetGeo(CreateCopyModeGeo(psite->GetEnvironmentGeo()));
        m_pimageStars->SetCount(pcluster->GetStarSeed(), pcluster->GetNstars());
        m_pimageModels->SetLightDirection(pcluster->GetLightDirection());
    }

    // As far as the things of the sector reach, for the map. Otherwise it is as in the cockpit
    void SetDepth(const LivePicture& picture)
    {
        if (!picture.bMap) {
            m_pcamera->SetZClip(5.0f, 10000.0f);
            return;
        }
        const Vector& backward = picture.orientation.GetBackward();
        const float grid = c_radiusGrid * sqrtf(std::max(0.0f, 1.0f - backward.z * backward.z));
        const float middle = picture.position * backward;
        float zMin = middle - grid, zMax = middle + grid;
        for (ModelLinkIGC* l = picture.pcluster->GetPickableModels()->first(); l != NULL; l = l->next()) {
            const float distance = (picture.position - l->data()->GetPosition()) * backward, radius = l->data()->GetRadius();
            zMin = std::min(zMin, distance - radius);
            zMax = std::max(zMax, distance + radius);
        }
        m_pcamera->SetZClip(std::max(5.0f, zMin), std::max(10.0f, zMax));
    }

public:
    SecondViewImpl(Modeler* pmodeler, Number* ptime, ModifiableNumber* pdebris) :
        m_pmodeler(pmodeler),
        m_ptime(ptime),
        m_pdebris(pdebris),
        m_pwrap(new WrapImage(Image::GetEmpty())),
        m_pwrapFront(new WrapImage(Image::GetEmpty()))
    {
    }

    Image* GetImage() override { return m_pwrap; }
    Image* FrontImage() override { return m_pwrapFront; }
    bool IsRaised() const override { return m_bShown && m_bFront; }
    bool IsShown() const override { return m_bShown; }

    Camera* SectorCamera(IclusterIGC* cluster) override
    {
        if (m_bShown && m_bMap && cluster && m_pcluster == cluster)
            return m_pcamera;
        return nullptr;
    }

    const std::vector<SmallMapMark>& MapMarks() const override { return m_pimageMarks->MapMarks(); }

    bool SectorMark(ImodelIGC* model, Point& center, float& radius) override
    {
        return c_bSmallPick && m_bShown && m_bMap && m_pimageMarks->SectorMark(model, center, radius);
    }

    void Raise(bool front) override
    {
        if (front == m_bFront)
            return;
        m_bFront = front;
        if (m_bShown) {
            (front ? m_pwrap : m_pwrapFront)->SetImage(Image::GetEmpty());
            (front ? m_pwrapFront : m_pwrap)->SetImage(m_pimageScene);
        }
    }

    void Show(const LivePicture& picture, const Rect& rect) override
    {
        m_bMap = picture.bMap;
        if (!m_pimageScene)
            Make(picture.bThumbnail);
        if (!(m_prect->GetValue() == rect))
            m_prect->SetValue(rect);
        const float height = GetWindow()->GetRenderRectValue()->GetValue().YSize();
        const Rect rectStars(rect.XMin(), height - rect.YMax(), rect.XMax(), height - rect.YMin());
        if (!(m_prectStars->GetValue() == rectStars))
            m_prectStars->SetValue(rectStars);
        if (m_pcluster != picture.pcluster)
            SetCluster(picture.pcluster);
        Geo* const pgeoExtra = GetExtra(picture.bMap);
        if (m_pgeoExtra->GetGeo() != pgeoExtra)
            m_pgeoExtra->SetGeo(pgeoExtra);

        IclusterIGC* pcluster = picture.pcluster;
        if (picture.bBidirectional) {
            m_pimageModels->SetLight(pcluster->GetLightColor(), pcluster->GetLightColorAlt());
            m_pimageModels->SetAmbientLevel(pcluster->GetBidirectionalAmbientLevel());
        } else {
            m_pimageModels->SetLight(pcluster->GetLightColor());
            m_pimageModels->SetAmbientLevel(pcluster->GetAmbientLevel());
        }

        m_pcamera->SetPosition(picture.position);
        m_pcamera->SetOrientation(picture.orientation);
        m_pcamera->SetFOV(picture.fov);
        SetDepth(picture);
        m_pcamera->Update();
        m_pcameraPosters->SetOrientation(picture.orientation);
        m_pcameraPosters->SetFOV(picture.fov);
        m_pcameraPosters->Update();

        if (!picture.bInLarge && !picture.bThumbnail)
            UpdateEngines(pcluster);
        m_pimagePosters->Darken(picture.bDocked && GetWindow()->IsModernHUD());
        m_pimageMarks->SetPicture(picture);
        m_pimageScene->SetPicture(picture, rect.XSize());
        if (!m_bShown) {
            m_bShown = true;
            (m_bFront ? m_pwrapFront : m_pwrap)->SetImage(m_pimageScene);
        }
    }

    void Hide() override
    {
        m_bFront = false;
        if (!m_bShown)
            return;
        // keeps nothing of the sector, which can go away meanwhile
        m_bShown = false;
        m_pwrap->SetImage(Image::GetEmpty());
        m_pwrapFront->SetImage(Image::GetEmpty());
        m_pcluster = NULL;
        m_pgeoMap->SetCluster(NULL);
        m_pgeoScene->SetGeo(Geo::GetEmpty());
        m_pimagePosters->SetPosters(NULL);
        m_pimageEnvironment->SetGeo(Geo::GetEmpty());
        m_pimageMarks->SetPicture(LivePicture());
        m_pimageScene->SetPicture(LivePicture(), 1.0f);
    }
};

Rect PictureRect(FlightBox box, int height)
{
    return Rect(box.x, height - box.y - box.height, box.x + box.width, height - box.y);
}

class PictureShade : public Image
{
public:
    void Render(Context* pcontext) override
    {
        pcontext->PushState();
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        pcontext->FillRect(GetWindow()->GetRenderRectValue()->GetValue(), Color(0.0f, 0.0f, 0.0f, 0.72f));
        pcontext->PopState();
    }

    ZString GetFunctionName() override { return "PictureShade"; }
};

class PictureNames : public Image
{
    unsigned m_buttons = 0;
    TRef<IEngineFont> m_pfont;
    int m_size = 0;
    int m_width = 0, m_height = 0, m_pointed = -1;

    void Label(Context* pcontext, float x, float y, const Color& color, const ZString& text)
    {
        const Point start(floorf(x - m_pfont->GetTextExtent(text).X() / 2.0f), floorf(y - m_pfont->GetHeight() / 2.0f));
        pcontext->DrawString(m_pfont, color, start, text);
    }

public:
    void Set(int width, int height, int pointed)
    {
        m_width = width;
        m_height = height;
        m_pointed = pointed;
    }

    MouseResult HitTest(IInputProvider*, const Point&, bool) override { return MouseResultHit(); }
    unsigned HeldButtons() const { return m_buttons; }
    void ClearButtons() { m_buttons = 0; }

    MouseResult Button(IInputProvider*, const Point&, int button, bool, bool, bool down) override
    {
        if (button >= 0 && button < 8) {    // 8 and 9 are the wheel
            if (down)
                m_buttons |= 1u << button;
            else
                m_buttons &= ~(1u << button);
        }
        return MouseResultHit();
    }

    void Render(Context* pcontext) override
    {
        const int size = std::max(1, FitFlightBox({0, 0, 0, 32}, m_width, m_height).height);
        if (size != m_size) {
            m_size = size;
            m_pfont = CreateEngineFont("Bahnschrift", size, 0, false, false, false);
        }
        const ShapeColor accent = GetAccentShapeColor();
        pcontext->PushState();
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        for (int slot = 0; slot < c_cShipViews; ++slot) {
            const ViewTile tile = GetViewTile(slot, m_width, m_height);
            FlightBox box = tile.first;
            if (ViewAtButton(slot) == shipViewSideBySide)
                box.width += tile.inset.width;
            const Rect rect = PictureRect(box, m_height);
            if (slot == 0)
                Label(pcontext, m_width / 2.0f, rect.YMax() + size, Color::White(), "Hold the key, point, let go");
            const bool pointed = ViewAtButton(slot) == m_pointed;
            const Color color = pointed ? Color(accent.red, accent.green, accent.blue) : Color::White();
            pcontext->DrawRectangle(rect, color);
            Label(pcontext, rect.Center().X(), rect.YMin() - size, color, ViewButtonName(slot));
        }
        pcontext->PopState();
    }

    ZString GetFunctionName() override { return "PictureNames"; }
};

class ViewPicturesImpl : public ViewPictures
{
    TRef<WrapImage> m_pwrap;
    TRef<GroupImage> m_pgroup;
    TRef<PictureNames> m_pnames;
    TRef<SecondView> m_views[7];

public:
    ViewPicturesImpl(Modeler* modeler, Number* time, ModifiableNumber* debris) :
        m_pwrap(new WrapImage(Image::GetEmpty())), m_pgroup(new GroupImage()), m_pnames(new PictureNames())
    {
        m_pgroup->AddImage(new PictureShade());
        for (auto& view : m_views) {
            view = SecondView::Create(modeler, time, debris);
            m_pgroup->AddImageToTop(view->GetImage());
        }
        m_pgroup->AddImageToTop(m_pnames);
    }

    Image* GetImage() override { return m_pwrap; }

    unsigned HeldButtons() const override { return m_pnames->HeldButtons(); }

    void Show(const LivePicture& ship, const LivePicture& map, int width, int height, int pointed) override
    {
        // In Map only there is no regular second picture to do this for our sector.
        if (!ship.bInLarge && ship.bUpdateEngines)
            UpdateEngines(ship.pcluster);
        int index = 0;
        auto show = [&](FlightBox box, const LivePicture& picture) {
            SecondView* view = m_views[index++];
            if (box.width && box.height)
                view->Show(picture, PictureRect(box, height));
            else
                view->Hide();
        };
        for (int slot = 0; slot < c_cShipViews; ++slot) {
            const ViewTile tile = GetViewTile(slot, width, height);
            show(tile.first, tile.firstShip ? ship : map);
            if (slot < 3)
                show(tile.inset, tile.firstShip ? map : ship);
        }
        m_pnames->Set(width, height, pointed);
        if (m_pwrap->GetImage() != m_pgroup) {
            m_pnames->ClearButtons();
            m_pwrap->SetImage(m_pgroup);
        }
    }

    void Hide() override
    {
        m_pwrap->SetImage(Image::GetEmpty());
        for (auto& view : m_views)
            view->Hide();
    }
};

}

TRef<ViewPictures> ViewPictures::Create(Modeler* modeler, Number* time, ModifiableNumber* debris)
{
    return new ViewPicturesImpl(modeler, time, debris);
}

TRef<SecondView> SecondView::Create(Modeler* pmodeler, Number* ptime, ModifiableNumber* pdebris)
{
    return new SecondViewImpl(pmodeler, ptime, pdebris);
}
