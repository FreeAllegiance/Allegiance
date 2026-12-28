#include "pch.h"
#include "drawshape.h"
#include "pointerimage.h"
#include <pointershapes.h>
#include <ordericons.h>
#include <cursoricons.h>

namespace {
    class PointerImage : public Image {
    private:
        std::string             m_strName;
        TRef<Image>             m_pimageOld;
        std::function<bool()>   m_fnModern;
        ReadyShape              m_shape;
        bool                    m_bReady = false;
        bool                    m_bOriginalColors = false;  // that m_shape is for

    public:
        PointerImage(const std::string& strName, Image* pimageOld, const std::function<bool()>& fnModern) :
            m_strName(strName),
            m_pimageOld(pimageOld),
            m_fnModern(fnModern)
        {
        }

        void CalcBounds()
        {
            // larger than any of them
            m_bounds.SetRect(Rect(-32.0f, -32.0f, 32.0f, 32.0f));
        }

        void Render(Context* pcontext)
        {
            const int order = c_bSharpOrderIcons ? GetOrderIconId(m_strName) : -1;
            const CursorIcon icon = GetCursorIcon(m_strName);
            if (order < 1 && icon == CursorIcon::Previous && !m_fnModern()) {
                m_pimageOld->Render(pcontext);
                return;
            }

            const bool bOriginalColors = UiEngine::IsOriginalColors();
            if (!m_bReady || bOriginalColors != m_bOriginalColors) {
                m_bReady = true;
                m_bOriginalColors = bOriginalColors;
                PointerColors colors;
                colors.arrow = MakeShapeColor(bOriginalColors ? 0xffffff : 0xe9ffff);
                colors.sign = GetAccentShapeColor();
                colors.warning = GetAlertShapeColor();
                colors.edge = GetSeaShapeColor(0.95f);
                if (order > 0)
                    m_shape = MakeReadyShape(GetOrderPointer(order, colors.sign, colors.edge));
                else if (icon == CursorIcon::Previous || icon == CursorIcon::Modern)
                    m_shape = MakeReadyShape(GetPointerShape(m_strName, colors));
                else if (icon == CursorIcon::Glass)
                    m_shape = MakeReadyShape(GetWaitPointer(colors));
                else
                    m_shape = MakeReadyShape(GetCursorArt(icon, colors.arrow, colors.edge));
            }
            DrawShape(pcontext, m_shape, Point(0.0f, 0.0f));
        }

        ZString GetFunctionName() { return "PointerImage"; }
    };
}

TRef<Image> CreatePointerImage(const std::string& strName, Image* pimageOld, const std::function<bool()>& fnModern)
{
    return new PointerImage(strName, pimageOld, fnModern);
}
