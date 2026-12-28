#include "pch.h"
#include "panelareas.h"

namespace {
    std::vector<NameArea> g_areas;      // of the frame that is being drawn
    std::vector<NameArea> g_areasLast;

    class WatchedImage : public WrapImage {
    public:
        WatchedImage(Image* pimage) :
            WrapImage(pimage)
        {
        }

        void Render(Context* pcontext) override
        {
            PanelAreas::Watch watch(pcontext, PanelAreas::Keep::EachPart);
            WrapImage::Render(pcontext);
        }
    };
}

namespace PanelAreas
{
    void StartFrame()
    {
        g_areasLast.swap(g_areas);
        g_areas.clear();
    }

    const std::vector<NameArea>& GetLast()
    {
        return g_areasLast;
    }

    Watch::Watch(Context* pcontext, Keep keep) :
        m_pcontext(pcontext),
        m_keep(keep)
    {
        m_pcontext->SetDrawListener(this);
    }

    Watch::~Watch()
    {
        m_pcontext->SetDrawListener(nullptr);
        if (!m_block.empty())
            AddNameArea(g_areas, GetAreaAround(m_block));
    }

    void Watch::Add(const Rect& rect)
    {
        AddNameArea(m_keep == Keep::Block ? m_block : g_areas, { rect.XMin(), rect.YMin(), rect.XMax(), rect.YMax() });
    }

    void Watch::AddDrawn(const Rect& rect)
    {
        AddNameArea(m_drawn, { rect.XMin(), rect.YMin(), rect.XMax(), rect.YMax() });
    }

    void Watch::OnDrawString(const Rect& rect, const Rect& rectVisible, const Color& color, const ZString& str)
    {
        if (color.A() <= 0 || rectVisible.IsEmpty())
            return;
        AddDrawn(rectVisible);
        Rect rectText = rectVisible;
        if (m_keep == Keep::Words) {    // some have a pill around them
            const float room = floorf(rectText.YSize() / 2);
            rectText = Rect(rectText.XMin() - room, rectText.YMin(), rectText.XMax() + room, rectText.YMax());
        }
        Add(rectText);
    }

    void Watch::OnDrawImage(const Rect& rect, const Rect& rectVisible)
    {
        AddDrawn(rectVisible);
        if (m_keep != Keep::Words)
            Add(rectVisible);
    }

    void Watch::OnFillRect(const Rect& rect, const Rect& rectVisible, const Color& color)
    {
        if (!KeepsNamesOff(color.R(), color.G(), color.B(), color.A()))
            return;
        AddDrawn(rectVisible);
        if (m_keep != Keep::Words)
            Add(rectVisible);
    }

    TRef<Image> CreateWatchedImage(Image* pimage)
    {
        return new WatchedImage(pimage);
    }
}
