#include "pch.h"
#include "badwords.h"
#include "localtest.h"
#include "drawshape.h"
#include "console.h"
#include "hudparts.h"
#include <trainingpointers.h>
#include "gamecontrols.h"

//////////////////////////////////////////////////////////////////////////////
//
// Whether the ship, a relay base or a relay ship tells where to aim at the target
//
//////////////////////////////////////////////////////////////////////////////

bool HasLeadIndicator(IshipIGC* pship, ImodelIGC* ptarget)
{
    if (trekClient.GetShip()->GetParentShip() || pship->GetBaseHullType()->HasCapability(c_habmLeadIndicator))
        return true;

    IclusterIGC* pcluster = pship->GetCluster();
    IsideIGC* pside = trekClient.GetSide();
    for (StationLinkIGC* psl = pcluster->GetStations()->first(); (psl != NULL); psl = psl->next())
    {
        IstationIGC*   ps = psl->data();
        if ((ps->GetSide() == pside) && ps->GetBaseStationType()->HasCapability(c_sabmRemoteLeadIndicator) && ps->InScannerRange(ptarget))
            return true;
    }
    for (ShipLinkIGC* psl = pcluster->GetShips()->first(); (psl != NULL); psl = psl->next())
    {
        IshipIGC*   ps = psl->data();
        if ((ps->GetSide() == pside) && //#ALLYTD: change this if allies should relay lead ind SCAN
            (ps->GetParentShip() == NULL) && ps->GetBaseHullType()->HasCapability(c_habmRemoteLeadIndicator) && ps->InScannerRange(ptarget))
            return true;
    }
    return false;
}

//////////////////////////////////////////////////////////////////////////////
//
// The pointer geometry
//
//////////////////////////////////////////////////////////////////////////////

float height = 30;
float base = 0.25f * height;
float c = sqrt(3.0f) / 2.0f;
float s = 0.5f;
float x = c * base;
float y = s * base;
float zn = 0.5f * height;
float zf = -0.5f * height;

Vector vector1(0, base, zn);
Vector vector2(-x, -y, zn);
Vector vector3(x, -y, zn);
Vector vector4(0, 0, zf);

float normalLength = sqrt(0.125f * 0.125f + 1.0f);
float normalPlane = 1.0f / normalLength;
float normalZ = 0.125f / normalLength;

Vector normal1(0, 0, 1);
Vector normal2(-c * normalPlane, s * normalPlane, -normalZ);
Vector normal3(0, -normalPlane, -normalZ);
Vector normal4(c * normalPlane, s * normalPlane, -normalZ);

Vertex g_pvertex[12] = {
    Vertex(vector1, normal1),
    Vertex(vector3, normal1),
    Vertex(vector2, normal1),

    Vertex(vector4, normal2),
    Vertex(vector1, normal2),
    Vertex(vector2, normal2),

    Vertex(vector4, normal3),
    Vertex(vector2, normal3),
    Vertex(vector3, normal3),

    Vertex(vector4, normal4),
    Vertex(vector3, normal4),
    Vertex(vector1, normal4),
};

WORD g_pindex[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };

/*
Color color1(1, 1, 1);
Color color2(1, 0, 0);
Color color3(0, 1, 0);
Color color4(0, 0, 1);

VertexL g_pvertexL[12] = {
VertexL(vector1, color1),
VertexL(vector3, color1),
VertexL(vector2, color1),

VertexL(vector4, color2),
VertexL(vector1, color2),
VertexL(vector2, color2),

VertexL(vector4, color3),
VertexL(vector2, color3),
VertexL(vector3, color3),

VertexL(vector4, color4),
VertexL(vector3, color4),
VertexL(vector1, color4),
};
*/

//////////////////////////////////////////////////////////////////////////////
//
// Aiming in third person
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    // What a shot fired now would do, worked out as CweaponIGC::FireWeapon does.
    struct Shot {
        Vector  position;       // where it starts: the middle of the guns that the fire button fires
        Vector  velocity;       // in the sector
        Vector  velocityShip;
        float   speed;          // before the ship's own is added
        bool    bAbsolute;      // or it isn't added
        float   lifespan;

        // of a model with this velocity, as the gun sees it
        Vector GetRelativeVelocity(const Vector& velocityModel) const
        {
            return bAbsolute ? velocityModel : velocityModel - velocityShip;
        }
    };

    bool GetShot(Shot& shot)
    {
        IshipIGC* pship = trekClient.GetShip();
        IshipIGC* pshipSource = pship->GetSourceShip();
        if (!pshipSource->GetBaseHullType())
            return false;

        Vector offset(0, 0, 0);
        IweaponIGC* pweapon = NULL;
        if (pship->GetParentShip()) {
            const Mount turretID = pship->GetTurretID();
            if (turretID != NA)
                pweapon = (IweaponIGC*)pshipSource->GetMountedPart(ET_Weapon, turretID);
            if (pweapon)
                offset = pweapon->GetPosition();
        } else {
            pweapon = trekClient.GetWeapon();
            if (pweapon)
                offset = pweapon->GetPosition();
            if (pweapon && trekClient.fGroupFire) {
                int cWeapons = 0;
                offset = Vector(0, 0, 0);
                for (Mount mount = 0; mount < pship->GetHullType()->GetMaxFixedWeapons(); mount++) {
                    IweaponIGC* pweaponOther = (IweaponIGC*)pship->GetMountedPart(ET_Weapon, mount);
                    if (pweaponOther) {
                        offset += pweaponOther->GetPosition();
                        cWeapons++;
                    }
                }
                offset = cWeapons > 0 ? offset / (float)cWeapons : pweapon->GetPosition();
            }
        }
        if (!pweapon)
            return false;

        IprojectileTypeIGC* ppt = pweapon->GetProjectileType();
        shot.speed = ppt->GetSpeed();
        if (pweapon->GetAmmoPerShot())
            shot.speed *= pshipSource->GetSide()->GetGlobalAttributeSet().GetAttribute(c_gaSpeedAmmo);
        shot.bAbsolute = ppt->GetAbsoluteF();
        shot.lifespan = pweapon->GetLifespan();
        shot.velocityShip = pshipSource->GetVelocity();
        shot.position = pshipSource->GetPosition() + offset * pshipSource->GetOrientation();
        shot.velocity = shot.speed * pship->GetOrientation().GetForward();  // a gunner aims apart from the ship
        if (!shot.bAbsolute)
            shot.velocity += shot.velocityShip;
        return true;
    }

    // How far from the target's middle a shot fired now would pass, in target radiuses. Below 1 it hits.
    float GetMiss(const Shot& shot, ImodelIGC* pmodelTarget)
    {
        const Vector position = pmodelTarget->GetPosition() - shot.position;
        const Vector velocity = pmodelTarget->GetVelocity() - shot.velocity;
        const float speedSquared = velocity.LengthSquared();
        float seconds = speedSquared > 0.0f ? -(position * velocity) / speedSquared : 0.0f;
        seconds = std::max(0.0f, std::min(shot.lifespan, seconds));
        return (position + velocity * seconds).Length() / std::max(1.0f, pmodelTarget->GetRadius());
    }
}

