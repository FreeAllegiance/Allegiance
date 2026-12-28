#pragma once

#include "ui.h"
#include "items.hpp"
#include "drawing.hpp"
#include "arcgauge.h"

// Gauge.Arc(size, {...}): a round gauge of segments, see arcgauge.h for its angles. In pixels, and they may change:
// CenterX, CenterY, Radius (of the outer edge) and Thickness. From 0 to 1, and it may change: Fraction. Read once: Start, Sweep,
// Segments, Gap (in degrees), Fill, and Track, the color under all of it. TrackOpacity may be left out: how much of the track's own opacity is
// left, from 0 to 1. It may change too.
//
// It is painted again when a number that may change does: with a new fraction only the segments that fill or empty, and otherwise all
// of it, in a new texture. So give it a fraction in whole percents that is always a number, and keep the size small, with one gauge
// in it.
class GaugeNamespace {
private:
    static sol::object ReadOption(const sol::table& options, const char* szKey) {
        sol::object option = options[szKey];
        if (!option.valid()) {
            throw std::runtime_error(std::string("Gauge.Arc needs ") + szKey);
        }
        return option;
    }

    static TRef<Number> ReadNumber(const sol::table& options, const char* szKey) {
        return wrapValue<float>(ReadOption(options, szKey));
    }

    static TRef<Image> CreateArc(Engine* pengine, PointValue* psize, const sol::table& options) {
        Arc arc;
        arc.start = ReadOption(options, "Start").as<float>();
        arc.sweep = ReadOption(options, "Sweep").as<float>();
        arc.gap = ReadOption(options, "Gap").as<float>();
        arc.cSegments = (int)ReadOption(options, "Segments").as<float>();
        arc.colorFill = DrawnStyle::ReadColor(ReadOption(options, "Fill"));
        arc.colorTrack = DrawnStyle::ReadColor(ReadOption(options, "Track"));

        std::vector<TRef<Number>> numbers = {
            ReadNumber(options, "CenterX"),
            ReadNumber(options, "CenterY"),
            ReadNumber(options, "Radius"),
            ReadNumber(options, "Thickness"),
        };
        const sol::object trackOpacity = options["TrackOpacity"];
        if (trackOpacity.valid()) {
            numbers.push_back(wrapValue<float>(trackOpacity));
        }
        numbers.push_back(ReadNumber(options, "Fraction")); // always the last one, see FindPart

        return (TRef<Image>)new DrawnImage(
            pengine,
            psize,
            numbers,
            [arc](Gdiplus::Graphics& graphics, const std::vector<float>& values) { arc.Paint(graphics, values); },
            [arc](const std::vector<float>& before, const std::vector<float>& after, Gdiplus::Rect& part) { return arc.FindPart(before, after, part); }
        );
    }

public:
    // What of a gauge doesn't change. The values are those of a DrawnImage: its size, the center, the radius, the thickness, how much of the track
    // shows if the script says that, and the fraction.
    struct Arc {
        float start = 0;
        float sweep = 0;
        float gap = 0;
        int cSegments = 0;
        Gdiplus::Color colorFill;
        Gdiplus::Color colorTrack;

        // The pixels that a segment can touch, with some to spare
        Gdiplus::Rect GetBox(const std::vector<float>& values, int iSegment) const {
            const ArcBox box = GetArcBox(values[2], values[3], values[4] - values[5], values[4], GetSegmentArc(start, sweep, gap, iSegment, cSegments));
            const int left = (int)floorf(box.left) - 2;
            const int top = (int)floorf(box.top) - 2;
            return Gdiplus::Rect(left, top, (int)ceilf(box.right) + 2 - left, (int)ceilf(box.bottom) + 2 - top);
        }

        void Paint(Gdiplus::Graphics& graphics, const std::vector<float>& values) const {
            const float thickness = values[5];
            const float radius = values[4] - thickness / 2; // GDI+ wants the middle of the line
            const float fraction = values.back();
            const float track = values.size() > 7 ? std::max(0.0f, std::min(1.0f, values[6])) : 1.0f;
            if (thickness <= 0.0f || radius <= 0.0f) {
                return;
            }

            const Gdiplus::RectF rect(values[2] - radius, values[3] - radius, 2 * radius, 2 * radius);
            Gdiplus::Pen penTrack(Gdiplus::Color((BYTE)(colorTrack.GetA() * track + 0.5f), colorTrack.GetR(), colorTrack.GetG(), colorTrack.GetB()), thickness);
            Gdiplus::Pen penFill(colorFill, thickness);
            for (int i = 0; i < cSegments; ++i) {
                if (!graphics.IsVisible(GetBox(values, i))) {
                    continue;
                }
                const ArcSegment arc = GetSegmentArc(start, sweep, gap, i, cSegments);
                const float fill = GetSegmentFill(fraction, i, cSegments);
                graphics.DrawArc(&penTrack, rect, arc.start, arc.sweep);
                if (fill > 0.0f) {
                    graphics.DrawArc(&penFill, rect, arc.start, arc.sweep * fill);
                }
            }
        }

        // The segments that fill or empty, if only the fraction is new
        bool FindPart(const std::vector<float>& before, const std::vector<float>& after, Gdiplus::Rect& part) const {
            if (before.size() != after.size() || !std::equal(before.begin(), before.end() - 1, after.begin())) {
                return false;
            }
            part = Gdiplus::Rect();
            for (int i = 0; i < cSegments; ++i) {
                if (GetSegmentFill(before.back(), i, cSegments) != GetSegmentFill(after.back(), i, cSegments)) {
                    const Gdiplus::Rect box = GetBox(after, i);
                    if (part.IsEmptyArea()) {
                        part = box;
                    } else {
                        Gdiplus::Rect::Union(part, part, box);
                    }
                }
            }
            return true;
        }
    };

    static void AddNamespace(LuaScriptContext& context) {
        sol::table table = context.GetLua().create_table();

        table["Arc"] = [&context](const TRef<PointValue>& size, sol::table options) {
            return CreateArc(context.GetEngine(), size, options);
        };

        context.GetLua().set("Gauge", table);
    }
};
