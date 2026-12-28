#include "menu.h"
#include <voicemenu.h>
#include <playerclick.h>

#include "controls.h"
#include "enginep.h"
#include "font.h"
#include "menusize.h"
#include "pane.h"
#include "surface.h"

#include <cmath>

/////////////////////////////////////////////////////////////////////////////
//
// SubmenuEventSinkDelegate
//
/////////////////////////////////////////////////////////////////////////////

class SubmenuEventSinkDelegate : public ISubmenuEventSink {
private:
    ISubmenuEventSink* m_psink;

public:
    SubmenuEventSinkDelegate(ISubmenuEventSink* psink) :
        m_psink(psink)
    {
    }

    TRef<IPopup> GetSubMenu(IMenuItem* pitem)
    {
        return m_psink->GetSubMenu(pitem);
    }
};

TRef<ISubmenuEventSink> ISubmenuEventSink::CreateDelegate(ISubmenuEventSink* psink)
{
    return new SubmenuEventSinkDelegate(psink);
}

/////////////////////////////////////////////////////////////////////////////
//
// MenuCommandSinkDelegate
//
/////////////////////////////////////////////////////////////////////////////

class MenuCommandSinkDelegate : public IMenuCommandSink {
private:
    IMenuCommandSink* m_psink;

public:
    MenuCommandSinkDelegate(IMenuCommandSink* psink) :
        m_psink(psink)
    {
    }

    void OnMenuCommand(IMenuItem* pitem)
    {
        m_psink->OnMenuCommand(pitem);
    }

    void OnMenuSelect(IMenuItem* pitem)
    {
        m_psink->OnMenuSelect(pitem);
    }

    void OnMenuClose(IMenu* pmenu)
    {
        m_psink->OnMenuClose(pmenu);
    }
};

TRef<IMenuCommandSink> IMenuCommandSink::CreateDelegate(IMenuCommandSink* psink)
{
    return new MenuCommandSinkDelegate(psink);
}

/////////////////////////////////////////////////////////////////////////////
//
//
//
/////////////////////////////////////////////////////////////////////////////

// The widths of the parts of a menu in the look of the new screens
struct MenuColumns {
    int text;       // where the text starts
    int key;        // where the letter starts
    int arrow;      // where the arrow of a submenu starts
    int width;
    int cap = 0;    // square key in quick chat
    int number = 0;
    bool prompt = false;
    bool player = false;
};

// A line of such a menu. The menu gives it its size.
class MenuLinePane : public Pane {
private:
    std::shared_ptr<const MenuLook> m_plook;
    ZString                         m_str;
    ZString                         m_strKey;
    bool                            m_bHeading;
    bool                            m_bArrow;
    bool                            m_bSelected;
    Color                           m_colorBack;
    Color                           m_colorText;
    Color                           m_colorSelected;
    TRef<IEngineFont>               m_pfont;
    MenuColumns                     m_columns;
    bool                            m_bVoice = false;
    int                             m_matchStart = 0;
    int                             m_matchLength = 0;

public:
    MenuLinePane(const std::shared_ptr<const MenuLook>& plook, bool bHeading, bool bArrow) :
        m_plook(plook),
        m_bHeading(bHeading),
        m_bArrow(bArrow),
        m_bSelected(false),
        m_colorBack(plook->colorBack),
        m_colorText(bHeading ? plook->colorHeading : plook->colorText),
        m_colorSelected(plook->colorSelected),
        m_columns()
    {
    }

    // Lines of dashes are drawn as a rule. They and empty lines are less high than the others.
    bool IsRule() const
    {
        for (int index = 0; index < m_str.GetLength(); index++) {
            if (m_str[index] != '-') {
                return false;
            }
        }
        return m_str.GetLength() > 1;
    }

    void SetVoiceParts(const ZString& group, int start, int length)
    {
        m_bVoice = true;
        m_matchStart = start;
        m_matchLength = length;
        SetKey(group);
    }

    bool IsNarrow() const
    {
        return !m_bVoice && (m_str.IsEmpty() || IsRule());
    }

    int GetTextWidth(IEngineFont* pfont) const
    {
        return IsNarrow() ? 0 : pfont->GetTextExtent(m_str).X();
    }

    int GetKeyWidth(IEngineFont* pfont) const
    {
        return pfont->GetTextExtent(m_strKey).X();
    }

    void SetText(const ZString& str)
    {
        // some lines end in spaces that made the old menu wider
        int length = str.GetLength();
        while (!m_bVoice && length > 0 && str[length - 1] == ' ') {
            length--;
        }
        m_str = str.Left(length);
        NeedPaint();
    }

    void SetKey(const ZString& str)
    {
        m_strKey = str;
        NeedPaint();
    }

    void SetLineSelected(bool bSelected)
    {
        m_bSelected = bSelected;
        NeedPaint();
    }

    void SetLineColors(const Color& colorBack, const Color& colorText, const Color& colorSelected)
    {
        m_colorBack = colorBack;
        m_colorText = colorText;
        m_colorSelected = colorSelected;
        NeedPaint();
    }

    bool HasArrow() const { return m_bArrow; }

    void SetSizes(const MenuSizes& sizes, const MenuColumns& columns, IEngineFont* pfont)
    {
        m_pfont = pfont;
        m_columns = columns;
        SetSize(WinPoint(columns.width, !columns.cap && !columns.player && IsNarrow() ? sizes.narrow : sizes.line));
        NeedPaint();
    }

    void UpdateLayout()
    {
        // the size is the one from SetSizes
    }

    void DrawCap(Surface* surface, int x, int width, const ZString& key)
    {
        const int top = (YSize() - m_columns.cap) / 2;
        surface->FillRect(WinRect(x, top, x + width, top + m_columns.cap), m_plook->colorText);
        const int left = x + (width - m_pfont->GetTextExtent(key).X()) / 2;
        surface->DrawString(m_pfont, m_colorBack, WinPoint(left, (YSize() - m_pfont->GetHeight()) / 2), key);
    }