bool GetAimMark(ImodelIGC* pmodelTarget, Vector* pposition, float* pseconds)
{
    Shot shot;
    if (!GetShot(shot))
        return false;

    float seconds = shot.lifespan;
    if (pmodelTarget) {
        Vector direction;
        seconds = std::min(seconds, solveForImpact(pmodelTarget->GetPosition() - shot.position,
            shot.GetRelativeVelocity(pmodelTarget->GetVelocity()), shot.speed, 0.0f, &direction));
    }
    // the camera flies along with the ship, so that is how the shots are seen
    *pposition = shot.position + (shot.velocity - shot.velocityShip) * seconds;
    *pseconds = seconds;
    return true;
}

//////////////////////////////////////////////////////////////////////////////
//
// The marks of the Modern flying screen. The shapes are in aimshapes.h.
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    // The old mark adds its color to a gray one that is there already, so this is what the player saw: red, and greener the better the aim
    ShapeColor GetAimColor(const Color& color)
    {
        const float gray = 0.4f;
        return { std::min(1.0f, color.R() + gray), std::min(1.0f, color.G() + gray), std::min(1.0f, color.B() + gray), 1.0f };
    }

    // What a training pointer points at, as the scripts call it (places.point_at in Artwork/flying). Null for the two marks in the middle, which
    // are drawn here.
    const char* GetPointerPart(TrainingOverlay overlay)
    {
        switch (overlay) {
        case MotionIndicatorTrainingOverlay:
        case ReticuleTrainingOverlay:   return nullptr;
        case SpeedTrainingOverlay:      return "Speed";
        case ThrottleTrainingOverlay:   return "Thrust";
        case FuelTrainingOverlay:       return "Fuel";
        case EnergyTrainingOverlay:     return "Energy";
        case AmmoTrainingOverlay:       return "Ammo";
        case HullTrainingOverlay:       return "Armor";
        case ShieldTrainingOverlay:     return "Shield";
        case ChatTrainingOverlay:       return "Chat";
        case SectorTrainingOverlay:     return "Map";
        case InventoryTrainingOverlay:  return "Weapons";
        case TargetTrainingOverlay:     return "Target";
        case CommandTrainingOverlay:    return "Orders";
        case EyeballTrainingOverlay:    return "Seen";
        case KillBonusTrainingOverlay:  return "Bonus";
        default:                        return "Instruction";   // words about a key, which point at nothing
        }
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// Indicator Image
//
//////////////////////////////////////////////////////////////////////////////

class IndicatorImage : public Image {
    TRef<Surface>    m_psurfaceDirection;
    TRef<Surface>    m_psurfaceDirectionIn;
    TRef<Surface>    m_psurfaceCenterInRange;
    TRef<Surface>    m_psurfaceCenterOutRange;
    TRef<Surface>    m_psurfaceLeadInRange;
    TRef<Surface>    m_psurfaceLeadOutRange;
    TRef<Camera>     m_pcamera;
    TRef<Geo>        m_pgeoPointer;
    TRef<Geo>        m_pgeoJoystickPointer;
    TRef<Material>   m_pmaterial;

    Viewport*  GetViewport() { return Viewport::Cast(GetChild(0)); }
    Camera*    GetCamera() { return GetViewport()->GetCamera(); }
    RectValue* GetViewRect() { return GetViewport()->GetViewRect(); }

    Number*    GetTime() { return Number::Cast(GetChild(1)); }

    TRef<Surface>    m_psurfaceTrainingOverlay;

    // Only for the Modern style: the color of the crosshair while the target is in range
    bool             m_bAimColor = false;
    ShapeColor       m_colorAim;
    ReadyShapes      m_marks;

    float GetScale()
    {
        const Rect& rect = GetViewRect()->GetValue();
        return GetAimScale(rect.XSize(), rect.YSize());
    }

    // Of the crosshair and the marks where to aim, which the player can make larger or smaller in the menu
    float GetMarkScale()
    {
        return GetScale() * GetHudMiddleSize(HudMiddle::AimingMark);
    }

    // The pictures of the older ones have one size in every window, but for the player's
    void DrawOldMark(Context* pcontext, Surface* psurface, const Color& color, const Point& point)
    {
        const float size = GetHudMiddleSize(HudMiddle::AimingMark);
        if (size == 1.0f) {
            pcontext->DrawImage3D(psurface, color, true, point);
            return;
        }
        pcontext->PushState();
        pcontext->Translate(point);
        pcontext->Scale2(size);
        pcontext->DrawImage3D(psurface, color, true, Point(0, 0));
        pcontext->PopState();
    }

    // DrawImage can't make a picture larger. These are light on black, so added to what is behind them they look the same
    void DrawOldMark(Context* pcontext, Surface* psurface, const Point& point)
    {
        if (GetHudMiddleSize(HudMiddle::AimingMark) == 1.0f) {
            pcontext->DrawImage(psurface, true, point);
            return;
        }
        pcontext->PushState();
        pcontext->SetBlendMode(BlendModeAdd);
        DrawOldMark(pcontext, psurface, Color::White(), point);
        pcontext->PopState();
    }

public:
    static TrainingOverlay  s_trainingOverlay;
    static std::map<std::string, std::string> s_overlayWords;

public:
    IndicatorImage(Modeler* pmodeler, Viewport* pviewport, Number* ptime) :
        Image(pviewport, ptime)
    {
        m_pcamera = new Camera();
        m_pcamera->SetZClip(-10000, 10000);

        m_psurfaceDirection = pmodeler->LoadSurface(AWF_FLIGHT_CURRENT_DIRECTION_ICON, true);
        m_psurfaceDirectionIn = pmodeler->LoadSurface("directioninbmp", true);
        m_psurfaceCenterInRange = pmodeler->LoadSurface(AWF_FLIGHT_CROSSHAIR_IN_ICON, true);
        m_psurfaceCenterOutRange = pmodeler->LoadSurface(AWF_FLIGHT_CROSSHAIR_OUT_ICON, true);
        m_psurfaceLeadInRange = pmodeler->LoadSurface(AWF_FLIGHT_LEAD_IN_ICON, true);
        m_psurfaceLeadOutRange = pmodeler->LoadSurface(AWF_FLIGHT_LEAD_OUT_ICON, true);

        m_psurfaceTrainingOverlay = pmodeler->LoadSurface(AWF_HUD_TRAINING_OVERLAY, true);

        m_pgeoPointer = pmodeler->LoadGeo("pointer", true);
        m_pgeoJoystickPointer = pmodeler->LoadGeo("joystickindicator", true);

        m_pmaterial = CreateMaterial(Color::Black());
    }

    void DrawCrosshair(Context* pcontext, const ShapeColor& ring, const ShapeColor& ticks, const Point& point)
    {
        const float scale = GetMarkScale();
        DrawShape(pcontext, m_marks.Get({ 3.0f, scale, ring.red, ring.green, ring.blue, ring.alpha, ticks.red, ticks.green, ticks.blue, ticks.alpha },
            [&]() { return GetCrosshair(scale, ring, ticks, MakeShapeColor(0xffffff)); }), point);
    }

    void RenderDirectionIndicator(Context* pcontext)
    {
        const bool bModern = UseAimIcons(GetWindow()->IsModernReticle());
        const Vector& myVelocity = trekClient.GetShip()->GetSourceShip()->GetVelocity();
        int speed = (int)(myVelocity.Length() + 0.5f);

        if (TrekWindow::InternalCamera(GetWindow()->GetCameraMode()))
        {
            const Rect& rect = GetViewRect()->GetValue();

            if (speed != 0)
            {
                Point pointImage;
                if (GetCamera()->TransformDirectionToImage(myVelocity, pointImage))
                {
                    pointImage = rect.TransformNDCToImage(pointImage);

                    if (rect.Inside(pointImage)) {
                        if (bModern)
                            DrawShape(pcontext, m_marks.Get({ 1.0f, GetMarkScale() }, [&]() { return GetMotionMark(GetMarkScale(), MakeShapeColor(0xffffff)); }), pointImage);
                        else
                            DrawOldMark(pcontext, m_psurfaceDirection, pointImage);
                    }
                }
            }

            if (bModern) {
                DrawCrosshair(pcontext, m_bAimColor ? m_colorAim : GetSoftShapeColor(0.6f),
                    m_bAimColor ? m_colorAim : GetSoftShapeColor(1.0f), rect.Center());
                return;
            }

            pcontext->SetBlendMode(BlendModeAdd);
            DrawOldMark(pcontext, m_psurfaceDirectionIn, Color(0.4f, 0.4f, 0.4f, 0.4f), rect.Center());
        }
    }

    void RenderJoystickIndicator(Context* pcontext) {
        const ControlData& shipControls = trekClient.GetShip()->GetControls();
        if (GetWindow()->IsModernHUD()) {
            const MouseArrow arrow = GetMouseArrow(shipControls.jsValues[c_axisYaw], shipControls.jsValues[c_axisPitch]);
            if (arrow.bShows) {
                DrawShape(pcontext,
                    ::GetArrow(arrow.directionX, arrow.directionY, 14.0f * GetScale() * (arrow.strength / 2.0f + 0.5f),
                        MakeShapeColor(0xffffff, arrow.strength), GetSeaShapeColor(0.85f)),
                    GetViewRect()->GetValue().Center() - Point(100.0f*shipControls.jsValues[c_axisYaw], 100.0f*shipControls.jsValues[c_axisPitch]));
            }
            return;
        }
        //Point pointJoystick = GetViewRect()->GetValue().Center() - Point(100.0f*shipControls.jsValues[c_axisYaw], 100.0f*shipControls.jsValues[c_axisPitch]);
        //pitch + yaw <= 1.0

        float angle = atan(shipControls.jsValues[c_axisPitch] / shipControls.jsValues[c_axisYaw]) + pi / 2;
        if (shipControls.jsValues[c_axisYaw] < 0) {
            angle += pi;
        }
        float turningSpeedRelativeToMax = std::min(1.0f, Point(shipControls.jsValues[c_axisYaw], shipControls.jsValues[c_axisPitch]).Length());

        pcontext->PushState();
        pcontext->Translate(GetViewRect()->GetValue().Center() - Point(100.0f*shipControls.jsValues[c_axisYaw], 100.0f*shipControls.jsValues[c_axisPitch]));
        pcontext->Begin3DLayer(m_pcamera, false);
        pcontext->DirectionalLight(Vector(0, 0, 1), Color(1.0f, 1.0f, 1.0f));
        pcontext->SetAmbientLevel(0.25f);
        pcontext->Rotate(Vector(0, 0, 1), angle);
        pcontext->Scale3(turningSpeedRelativeToMax / 2 + 0.5f);
        m_pmaterial->SetDiffuse(Color(1.0f, 1.0f, 1.0f, turningSpeedRelativeToMax));
        pcontext->SetMaterial(m_pmaterial);
        m_pgeoJoystickPointer->Render(pcontext);
        pcontext->End3DLayer();
        pcontext->PopState();
    }

    void RenderAimMark(Context* pcontext, ImodelIGC* pmodelTarget, const Color& color)
    {
        Vector  position;
        float   seconds;
        Point   point;
        if (GetAimMark(pmodelTarget, &position, &seconds)
            && GetCamera()->TransformDirectionToImage((position - GetWindow()->GetCamera()->GetPosition()).Normalize(), point)) {
            if (UseAimIcons(GetWindow()->IsModernReticle())) {
                // without a target in range the color is a gray one, with less alpha
                const bool bGray = color.A() < 1.0f;
                DrawCrosshair(pcontext, bGray ? GetSoftShapeColor(0.6f) : GetAimColor(color),
                    bGray ? GetSoftShapeColor(1.0f) : GetAimColor(color), GetViewRect()->GetValue().TransformNDCToImage(point));
                return;
            }
            pcontext->SetBlendMode(BlendModeAdd);
            DrawOldMark(pcontext, m_psurfaceCenterOutRange, color, GetViewRect()->GetValue().TransformNDCToImage(point));
        }
    }

    void RenderLeadIndicator(Context* pcontext)
    {
        m_bAimColor = false;
        IshipIGC*       pshipSource = trekClient.GetShip()->GetSourceShip();
        IclusterIGC*    pcluster = pshipSource->GetCluster();

        if (pcluster)
        {
            bool            bIisInRange = false;

            ImodelIGC* targetModel = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);
            if (targetModel &&
                (targetModel->GetCluster() == pcluster) &&
                //(targetModel->GetSide() != trekClient.GetSide()) &&
                pshipSource->CanSee(targetModel))
            {
                IshipIGC*   pshipParent = trekClient.GetShip()->GetParentShip();
                IshipIGC*   pship;

                IweaponIGC* w;

                if (pshipParent)
                {
                    pship = pshipParent;

                    Mount   turretID = trekClient.GetShip()->GetTurretID();
                    w = (turretID != NA) ? ((IweaponIGC*)(pship->GetMountedPart(ET_Weapon, turretID))) : NULL;
                }
                else
                {
                    pship = trekClient.GetShip();
                    w = trekClient.GetWeapon();
                }

                // Only show the indicator if we have a weapon, and it is a healing weapon on a friendly or a non-healing weapon on an enemy
                // or it is the external chase view or missile view
                IsideIGC*   pside = trekClient.GetSide();
                //Imago fixed 7/8/09 ALLY
                if (w && ((GetWindow()->GetCameraMode() == TrekWindow::cmExternalChase) ||
                    (GetWindow()->GetCameraMode() == TrekWindow::cmExternalMissile) ||
                    (((targetModel->GetSide() == pside) || IsideIGC::AlliedSides(targetModel->GetSide(), pside)) == (w->GetProjectileType()->GetPower() < 0.0f))))
                {
                    Vector      vecLeadPosition;
                    float       t = solveForLead(pship, targetModel, w, &vecLeadPosition);
                    float       l = w->GetLifespan();
                    Rect        rect = GetViewRect()->GetValue();
                    Point       pointCenter = rect.Center();
                    Point       pointLead;

                    if (t <= l)
                        bIisInRange = true;

                    if ((GetWindow()->GetCameraMode() == TrekWindow::cmExternalChase) || (GetWindow()->GetCameraMode() == TrekWindow::cmExternalMissile))
                    {
                        Color color(0.33f, 0.33f, 0.33f, 0.5f);
                        Shot shot;
                        if (bIisInRange && GetShot(shot))
                        {
                            // red, and greener the closer to its middle a shot fired now would hit
                            const float miss = GetMiss(shot, targetModel);
                            const float green = std::max(0.0f, 1.0f - miss * miss);
                            color = Color(1.0f - green, green, 0.0f);
                        }
                        RenderAimMark(pcontext, targetModel, color);
                    }
                    else
                    {
                        if (GetCamera()->TransformDirectionToImage(vecLeadPosition, pointLead))
                        {
                            pointLead = rect.TransformNDCToImage(pointLead);

                            const bool bLeadIndicator = HasLeadIndicator(pship, targetModel);

                            if (bLeadIndicator && UseAimIcons(GetWindow()->IsModernReticle()))
                            {
                                const ShapeColor colorLead = t <= l ? ShapeColor{ 131.0f / 255.0f, 230.0f / 255.0f, 0.0f, 1.0f }
                                                                   : ShapeColor{ 1.0f, 0.0f, 0.0f, 1.0f };
                                DrawShape(pcontext, m_marks.Get({ 2.0f, GetMarkScale(), colorLead.red, colorLead.green, colorLead.blue, colorLead.alpha },
                                    [&]() { return GetLeadMark(GetMarkScale(), colorLead); }), pointLead);
                            }
                            else if (bLeadIndicator)
                            {
                                DrawOldMark(pcontext, (t <= l) ? m_psurfaceLeadInRange : m_psurfaceLeadOutRange, pointLead);
                            }


                            if (bIisInRange)
                            {
                                float  dx = (pointCenter.X() - pointLead.X());
                                float  dy = (pointCenter.Y() - pointLead.Y());

                                float   l2 = dx * dx + dy * dy;
                                float   r = targetModel->GetThingSite()->GetScreenRadius();

                                float   g;
                                float   f = l2 / (r * r);
                                if (f < 2.0f)
                                {
                                    if (f < 1.0f)
                                        g = 1.0f - f * 0.75f;
                                    else
                                        g = 0.5f - f / 4.0f;
                                }
                                else
                                    g = 0.0f;

                                /*
                                Surface*    psurfaceIndicator   = m_psurfaceCenterOutRange;
                                if (l2 <= r*r)
                                psurfaceIndicator = m_psurfaceCenterInRange;
                                pcontext->DrawImage(psurfaceIndicator, true, pointCenter);
                                */

                                if (UseAimIcons(GetWindow()->IsModernReticle())) {
                                    // RenderDirectionIndicator draws the crosshair later, and only once
                                    m_bAimColor = true;
                                    m_colorAim = GetAimColor(Color(1.0f - g, g, 0.0f));
                                }
                                else {
                                    pcontext->SetBlendMode(BlendModeAdd);
                                    DrawOldMark(pcontext, m_psurfaceCenterOutRange, Color(1.0f - g, g, 0.0f), pointCenter);
                                }
                            }
                        }
                    }
                }
            }
            else if ((GetWindow()->GetCameraMode() == TrekWindow::cmExternalChase) || (GetWindow()->GetCameraMode() == TrekWindow::cmExternalMissile))
            {
                if (!trekClient.GetShip()->GetParentShip())
                    RenderAimMark(pcontext, NULL, Color(0.33f, 0.33f, 0.33f, 0.5f));
            }

            GetWindow()->GetConsoleImage()->SetInRange(bIisInRange);
        }
    }

    // color is for the old styles, and colorModern for the Modern one
    void RenderTurnIndicator(Context* pcontext, ImodelIGC* pmodelTarget, const Color& color, const ShapeColor& colorModern)
    {
        IshipIGC*   pshipSource = trekClient.GetShip()->GetSourceShip();

        if (pmodelTarget &&
            ((pmodelTarget->GetObjectType() != OT_ship) ||
            (((IshipIGC*)pmodelTarget)->GetSourceShip() != pshipSource)))
        {
            IclusterIGC*    pcluster = pmodelTarget->GetCluster();
            if (pcluster && (pcluster == pshipSource->GetCluster()) && pshipSource->CanSee(pmodelTarget))
            {
                const Point&    dxy = pmodelTarget->GetThingSite()->GetScreenPosition();
                float   l = dxy.X() * dxy.X() + dxy.Y() * dxy.Y();
                const float radiusRing = 108.0f;
                if (l > radiusRing * radiusRing)
                {
                    Point ndx(dxy / float(sqrt(l)));

                    if (GetWindow()->IsModernHUD()) {
                        DrawShape(pcontext, ::GetArrow(ndx.X(), ndx.Y(), 20.0f * GetScale(), colorModern, GetSeaShapeColor(0.85f)),
                            GetViewRect()->GetValue().Center() + radiusRing * ndx);
                        return;
                    }

                    Orientation orientShip(/*trekClient.GetShip()->GetOrientation()*/ GetWindow()->GetCameraOrientation());
                    Vector vecForward(pmodelTarget->GetPosition() - pshipSource->GetPosition());
                    vecForward = orientShip.TimesInverse(vecForward).Normalize();

                    Vector vecLeft = vecForward.GetOrthogonalVector(); //CrossProduct(Vector(0, 0, -1), vecForward);
                    Vector vecUp = CrossProduct(vecForward, vecLeft);

                    Orientation orient(vecForward, vecUp);

                    pcontext->PushState();
                    pcontext->Translate(GetViewRect()->GetValue().Center() + radiusRing * ndx);

                    pcontext->Begin3DLayer(m_pcamera, false);
                    pcontext->DirectionalLight(Vector(0, 0, 1), color);
                    pcontext->SetAmbientLevel(0.25f);

                    pcontext->Multiply(Matrix(orient, Vector(0, 0, 0), 1.0f));
                    pcontext->Rotate(Vector(0, 0, 1), GetTime()->GetValue());

                    m_pmaterial->SetDiffuse(color);
                    pcontext->SetMaterial(m_pmaterial);

                    m_pgeoPointer->Render(pcontext);
                    //pcontext->DrawTriangles(g_pvertex, 12, g_pindex, 12);

                    pcontext->End3DLayer();
                    pcontext->PopState();
                }
            }
        }
    }

    // The words with the player's own keys. Worked out once for each pointer, because the keys are in a file.
    static std::string GetOverlayWords(const std::string& strWords)
    {
        auto found = s_overlayWords.find(strWords);
        if (found == s_overlayWords.end())
            found = s_overlayWords.emplace(strWords, GetLessonText(strWords)).first;
        return found->second;
    }

    // The Modern look of picture 8 in the mockups of release-5-hud. The two points are Classic's: it goes there if the panel doesn't show.
    // trainingpointers.h says where everything goes, down from the top of the window. Here up is larger.
    void RenderModernTrainingOverlay(Context* pcontext, const Point& pointClassic, const Point& pointClassicBend, const ZString& strWords, const ZString& strMore)
    {
        const Rect& rect = GetViewRect()->GetValue();
        const float width = rect.XSize(), height = rect.YSize(), yTop = rect.YMax();
        const float scale = GetPointerScale(width, height);

        TRef<IEngineFont> pfont = CreateEngineFont("Bahnschrift SemiBold", GetMarkerNameHeight(width, height), 0, false, false, false);
        std::vector<ZString> lines(1, GetOverlayWords(GetPointerWords((PCC)strWords)).c_str());
        if (!strMore.IsEmpty())
            lines.push_back(GetOverlayWords(GetPointerWords((PCC)strMore)).c_str());
        float widthWords = 0.0f;
        for (const ZString& strLine : lines)
            widthWords = std::max(widthWords, float(pfont->GetTextExtent(strLine).X()));
        const float heightLine = float(pfont->GetHeight());
        const float xPad = floorf(5.0f * scale), yPad = floorf(3.0f * scale);
        const float widthBox = widthWords + xPad * 2.0f, heightBox = heightLine * lines.size() + yPad * 2.0f;

        PointerPlace place = { pointClassic.X(), yTop - pointClassic.Y(), pointClassicBend.X(), yTop - pointClassicBend.Y() };
        const char* const szPart = GetPointerPart(s_trainingOverlay);
        const bool bInstruction = szPart && strcmp(szPart, "Instruction") == 0;
        ConsoleImage* pconsole = GetWindow()->GetConsoleImage();
        bool bHasPlace = false;
        if (szPart)
            bHasPlace = pconsole && pconsole->GetPointerPlace(szPart, place);
        else
            place = GetPointerAtMiddle(s_trainingOverlay == ReticuleTrainingOverlay ? 19.7f : 9.5f, width, height);    // as in aimshapes.h

        float xBox, yBox;
        bool bWordsAtRight = false;     // the end of every line at the line that comes from the right
        const ShapeColor color = GetAccentShapeColor();
        pcontext->PushState();
        if (bInstruction) {
            xBox = floorf((bHasPlace ? place.x : width / 2.0f) - widthBox / 2.0f);
            yBox = GetInstructionTop(bHasPlace ? &place : nullptr, heightBox, height);
        } else {
            const PointerLayout layout = GetPointerLayout(place, widthBox, heightBox, width, height, scale);
            xBox = layout.xBox;
            yBox = layout.yBox;
            bWordsAtRight = place.xBend < place.x;

            const float xBend = place.xBend - place.x, yBend = place.y - place.yBend, widthLine = std::max(2.0f * scale, 1.5f);
            AimShape pointer;
            pointer.AddLine(0.0f, 0.0f, xBend, yBend, widthLine, color);
            pointer.AddLine(xBend, yBend, layout.xEnd - place.x, yBend, widthLine, color);
            pointer.AddDot(widthLine / 2.0f, color, xBend, yBend);
            pointer.AddDot(GetPointerDotRadius(scale), color);
            DrawShape(pcontext, pointer, Point(place.x, yTop - place.y));
        }

        // a soft dark box behind the words, as for the messages (stack in Artwork/flying/places.lua), because a bright planet can be behind them
        AimShape box;
        box.AddFilled(widthBox / 2.0f, heightBox / -2.0f, { { 0.0f, 0.0f }, { widthBox, 0.0f }, { widthBox, -heightBox }, { 0.0f, -heightBox } },
            GetSeaShapeColor(0.7f));
        DrawShape(pcontext, box, Point(xBox, yTop - yBox));

        pcontext->SetBlendMode(BlendModeSourceAlpha);
        float y = yTop - yBox - yPad;
        for (const ZString& strLine : lines) {
            const float free = widthWords - float(pfont->GetTextExtent(strLine).X());
            y -= heightLine;
            pcontext->DrawString(pfont, Color(color.red, color.green, color.blue),
                Point(xBox + xPad + (bInstruction ? floorf(free / 2.0f) : bWordsAtRight ? free : 0.0f), y), strLine);
        }
        pcontext->PopState();
    }

    void RenderTrainingOverlay(Context* pContext)
    {
        // the training overlay consists of two lines in an angular formation,
        // a hilite dot, and some text describing the element referred to.
        Rect                rect = GetViewRect()->GetValue();
        Point               pointCenter = rect.Center();
        Point               pointA;
        Point               pointB;
        Point               pointC;
        Point               pointDelta;
        Point               pointText;
        Point				pointText2;
        Point               pointTextSize;
        TVector<VertexL>    edgeVertices;
        TVector<MeshIndex>  edgeIndices;
        ZString             description;
        ZString				description2;
        Color               colorLine(1.0f, 0.0f, 0.0f, 0.9f);

        // depending on the overlay we want to draw, this sets the point for the hilite dot,
        // the direction that the arrow will draw from, the second point in the hilite line,
        // and the textual description
        switch (s_trainingOverlay)
        {
        case NoTrainingOverlay:
            return;

        case SpeedTrainingOverlay:
        {
            pointDelta = Point(-1.0f, -1.0f);
            pointA = pointCenter + Point(-25.0f, -105.5f);
            pointB = pointA + (pointDelta * 100.0f);
            description = "SPEED (meters per second)";
            break;
        }

        case MotionIndicatorTrainingOverlay:
        {
            pointDelta = Point(-1.0f, 1.0f);
            pointA = pointCenter + Point(-10.5f, 10.5f);
            pointB = pointA + (pointDelta * 150.0f);
            description = "MOTION INDICATOR";
            break;
        }

        case ReticuleTrainingOverlay:
        {
            pointDelta = Point(-1.0f, 1.0f);
            pointA = pointCenter + Point(-10.5f, 10.5f);
            pointB = pointA + (pointDelta * 150.0f);
            description = "RETICULE";
            break;
        }

        case ThrottleTrainingOverlay:
        {
            pointDelta = Point(-1.0f, 1.0f);
            pointA = pointCenter + Point(-126.5f, 93.5f);
            pointB = pointA + (pointDelta * 50.0f);
            description = "THROTTLE GAUGE";
            description2 = "SCROLL WHEEL ALSO CONTROLS THROTTLE";
            break;
        }

        case FuelTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(126.5f, 93.5f);
            pointB = pointA + (pointDelta * 100.0f);
            description = "FUEL GAUGE";
            description2 = "PUSH {RELOAD} TO RELOAD";
            break;
        }

        case EnergyTrainingOverlay:
        {
            pointDelta = Point(1.0f, -1.0f);
            pointA = pointCenter + Point(126.5f, -112.5f);
            pointB = pointA + (pointDelta * 50.0f);
            description = "ENERGY GAUGE";
            break;
        }

        case AmmoTrainingOverlay:
        {
            pointDelta = Point(-1.0f, -1.0f);
            pointA = pointCenter + Point(-126.5f, -112.5f);
            pointB = pointA + (pointDelta * 50.0f);
            description = "AMMUNITION GAUGE";
            break;
        }

        case HullTrainingOverlay:
        {
            pointDelta = Point(-1.0f, 1.0f);
            pointA = pointCenter + Point(-65.5f, 35.5f);
            pointB = pointA + (pointDelta * 100.0f);
            description = "ARMOR STRENGTH GAUGE";
            break;
        }

        case ShieldTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(65.5f, 35.5f);
            pointB = pointA + (pointDelta * 100.0f);
            description = "SHIELD STRENGTH GAUGE";
            break;
        }

        case ChatTrainingOverlay:
        {
            pointDelta = Point(-1.0f, -1.0f);
            pointA = pointCenter + Point(-140.0f, -50.0f + (rect.YMax() - pointCenter.Y()));
            pointB = pointA + (pointDelta * 100.0f);
            description = "CHAT PANE";
            break;
        }

        case SectorTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = Point(99.0f, 190.0f);
            pointB = pointA + (pointDelta * 20.0f);
            description = "SECTOR MAP";
            break;
        }

        case InventoryTrainingOverlay:
        {
            pointDelta = Point(-1.0f, 1.0f);
            pointA = Point(rect.XMax() - 150.0f, 265.0f);
            pointB = pointA + (pointDelta * 50.0f);
            description = "INVENTORY DISPLAY";
            break;
        }

        case TargetTrainingOverlay:
        {
            pointDelta = Point(-1.0f, 1.0f);
            pointA = pointCenter + Point(-70.0f, 120.0f - pointCenter.Y());
            pointB = pointA + (pointDelta * 100.0f);
            description = "TARGET HUD";
            break;
        }

        case CommandTrainingOverlay:
        {
            pointDelta = Point(1.0f, -1.0f);
            pointA = pointCenter + Point(-(pointCenter.X() + -100.0f), -85.0f + (rect.YMax() - pointCenter.Y()));
            pointB = pointA + (pointDelta * 50.0f);
            description = "CURRENT COMMAND";
            break;
        }

        case EyeballTrainingOverlay:
        {
            pointDelta = Point(1.0f, -1.0f);
            pointA = pointCenter + Point(140.5f, -140.5f);
            pointB = pointA + (pointDelta * 50.0f);
            description = "DETECTION INDICATOR";
            break;
        }

        case KillBonusTrainingOverlay:
        {
            pointDelta = Point(-1.0f, -0.375f);
            pointA = pointCenter + Point(-15.0f, -160.5f);
            pointB = pointA + (pointDelta * 70.0f);
            description = "KILL BONUS";
            break;
        }

        case RollTrainingOverlay:
        {
            pointDelta = Point(1.0f, 0.0f);
            pointA = pointCenter + Point(-110.0f, -170.0f);
            pointB = pointA + Point(5.0f, 0.0f);
            description = "PUSH {ROLL LEFT} AND {ROLL RIGHT} TO ROLL LEFT AND RIGHT";
            description2 = "PUSH {MOUSE} TO TOGGLE MOUSE CONTROL";
            break;
        }

        case BoosterTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(-70.0f, -170.0f);
            pointB = pointA + Point(5.0f, 0.0f);
            description = "{BOOST} TO BOOST";
            description2 = "";
            break;
        }

        case TargetCenterTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(-144.0f, -170.0f);
            pointB = pointA + Point(5.0f, 0.0f);
            description = "PRESS {CENTER} TO TARGET CENTER";
            description2 = "";
            break;
        }

        case FireGunsTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(-75.0, -170.0f);
            pointB = pointA + Point(5.0f, 0.0f);
            description = "PRESS {FIRE} TO FIRE GUNS";
            description2 = "";
            break;
        }

        case TargetEnemyTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(-72.0, -170.0f);
            pointB = pointA + Point(5.0f, 0.0f);
            description = "PUSH {ENEMY} TO TARGET ENEMY";
            description2 = "";
            break;
        }

        case MissileTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(-140.0, -170.0f);
            pointB = pointA + Point(5.0f, 0.0f);
            description = "PRESS {MISSILE} TO FIRE MISSILE";
            description2 = "";
            break;
        }

        case CloakTrainingOverlay:
        {
            pointDelta = Point(1.0f, 1.0f);
            pointA = pointCenter + Point(-75.0, -170.0f);
            pointB = pointA + Point(5.0f, 0.0f);
            description = "PUSH {CLOAK} TO TOGGLE CLOAK";
            description2 = "";
            break;
        }

        }

        if (GetWindow()->IsModernHUD()) {
            RenderModernTrainingOverlay(pContext, pointA, pointB, description, description2);
            return;
        }
        description = GetOverlayWords((PCC)description).c_str();
        description2 = GetOverlayWords((PCC)description2).c_str();

        // begin the ddraw procedure
        pContext->PushState();

        // we want to use a red line with red text, and the thing has to be visible
        pContext->SetLineWidth(2.0f);

        // compute the third vertex from the first two and the width of the description.
        // this is then used to compute where to draw the text

        TRef<IEngineFont> pfont = TrekResources::SmallFont();

        pointTextSize = Point::Cast(pfont->GetTextExtent(description));
        pointC = pointB + Point(pointDelta.X() * pointTextSize.X(), 0.0f);
        float   fLeft;
        float   fBottom;
        if (pointDelta.X() < 0.0f)
            fLeft = pointC.X();
        else
            fLeft = pointB.X();

        if (pointDelta.Y() < 0.0f)
            fBottom = pointB.Y() + 2.0f;
        else
            fBottom = pointB.Y() - (float(pfont->GetHeight()) + 2.0f);
        pointText = Point(fLeft, fBottom);
        pointText2 = Point(fLeft, (fBottom - (float(pfont->GetHeight()) + 4.0f)));

        // build the vertex list from the three points
        edgeVertices.SetCount(3);
        edgeVertices.Set(0, VertexL(Vector(pointA.X(), pointA.Y(), 0.0f), colorLine));
        edgeVertices.Set(1, VertexL(Vector(pointB.X(), pointB.Y(), 0.0f), colorLine));
        edgeVertices.Set(2, VertexL(Vector(pointC.X(), pointC.Y(), 0.0f), colorLine));

        // set the indices up for the edge list. There are two edges to draw
        edgeIndices.SetCount(4);
        edgeIndices.Set(0, 0);
        edgeIndices.Set(1, 1);
        edgeIndices.Set(2, 1);
        edgeIndices.Set(3, 2);

        // draw the lines, the description, and the hilite image
        pContext->DrawLines(edgeVertices, edgeIndices);
        pContext->DrawString(pfont, colorLine, pointText, description);
        if (s_trainingOverlay == RollTrainingOverlay || s_trainingOverlay == FuelTrainingOverlay) {
            pContext->DrawString(pfont, colorLine, pointText2, description2);
        }
        if (s_trainingOverlay == ThrottleTrainingOverlay) {
            pointText2 = Point((fLeft - 140.0f), (fBottom - (float(pfont->GetHeight()) + 4.0f)));
            pContext->DrawString(pfont, colorLine, pointText2, description2);
        }
        pContext->DrawImage(m_psurfaceTrainingOverlay, true, pointA);

        // finished drawing
        pContext->PopState();
    }

    void Render(Context* pcontext)
    {
        if (TrekWindow::InternalCamera(GetWindow()->GetCameraMode()) || (GetWindow()->GetCameraMode() == TrekWindow::cmExternalChase) || (GetWindow()->GetCameraMode() == TrekWindow::cmExternalMissile))
        {
            //
            // Rendering attributes
            //

            pcontext->SetShadeMode(ShadeModeFlat);
            pcontext->SetLinearFilter(false, true);
            pcontext->Clip(GetViewRect()->GetValue());

            //
            // Draw the indicators
            //

            if (GetWindow()->GetShowJoystickIndicator())
                RenderJoystickIndicator(pcontext);

            RenderLeadIndicator(pcontext);

            ImodelIGC* pmodelAccepted = trekClient.GetShip()->GetCommandTarget(c_cmdAccepted);
            ImodelIGC* pmodelCurrent = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);

            if (pmodelAccepted == pmodelCurrent)
                RenderTurnIndicator(pcontext, pmodelAccepted, Color(1, 1, 0), MakeShapeColor(0xffe94a));
            else
            {
                RenderTurnIndicator(pcontext, pmodelAccepted, Color(0, 1, 0), GetAccentShapeColor());
                RenderTurnIndicator(pcontext, pmodelCurrent, Color(1, 0, 0), GetAlertShapeColor());
            }

            RenderTrainingOverlay(pcontext);

            RenderDirectionIndicator(pcontext);
        }
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Indicator Image Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Image> CreateIndicatorImage(Modeler* pmodeler, Viewport* pviewport, Number* ptime)
{
    return new IndicatorImage(pmodeler, pviewport, ptime);
}

