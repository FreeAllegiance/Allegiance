/////////////////////////////////////////////////////////////////////////////

//
// Menu
//
/////////////////////////////////////////////////////////////////////////////
#ifndef _Menu_H_
#define _Menu_H_

#include <tref.h>

#include <functional>
#include <memory>

#include <color.h>
#include <zstring.h>

#include "popup.h"

class IEngineFont;
class Modeler;

/////////////////////////////////////////////////////////////////////////////
//
// IMenuItem
//
/////////////////////////////////////////////////////////////////////////////

class IMenuItem : public IObject {
public:
    virtual int   GetID()                       = 0;
    virtual const ZString& GetString()          = 0;
    virtual void  SetString(const ZString& str) = 0;
    virtual void  SetColors(
        const Color& colorBack,
        const Color& colorText,
        const Color& colorSelectedBack,
        const Color& colorSelectedText
    ) = 0;
    virtual Color GetColor()                = 0;
    virtual void  SetEnabled(bool bEnabled) = 0;
    virtual bool  IsEnabled()               = 0;
    virtual void  SetAccelerator(char ch)   = 0;
};

/////////////////////////////////////////////////////////////////////////////
//
// Sinks
//
/////////////////////////////////////////////////////////////////////////////

class ISubmenuEventSink : public IObject {
public:
    static TRef<ISubmenuEventSink> CreateDelegate(ISubmenuEventSink* psink);

    virtual TRef<IPopup> GetSubMenu(IMenuItem* pitem) = 0;
};

class IMenu;
class IMenuCommandSink : public IObject {
public:
    static TRef<IMenuCommandSink> CreateDelegate(IMenuCommandSink* psink);

    virtual void OnMenuCommand(IMenuItem* pitem) = 0;
    virtual void OnMenuSelect(IMenuItem* pitem) {};
    virtual void OnMenuClose(IMenu* pmenu) {};
};

/////////////////////////////////////////////////////////////////////////////
//
// IMenu
//
/////////////////////////////////////////////////////////////////////////////

class IMenu : public IPopup {
public:
    virtual TRef<IMenuItem> AddMenuItem(
        int                id,
        const ZString&     str,
        char               chAccelerator     = 0,
        ISubmenuEventSink* psubmenuEventSink = NULL
    ) = 0;

    virtual IMenuItem* FindMenuItem(int id) = 0;
    virtual void SetMenuCommandSink(IMenuCommandSink* psink) = 0;
};

// The look of the new screens. Its sizes are in menusize.h.
struct MenuLook {
    Color colorBack;
    Color colorText;
    Color colorSelected;    // behind the line that is selected
    Color colorHeading;     // of the text of a line that does nothing
    Color colorKey;         // of the letter at the end of a line
    Color colorEdge;
    std::function<TRef<IEngineFont>(int height)> fnCreateFont;
    std::function<Point()> fnGetMouse;      // where the mouse is in the window
    int   heightWindow;
    int   heightFont = 0;   // of the letters' line, or 0 for the size that goes with the window
};

// Without a look, the menu has its old colors and pfont.
TRef<IMenu> CreateMenu(
    Modeler* pmodeler,
    IEngineFont* pfont,
    IMenuCommandSink* psink,
    const std::shared_ptr<const MenuLook>& plook = nullptr
);

#endif
