#ifndef _efpopup_H_
#define _efpopup_H_

#include <popup.h>

#include <functional>

/////////////////////////////////////////////////////////////////////////////
//
// Message Box
//
/////////////////////////////////////////////////////////////////////////////
class IntegerEventSourceImpl;
class Modeler;
class ButtonPane;
class IMessageBox : public IPopup
{
public:
    virtual IntegerEventSourceImpl* GetEventSource() = 0;

    // A check box, such as "Don't ask me again". The old panel shows the button's own picture, at the place its caller gave it.
    // The newer look draws one with this label, and checks and unchecks the button.
    virtual void AddCheckBox(ButtonPane* pbutton, const ZString& strLabel) = 0;
};

// What a newer look has to show, and what it calls when the player clicks something
struct MessageBoxContent
{
    ZString strText;
    bool    bOK;
    bool    bCancel;
    ZString strCheckBox;                    // empty for none
    bool    bChecked;
    std::function<void(int)>  fnChoose;     // IDOK or IDCANCEL
    std::function<void(bool)> fnCheck;
};

// Makes an image as large as the window with the box in the middle, or null if it can't
typedef std::function<TRef<Image>(const MessageBoxContent&)> MessageBoxDrawer;

TRef<IMessageBox> CreateMessageBox(
    ITimerEventSource* ptimerEventSource,
    Modeler*           pmodeler, 
    const ZString&     str, 
    ButtonPane*        pbuttonIn, 
    bool               fAddDefaultButton,
    ButtonPane*        pbuttonCancel,
    float              paintDelay,
    const MessageBoxDrawer& fnDraw = nullptr    // the newer look, or null for the old panel
);

#endif
