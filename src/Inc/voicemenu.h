#ifndef VOICEMENU_H
#define VOICEMENU_H

#include "../engine/menu.h"
#include "voicefind.h"
#include "quickbox.h"

// Only for menus made by CreateMenu.
void SetQuickBox(IMenu* menu, FlightBox box, bool search);
void SetPlayerBox(IMenu* menu, FlightBox box);
void SetVoiceRoot(IMenu* menu);
void SetVoiceSearch(IMenu* menu, const std::vector<VoiceLine>& lines, const std::function<void(int)>& say);

#endif
