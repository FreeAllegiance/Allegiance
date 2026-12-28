#ifndef _DRAWSHAPE_H_
#define _DRAWSHAPE_H_

// Draws the marks of the Modern flying screen (src/Inc/aimshapes.h, src/Inc/radarmarks.h). The colors are those of the scripts, Artwork/global/colors.lua
// and colors_original.lua.

#include <aimshapes.h>

inline ShapeColor MakeShapeColor(int rgb, float alpha = 1.0f)
{
    return { ((rgb >> 16) & 0xff) / 255.0f, ((rgb >> 8) & 0xff) / 255.0f, (rgb & 0xff) / 255.0f, alpha };
}

inline ShapeColor MakeShapeColor(const Color& color)
{
    return { color.R(), color.G(), color.B(), color.A() };
}

inline ShapeColor GetAccentShapeColor() { return MakeShapeColor(UiEngine::IsOriginalColors() ? 0xffcf43 : 0x62e6e2); }
inline ShapeColor GetAlertShapeColor()  { return MakeShapeColor(UiEngine::IsOriginalColors() ? 0xff7693 : 0xff7d8c); }
inline ShapeColor GetSeaShapeColor(float alpha)  { return MakeShapeColor(UiEngine::IsOriginalColors() ? 0x140000 : 0x031417, alpha); }
inline ShapeColor GetSoftShapeColor(float alpha) { return MakeShapeColor(UiEngine::IsOriginalColors() ? 0xc5c6de : 0x8fd5d4, alpha); }

// A shape with its colors as Direct3D has them, ready to draw
typedef std::vector<ShapeCorner> ReadyShape;

inline ReadyShape MakeReadyShape(const AimShape& shape)
{
    ReadyShape corners;
    corners.reserve(shape.GetPoints().size());
    for (const ShapePoint& each : shape.GetPoints())
        corners.push_back({ each.x, each.y, MakeD3DCOLOR(Color(each.color.red, each.color.green, each.color.blue, each.color.alpha)) });
    return corners;
}

inline void DrawShape(Context* pcontext, const ReadyShape& shape, const Point& point)
{
    pcontext->DrawShape(shape.data(), (int)shape.size(), point);
}

inline void DrawShape(Context* pcontext, const AimShape& shape, const Point& point)
{
    DrawShape(pcontext, MakeReadyShape(shape), point);
}

// Marks that look the same frame after frame, so that they aren't made again each time. values is all that their look depends on.
class ReadyShapes
{
private:
    struct Entry
    {
        std::vector<float>  values;
        ReadyShape          shape;
    };

    std::vector<Entry>  m_entries;      // the one that was used last is the last one

public:
    template<class Make>
    const ReadyShape& Get(std::initializer_list<float> values, Make make)
    {
        for (size_t i = m_entries.size(); i-- > 0; )
        {
            if (std::equal(values.begin(), values.end(), m_entries[i].values.begin(), m_entries[i].values.end()))
            {
                std::rotate(m_entries.begin() + i, m_entries.begin() + i + 1, m_entries.end());
                return m_entries.back().shape;
            }
        }
        if (m_entries.size() >= 24)
            m_entries.erase(m_entries.begin());
        m_entries.push_back({ values, MakeReadyShape(make()) });
        return m_entries.back().shape;
    }
};

// A shape as an image. Its middle is where the image is.
class ShapeImage : public Image
{
private:
    AimShape    m_shape;
    ReadyShape  m_ready;

public:
    ShapeImage(const AimShape& shape) :
        m_shape(shape),
        m_ready(MakeReadyShape(shape))
    {
    }

    void SetShape(const AimShape& shape)
    {
        m_shape = shape;
        m_ready = MakeReadyShape(shape);
        Changed();
    }

    void CalcBounds()
    {
        if (m_shape.GetPoints().empty()) {
            m_bounds.SetRect(Rect(0.0f, 0.0f, 0.0f, 0.0f));
            return;
        }
        Rect rect(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
        for (const ShapePoint& point : m_shape.GetPoints())
        {
            rect.SetXMin(std::min(rect.XMin(), point.x));
            rect.SetYMin(std::min(rect.YMin(), point.y));
            rect.SetXMax(std::max(rect.XMax(), point.x));
            rect.SetYMax(std::max(rect.YMax(), point.y));
        }
        m_bounds.SetRect(rect);
    }

    void Render(Context* pcontext)
    {
        DrawShape(pcontext, m_ready, Point(0.0f, 0.0f));
    }

    ZString GetFunctionName() { return "ShapeImage"; }
};

#endif