    void PaintQuick(Surface* surface, int y)
    {
        const int cap = m_columns.cap;
        const int gap = m_columns.key;
        int left = gap;
        int right = XSize() - gap;
        ZString name = m_str;
        if (m_bHeading) {
            if (!m_strKey.IsEmpty()) {
                const int half = std::max(1, cap / 5);
                for (int direction : {1, -1}) {
                    right -= half;
                    for (int i = 0; i < half; ++i) {
                        const int row = YSize() / 2 + direction * (half / 2 - i);
                        surface->FillRect(WinRect(right - i, row, right + i + 1, row + 1), m_plook->colorKey);
                    }
                    right -= half + gap;
                }
            }
            right -= GetKeyWidth(m_pfont);
            surface->DrawString(m_pfont, m_plook->colorKey, WinPoint(right, y), m_strKey);
            right -= gap;
        } else if (m_columns.prompt) {
            name = "Find a line";
            const int width = m_pfont->GetTextExtent("Space").X() + gap;
            DrawCap(surface, right - width, width, "Space");
            right -= width + gap;

            // A ring and its handle.
            const int radius = std::max(1, cap / 4);
            const int cx = left + cap / 3;
            const int cy = YSize() / 2 - cap / 8;
            const int stroke = std::max(1, cap / 10);
            for (int dy = -radius; dy <= radius; ++dy) {
                const int dx = (int)sqrtf(float(radius * radius - dy * dy));
                for (int x : {cx - dx, cx + dx})
                    surface->FillRect(WinRect(x, cy + dy, x + stroke, cy + dy + stroke), m_colorText);
            }
            for (int d = radius / 2; d <= 2 * radius; ++d)
                surface->FillRect(WinRect(cx + d, cy + d, cx + d + stroke, cy + d + stroke), m_colorText);
            left = m_columns.text;
        } else {
            DrawCap(surface, left, cap, m_strKey);
            left = m_columns.text;
            if (m_bArrow)
                right = m_columns.arrow - gap;
        }
        name = name.Left(m_pfont->GetMaxTextLength(name, right - left, true));
        surface->DrawString(m_pfont, m_colorText, WinPoint(left, y), name);
    }

    void Paint(Surface* psurface)
    {
        const int height = YSize();
        if (m_columns.cap && height == 0)
            return;
        psurface->FillRect(WinRect(0, 0, XSize(), height), m_bSelected ? m_colorSelected : m_colorBack);
        if (m_pfont == NULL) {
            return;
        }

        if (m_columns.player) {
            const int y = (height - m_pfont->GetHeight()) / 2;
            const int gap = m_columns.text;
            int right = XSize() - gap;
            if (!m_strKey.IsEmpty()) {
                right -= GetKeyWidth(m_pfont);
                psurface->DrawString(m_pfont, m_plook->colorKey, WinPoint(right, y), m_strKey);
                right -= gap;
            }
            if (right > gap) {
                const int length = m_pfont->GetMaxTextLength(m_str, right - gap, true);
                psurface->DrawString(m_pfont, m_colorText, WinPoint(gap, y), m_str.Left(length));
            }
            return;
        }

        if (m_bVoice) {
            if (m_columns.number && !m_str.IsEmpty() && !m_strKey.IsEmpty())
                DrawCap(psurface, m_columns.key, m_columns.cap, ZString(m_columns.number));
            const int y = (height - 2 * m_pfont->GetHeight()) / 2;
            int x = m_columns.text;
            auto draw = [&](const ZString& text, const Color& color) {
                psurface->DrawString(m_pfont, color, WinPoint(x, y), text);
                x += m_pfont->GetTextExtent(text).X();
            };
            draw(m_str.Left(m_matchStart), m_colorText);
            draw(m_str.Middle(m_matchStart, m_matchLength), m_plook->colorHeading);
            draw(m_str.Right(m_str.GetLength() - m_matchStart - m_matchLength), m_colorText);
            const int margin = m_columns.cap ? m_columns.key : m_columns.text;
            const int width = XSize() - margin - m_columns.text;
            const ZString group = m_strKey.Left(m_pfont->GetMaxTextLength(m_strKey, width, true));
            x = XSize() - margin - m_pfont->GetTextExtent(group).X();
            psurface->DrawString(m_pfont, m_plook->colorKey, WinPoint(x, y + m_pfont->GetHeight()), group);
            return;
        }

        if (!m_columns.cap && IsRule()) {
            const int thick = std::max(1, height / 12);
            const int y = (height - thick) / 2;
            psurface->FillRect(WinRect(m_columns.text, y, XSize() - m_columns.text, y + thick), m_plook->colorEdge);
            return;
        }

        const int y = (height - m_pfont->GetHeight()) / 2;
        if (m_columns.cap) {
            PaintQuick(psurface, y);
            if (m_columns.prompt)
                return;
        } else {
            psurface->DrawString(m_pfont, m_colorText, WinPoint(m_columns.text, y), m_str);
            psurface->DrawString(m_pfont, m_plook->colorKey, WinPoint(m_columns.key, y), m_strKey);
        }

        if (m_bArrow) {
            const int half = std::max(2, height / 6);
            for (int x = 0; x < half; x++) {
                psurface->FillRect(
                    WinRect(m_columns.arrow + x, height / 2 - (half - x), m_columns.arrow + x + 1, height / 2 + (half - x)),
                    m_plook->colorHeading
                );
            }
        }
    }
};

// The outline of such a menu, with round corners
class MenuFramePane : public Pane {
private:
    std::shared_ptr<const MenuLook> m_plook;
    MenuSizes                       m_sizes;

    static int GetInset(int row, int height, int radius)
    {
        const int rowFromEdge = std::min(row, height - 1 - row);
        if (rowFromEdge >= radius) {
            return 0;
        }
        const float y = radius - rowFromEdge - 0.5f;
        return (int)(radius - sqrtf(radius * radius - y * y) + 0.5f);
    }

    void FillRounded(Surface* psurface, int inset, int radius, const Color& color)
    {
        const int height = YSize() - 2 * inset;
        radius = std::min(radius, height / 2);
        for (int row = 0; row < height; row++) {
            if (row == radius && height > 2 * radius) {
                // the straight part in one piece
                psurface->FillRect(WinRect(inset, inset + row, XSize() - inset, inset + height - radius), color);
                row = height - radius;
                if (row >= height) {
                    return;
                }
            }
            const int x = inset + GetInset(row, height, radius);
            psurface->FillRect(WinRect(x, inset + row, XSize() - x, inset + row + 1), color);
        }
    }

public:
    MenuFramePane(const std::shared_ptr<const MenuLook>& plook, Pane* pchild) :
        Pane(pchild),
        m_plook(plook),
        m_sizes()
    {
    }

