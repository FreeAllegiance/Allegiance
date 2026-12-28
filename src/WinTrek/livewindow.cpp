#include "pch.h"
#include "scriptvalue.h"
#include "livewindow.h"
#include "secondview.h"
#include "drawshape.h"
#include "symbolpictures.h"
#include <smallnames.h>
#include <markernames.h>
#include <hangarview.h>
#include <scriptclose.h>

//////////////////////////////////////////////////////////////////////////////
//
// LiveWindow
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    int GetSectorID(IclusterIGC* pcluster)
    {
        return pcluster ? (int)pcluster->GetObjectID() : c_noLiveSector;
    }

    // Shows nothing outside the rectangle, and nothing at all while something else is there
    class LiveWindowImage : public WrapImage {
    private:
        TRef<SimpleModifiableValue<bool>> m_pbShown;

    public:
        LiveWindowImage(Image* pimage, RectValue* prect, SimpleModifiableValue<bool>* pbShown) :
            WrapImage(pimage, prect),
            m_pbShown(pbShown)
        {
        }

        void CalcBounds() override
        {
            m_bounds.SetRect(RectValue::Cast(GetChild(1))->GetValue());
        }

        void Render(Context* pcontext) override
        {
            if (!m_pbShown->GetValue() || !trekClient.GetCluster())
                return;
            const Rect rect = RectValue::Cast(GetChild(1))->GetValue();
            pcontext->Clip(rect);
            pcontext->BeginScissor(rect);
            WrapImage::Render(pcontext);
            pcontext->EndScissor();
        }

        // Whether it shows isn't something that the engine sees change
        bool CanKeepDrawing() override { return false; }

        // The hangar's screen is behind it, and has the button
        MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured) override
        {
            return MouseResult();
        }
    };
}

DockedMap::DockedMap() :
    WrapImage(Image::GetEmpty(), new ModifiableRectValue(Rect(0, 0, 0, 0))),
    m_pdebris(new ModifiableNumber(0.0f)),
    m_pview(SecondView::Create(GetModeler(), GetWindow()->GetTime(), m_pdebris))
{
    SetImage(m_pview->GetImage());
}

DockedMap::~DockedMap()
{
    Hide();
}

void DockedMap::Hide()
{
    m_pview->Hide();
    m_pcluster = NULL;
}

void DockedMap::UpdateMap(IclusterIGC* pcluster, const Rect& room)
{
    const float width = room.XSize(), height = room.YSize();
    if (!pcluster || width < 1 || height < 1) {
        Hide();
        return;
    }
    const LiveWindowPlace place = GetLiveWindowPlace(room.XMin(), room.YMin(), width, height,
        GetWindow()->GetScreenRectValue()->GetValue().YSize());
    const Rect rect(place.left, place.bottom, place.right, place.top);
    ModifiableRectValue* prect = static_cast<ModifiableRectValue*>(GetChild(1));
    if (!(prect->GetValue() == rect))
        prect->SetValue(rect);

    LivePicture picture;
    picture.pcluster = pcluster;
    picture.bMap = picture.bPickRocks = true;
    picture.bDocked = true;
    picture.bInLarge = false;
    picture.fov = s_fDefaultFOV;
    picture.marks = 0.8f;
    const float half = picture.fov / 2;
    const LiveViewFit fit = FitLiveView({ 0, 0, width, height }, width, height, 7500.0f, 1.0f, cosf(half) / sinf(half));
    picture.position = Vector(0, 0, fit.distance);
    picture.orientation.Set(Vector(0, 0, -1), Vector(0, 1, 0));
    m_pcluster = pcluster;
    m_pview->Show(picture, rect);
}

void DockedMap::CalcBounds()
{
    m_bounds.SetRect(RectValue::Cast(GetChild(1))->GetValue());
}

