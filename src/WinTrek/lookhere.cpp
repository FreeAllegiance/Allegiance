#include "pch.h"
#include "lookhere.h"
#include "drawshape.h"
#include "gamecontrols.h"
#include "panelareas.h"
#include <lookheremark.h>
#include <markernames.h>
#include <sectorlook.h>

void DrawAlephPlates(Context* pcontext, Viewport* viewport);

class LookHereImage : public Image {
private:
    std::function<IclusterIGC*()> m_fnCluster;
    std::vector<LookHereMark>   m_marks;    // kept for its room
    ReadyShapes                 m_shapes;
    TRef<IEngineFont>           m_pfont;
    int                         m_heightFont = 0;

    Viewport* GetViewport() { return Viewport::Cast(GetChild(0)); }

    static void DrawLine(Context* pcontext, IEngineFont* pfont, const Color& color, const Point& point, const ZString& str, float edge)
    {
        const Color colorEdge(0.0f, 0.0f, 0.0f, 0.8f * color.A());
        for (const float x : { -edge, edge })
        {
            for (const float y : { -edge, edge })
                pcontext->DrawString(pfont, colorEdge, point + Point(x, y), str);
        }
        pcontext->DrawString(pfont, color, point, str);
    }

    void DrawMark(Context* pcontext, const LookHereMark& mark, const Point& half, float scale)
    {
        const float alpha = GetLookHereAlpha(mark.timeEnd - trekClient.m_now);
        const ShapeColor color = GetLookHereColor(mark.bCommander, alpha);
        const float reach = GetLookHereReach(mark.bCommander, scale);

        // Where the spot is, as for the markers of ships (UpdateScreenPosition in WinTrek.cpp)
        Camera* pcamera = GetViewport()->GetCamera();
        Point point;
        const bool bInFront = pcamera->TransformLocalToImage(mark.position, point);
        if (bInFront)
            point = point * half.X();
        else
        {
            const Vector direction = pcamera->TransformLocalToEye(mark.position);
            point = Point(direction.X(), direction.Y());
        }
        const LookHerePlace place = PlaceLookHere(point.X(), point.Y(), bInFront, half.X() - reach - c_flBorderSide, half.Y() - reach - c_flBorderSide);
        const Point middle(float(floor(place.x)), float(floor(place.y)));

        DrawShape(pcontext,
                  m_shapes.Get({ mark.bCommander ? 1.0f : 0.0f, scale, alpha },
                               [&]() { return GetLookHereMark(mark.bCommander, scale, color, { 0.0f, 0.0f, 0.0f, 0.6f * alpha }); }),
                  middle);

        // Under it, or over it where there is no room
        const Color colorText(color.red, color.green, color.blue, alpha);
        const float heightLine = float(m_pfont->GetHeight());
        const float edge = std::max(1.0f, float(floor(m_heightFont / 20.0f + 0.5f)));
        IshipIGC* pship = trekClient.m_pCoreIGC->GetShip(mark.shipID);
        const ZString lines[] = { "Look here", pship ? ZString(pship->GetName()) : ZString() };
        const bool bUnder = middle.Y() - reach - 2.0f * heightLine > -half.Y();
        float y = bUnder ? middle.Y() - reach - heightLine : middle.Y() + reach + heightLine;
        for (const ZString& str : lines)
        {
            const float width = float(m_pfont->GetTextExtent(str).X());
            const float x = KeepBetween(middle.X() - width / 2.0f, width, edge - half.X(), half.X() - edge);
            DrawLine(pcontext, m_pfont, colorText, Point(float(floor(x)), float(floor(y))), str, edge);
            y -= heightLine;
        }
    }

public:
    LookHereImage(Viewport* pviewport, const std::function<IclusterIGC*()>& fnCluster) :
        Image(pviewport),
        m_fnCluster(fnCluster)
    {
    }