    void SetSizes(const MenuSizes& sizes)
    {
        m_sizes = sizes;
        NeedLayout();
        NeedPaint();
    }

    void UpdateLayout()
    {
        const int border = m_sizes.edge + m_sizes.pad;
        InternalSetExpand(Child(), WinPoint(0, 0));
        Child()->UpdateLayout();
        InternalSetOffset(Child(), WinPoint(border, border));
        InternalSetSize(Child()->GetSize() + WinPoint(2 * border, 2 * border));
    }

    void Paint(Surface* psurface)
    {
        psurface->FillRect(WinRect(0, 0, XSize(), YSize()), Color(0, 0, 0, 0));
        FillRounded(psurface, 0, m_sizes.radius, m_plook->colorEdge);
        FillRounded(psurface, m_sizes.edge, m_sizes.radius - m_sizes.edge, m_plook->colorBack);
    }
};

/////////////////////////////////////////////////////////////////////////////
//
//
//
/////////////////////////////////////////////////////////////////////////////

class IMenuItemPrivate : public IMenuItem {
public:
    virtual TRef<IPopup> GetPopup(Rect& rect) = 0;
    virtual void         Select(bool bSelect) = 0;
    virtual TRef<Pane>   GetPane()            = 0;
    virtual char         GetAccelerator()     = 0;
    virtual MenuLinePane* GetLinePane()       = 0; // null in the old look
};

class IMenuPrivate : public IMenu {
public:
    virtual void MouseOver(IMenuItemPrivate* pitem, bool bEntered) = 0; // it came to this line, or was already on it
    virtual void MouseLeave(IMenuItemPrivate* pitem) = 0;
    virtual void MouseClick(IMenuItemPrivate* pitem) = 0;
    virtual void TextChanged()                       = 0;
};

/////////////////////////////////////////////////////////////////////////////
//
//
//
/////////////////////////////////////////////////////////////////////////////

class PopupSurfaceSite : public SurfaceSite {
public:
    void UpdateSurface(Surface* psurface) 
    {
        const Color color(74.0f / 255.0f, 124.0f / 255.0f, 88.0f / 255.0f);

//        psurface->FillSurface(Color::Black());
		psurface->FillSurface( Pixel::Create( 0 ) );
        psurface->FillRect(WinRect(1, 1, 2, 8), color);
        psurface->FillRect(WinRect(2, 2, 3, 7), color);
        psurface->FillRect(WinRect(3, 2, 4, 7), color);
        psurface->FillRect(WinRect(4, 3, 5, 6), color);
        psurface->FillRect(WinRect(5, 3, 6, 6), color);
        psurface->FillRect(WinRect(6, 4, 7, 5), color);
    }
};

/////////////////////////////////////////////////////////////////////////////
//
//
//
/////////////////////////////////////////////////////////////////////////////

class IMenuItemImpl : public IMenuItemPrivate {
private:
    /////////////////////////////////////////////////////////////////////////////
    //
    // Types
    //
    /////////////////////////////////////////////////////////////////////////////

    class MenuItemPane : public Pane {
    private:
        IMenuPrivate*     m_pmenu;
        IMenuItemPrivate* m_pitem;

    public:
        MenuItemPane(
            IMenuPrivate*      pmenu,
            IMenuItemPrivate*  pitem,
            Pane*              ppaneChild
        ) :
            m_pmenu(pmenu),
            m_pitem(pitem)
        {
            InsertAtBottom(ppaneChild);
        }

        void UpdateLayout()
        {
            DefaultUpdateLayout();
        }

        void MouseEnter(IInputProvider* pprovider, const Point& point)
        {
            m_pmenu->MouseOver(m_pitem, true);
        }

        void MouseMove(IInputProvider* pprovider, const Point& point, bool bCaptured, bool bInside)
        {
            m_pmenu->MouseOver(m_pitem, false);
        }

        void MouseLeave(IInputProvider* pprovider, const Point& point)
        {
            m_pmenu->MouseLeave(m_pitem);
        }

        MouseResult Button(
            IInputProvider* pprovider,
            const Point& point,
            int button,
            bool bCaptured,
            bool bInside,
            bool bDown
        ) {
            if (button == 0 && !bDown) {
                m_pmenu->MouseClick(m_pitem);
            }

            return MouseResult();
        }
    };

    /////////////////////////////////////////////////////////////////////////////
    //
    // data members
    //
    /////////////////////////////////////////////////////////////////////////////

    IMenuPrivate*           m_pmenu;
    TRef<ISubmenuEventSink> m_psubmenuEventSink;
    int                     m_id;