void DockedMap::Render(Context* pcontext)
{
    if (!m_pcluster || !trekClient.GetShip())
        return;
    const Rect rect = RectValue::Cast(GetChild(1))->GetValue();
    pcontext->Clip(rect);
    pcontext->BeginScissor(rect);
    WrapImage::Render(pcontext);
    DrawNames(pcontext, m_pcluster, rect);
    pcontext->EndScissor();
}

void DockedMap::DrawNames(Context* pcontext, IclusterIGC* pcluster, const Rect& rect)
{
    const Rect& screen = GetWindow()->GetScreenRectValue()->GetValue();
    const int height = GetMarkerNameHeight(screen.XSize(), screen.YSize());
    if (!m_pfont || m_heightFont != height) {
        m_heightFont = height;
        m_pfont = CreateEngineFont("Bahnschrift", height, 0, false, false, false);
    }
    const float line = (float)m_pfont->GetHeight();
    if (GetWindow()->IsModernHUD()) {
        const float edge = std::max(1.0f, floorf(height / 20.0f + 0.5f));
        const auto& marks = m_pview->MapMarks();
        std::vector<SmallMapThing> things;
        things.reserve(marks.size());
        for (const SmallMapMark& mark : marks) {
            const float width = mark.name.IsEmpty() ? 0.0f : float(m_pfont->GetTextExtent(mark.name).X()) + 2 * edge;
            things.push_back({ mark.point.X(), mark.point.Y(), mark.half, width, mark.weight });
        }
        const auto names = PlaceSmallNames(things, line + 2 * edge, rect.XMin(), rect.YMin(), rect.XMax(), rect.YMax());
        pcontext->PushState();
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        for (size_t i = 0; i < names.size(); ++i) {
            if (!names[i].shown)
                continue;
            const Color& color = marks[i].color;
            // F3 averages the icon color with its half-bright label color.
            const Color text(color.R() * 0.75f, color.G() * 0.75f, color.B() * 0.75f);
            DrawNameText(pcontext, m_pfont, text, Point(names[i].x + edge, names[i].y + edge), marks[i].name, edge);
        }
        pcontext->PopState();
        return;
    }

    const ShapeColor color = GetSoftShapeColor(1.0f);
    std::vector<Rect> labels;
    pcontext->PushState();
    pcontext->SetBlendMode(BlendModeSourceAlpha);
    for (ObjectType type : { OT_station, OT_ship, OT_warp, OT_asteroid }) {
        for (ModelLinkIGC* link = pcluster->GetPickableModels()->first(); link; link = link->next()) {
            ImodelIGC* model = link->data();
            Point point;
            float radius;
            if (model->GetObjectType() != type || !m_pview->SectorMark(model, point, radius))
                continue;
            const ZString name(GetModelName(model));
            const float width = (float)m_pfont->GetTextExtent(name).X();
            if (name.IsEmpty() || width > rect.XSize() || line > rect.YSize())
                continue;
            const float x = floorf(std::max(rect.XMin(), std::min(rect.XMax() - width, point.X() - width / 2)));
            const float gap = std::max(5.0f, radius);
            const float below = point.Y() - gap - line;
            const float y = floorf(below >= rect.YMin() ? below : point.Y() + gap);
            if (y + line > rect.YMax() || std::any_of(labels.begin(), labels.end(), [&](const Rect& box) {
                return x < box.XMax() && x + width > box.XMin() && y < box.YMax() && y + line > box.YMin();
            }))
                continue;
            labels.emplace_back(x, y, x + width, y + line);
            pcontext->DrawString(m_pfont, Color(color.red, color.green, color.blue), Point(x, y), name);
        }
    }
    pcontext->PopState();
}

LiveWindow::LiveWindow(Image* pimageSector) :
    m_prect(new ModifiableRectValue(Rect(0, 0, 640, 360))), // until a script says where
    m_prectStars(new ModifiableRectValue(Rect(0, 0, 640, 360))),
    m_pstrText(new SimpleModifiableValue<ZString>("")),
    m_pbShown(new SimpleModifiableValue<bool>(false))
{
    m_pimage = new LiveWindowImage(pimageSector, m_prect, m_pbShown);
}