    void Render(Context* pcontext) override
    {
        trekClient.GetLookHereMarks(m_fnCluster ? m_fnCluster() : GetWindow()->GetSceneCluster(), trekClient.m_now, m_marks);
        if (!m_marks.empty() && GetViewport()->GetCamera()->GetFocus() != 0.0f)
            DrawMarks(pcontext);
        if (!m_fnCluster)
            DrawAlephPlates(pcontext, GetViewport());
    }

    void DrawMarks(Context* pcontext)
    {
        const Rect& rect = GetViewport()->GetViewRect()->GetValue();
        const int heightFont = GetMarkerNameHeight(rect.XSize(), rect.YSize());
        if (!m_pfont || heightFont != m_heightFont)
        {
            m_pfont = CreateEngineFont("Bahnschrift", heightFont, 0, false, false, false);
            m_heightFont = heightFont;
        }

        const float scale = std::max(GetAimScale(rect.XSize(), rect.YSize()), 0.7f);
        const Point center = rect.Center();
        pcontext->PushState();
        pcontext->Translate(Point(float(floor(center.X())), float(floor(center.Y()))));
        {
            // the names of ships and bases keep off these lines
            PanelAreas::Watch watch(pcontext, PanelAreas::Keep::Words);

            // the commander's in front of the others
            for (const bool bCommander : { false, true })
            {
                for (const LookHereMark& mark : m_marks)
                {
                    if (mark.bCommander == bCommander)
                        DrawMark(pcontext, mark, Point(rect.XSize() / 2.0f, rect.YSize() / 2.0f), scale);
                }
            }
        }
        pcontext->PopState();
    }

    ZString GetFunctionName() override { return "LookHereImage"; }
};

TRef<Image> CreateLookHereImage(Viewport* pviewport, const std::function<IclusterIGC*()>& fnCluster)
{
    return new LookHereImage(pviewport, fnCluster);
}

LookHereKind GetLookHereKind(IclusterIGC* pcluster)
{
    std::vector<LookHereMark> marks;
    trekClient.GetLookHereMarks(pcluster, trekClient.m_now, marks);
    LookHereKind kind = LookHereKind::None;
    for (const LookHereMark& mark : marks)
        kind = std::max(kind, mark.bCommander ? LookHereKind::Commander : LookHereKind::Player);
    return kind;
}

void AskLookHere(bool bOnMap)
{
    ConsoleImage* pconsole = GetWindow()->GetConsoleImage();
    if (!pconsole)
        return;
    if (!trekClient.m_fm.IsConnected())
    {
        trekClient.PostText(false, "Look here only works in a match");
        return;
    }

    Vector position;
    if (!bOnMap || !pconsole->GetConsoleData()->GetPointedSpot(position) || !MayLookHereAt(position.LengthSquared()))
    {
        const std::string strMap = GetPlayerKeyName(TK_ConModeCommand), strKey = GetPlayerKeyName(TK_LookHere);
        trekClient.PostText(false, "Look here: in the command view (%s), point at a spot and press %s", strMap.c_str(), strKey.c_str());
    }
    else if (trekClient.LookHere(GetWindow()->GetSceneCluster(), position))
        trekClient.PlaySoundEffect(positiveButtonClickSound);
    else
        trekClient.PostText(false, "Look here: wait a few seconds");
}

void TellLookHere(const LookHereMark& mark)
{
    IshipIGC* pship = trekClient.m_pCoreIGC->GetShip(mark.shipID);
    IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(mark.sectorID);
    debugf("Look: here, from %s%s, in %s at %.0f %.0f %.0f\n", pship ? pship->GetName() : "nobody", mark.bCommander ? " (commander)" : "",
        pcluster ? pcluster->GetName() : "no sector", mark.position.x, mark.position.y, mark.position.z);
    if (!pship || !pcluster || pship == trekClient.GetShip())
        return; // our own one is on the screen, where we pointed

    if (pcluster == GetWindow()->GetSceneCluster())
        trekClient.PostText(mark.bCommander, "%s: Look here", pship->GetName());
    else
        trekClient.PostText(mark.bCommander, "%s: Look here, in %s", pship->GetName(), pcluster->GetName());
}