//////////////////////////////////////////////////////////////////////////////
//
// Waiting room text
//
//////////////////////////////////////////////////////////////////////////////

static bool IsInWaitingRoom()
{
    MissionInfo* pmission = trekClient.MyMission();
    return pmission && pmission->IsWaitingRoom() && trekClient.IsInGame() && trekClient.GetShip();
}

ZString GetWaitingRoomText()
{
    if (!IsInWaitingRoom())
        return ZString();

    int cPlayers = 0;
    for (ShipLinkIGC* psl = trekClient.GetSide()->GetShips()->first(); psl; psl = psl->next()) {
        if (psl->data()->GetPilotType() >= c_ptPlayer)
            ++cPlayers;
    }
    return "Waiting room: " + ZString(cPlayers) + (cPlayers == 1 ? " player" : " players");
}

static ZString GetStartsInText(int seconds)
{
    return "The match starts in " + ZString(seconds) + (seconds == 1 ? " second" : " seconds");
}

ZString GetReadyCheckText()
{
    MissionInfo* pmission = trekClient.MyMission();
    if (!IsInWaitingRoom() || !pmission->IsReadyCheckRunning())
        return ZString();

    const ZString strSeconds = " (" + ZString(pmission->GetReadyCheckSeconds()) + ")";
    if (!pmission->IsReadyForMatch(trekClient.GetShipID()))
        return (GetWindow()->GetNewLook() ? "Are you ready? Press Esc to answer" : "Are you ready? Press Esc, then Y") + strSeconds;

    if (const int count = pmission->GetMatchCount())
        return GetStartsInText(count);

    // everyone who still has to answer
    std::vector<std::string> names;
    for (ShipLinkIGC* psl = trekClient.GetSide()->GetShips()->first(); psl; psl = psl->next()) {
        if (psl->data()->GetPilotType() < c_ptPlayer || pmission->IsReadyForMatch(psl->data()->GetObjectID()))
            continue;
        names.push_back(psl->data()->GetName());
    }
    return GetReadyWaitText(names, pmission->GetReadyCheckSeconds()).c_str();
}