void LiveWindow::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    map["Live window text"] = Expose<ZString>(m_pstrText);

    TRef<LiveWindow> pthis = this;
    typedef std::function<void(sol::this_state, TRef<PointValue>, TRef<PointValue>)> PlaceFunction;
    map["Live window place"] = TypeExposer<PlaceFunction>::Create(PlaceFunction(
        [pthis](sol::this_state state, TRef<PointValue> ppoint, TRef<PointValue> psize) {
            if (!ppoint || !psize)
                throw std::runtime_error("Live window place needs a point and a size");
            pthis->m_ppoint = ppoint;
            pthis->m_psize = psize;
            // not if another script gave a new one since, as after a change of colors
            AtScriptClose(state, [pthis, psize]() {
                if ((PointValue*)pthis->m_psize == (PointValue*)psize) {
                    pthis->m_ppoint = NULL;
                    pthis->m_psize = NULL;
                }
            });
        }
    ));
}

void LiveWindow::Open()
{
    m_view = LiveViewRequest();
    m_wait = LiveViewWait();
    m_idStation = -1;
    m_idCameraSector = c_noLiveSector;
    m_pbShown->SetValue(false);
    UpdatePlace();
}

void LiveWindow::UpdatePlace()
{
    if (!m_ppoint || !m_psize)
        return;
    m_ppoint->Update();
    m_psize->Update();
    const Point point = m_ppoint->GetValue();
    const Point size = m_psize->GetValue();
    if (size.X() < 1.0f || size.Y() < 1.0f)
        return;
    const LiveWindowPlace place = GetLiveWindowPlace(point.X(), point.Y(), size.X(), size.Y(),
        GetWindow()->GetScreenRectValue()->GetValue().YSize());
    const Rect rect(place.left, place.bottom, place.right, place.top);
    if (!(m_prect->GetValue() == rect))
        m_prect->SetValue(rect);
    const Rect rectStars(point, point + size);
    if (!(m_prectStars->GetValue() == rectStars))
        m_prectStars->SetValue(rectStars);
}

void LiveWindow::Update(float dt, bool bShown)
{
    IstationIGC* pstation = trekClient.GetShip() ? trekClient.GetShip()->GetStation() : NULL;
    IclusterIGC* pcluster = pstation ? pstation->GetCluster() : NULL;
    if (!pcluster) {
        SetIfChanged<bool>(m_pbShown, false); // there is none for a moment while launching
        return;
    }

    if ((int)pstation->GetObjectID() != m_idStation) {
        // The server stops telling us about the sector that it showed when we change base, so ask again if it's the same one
        if (m_idStation != -1 && trekClient.GetViewCluster() == pcluster)
            trekClient.RequestViewCluster(NULL);
        m_view = LiveViewRequest();
        m_idStation = pstation->GetObjectID();
        m_idCameraSector = c_noLiveSector;
    }

    const int idWanted = GetSectorID(pcluster);
    if (m_view.Update(GetSectorID(trekClient.GetViewCluster()), idWanted, dt) != c_noLiveSector)
        trekClient.RequestViewCluster(pcluster);
    m_wait.Update(GetSectorID(trekClient.GetViewCluster()), idWanted, dt);
    SetIfChanged<ZString>(m_pstrText, m_wait.GetText(pcluster->GetName()).c_str());

    SetIfChanged<bool>(m_pbShown, bShown && m_psize && trekClient.GetViewCluster() == pcluster);
    UpdatePlace();
}

void LiveWindow::UpdateCamera(float dt)
{
    IclusterIGC* pcluster = trekClient.GetCluster();
    if (GetSectorID(pcluster) != m_idCameraSector) {
        m_idCameraSector = GetSectorID(pcluster);
        m_camera.Start(pcluster, NULL, true);
    }
    else
        m_camera.Update(dt);
}
