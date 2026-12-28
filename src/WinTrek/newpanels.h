#ifndef _newpanels_h_
#define _newpanels_h_

//////////////////////////////////////////////////////////////////////////////
//
// Game Details and Player Pings of the main menu while the new screens are in
// use. Their layouts are Artwork/global/gamedetails.lua and playerpings.lua.
// Escape, Enter, their button and a click outside close them, like the old
// ones (mmlpopup.cpp).
//
// And the box that asks for a locked game's password, gamepassword.lua.
//
//////////////////////////////////////////////////////////////////////////////

#include "gameoption.h"

// For a button that closes the popup it is in. Closing takes the script away, so that waits until the click has been dealt with.
class NextFrameCall
{
private:
    TRef<IEventSink> m_psink; // from the click until the next frame

public:
    std::function<bool()> For(std::function<void()> fnCall); // what the button does
    void Forget(); // when the popup closes
};

// All are null if the script failed, and then lua.log says why.

// From the text of the old window, see newgamescreen.cpp
TRef<IPopup> CreateNewDetailsPopup(UiEngine& uiEngine, const ZString& strOldText);

// Of the players that the server has told us about
TRef<IPopup> CreateNewPingsPopup(UiEngine& uiEngine);

// Works as the old one in passworddialog.cpp, and Escape is Cancel. bWrong: a password has been sent, and it was refused.
// The script only gets a star for each letter, and nothing here may log what is typed.
TRef<IPopup> CreateNewPasswordPopup(UiEngine& uiEngine, PasswordDialogSink* psink, bool bWrong);

//////////////////////////////////////////////////////////////////////////////
//
// The Escape menu, escapemenu.lua
//
//////////////////////////////////////////////////////////////////////////////

struct EscapeMenuContent
{
    std::string             strNote;        // under "Back to the game"
    std::vector<std::string> sections;      // on the left, in this order
    std::string             strSection;     // the one that shows first
    std::vector<GameOption> options;
    std::string             strLeave;       // on the button, or empty: there is nothing to leave
    std::function<void()>   fnLeave;        // both ask first
    std::function<void()>   fnQuit;
    std::function<void()>   fnClassic;      // Shift+Escape: the classic menu instead
    std::function<void(const std::string& strSection)> fnReopen; // after something that changes how the menu itself looks
};

TRef<IPopup> CreateEscapeMenu(UiEngine& uiEngine, const EscapeMenuContent& content);

//////////////////////////////////////////////////////////////////////////////
//
// The controls screen, controls.lua, and the question about the keys of an
// older Allegiance, oldcontrols.lua. src/Inc/controlmap.h has what they do to
// the keys. All of it is saved at once, in Artwork/inputmap1.mdl.
//
//////////////////////////////////////////////////////////////////////////////

struct ControlsContent
{
    InputEngine*            pinputEngine;
    TrekInput*              ptrekInput;     // gets the new keys when the window closes
    std::vector<GameOption> options;        // of the mouse
    std::function<float()>  fnMouseSpeed;
    std::function<bool()>   fnFlipped;      // the mouse up turns the nose down
    std::function<void()>   fnBringOver;    // opens the question about the older keys
    std::function<void()>   fnAfter;        // when it has closed. May be empty
    bool                    bLookAtOld = false; // shows the older keys, and saves them only if the player keeps them
    std::string             strOldFolder;       // where to look for them, or empty: the usual places
};

TRef<IPopup> CreateControlsPopup(UiEngine& uiEngine, const ControlsContent& content);

struct OldControlsContent
{
    TrekInput*              ptrekInput;
    std::function<void(const std::string& strOldFolder)> fnLook; // opens the controls screen with bLookAtOld
    std::function<void(int effects, int voices)> fnSetVolume; // in decibels below the loudest
    std::function<void()>   fnAnswered;     // the first start doesn't ask again
    std::function<void()>   fnAfter;
    bool                    bFirstStart = false;
};

// Null too if there is nothing to ask at the first start
TRef<IPopup> CreateOldControlsPopup(UiEngine& uiEngine, const OldControlsContent& content);

//////////////////////////////////////////////////////////////////////////////
//
// The help (F1), helppanel.cpp and help.lua
//
//////////////////////////////////////////////////////////////////////////////

struct HelpContent
{
    std::function<bool(const KeyState&)> fnIsHelpKey;   // it closes the help too
    bool                    bMatchGoesOn;
};

TRef<IPopup> CreateHelpPopup(UiEngine& uiEngine, const HelpContent& content);

// This player has no keys of their own yet, and there is an older Allegiance on this PC that has some
bool HasOldControlsToBring();

#endif