    TRef<MenuItemPane>      m_ppane;
    TRef<StringPane>        m_pstringPane;
    TRef<StringPane>        m_pstringPaneAccelerator;
    TRef<BorderPane>        m_pborderPane;
    TRef<MenuLinePane>      m_plinePane; // instead of the other panes, in the look of the new screens
    Color                   m_colorBack;
    Color                   m_colorText;
    Color                   m_colorSelectedBack;
    Color                   m_colorSelectedText;
    bool                    m_bSelected;
    bool                    m_bEnabled;
    char                    m_chAccelerator;

public:
    IMenuItemImpl(
        IMenuPrivate* pmenu,
        Modeler* pmodeler,
        ISubmenuEventSink* psubmenuEventSink,
        char chAccelerator,
        int id,
        const ZString& str,
        IEngineFont* pfont,
        const std::shared_ptr<const MenuLook>& plook,
        bool voice
    ) :
        m_pmenu(pmenu),
        m_psubmenuEventSink(psubmenuEventSink),
        m_id(id),
        m_colorBack(         33 / 255.0f,  20 / 255.0f,  30 / 255.0f),
        m_colorText(        255 / 255.0f, 255 / 255.0f, 255 / 255.0f),
        m_colorSelectedBack(197 / 255.0f,   0 / 255.0f,  41 / 255.0f),
        m_colorSelectedText(255 / 255.0f, 255 / 255.0f, 255 / 255.0f),
        m_bSelected(false),
        m_bEnabled(true)
    {
        TRef<Pane> ppaneLeft;
        TRef<Pane> ppaneRight;

        ppaneLeft = new Pane();
        ppaneLeft->SetSize(WinPoint(11,11));

        TRef<Surface> psurfacePopup = 
            pmodeler->GetEngine()->CreateSurface(
                WinPoint(9, 9),
                SurfaceType2D(),// | SurfaceTypeColorKey(),
                new PopupSurfaceSite()
            );

        if (m_psubmenuEventSink) {
            ppaneRight = new SurfacePane(psurfacePopup);
        } else {
            ppaneRight = new Pane();
            ppaneRight->SetSize(psurfacePopup->GetSize());
        }
                      
        if (voice && !plook) {
            // Fixed columns for the line and its group in the old look.
            const int groupWidth = id == 0 ? 0 : 116;
            m_pstringPane = new StringPane(str, pfont, WinPoint(356 - groupWidth, 64));
            m_pstringPaneAccelerator = new StringPane(ZString(), pfont, WinPoint(groupWidth, 64), JustifyRight());
        } else {
            m_pstringPane            = new StringPane(str, pfont);
            m_pstringPaneAccelerator = new StringPane(ZString(), pfont);
        }

        TRef<Pane> ppaneSpace = new Pane();
        ppaneSpace->SetSize(WinPoint(2, 0));

        TRef<RowPane> pRow = new RowPane();
        pRow->InsertAtBottom(ppaneLeft);
        pRow->InsertAtBottom(m_pstringPane);
        pRow->InsertAtBottom(ppaneSpace);
        pRow->InsertAtBottom(new JustifyPane(JustifyPane::Right, WinPoint(0, 0), m_pstringPaneAccelerator));
        pRow->InsertAtBottom(ppaneRight);

        m_pborderPane = new BorderPane(1, m_colorBack, pRow);

        m_ppane =
            new MenuItemPane(
                m_pmenu,
                this,
                m_pborderPane
            );

        if (plook) {
            m_plinePane = new MenuLinePane(plook, id == 0, m_psubmenuEventSink != NULL);
            if (voice)
                m_plinePane->SetVoiceParts("", 0, 0);
            m_plinePane->SetText(str);
            m_ppane = new MenuItemPane(m_pmenu, this, m_plinePane);
        }

        UpdateColors();

        SetAccelerator(chAccelerator);
    }

    void SetVoiceParts(const ZString& group, int start, int length)
    {
        if (m_plinePane)
            m_plinePane->SetVoiceParts(group, start, length);
        else
            m_pstringPaneAccelerator->SetString(group);
    }

    void UpdateColors()
    {
        if (m_bSelected) {
            m_pstringPane           ->SetTextColor(m_colorSelectedText);
            m_pstringPaneAccelerator->SetTextColor(m_colorSelectedText);
            m_pborderPane           ->SetColor(m_colorSelectedBack);
        } else {
            m_pstringPane           ->SetTextColor(m_colorText);
            m_pstringPaneAccelerator->SetTextColor(m_colorText);
            m_pborderPane           ->SetColor(m_colorBack);
        }

        if (m_plinePane) {
            m_plinePane->SetLineSelected(m_bSelected);
        }
    }

    /////////////////////////////////////////////////////////////////////////////
    //
    // IMenuItemPrivate methods
    //
    /////////////////////////////////////////////////////////////////////////////

    TRef<IPopup> GetPopup(Rect& rect)
    {
        if (m_psubmenuEventSink) {
            Point point = m_ppane->TransformLocalToImage(WinPoint(0, 0));

            rect =
                Rect(
                    point.X(),
                    point.Y() - (float)m_ppane->YSize(),
                    point.X() + (float)m_ppane->XSize(),
                    point.Y()
                );

            return m_psubmenuEventSink->GetSubMenu(this);
        }

        return NULL;
    }

    void Select(bool bSelect)
    {
        m_bSelected = bSelect;
        UpdateColors();
    }

    TRef<Pane> GetPane()
    {
        return m_ppane;
    }

    char GetAccelerator()
    {
        return m_chAccelerator;
    }

    MenuLinePane* GetLinePane()
    {
        return m_plinePane;
    }

    /////////////////////////////////////////////////////////////////////////////
    //
    // IMenuItem methods
    //
    /////////////////////////////////////////////////////////////////////////////

    int GetID()
    {
        return m_id;
    }

    const ZString& GetString()
    {
        return m_pstringPane->GetString();
    }

    void SetString(const ZString& str)
    {
        m_pstringPane->SetString(str);

        if (m_plinePane) {
            m_plinePane->SetText(str);
            m_pmenu->TextChanged();
        }
    }

    void SetColors(
        const Color& colorBack,
        const Color& colorText,
        const Color& colorSelectedBack,
        const Color& colorSelectedText
    ) {
        m_colorBack         = colorBack        ;
        m_colorText         = colorText        ;
        m_colorSelectedBack = colorSelectedBack;
        m_colorSelectedText = colorSelectedText;

        if (m_plinePane) {
            m_plinePane->SetLineColors(colorBack, colorText, colorSelectedBack);
        }

        UpdateColors();
    }

    Color GetColor()
    {
        return m_colorBack;
    }

    void SetEnabled(bool bEnabled)
    {
        m_bEnabled = bEnabled;
    }

    bool IsEnabled()
    {
        return m_bEnabled;
    }

    void SetAccelerator(char ch)
    {
        if (ch >= 'a' && ch <= 'z') {
            ch += 'A' - 'a';
        }
        m_chAccelerator = ch;

        char chShow = ch;
        if (chShow == 0) {
            chShow = ' ';
        }

        m_pstringPaneAccelerator->SetString(ZString(chShow, 1));

        if (m_plinePane) {
            m_plinePane->SetKey(ch == 0 ? ZString() : ZString(chShow, 1));
        }
    }
};

/////////////////////////////////////////////////////////////////////////////
//
//
//
/////////////////////////////////////////////////////////////////////////////

class IMenuImpl : public IMenuPrivate {
private:
    /////////////////////////////////////////////////////////////////////////////
    //
    // types
    //
    /////////////////////////////////////////////////////////////////////////////

    typedef TList<TRef<IMenuItemPrivate> > MenuItemList;

    /////////////////////////////////////////////////////////////////////////////
    //
    // data members
    //
    /////////////////////////////////////////////////////////////////////////////