ZString GetMatchCountdownText()
{
    const ZString strReady = GetReadyCheckText();
    if (!strReady.IsEmpty())
        return strReady;

    const int seconds = IsInWaitingRoom() ? trekClient.MyMission()->GetAutoStartSeconds() : 0;
    if (seconds == 0)
        return ZString();
    return GetStartsInText(seconds);
}

ZString GetTeamPickText(bool* pbWaiting)
{
    *pbWaiting = false;
    MissionInfo* pmission = trekClient.MyMission();
    if (!IsInWaitingRoom() || !pmission->GetSetup())
        return ZString();

    const MissionInfo::TeamPick pick = pmission->GetTeamPick(trekClient.GetShipID());
    PlayerInfo* pfriend = pick.shipidFriend == NA ? nullptr : trekClient.FindPlayer(pick.shipidFriend);
    if (pick.sideID == NA)
        return pfriend ? ZString("You will play on the same team as ") + pfriend->CharacterName() : ZString();

    const ZString strTeam = CensorBadWords(ZString(pmission->GetSetup()->rgszName[pick.sideID]));
    if (pick.bAccepted)
        return "You will play on " + strTeam + (pfriend ? ZString(", with ") + pfriend->CharacterName() : ZString());

    *pbWaiting = true;
    const ShipID shipidCommander = pmission->GetPickCommander(pick.sideID);
    PlayerInfo* pcommander = shipidCommander == NA ? nullptr : trekClient.FindPlayer(shipidCommander);
    return "Waiting for " + (pcommander ? ZString(pcommander->CharacterName()) : ZString("the commander")) + " to accept you on " + strTeam;
}

