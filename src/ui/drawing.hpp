#pragma once

#include "ui.h"
#include "items.hpp"
#include "BackendDX9.h"

#include <functional>
#include <string>
#include <vector>

#include <objidl.h>
namespace Gdiplus {
    // the GDI+ headers expect the min and max macros
    using std::min;
    using std::max;
}
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

// An image made of shapes instead of a file. It is drawn at the size it has on the screen, and again when that size
// changes, so it stays sharp at every resolution. Place it on whole pixels.
class DrawnImage : public WrapImage {
public:
    typedef std::function<void(Gdiplus::Graphics&, const std::vector<float>& values)> Painter;

    // Which part of the picture looks different with the new values, in whole pixels. False if it could be all of it. The rest has to
    // come out the same to the last bit, whatever the values are.
    typedef std::function<bool(const std::vector<float>& before, const std::vector<float>& after, Gdiplus::Rect& part)> PartFinder;

    // The pixels of a part of the picture, as they are in the whole one. Nothing if GDI+ fails
    static void PaintPart(const Painter& painter, const std::vector<float>& values, const Gdiplus::Rect& part,
                          const std::function<void(const Gdiplus::BitmapData&)>& fnUse) {
        Gdiplus::Bitmap bitmap(part.Width, part.Height, PixelFormat32bppARGB);
        {
            Gdiplus::Graphics graphics(&bitmap);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            if (part.X != 0 || part.Y != 0) {
                graphics.TranslateTransform((float)-part.X, (float)-part.Y);
            }
            painter(graphics, values);
        }

        Gdiplus::BitmapData data;
        Gdiplus::Rect all(0, 0, part.Width, part.Height);
        if (bitmap.LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) == Gdiplus::Ok) {
            fnUse(data);
            bitmap.UnlockBits(&data);
        }
    }