    struct VoiceSearch {
        std::vector<VoiceLine> lines;
        std::vector<VoiceHit> hits;
        std::function<void(int)> say;
        std::string query;
        int first = 0;
        int width = 240;
        IMenuItemImpl* items[c_voiceRows + 1]; // owned by m_listItems
    };

    std::unique_ptr<VoiceSearch> m_voice;
    bool m_bVoiceRoot = false;
    FlightBox m_quickBox = {};
    FlightBox m_playerBox = {};
    TRef<MenuLinePane> m_quickTitle;
    std::vector<IMenuItemPrivate*> m_choices; // in m_listItems order, without Find
    int m_first = 0;

    TRef<IPopup>            m_ppopup;

    MenuItemList            m_listItems;
    TRef<IMenuItemPrivate>  m_pitemSelection;
    TRef<IMenuCommandSink>  m_psink;

    TRef<Modeler>           m_pmodeler;
    TRef<ColumnPane>        m_pcolumnPane;
    TRef<Pane>              m_ppane;
    TRef<IEngineFont>       m_pfont;

    // the look of the new screens
    std::shared_ptr<const MenuLook> m_plook;    // null for the old one
    TRef<MenuFramePane>     m_pframePane;
    bool                    m_bSized;           // the lines have their sizes
    Point                   m_pointMouseOpened; // where the mouse was when the menu opened
    bool                    m_bMouseCounts;     // it has moved since then

public:
    IMenuImpl(
        Modeler* pmodeler,
        IEngineFont* pfont,
        IMenuCommandSink* psink,
        const std::shared_ptr<const MenuLook>& plook
    ) :
        m_pmodeler(pmodeler),
        m_pfont(pfont),
        m_psink(psink),
        m_plook(plook),
        m_bSized(false),
        m_bMouseCounts(!plook)
    {
        if (m_plook) {
            m_pcolumnPane = new ColumnPane();
            m_ppane = m_pframePane = new MenuFramePane(m_plook, m_pcolumnPane);
            return;
        }

        m_ppane =
            new EdgePane(
                m_pcolumnPane = new ColumnPane(),
                true
            );
    }

    /////////////////////////////////////////////////////////////////////////////
    //
    // methods
    //
    /////////////////////////////////////////////////////////////////////////////

    void SetQuickBox(FlightBox box, bool search)
    {
        m_quickBox = box;
        m_quickTitle = new MenuLinePane(m_plook, true, false);
        m_quickTitle->SetText(search ? "Find a line" : "Quick chat");
        int firstGroup = -1;
        for (MenuItemList::Iterator iter(m_listItems); !iter.End(); iter.Next()) {
            IMenuItemPrivate* item = iter.Value();
            if (m_bVoiceRoot && item->GetID() == c_findVoiceItem) {
                m_pcolumnPane->InsertAtTop(item->GetPane());
            } else {
                if (firstGroup < 0 && item->GetLinePane()->HasArrow())
                    firstGroup = (int)m_choices.size();
                m_choices.push_back(item);
            }
        }
        m_first = QuickStart(firstGroup, (int)m_choices.size());
        m_pcolumnPane->InsertAtTop(m_quickTitle);
    }

    void SetVoiceRoot()
    {
        m_bVoiceRoot = true;
    }

    void SetVoiceSearch(const std::vector<VoiceLine>& lines, const std::function<void(int)>& say)
    {
        m_voice.reset(new VoiceSearch);
        m_voice->lines = lines;
        m_voice->say = say;
        for (int id = 0; id <= c_voiceRows; ++id) {
            AddMenuItem(id, "");
            m_voice->items[id] = static_cast<IMenuItemImpl*>(FindMenuItem(id));
        }
        RefreshVoice();
    }

    void RefreshVoice()
    {
        VoiceSearch& voice = *m_voice;
        const int count = (int)voice.hits.size();
        const int end = std::min(count, voice.first + c_voiceRows);
        std::string range = std::to_string(count ? voice.first + 1 : 0) + "-" + std::to_string(end)
                          + "/" + std::to_string(count) + "  PgUp/PgDn";
        auto width = [this](const std::string& str) { return m_pfont->GetTextExtent(str.c_str()).X(); };
        std::string query = voice.query + "|";
        if (!m_plook)
            query += "  " + range;
        while (query.size() > 1 && width(query) > (m_plook ? voice.width : 356))
            query.erase(0, 1);
        voice.items[0]->SetEnabled(false);
        voice.items[0]->SetString(query.c_str());
        voice.items[0]->SetVoiceParts(m_plook ? range.c_str() : "", 0, 0);

        for (int row = 0; row < c_voiceRows; ++row) {
            IMenuItemImpl* item = voice.items[row + 1];
            const int index = voice.first + row;
            item->SetEnabled(index < end);
            if (index >= end) {
                item->SetString(!count && !row && !voice.query.empty() ? "No matches" : "");
                item->SetVoiceParts("", 0, 0);
                continue;
            }

            const VoiceHit& hit = voice.hits[index];
            const VoiceLine& line = voice.lines[hit.index];
            const std::string number = m_quickTitle ? "" : std::to_string(row + 1) + ". ";
            std::string text = line.text;
            int start = hit.start;
            int length = (int)voice.query.size();
            // Trim the longer side first, keeping the number and the match.
            while (!text.empty() && width(number + text) > voice.width) {
                if (start > (int)text.size() - start - length) {
                    text.erase(0, 1);
                    --start;
                } else {
                    text.pop_back();
                    length = std::min(length, (int)text.size() - start);
                }
            }
            item->SetString((number + text).c_str());
            item->SetVoiceParts(line.group.c_str(), (int)number.size() + start, length);
        }
        SelectItem(count ? voice.items[1] : NULL);
    }

    void EditVoice(int ch)
    {
        const auto query = EditVoiceQuery(m_voice->query, ch);
        if (query != m_voice->query) {
            m_voice->query = query;
            m_voice->first = 0;
            m_voice->hits = FindVoiceLines(m_voice->lines, query);
            RefreshVoice();
        }
    }

    void PickVoice(int key)
    {
        const int index = VoicePick(m_voice->first, key, (int)m_voice->hits.size());
        if (index >= 0 && m_voice->items[index - m_voice->first + 1]->IsEnabled()) {
            TRef<IMenu> keepMenu = this;
            auto say = m_voice->say;
            say(m_voice->hits[index].index);
        }
    }

