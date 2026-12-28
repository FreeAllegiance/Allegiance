/*-------------------------------------------------------------------------
 * podcalls.h
 *
 * A player in a pod calls for help (C_POD_HELP), and whoever could pick them up now hears it (S_POD_HELP). The rules are in
 * ..\Inc\podcallrules.h.
 *-----------------------------------------------------------------------*/

#ifndef _PODCALLS_SERVER_H_
#define _PODCALLS_SERVER_H_

class CFSPlayer;

void CallForPodHelp(CFSPlayer* pfsPlayer);

#endif