private:
    struct Tile {
        int x, y;
        TRef<Surface> psurface;
    };

    Engine* m_pengine;
    Painter m_painter;
    PartFinder m_finder;
    std::vector<float> m_values;
    std::vector<Tile> m_tiles;      // only with a finder

    // Paints only what is different, into the textures that are there. False if that can't be done
    bool Repaint(const std::vector<float>& before, int width, int height) {
        Gdiplus::Rect part;
        if (!m_finder || m_tiles.empty() || !m_finder(before, m_values, part)) {
            return false;
        }
        if (!part.Intersect(Gdiplus::Rect(0, 0, width, height))) {
            return true;    // nothing that can be seen
        }

        bool bDone = false;
        PaintPart(m_painter, m_values, part, [&](const Gdiplus::BitmapData& data) {
            bDone = true;
            for (const Tile& tile : m_tiles) {
                const WinPoint& size = tile.psurface->GetSize();
                Gdiplus::Rect in(tile.x, tile.y, size.X(), size.Y());
                if (!in.Intersect(part)) {
                    continue;
                }
                const PixelRect area = { in.X - tile.x, in.Y - tile.y, in.GetRight() - tile.x, in.GetBottom() - tile.y };
                void* ppixels = nullptr;
                int pitch = 0;
                if (!BackendDX9::Get()->OpenTexture(tile.psurface->GetTexHandle(), TextureAccess::Write, &area, ppixels, pitch)) {
                    bDone = false;
                    continue;
                }
                for (int y = 0; y < in.Height; ++y) {
                    memcpy((BYTE*)ppixels + y * pitch, (const BYTE*)data.Scan0 + (in.Y - part.Y + y) * data.Stride + (in.X - part.X) * 4, in.Width * 4);
                }
                BackendDX9::Get()->CloseTexture(tile.psurface->GetTexHandle());
            }
        });
        return bDone;
    }

    TRef<Image> Paint(int width, int height) {
        // Cards aren't required to support textures over 2048 pixels. A multiple of 512 could be shrunk by the engine's
        // texture size setting, so stay clear of those too.
        static const int c_tile = 1000;

        static bool bStarted = []() {
            ULONG_PTR token;
            Gdiplus::GdiplusStartupInput input;
            return Gdiplus::GdiplusStartup(&token, &input, NULL) == Gdiplus::Ok;
        }();
        if (!bStarted || width <= 0 || height <= 0) {
            return Image::GetEmpty();
        }

        TRef<Image> presult = Image::GetEmpty();
        m_tiles.clear();
        PaintPart(m_painter, m_values, Gdiplus::Rect(0, 0, width, height), [&](const Gdiplus::BitmapData& data) {
            TRef<PixelFormat> ppf = new PixelFormat(32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
            TRef<GroupImage> pgroup = new GroupImage();
            for (int y = 0; y < height; y += c_tile) {
                for (int x = 0; x < width; x += c_tile) {
                    TRef<Surface> psurface = m_pengine->CreateSurface(
                        WinPoint(std::min(c_tile, width - x), std::min(c_tile, height - y)),
                        ppf,
                        data.Stride,
                        (BYTE*)data.Scan0 + y * data.Stride + x * 4,
                        NULL,
                        false,
                        Color(0, 0, 0)
                    );
                    pgroup->AddImageToTop(ImageTransform::Translate(
                        new ConstantImage(psurface, "drawing"),
                        new PointValue(Point((float)x, (float)y))
                    ));
                    if (m_finder) {
                        m_tiles.push_back({ x, y, psurface });
                    }
                }
            }
            presult = (TRef<Image>)pgroup;
        });
        return presult;
    }

public:
    // The painter gets the width, the height and then the other values.
    DrawnImage(Engine* pengine, PointValue* psize, const std::vector<TRef<Number>>& values, Painter painter, PartFinder finder = nullptr) :
        m_pengine(pengine),
        m_painter(painter),
        m_finder(finder),
        WrapImage(Image::GetEmpty(), PointTransform::X(psize))
    {
        AddChild(PointTransform::Y(psize));
        for (const TRef<Number>& value : values) {
            AddChild(value);
        }
    }

    bool CanKeepDrawing() override { return true; }

    void Evaluate() override {
        std::vector<float> values;
        for (int i = 1; i < GetChildCount(); ++i) {
            values.push_back(Number::Cast(GetChild(i))->GetValue());
        }
        if (values != m_values) {
            const std::vector<float> before = m_values;
            m_values = values;
            const int width = (int)ceilf(values[0]);
            const int height = (int)ceilf(values[1]);
            if (!Repaint(before, width, height)) {
                TRef<Image> pimage = Paint(width, height);
                pimage->Update();
                SetChildSilently(0, pimage);
            }
        }
        WrapImage::Evaluate();
    }
};

// How a shape is filled and outlined. The colors are read once.
struct DrawnStyle {
    bool bFill = false;
    bool bStroke = false;
    Gdiplus::Color colorFill;
    Gdiplus::Color colorStroke;

    static Gdiplus::Color ReadColor(const sol::object& object) {
        TRef<ColorValue> pcolor = object.as<TRef<ColorValue>>();
        pcolor->Update();
        const Color& color = pcolor->GetValue();
        auto channel = [](float f) { return (BYTE)(std::max(0.0f, std::min(1.0f, f)) * 255.0f + 0.5f); };
        return Gdiplus::Color(channel(color.A()), channel(color.R()), channel(color.G()), channel(color.B()));
    }

    DrawnStyle(const sol::table& table) {
        sol::object fill = table["Fill"];
        if (fill.valid()) {
            bFill = true;
            colorFill = ReadColor(fill);
        }
        sol::object stroke = table["Stroke"];
        if (stroke.valid()) {
            bStroke = true;
            colorStroke = ReadColor(stroke);
        }
    }

    // The same colors with less of their opacity: 1 is all of it, and 0 none
    DrawnStyle Fade(float fill, float stroke) const {
        auto fade = [](const Gdiplus::Color& color, float share) {
            return Gdiplus::Color((BYTE)(color.GetA() * std::max(0.0f, std::min(1.0f, share)) + 0.5f), color.GetR(), color.GetG(), color.GetB());
        };
        DrawnStyle style = *this;
        style.colorFill = fade(colorFill, fill);
        style.colorStroke = fade(colorStroke, stroke);
        return style;
    }