static bool IsFlyingInWaitingRoom()
{
    return trekClient.GetShip()->GetSourceShip()->GetCluster() != NULL;
}

// not over the ship list in base, which fills the screen
static bool HasPlaceForWaitingRoomText()
{
    return IsInWaitingRoom() && (IsFlyingInWaitingRoom() || GetWindow()->GetViewMode() != TrekWindow::vmLoadout);
}

std::vector<WaitingRoomLine> GetWaitingRoomLines()
{
    if (!HasPlaceForWaitingRoomText() || GetWindow()->IsShowingNewHangar())
        return {};

    MissionInfo* pmission = trekClient.MyMission();
    const ShipID shipID = trekClient.GetShipID();
    const SideID sideCommand = pmission->GetCommandSide(shipID);

    WaitingRoomState state;
    state.strTitle = (PCC)GetWaitingRoomText();
    state.strCountdown = (PCC)GetMatchCountdownText();
    state.bCanStartMatch = GetWindow()->CanStartMatch();
    state.bCanOpenSetup = GetWindow()->CanOpenGameSetup();
    state.bCanVolunteer = GetWindow()->CanVolunteer();
    state.bCommandsTeam = sideCommand != NA;
    state.bHasSetup = pmission->GetSetup() != nullptr;
    if (state.bCommandsTeam && state.bHasSetup)
        state.strCommandedTeam = (PCC)CensorBadWords(ZString(pmission->GetSetup()->rgszName[sideCommand]));
    state.bMissedReadyCheck = pmission->HasMissedReadyCheck();
    state.strTeamPick = (PCC)GetTeamPickText(&state.bTeamPickWaits);
    state.cAsking = pmission->CountPickRequests(sideCommand);
    state.bHasVolunteered = pmission->HasVolunteered(shipID);
    state.bFlying = IsFlyingInWaitingRoom();
    state.bNewMenu = GetWindow()->GetNewLook() != nullptr;
    return GetWaitingRoomLines(state);
}

