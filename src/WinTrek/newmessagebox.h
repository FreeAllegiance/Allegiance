#ifndef _newmessagebox_h_
#define _newmessagebox_h_

#include <efpopup.h>

//////////////////////////////////////////////////////////////////////////////
//
// The message box while the new screens are in use. Its layout is
// Artwork/global/messagebox.lua. The old panel is in efpopup.cpp, which also
// does the keys, the delay and the closing for both.
//
//////////////////////////////////////////////////////////////////////////////

// An image as large as the window, for CreateMessageBox. Null if the script failed, and then lua.log says why. strButtonLook is "hover"
// or "pressed", only for previews.
TRef<Image> DrawNewMessageBox(UiEngine& uiEngine, const MessageBoxContent& content, const std::string& strButtonLook = "");

// Takes every key until it is closed, as a box does, but shows nothing. For a wait that the screen shows itself, with a Cancel button and
// with everything else covered: clicks go to the screen. Escape calls fnCancel. What closes the box has one to close.
TRef<IPopup> CreateUnseenBox(const std::function<void()>& fnCancel);

#endif