    void SetPlayerBox(FlightBox box)
    {
        m_playerBox = box;
        // Only enabled actions take part in the arrow keys.
        for (MenuItemList::Iterator iter(m_listItems); !iter.End(); iter.Next()) {
            IMenuItemPrivate* item = iter.Value();
            if (item->GetID() != 6 && item->IsEnabled())
                m_choices.push_back(item);
        }
        SelectItem(m_choices.empty() ? nullptr : m_choices.front());
    }

    void SizePlayerLines()
    {
        auto scaled = [&](int n) { return (n * m_playerBox.height + 132) / 264; };
        MenuSizes sizes = {};
        sizes.edge = std::max(1, scaled(2));
        const int inset = std::max(sizes.edge, scaled(8));
        sizes.pad = inset - sizes.edge;
        sizes.radius = scaled(6);
        MenuColumns columns = {};
        columns.player = true;
        columns.width = m_playerBox.width - 2 * inset;
        columns.text = scaled(10);
        m_pfont = m_plook->fnCreateFont(std::max(1, scaled(20)));
        const int rows = scaled(190);
        for (MenuItemList::Iterator iter(m_listItems); !iter.End(); iter.Next()) {
            IMenuItemPrivate* item = iter.Value();
            MenuLinePane* line = item->GetLinePane();
            const int id = item->GetID();
            if (id == 6) {
                sizes.line = m_playerBox.height - 2 * inset - rows;
                line->SetKey("right click");
                line->SetLineColors(m_plook->colorBack, m_plook->colorHeading, m_plook->colorSelected);
            } else {
                sizes.line = scaled(38 * id) - scaled(38 * (id - 1));
                if (!item->IsEnabled())
                    line->SetLineColors(m_plook->colorBack, m_plook->colorKey, m_plook->colorSelected);
            }
            line->SetSizes(sizes, columns, m_pfont);
        }
        m_pframePane->SetSizes(sizes);
    }

    void SizeQuickLines()
    {
        const int design = m_voice ? 336 : 330;
        auto scaled = [&](int n) { return (n * m_quickBox.height + design / 2) / design; };
        MenuSizes sizes = {};
        sizes.edge = std::max(1, scaled(1));
        sizes.pad = scaled(2);
        sizes.radius = scaled(6);
        const int border = 2 * (sizes.edge + sizes.pad);
        MenuColumns columns = {};
        columns.width = m_quickBox.width - border;
        columns.key = scaled(8);
        columns.cap = std::max(1, scaled(22));
        columns.text = columns.key * 2 + columns.cap;
        columns.arrow = columns.width - scaled(15);
        const int count = (int)m_choices.size();
        if (count > c_quickRows) {
            std::string range = std::to_string(m_first + 1) + "-" + std::to_string(m_first + c_quickRows)
                              + "/" + std::to_string(count);
            m_quickTitle->SetKey(range.c_str());
        }
        if (!m_bSized) {
            int font = std::min(m_plook->heightFont, columns.cap);
            do {
                m_pfont = m_plook->fnCreateFont(font--);
            } while (font > 0 && (m_pfont->GetHeight() > columns.cap ||
                m_quickTitle->GetTextWidth(m_pfont) + m_quickTitle->GetKeyWidth(m_pfont) >
                    columns.width - 5 * columns.key - 4 * std::max(1, columns.cap / 5)));
        }

        // Round row boundaries so the last row ends at the fitted edge.
        const int header = scaled(m_voice ? 152 : 57) - border;
        sizes.line = m_voice ? scaled(54) : header - scaled(27);
        m_quickTitle->SetSizes(sizes, columns, m_pfont);
        sizes.line = header - sizes.line;
        if (m_voice) {
            m_voice->width = columns.width - columns.text - columns.key;
            MenuColumns query = columns;
            query.text = columns.key;
            m_voice->items[0]->GetLinePane()->SetSizes(sizes, query, m_pfont);
            for (int i = 0; i < c_voiceRows; ++i) {
                columns.number = i + 1;
                sizes.line = scaled(152 + 46 * (i + 1)) - scaled(152 + 46 * i);
                m_voice->items[i + 1]->GetLinePane()->SetSizes(sizes, columns, m_pfont);
            }
            RefreshVoice();
        } else {
            if (m_bVoiceRoot) {
                columns.prompt = true;
                static_cast<IMenuItemPrivate*>(FindMenuItem(c_findVoiceItem))->GetLinePane()->SetSizes(sizes, columns, m_pfont);
                columns.prompt = false;
            }
            for (int i = 0; i < count; ++i) {
                const int row = i - m_first;
                sizes.line = row < 0 || row >= c_quickRows ? 0 :
                    scaled(57 + 39 * (row + 1)) - scaled(57 + 39 * row);
                m_choices[i]->GetLinePane()->SetSizes(sizes, columns, m_pfont);
            }
        }
        m_pframePane->SetSizes(sizes);
    }

    // Gives the lines their sizes, now that all of them are known. All are as wide as the widest needs.
    void SizeLines()
    {
        if (m_playerBox.width) {
            SizePlayerLines();
            m_bSized = true;
            return;
        }
        if (m_quickTitle) {
            SizeQuickLines();
            m_bSized = true;
            return;
        }
        m_bSized = true;

        int cNarrow = 0;
        for (MenuItemList::Iterator iter(m_listItems); !iter.End(); iter.Next()) {
            if (iter.Value()->GetLinePane()->IsNarrow()) {
                cNarrow++;
            }
        }

        const int cLines = m_listItems.GetCount() - cNarrow;
        MenuSizes sizes = m_plook->heightFont > 0
            ? GetMenuSizesForFont(m_plook->heightWindow, cLines, cNarrow, m_plook->heightFont)
            : GetMenuSizes(m_plook->heightWindow, cLines, cNarrow);
        int voiceWidth = 0;
        if (m_voice) {
            // Each row has room for the line and its group below it.
            const int height = m_plook->heightWindow > 0 ? m_plook->heightWindow : 1080;
            const float scale = height / 1080.0f;
            const int font = m_plook->heightFont > 0 ? m_plook->heightFont : sizes.font;
            sizes = GetMenuSizesForFont(height, cLines, 0, font);
            const int border = 2 * (sizes.edge + sizes.pad);
            const int target = std::min((int)(336 * scale), height - 2 * c_menuMargin);
            sizes.line = std::max(13, (target - border) / cLines);
            sizes.font = std::min(sizes.font, sizes.line / 2);
            voiceWidth = (int)(384 * scale) - border;
        }
        m_pfont = m_plook->fnCreateFont(sizes.font);

        int widthText = 0;
        int widthKey = 0;
        for (MenuItemList::Iterator iter(m_listItems); !iter.End(); iter.Next()) {
            widthText = std::max(widthText, iter.Value()->GetLinePane()->GetTextWidth(m_pfont));
            widthKey = std::max(widthKey, iter.Value()->GetLinePane()->GetKeyWidth(m_pfont));
        }

        MenuColumns columns;
        columns.text = sizes.line / 2;
        columns.key = columns.text + widthText + sizes.line;
        columns.arrow = columns.key + widthKey + sizes.line / 3;
        columns.width = columns.arrow + sizes.line / 2;
        if (m_voice) {
            columns.text = sizes.line / 6;
            columns.width = voiceWidth;
            m_voice->width = columns.width - 2 * columns.text;
        }

        for (MenuItemList::Iterator iter(m_listItems); !iter.End(); iter.Next()) {
            iter.Value()->GetLinePane()->SetSizes(sizes, columns, m_pfont);
        }
        m_pframePane->SetSizes(sizes);
    }