    void Paint(Gdiplus::Graphics& graphics, const Gdiplus::GraphicsPath& path, float width, const std::vector<float>& dash) const {
        if (bFill) {
            Gdiplus::SolidBrush brush(colorFill);
            graphics.FillPath(&brush, &path);
        }
        if (bStroke) {
            Gdiplus::Pen pen(colorStroke, width);
            pen.SetLineJoin(Gdiplus::LineJoinRound);
            if (!dash.empty()) {
                pen.SetDashPattern(dash.data(), (int)dash.size());
            }
            graphics.DrawPath(&pen, &path);
        }
    }
};

// One shape of Image.Drawing: { Points={x,y,...}, Closed=true }, { Ellipse={x,y,rx,ry} } or { Text="", Font="", Size=n, X=n, Y=n },
// each with Fill and/or Stroke, Width and Dash={on,off}.
class DrawnShape {
private:
    DrawnStyle m_style;
    std::vector<float> m_points;
    std::vector<float> m_ellipse;
    std::vector<float> m_dash;
    bool m_bClosed;
    float m_width;
    std::wstring m_strText;
    std::wstring m_strFont;
    float m_size;
    float m_x;
    float m_y;

    static std::vector<float> ReadNumbers(const sol::table& table, const char* szKey) {
        std::vector<float> result;
        sol::optional<sol::table> numbers = table[szKey];
        if (numbers) {
            for (size_t i = 1; i <= numbers.value().size(); ++i) {
                result.push_back(numbers.value().get<float>(i));
            }
        }
        return result;
    }

    static std::wstring ReadText(const sol::table& table, const char* szKey) {
        std::string str = table.get_or(szKey, std::string());
        return std::wstring(str.begin(), str.end());
    }

public:
    DrawnShape(const sol::table& table) :
        m_style(table),
        m_points(ReadNumbers(table, "Points")),
        m_ellipse(ReadNumbers(table, "Ellipse")),
        m_dash(ReadNumbers(table, "Dash")),
        m_bClosed(table.get_or("Closed", false)),
        m_width(table.get_or("Width", 1.0f)),
        m_strText(ReadText(table, "Text")),
        m_strFont(ReadText(table, "Font")),
        m_size(table.get_or("Size", 0.0f)),
        m_x(table.get_or("X", 0.0f)),
        m_y(table.get_or("Y", 0.0f))
    {
        bool bPoints = m_points.size() >= 4 && m_points.size() % 2 == 0;
        if (!bPoints && m_ellipse.size() != 4 && (m_strText.empty() || m_size <= 0.0f)) {
            throw std::runtime_error("A shape needs Points (two or more), Ellipse (four numbers), or Text with Font and Size");
        }
        for (float& length : m_dash) {
            length /= m_width; // GDI+ counts in line widths
        }
    }