// How the old text looks: the title and the countdown are large
static TRef<IEngineFont> GetWaitingRoomFont(WaitingRoomLineKind kind)
{
    return kind == WaitingRoomLineKind::Title || kind == WaitingRoomLineKind::Countdown
        ? TrekResources::LargeBoldFont() : TrekResources::SmallFont();
}

static float GetWaitingRoomStep(WaitingRoomLineKind kind)
{
    const float gap = kind == WaitingRoomLineKind::Title || kind == WaitingRoomLineKind::Countdown ? 4.0f : 2.0f;
    return GetWaitingRoomFont(kind)->GetHeight() + gap;
}

static Color GetWaitingRoomColor(WaitingRoomLineKind kind)
{
    switch (kind)
    {
        case WaitingRoomLineKind::Countdown:
        case WaitingRoomLineKind::Notice:   return Color(1.0f, 0.8f, 0.2f);
        case WaitingRoomLineKind::Hint:     return Color(0.75f, 0.75f, 0.75f);
        default:                            return Color::White();
    }
}

float GetOldWaitingRoomHeight(const std::vector<WaitingRoomLine>& lines)
{
    float height = 0.0f;
    for (const WaitingRoomLine& line : lines)
        height += GetWaitingRoomStep(line.kind);
    return height;
}

