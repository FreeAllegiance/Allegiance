#ifndef _teamcolor_h_
#define _teamcolor_h_

#include <localteam.h>

// The one place that says which color a team has on this player's screen. The window code asks here and never the side itself.
inline Color GetTeamColor(IsideIGC* pside) { return LocalTeamColor(pside); }

#endif
