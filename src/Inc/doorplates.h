#ifndef _DOORPLATES_H_
#define _DOORPLATES_H_

#include "doorcolors.h"
#include <Configuration.h>
#include "../WinTrek/Treki.h"
#include "../WinTrek/drawshape.h"

inline void DrawTeamLetter(Context* pcontext, const Point& point, IsideIGC* side, float size)
{
    if (!c_bDoorColors || !side || !trekClient.GetShip() || !GetConfiguration())
        return;
    static auto setting = GetConfiguration()->GetInt("Ui.TeamSet", 0);
    const int set = (int)setting->GetValue();
    if (set != 3)
        return;
    const std::string letter = RadarLetter(set, side->GetObjectID(), trekClient.GetSideID());
    if (letter.empty())
        return;

    TRef<IEngineFont> font = TrekResources::SmallFont();
    const auto extent = font->GetTextExtent(letter.c_str());
    const float w = extent.X() / 2.0f + 2;
    const float h = extent.Y() / 2.0f + 1;
    const Point center(point.X(), point.Y() + size / 2 + 2 + h);
    static ReadyShapes badges;
    pcontext->PushState();
    pcontext->SetBlendMode(BlendModeSourceAlpha);
    DrawShape(pcontext, badges.Get({ w, h, float(UiEngine::IsOriginalColors()) }, [=]() {
        AimShape shape;
        shape.AddFilled(0, 0, { { -w, -h }, { w, -h }, { w, h }, { -w, h } }, GetSeaShapeColor(1));
        return shape;
    }), center);
    pcontext->DrawString(font, Color::White(), center + Point(2 - w, 1 - h), letter.c_str());
    pcontext->PopState();
}

inline void DrawDoorPlate(Context* pcontext, const Point& center, const DoorInk& ink, float scale)
{
    TRef<IEngineFont> font = TrekResources::SmallFont();
    const auto extent = font->GetTextExtent(ink.word.c_str());
    const float left = -(extent.X() + 24 * scale) / 2;
    const float x = left + extent.X() + 16 * scale;
    const float y = ink.arrow * 7 * scale;
    const float w = 84 * scale;
    const float h = 27 * scale;
    const ShapeColor edge = MakeShapeColor(ink.rgb);
    AimShape shape;
    shape.AddFilled(0, 0, { { -w, -h }, { w, -h }, { w, h }, { -w, h } }, GetSeaShapeColor(1));
    for (int sign : { -1, 1 }) {
        const float ex = sign * (w - scale);
        const float ey = sign * (h - scale);
        shape.AddLine(-w, ey, w, ey, 2 * scale, edge);
        shape.AddLine(ex, -h, ex, h, 2 * scale, edge);
    }
    shape.AddFilled(x, 0, { { x, y }, { x - 8 * scale, -y }, { x + 8 * scale, -y } }, edge);

    pcontext->PushState();
    pcontext->SetBlendMode(BlendModeSourceAlpha);
    DrawShape(pcontext, shape, center);
    pcontext->DrawString(font, Color::White(), center + Point(left, -extent.Y() / 2.0f), ink.word.c_str());
    pcontext->PopState();
}

inline void DrawDoorPlates(Context* pcontext, Camera* camera, const Rect& image, ImodelIGC* model)
{
    if (!c_bDoorColors || !model || model->GetObjectType() != OT_station || !GetConfiguration())
        return;
    static auto setting = GetConfiguration()->GetInt("Ui.DoorMode", 0);
    const int mode = (int)setting->GetValue();
    if (mode < 1 || mode > 4 || !camera || camera->GetFocus() == 0 || GetWindow()->GetRadarMode() == -1)
        return;
    IshipIGC* ship = trekClient.GetShip();
    if (!ship || !ship->GetCluster() || ship->GetCluster() != model->GetCluster())
        return;
    ThingSite* site = model->GetThingSite();
    if (!site || site->GetRadarState() == c_ucRadarOffScreen)
        return;
    const float scale = GetAimScale(image.XSize(), image.YSize()) / GetAimScale(1920, 1080);
    const float radius = site->GetScreenRadius();
    if (radius < 168 * scale)
        return;
    const IstationTypeIGC* type = static_cast<IstationIGC*>(model)->GetStationType();
    if (!type)
        return;

    int ownOut = 0, ownIn = 0;
    if (mode == 4) {
        static auto paintOut = GetConfiguration()->GetInt("Ui.TeamPaint0", StartTeamPaint()[0]);
        static auto paintIn = GetConfiguration()->GetInt("Ui.TeamPaint1", StartTeamPaint()[1]);
        ownOut = (int)paintOut->GetValue();
        ownIn = (int)paintIn->GetValue();
    }

    Rect rect = image;
    rect.Offset(-rect.Center());
    const Orientation& orientation = model->GetOrientation();
    std::vector<Point> placed;
    auto place = [&](const Vector& position, const Vector& direction, bool out) {
        const Vector door = model->GetPosition() + position * orientation;
        const float facing = (direction * orientation) * (camera->GetPosition() - door);
        Point point;
        if (!camera->TransformLocalToImage(door, point))
            return;
        point = rect.TransformNDCToImage(point);
        if (!ShowDoorPlate(point.X(), point.Y(), image.XSize(), image.YSize(), scale, radius, facing, true))
            return;
        for (const Point& other : placed)
            if (std::fabs(point.X() - other.X()) < 168 * scale && std::fabs(point.Y() - other.Y()) < 54 * scale)
                return;
        placed.push_back(point);
        DrawDoorPlate(pcontext, point, DoorWords(mode, out, ownOut, ownIn), scale);
    };

    // Give landing slots first choice when two doors overlap.
    for (int i = 0; i < type->GetLandSlots(); ++i)
        if (type->GetLandPlanes(i) > 0)
            place(type->GetLandPosition(i, 0), type->GetLandDirection(i, 0), false);
    for (int i = 0; i < type->GetLaunchSlots(); ++i)
        place(type->GetLaunchPosition(i), type->GetLaunchDirection(i), true);
}

#endif
