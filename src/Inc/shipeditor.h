#ifndef _SHIPEDITOR_H_
#define _SHIPEDITOR_H_

constexpr bool c_bShipEditor = true;

enum class ShipBack { Pass, List, Editor };

inline ShipBack GetShipBack(bool editing, bool list, bool on = c_bShipEditor)
{
    return !on || !editing ? ShipBack::Pass : list ? ShipBack::List : ShipBack::Editor;
}

inline int ShipEditorStart(int pointed, bool sold, int own, bool on = c_bShipEditor)
{
    return on && sold && pointed >= 0 ? pointed : own;
}

inline bool UseShipEditor(bool full, bool live, bool docked, bool lesson, bool on = c_bShipEditor)
{
    return on && full && live && docked && !lesson;
}

#endif