    // In the look of the new screens, the selection skips the lines that do nothing
    bool CanSelect(IMenuItemPrivate* pitem)
    {
        if (m_voice || m_playerBox.width)
            return pitem->GetID() != 0 && pitem->IsEnabled();
        return !m_plook || pitem->GetID() != 0;
    }

    int ChoiceIndex(IMenuItemPrivate* item)
    {
        return (int)(std::find(m_choices.begin(), m_choices.end(), item) - m_choices.begin());
    }

    void MoveSelection(bool bDown)
    {
        if (!m_choices.empty()) {
            const int count = (int)m_choices.size();
            int index = ChoiceIndex(m_pitemSelection);
            if (index == count || index < m_first || index >= m_first + c_quickRows)
                index = bDown ? m_first - 1 : m_first;
            SelectItem(m_choices[QuickStep(index, bDown ? 1 : -1, count)]);
            return;
        }
        int cTries = m_listItems.GetCount();
        do {
            if (bDown) {
                NextItem();
            } else {
                PreviousItem();
            }
        } while (--cTries > 0 && !CanSelect(m_pitemSelection));
    }

    void NextItem()
    {
        if (m_pitemSelection == NULL) {
            SelectItem(m_listItems.GetFront());
        } else {
            MenuItemList::Iterator iter(m_listItems);

            while (!iter.End()) {
                if (iter.Value() == m_pitemSelection) {
                    iter.Next();
                    if (!iter.End()) {
                        SelectItem(iter.Value());
                        return;
                    } else {
                        SelectItem(m_listItems.GetFront());
                    }
                }
                iter.Next();
            }
        }
    }

    void PreviousItem()
    {
        if (m_pitemSelection == NULL) {
            SelectItem(m_listItems.GetEnd());
        } else {
            MenuItemList::Iterator iter(m_listItems);

            while (!iter.End()) {
                if (iter.Value() == m_pitemSelection) {
                    iter.Prev();
                    if (!iter.End()) {
                        SelectItem(iter.Value());
                        return;
                    } else {
                        SelectItem(m_listItems.GetEnd());
                    }
                }
                iter.Next();
            }
        }
    }

    bool OpenItem(IMenuItemPrivate* pitem)
    {
        if (pitem && m_ppopup == NULL) {
            if (m_ppopup) {
                m_pcontainer->ClosePopup(m_ppopup);
            }

            Rect rect;
            m_ppopup = pitem->GetPopup(rect);

            if (m_ppopup) {
                if (m_quickTitle && m_bVoiceRoot && pitem->GetID() == c_findVoiceItem) {
                    const Point corner((float)(m_quickBox.x + m_ppane->XSize()),
                                       (float)(m_plook->heightWindow - m_quickBox.y));
                    const Point size = m_ppopup->GetRect().Size();
                    m_pcontainer->OpenPopup(m_ppopup, corner - size, true, this);
                } else {
                    m_pcontainer->OpenPopup(m_ppopup, rect, true, true, this);
                }
                return true;
            }
        }

        return false;
    }

    void SelectItem(IMenuItemPrivate* pitem)
    {
        if (!m_choices.empty()) {
            const int index = ChoiceIndex(pitem);
            const int count = (int)m_choices.size();
            if (index < count) {
                const int first = QuickFirst(m_first, index, count);
                if (first != m_first) {
                    m_first = first;
                    SizeLines();
                    m_ppane->UpdateLayout();
                }
            }
        }
        if (pitem != m_pitemSelection) {
            if (m_ppopup) {
                m_pcontainer->ClosePopup(m_ppopup);
                m_ppopup = NULL;
            }
            if (m_pitemSelection) {
                m_pitemSelection->Select(false);
            }
            m_pitemSelection = pitem;
            if (m_pitemSelection) {
                m_pitemSelection->Select(true);
            }
            if (m_psink) {
                m_psink->OnMenuSelect(m_pitemSelection);
            }
        }
    }

    void ItemCommand(IMenuItemPrivate* pitem)
    {
        if (pitem && pitem->IsEnabled()) {
            if (!(m_quickTitle && m_bVoiceRoot && pitem->GetID() == c_findVoiceItem))
                SelectItem(pitem);
            else if (m_ppopup) {
                // a group that was opened with its key
                m_pcontainer->ClosePopup(m_ppopup);
                m_ppopup = NULL;
            }

            if (!OpenItem(pitem)) {
                if (m_psink) {
                    m_psink->OnMenuCommand(pitem);
                }
            }
        }
    }

    bool HandleAccelerator(char ch) 
    {
        MenuItemList::Iterator iter(m_listItems);

        while (!iter.End()) {
            if (iter.Value()->GetAccelerator() == ch) {
                ItemCommand(iter.Value());
                return true;
            }
            iter.Next();
        }

        return false;
    }

    /////////////////////////////////////////////////////////////////////////////
    //
    // IMenuPrivate methods
    //
    /////////////////////////////////////////////////////////////////////////////

