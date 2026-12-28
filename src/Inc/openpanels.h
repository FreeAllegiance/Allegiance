#ifndef _OPENPANELS_H_
#define _OPENPANELS_H_

constexpr bool c_bPanelsTogether = true;
constexpr unsigned c_panelInvest = 1, c_panelTeam = 2, c_panelScore = 4, c_panelsAll = 7;

inline bool KeepsPanels(bool flying, bool modern, bool on = c_bPanelsTogether)
{
    return on && flying && modern;
}

inline unsigned PanelsToClose(unsigned key, bool together)
{
    return together ? 0 : c_panelsAll & ~key;
}

inline unsigned FreshAfterKey(unsigned openAfter, unsigned fresh, unsigned key)
{
    return openAfter & (fresh | key);
}

inline bool PanelsTakeMouse(unsigned open, unsigned fresh)
{
    return (open & fresh) != 0;
}

inline unsigned FreshAfterMouseKey(unsigned open, unsigned fresh)
{
    return PanelsTakeMouse(open, fresh) ? 0 : open;
}

// Whether the new map stands in the command view. keep: what KeepsPanels gives. open: bits of the three windows. others: another old pane is open.
inline bool MapStaysInCommand(bool newMap, bool keep, unsigned open, bool others)
{
    return newMap && !others && (keep || !open);
}

inline unsigned PanelsToCloseOnView(bool keptBefore, bool keepsNow)
{
    return keptBefore && keepsNow ? 0 : c_panelsAll;
}

#endif