class WaitingRoomImage : public Image {
    TRef<Boolean> m_pboolShowOld;
    TRef<Number>  m_ptop;       // from the top of the window

    Viewport* GetViewport() { return Viewport::Cast(GetChild(0)); }

    static void DrawCentered(Context* pcontext, IEngineFont* pfont, const Color& color, float x, float yTop, const ZString& str)
    {
        WinPoint size = pfont->GetTextExtent(str);
        // whole pixels, or the letters blur
        pcontext->DrawString(pfont, color, Point(floor(x - size.X() / 2.0f), floor(yTop - size.Y())), str);
    }

public:
    WaitingRoomImage(Viewport* pviewport, Number* ptime, Boolean* pboolShowOld, Number* ptop) :
        Image(pviewport, ptime),
        m_pboolShowOld(pboolShowOld),
        m_ptop(ptop)
    {
    }

    void Render(Context* pcontext)
    {
        // in every style, also where something else shows the countdown
        if (HasPlaceForWaitingRoomText() && !GetMatchCountdownText().IsEmpty() && trekClient.MyMission()->GetAutoStartSeconds() > 0)
            LocalTest::Step("countdown shown");
        if (!m_pboolShowOld->GetValue())
            return;

        const Rect& rect = GetViewport()->GetViewRect()->GetValue();
        const float x = rect.Center().X();
        float yTop = rect.YMax() - m_ptop->GetValue();
        for (const WaitingRoomLine& line : GetWaitingRoomLines())
        {
            DrawCentered(pcontext, GetWaitingRoomFont(line.kind), GetWaitingRoomColor(line.kind), x, yTop, line.strText.c_str());
            yTop -= GetWaitingRoomStep(line.kind);
        }
    }
};

TRef<Image> CreateWaitingRoomImage(Viewport* pviewport, Number* ptime, Boolean* pboolShowOld, Number* ptop)
{
    return new WaitingRoomImage(pviewport, ptime, pboolShowOld, ptop);
}

//////////////////////////////////////////////////////////////////////////////
//
// static member management
//
//////////////////////////////////////////////////////////////////////////////
TrainingOverlay  IndicatorImage::s_trainingOverlay = NoTrainingOverlay;
std::map<std::string, std::string> IndicatorImage::s_overlayWords;

void    SetTrainingOverlay(TrainingOverlay overlay)
{
    IndicatorImage::s_trainingOverlay = overlay;
    IndicatorImage::s_overlayWords.clear();
}