    void Paint(Gdiplus::Graphics& graphics, float scale, float xOrigin, float yOrigin) const {
        // a line never gets so thin that it fades away
        float width = std::max(1.0f, m_width * scale);
        Gdiplus::GraphicsPath path(Gdiplus::FillModeWinding);

        if (!m_points.empty()) {
            std::vector<Gdiplus::PointF> points;
            for (size_t i = 0; i < m_points.size(); i += 2) {
                points.push_back(Gdiplus::PointF(xOrigin + m_points[i] * scale, yOrigin + m_points[i + 1] * scale));
            }
            if (points.size() == 2 && points[0].Y == points[1].Y) {
                // put a level line on whole pixels, or it is drawn as a blurred one
                width = floorf(width + 0.5f);
                points[0].Y = points[1].Y = floorf(points[0].Y - width / 2 + 0.5f) + width / 2;
            }
            path.AddLines(points.data(), (int)points.size());
            if (m_bClosed) {
                path.CloseFigure();
            }
        }
        else if (!m_ellipse.empty()) {
            path.AddEllipse(
                xOrigin + (m_ellipse[0] - m_ellipse[2]) * scale,
                yOrigin + (m_ellipse[1] - m_ellipse[3]) * scale,
                2 * m_ellipse[2] * scale,
                2 * m_ellipse[3] * scale
            );
        }
        else {
            Gdiplus::FontFamily named(m_strFont.c_str());
            const Gdiplus::FontFamily* pfamily = named.IsAvailable() ? &named : Gdiplus::FontFamily::GenericSansSerif();
            path.AddString(m_strText.c_str(), -1, pfamily, Gdiplus::FontStyleRegular, m_size * scale,
                Gdiplus::PointF(xOrigin + m_x * scale, yOrigin + m_y * scale), Gdiplus::StringFormat::GenericTypographic());
        }
        m_style.Paint(graphics, path, width, m_dash);
    }
};

// Image.Drawing(size, scale, origin, shapes): shapes are in their own units, where one unit is "scale" pixels and (0, 0) is
// at "origin". Anything outside the size is cut off.
static TRef<Image> CreateDrawing(Engine* pengine, PointValue* psize, const TRef<Number>& scale, PointValue* porigin, const sol::table& table)
{
    std::vector<DrawnShape> shapes;
    for (size_t i = 1; i <= table.size(); ++i) {
        shapes.push_back(DrawnShape(table.get<sol::table>(i)));
    }
    return (TRef<Image>)new DrawnImage(pengine, psize, { scale, PointTransform::X(porigin), PointTransform::Y(porigin) },
        [shapes](Gdiplus::Graphics& graphics, const std::vector<float>& values) {
            for (const DrawnShape& shape : shapes) {
                shape.Paint(graphics, values[2], values[3], values[4]);
            }
        });
}

// Image.RoundedBox(size, {Radius, Width, Fill, Stroke, Opacity, FillOpacity}) in pixels. The outline stays inside the size.
// Opacity is how much of the colors' own opacity is left, from 0 to 1, and FillOpacity the same for the fill alone. Both may change: the box is
// painted again then, and costs the same as before in every other frame.
static TRef<Image> CreateRoundedBox(Engine* pengine, PointValue* psize, const TRef<Number>& radius, const TRef<Number>& strokeWidth, const sol::table& table)
{
    const DrawnStyle own(table);
    const sol::object opacity = table["Opacity"];
    const sol::object fillOpacity = table["FillOpacity"];
    std::vector<TRef<Number>> numbers = { radius, strokeWidth };
    if (opacity.valid() || fillOpacity.valid()) {
        numbers.push_back(wrapValue<float>(fillOpacity.valid() ? fillOpacity : opacity));
        numbers.push_back(opacity.valid() ? wrapValue<float>(opacity) : (TRef<Number>)new Number(1.0f));
    }
    return (TRef<Image>)new DrawnImage(pengine, psize, numbers,
        [own](Gdiplus::Graphics& graphics, const std::vector<float>& values) {
            const DrawnStyle style = values.size() > 5 ? own.Fade(values[4], values[5]) : own;
            float width = style.bStroke ? std::max(1.0f, floorf(values[3] + 0.5f)) : 0.0f;
            float x = width / 2;
            float y = width / 2;
            float w = ceilf(values[0]) - width;
            float h = ceilf(values[1]) - width;
            if (w <= 0 || h <= 0) {
                return;
            }
            // a diameter of zero isn't a valid arc
            float d = std::max(0.01f, std::min(2 * values[2] - width, std::min(w, h)));

            Gdiplus::GraphicsPath path;
            path.AddArc(x, y, d, d, 180, 90);
            path.AddArc(x + w - d, y, d, d, 270, 90);
            path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
            path.AddArc(x, y + h - d, d, d, 90, 90);
            path.CloseFigure();
            style.Paint(graphics, path, width, {});
        });
}
