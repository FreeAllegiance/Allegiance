#pragma once

// Made-up groups of images, for the tests of drawings that are kept: whole_kept_drawings_tests.cpp compares what Direct3D gets, and
// panelspeed_tests.cpp the pixels on the graphics card.
#include <font.h>
#include <image.h>
#include <imagetransform.h>
#include <surface.h>
#include <valuetransform.h>

#include <functional>
#include <vector>

namespace MadeUp {
    // The same numbers every time
    class Dice {
        uint32_t m_state;
    public:
        Dice(uint32_t seed) : m_state(seed * 2654435761u + 1) {}
        int Below(int count) { m_state = m_state * 1664525u + 1013904223u; return (int)((m_state >> 8) % count); }
        bool Is(int percent) { return Below(100) < percent; }
    };

    // An area of one color, and one that says that it can't be kept
    class AreaImage : public Image {
        bool m_bKeep;
    public:
        AreaImage(Number* pwidth, Number* pblue, bool bKeep) : Image(pwidth, pblue), m_bKeep(bKeep) {}
        bool CanKeepDrawing() override { return m_bKeep; }
        void CalcBounds() override { m_bounds.SetRect(Rect(0, 0, Number::Cast(GetChild(0))->GetValue(), 20)); }
        void Render(Context* pcontext) override
        {
            pcontext->FillRect(Rect(0, 0, Number::Cast(GetChild(0))->GetValue(), 20), Color(0.5f, 0.25f, Number::Cast(GetChild(1))->GetValue() / 100, 0.5f));
        }
    };

    // Makes the images. The same seed gives the same ones, with numbers from fnNumber.
    class Maker {
    public:
        const std::vector<TRef<Surface>>&       pictures;       // three
        const std::vector<TRef<IEngineFont>>&   fonts;          // two
        std::function<TRef<Number>(int)>        fnNumber;
        Dice                                    dice;
        int                                     cNumbers = 0;

        Maker(const std::vector<TRef<Surface>>& picturesArg, const std::vector<TRef<IEngineFont>>& fontsArg, uint32_t seed,
              const std::function<TRef<Number>(int)>& fn)
            : pictures(picturesArg), fonts(fontsArg), fnNumber(fn), dice(seed) {}

        TRef<Number> MakeNumber() { return fnNumber(cNumbers++); }      // 0 to 99

        TRef<Image> MakeImage(int depth)
        {
            switch (dice.Below(depth < 4 ? 10 : 4)) {
                case 0: return (TRef<Image>)new ConstantImage(pictures[dice.Below(3)], "picture");
                case 1: {
                    TRef<Number> pwidth = MakeNumber();
                    return (TRef<Image>)new AreaImage(pwidth, MakeNumber(), dice.Is(90));
                }
                case 2:
                case 3: {
                    static const char* const texts[] = { "Kestrel 42", "Take the garrison now  please", "1,250 m  |  WiMpq" };
                    TRef<StringValue> pstring = new StringValue(ZString(texts[dice.Below(3)]));
                    if (dice.Is(50))
                        pstring = StringTransform::Concat(pstring, NumberTransform::ToString(MakeNumber(), 0));
                    TRef<ColorValue> pcolor = ColorTransform::Create(new Number(1), new Number(0.5f), new Number(0.25f),
                        NumberTransform::Divide(MakeNumber(), new Number(99)));
                    return ImageTransform::String(new FontValue(fonts[dice.Below(2)]), pcolor, new Number(150.0f + dice.Below(100)), pstring,
                        dice.Is(50) ? (Justification)JustifyLeft() : (Justification)JustifyRight(), new Number(2));
                }
                case 4: {
                    TRef<Number> px = MakeNumber();
                    return ImageTransform::Translate(MakeImage(depth + 1), PointTransform::Create(px, MakeNumber()));
                }
                case 5: {
                    TRef<Number> px = MakeNumber(), pwidth = MakeNumber();
                    TRef<RectValue> prect = RectTransform::Create(new Number(0.0f), new Number(0.0f), NumberTransform::Add(px, new Number(40)), pwidth);
                    TRef<Image> pimage = MakeImage(depth + 1);
                    return dice.Is(50) ? ImageTransform::Clip(pimage, prect) : ImageTransform::Cut(pimage, prect);
                }
                case 6: {
                    TRef<Number> pwhich = NumberTransform::Mod(MakeNumber(), new Number(3));
                    TRef<Image> pfirst = MakeImage(depth + 1);
                    return ImageTransform::Switch(pwhich, { { 0, pfirst }, { 1, MakeImage(depth + 1) } });     // and nothing for 2
                }
                case 7: {
                    TRef<Number> palpha = NumberTransform::Divide(MakeNumber(), new Number(99));
                    return ImageTransform::Multiply(new ConstantImage(pictures[dice.Below(3)], "picture"), ColorTransform::Create(new Number(1), new Number(1), new Number(1), palpha));
                }
                default: {
                    TRef<GroupImage> pgroup = new GroupImage();
                    for (int i = 2 + dice.Below(4); i > 0; --i)
                        pgroup->AddImageToTop(MakeImage(depth + 1));
                    return (TRef<Image>)pgroup;
                }
            }
        }

        TRef<Image> MakeAll()
        {
            TRef<GroupImage> pgroup = new GroupImage();
            for (int i = 0; i < 4; ++i) {
                TRef<Number> px = MakeNumber();
                pgroup->AddImageToTop(ImageTransform::Translate(MakeImage(0), PointTransform::Create(px, new Number(20.0f + 100 * i))));
            }
            return (TRef<Image>)pgroup;
        }
    };
}
