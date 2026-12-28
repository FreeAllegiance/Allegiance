#ifndef _NAMESTRIP_H_
#define _NAMESTRIP_H_

constexpr bool c_bNameStrip = true;

inline bool ShowsNameStrip(int level, bool command, bool bOn = c_bNameStrip)
{
    return bOn && command && level >= 0 && level <= 3;
}

inline const char* NameStripLabel(int button)
{
    static const char* const labels[] = { "All", "Normal", "Target", "None" };
    return button >= 0 && button <= 3 ? labels[button] : "";
}

inline bool IsNameStripLit(int button, int level)
{
    return button >= 0 && button <= 3 && button == level;
}

inline int PressNameStrip(int button, int level)
{
    return level >= 0 && level <= 3 && button >= 0 && button <= 3 ? button : level;
}

#endif