    void MouseOver(IMenuItemPrivate* pitem, bool bEntered)
    {
        if (!m_bMouseCounts) {
            const Point point = m_plook->fnGetMouse();
            if (!HasMenuMouseMoved(m_pointMouseOpened.X(), m_pointMouseOpened.Y(), point.X(), point.Y())) {
                return;
            }
            m_bMouseCounts = true;
        } else if (!bEntered) {
            return;
        }
        if (CanSelect(pitem)) {
            SelectItem(pitem);
            if (!(m_bVoiceRoot && pitem->GetID() == c_findVoiceItem))
                OpenItem(m_pitemSelection);
        }
    }

    void MouseLeave(IMenuItemPrivate* pitem)
    {
    }

    void MouseClick(IMenuItemPrivate* pitem)
    {
        if (m_playerBox.width) {
            ItemCommand(pitem);
            return;
        }
        if (m_voice) {
            if (CanSelect(pitem))
                PickVoice('0' + pitem->GetID());
            return;
        }
        if (m_quickTitle) {
            if (pitem->GetPane()->YSize() > 0) {
                m_bMouseCounts = true;
                ItemCommand(pitem);
            }
            return;
        }
        if (CanSelect(pitem)) {
            if (!m_bMouseCounts) {
                m_bMouseCounts = true;
                SelectItem(pitem);
            }
            ItemCommand(m_pitemSelection);
        }
    }

    void TextChanged()
    {
        if (m_bSized && !m_voice) {
            SizeLines();
        }
    }

    /////////////////////////////////////////////////////////////////////////////
    //
    // IMenu methods
    //
    /////////////////////////////////////////////////////////////////////////////

    TRef<IMenuItem> AddMenuItem(
        int                id,
        const ZString&     str,
        char               chAccelerator     = 0,
        ISubmenuEventSink* psubmenuEventSink = NULL
    ) {
        TRef<IMenuItemPrivate> pitem =
            new IMenuItemImpl(
                this,
                m_pmodeler,
                psubmenuEventSink,
                chAccelerator,
                id,
                str,
                m_pfont,
                m_plook,
                m_voice != nullptr
            );

        m_listItems.PushEnd(pitem);
        m_pcolumnPane->InsertAtBottom(pitem->GetPane());

        if (m_bSized) {
            SizeLines();
        }

        if (m_pitemSelection == NULL && CanSelect(pitem)) {
            m_pitemSelection = pitem;
            pitem->Select(true);
        }

        return pitem;
    }


    IMenuItem* FindMenuItem(int id)
    {
        MenuItemList::Iterator iter(m_listItems);

        while (!iter.End()) {
            if (iter.Value()->GetID() == id) {
                return iter.Value();
            }
            iter.Next();
        }

        // not found
        return NULL;
    }

    void SetMenuCommandSink(IMenuCommandSink* psink)
    {
        m_psink = psink;
    }

    /////////////////////////////////////////////////////////////////////////////
    //
    // IPopup methods
    //
    /////////////////////////////////////////////////////////////////////////////

    Pane* GetPane()
    {
        // asked for when the menu opens
        if (m_plook && !m_bSized) {
            SizeLines();
            m_pointMouseOpened = m_plook->fnGetMouse();
        }
        return m_ppane;
    }

    void ClosePopup(IPopup* ppopup)
    {
        ZAssert(m_ppopup == ppopup);
        m_pcontainer->ClosePopup(ppopup);
        m_ppopup = NULL;
    }

    void OnClose()
    {
        if (m_psink) {
            m_psink->OnMenuClose(this);
        }
    }

    /////////////////////////////////////////////////////////////////////////////
    //
    // IKeyboardInput methods
    //
    /////////////////////////////////////////////////////////////////////////////

    bool OnChar(IInputProvider* pprovider, const KeyState& ks)
    {
        if (m_voice) {
            if (ks.vk >= 32 && ks.vk <= 126)
                EditVoice(ks.vk);
            return true;
        }
        return false;
    }

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
    {
        if (m_voice && ks.vk != VK_ESCAPE && ks.vk != VK_LEFT) {
            if (!ks.bDown)
                return true;

            const int key = ks.vk;
            if (key == VK_BACK) {
                EditVoice(8);
            } else if (key == VK_PRIOR || key == VK_NEXT) {
                m_voice->first = VoicePage(m_voice->first, key == VK_NEXT ? 1 : -1, (int)m_voice->hits.size());
                RefreshVoice();
            } else if (key == VK_RETURN || (key >= '0' && key <= '9' && !ks.bShift)) {  // with Shift it is a sign to look for, like "!"
                PickVoice(key);
            } else if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) {
                PickVoice('0' + key - VK_NUMPAD0);
            } else {
                fForceTranslate = true;
            }
            return true;
        }

        if (ks.bDown) {
            switch (ks.vk) {
                case VK_DOWN:
                    MoveSelection(true);
                    return true;

                case VK_UP:
                    MoveSelection(false);
                    return true;

                case VK_RIGHT:
                    OpenItem(m_pitemSelection);
                    return true;

                case VK_LEFT:
                case VK_ESCAPE:
                    if (m_ppopupOwner) {
                        m_ppopupOwner->ClosePopup(this);
                    } else {
                        m_pcontainer->ClosePopup(this);
                    }
                    return true;

                case 13: // enter
                    ItemCommand(m_pitemSelection);
                    return true;

                default:
                    return HandleAccelerator(ks.vk);
            }
        }

        return false;
    }
};

TRef<IMenu> CreateMenu(
    Modeler* pmodeler,
    IEngineFont* pfont,
    IMenuCommandSink* psink,
    const std::shared_ptr<const MenuLook>& plook
) {
    return new IMenuImpl(pmodeler, pfont, psink, plook);
}

void SetPlayerBox(IMenu* menu, FlightBox box)
{
    static_cast<IMenuImpl*>(menu)->SetPlayerBox(box);
}

void SetQuickBox(IMenu* menu, FlightBox box, bool search)
{
    static_cast<IMenuImpl*>(menu)->SetQuickBox(box, search);
}

void SetVoiceRoot(IMenu* menu)
{
    static_cast<IMenuImpl*>(menu)->SetVoiceRoot();
}

void SetVoiceSearch(IMenu* menu, const std::vector<VoiceLine>& lines, const std::function<void(int)>& say)
{
    static_cast<IMenuImpl*>(menu)->SetVoiceSearch(lines, say);
}
