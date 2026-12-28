#ifndef _WEAPONROWS_H_
#define _WEAPONROWS_H_

#include <cstdio>
#include <string>
#include <vector>

// The rows of the weapons and cargo panel of the Modern flying screen. The old panel (src/WinTrek/inventoryimage.cpp) has the same
// words in ../Artwork/inv*.mdl. The rules take plain values and need only the standard library, so tests can call them.

// The small picture in front of the name, as in the old panel.
enum class WeaponRowIcon
{
    None,
    Weapon,
    Missile,
    Equipment,
    Turret,
    Cargo
};

enum class WeaponRowBar
{
    None,
    Arming,
    Mounting
};

// Everything is a copy: parts and ships can be deleted while flying, so a row never points at one.
struct WeaponRow
{
    // which row it is
    std::string     strKey;                         // "1", or empty
    WeaponRowIcon   icon = WeaponRowIcon::None;
    std::string     strName;
    bool            bDim = false;                   // nothing is mounted there, or nobody sits there

    // what changes inside it
    std::string     strText;                        // on the right. Empty while a bar shows
    WeaponRowBar    bar = WeaponRowBar::None;
    float           fBar = 0.0f;                    // how much of the bar is full: 0 to 1, in whole percents
    bool            bPicked = false;                // the weapon that fires
    bool            bOutOfAmmo = false;
    bool            bLonger = false;                // show the arrow before the range
};

// The two panels: the weapons and parts, and the cargo
struct ShipRows
{
    std::vector<WeaponRow> weapons;
    std::vector<WeaponRow> cargo;
};

// The same row, whatever its text, bar, selection and ammo are now.
inline bool IsSameRow(const WeaponRow& row1, const WeaponRow& row2)
{
    return row1.strKey == row2.strKey && row1.icon == row2.icon && row1.strName == row2.strName && row1.bDim == row2.bDim;
}

// False if a row came, went or changed places.
inline bool HasSameRows(const std::vector<WeaponRow>& rows1, const std::vector<WeaponRow>& rows2)
{
    if (rows1.size() != rows2.size())
        return false;
    for (size_t i = 0; i < rows1.size(); ++i)
    {
        if (!IsSameRow(rows1[i], rows2[i]))
            return false;
    }
    return true;
}

// A part's kind is its layout in the old panel, which the core names.
enum class WeaponRowKind
{
    Weapon,         // invsweapon.mdl
    Missile,        // invsmissile.mdl
    Chaff,          // invchaff.mdl
    Mine,           // invsmine.mdl
    Shield,         // invshield.mdl
    Cloak,          // invcloak.mdl
    Afterburner,    // invafterburn.mdl
    Default         // invdefault.mdl: packs of fuel and ammo
};

enum class WeaponRowContent
{
    Nothing,
    Text,
    ArmingBar,
    MountingBar
};

// What the right side shows. The ready state is that of PartWrapper::GetReadyState: 0 in cargo, 1 mounting, 2 arming, 3 ready.
inline WeaponRowContent GetRowContent(WeaponRowKind kind, int readyState)
{
    switch (readyState)
    {
        case 0:
            return kind == WeaponRowKind::Cloak ? WeaponRowContent::Nothing : WeaponRowContent::Text;
        case 1:
            return WeaponRowContent::MountingBar;
        case 2:
            return kind == WeaponRowKind::Missile || kind == WeaponRowKind::Chaff || kind == WeaponRowKind::Mine
                ? WeaponRowContent::ArmingBar : WeaponRowContent::Nothing;
        case 3:
            return kind == WeaponRowKind::Default ? WeaponRowContent::Nothing : WeaponRowContent::Text;
        default:
            return WeaponRowContent::Nothing;
    }
}

// To the nearest whole number, as NumberString in src/engine/modeler.cpp does it for the old panel.
inline std::string GetRowNumber(float value)
{
    return std::to_string((int)(value + 0.5));
}

// -1 means that it never runs out.
inline std::string GetTimeLeftText(float seconds)
{
    return seconds == -1.0f ? "Inf." : GetRowNumber(seconds);
}

inline std::string GetWeaponText(float range, float damage, float rate)
{
    return GetRowNumber(range) + "m / " + GetRowNumber(damage) + " X " + GetRowNumber(rate);
}

inline std::string GetMissileText(float count, float range, float damage)
{
    return GetRowNumber(count) + " / " + GetRowNumber(range) + "m / " + GetRowNumber(damage);
}

// Chaff and mines.
inline std::string GetCountText(float count)
{
    return GetRowNumber(count);
}

// Packs count in full tanks or magazines, so this isn't always whole. As RealNumberString in src/engine/modeler.cpp does it.
inline std::string GetPackCountText(float count)
{
    char sz[80];
    std::snprintf(sz, sizeof(sz), "%.2g", (double)count);
    return sz;
}

inline std::string GetShieldText(float strength, float secondsRecharge)
{
    return GetRowNumber(strength) + " / " + GetRowNumber(secondsRecharge) + " sec";
}

inline std::string GetCloakText(float percent, float secondsLeft)
{
    return GetRowNumber(percent) + "% / " + GetTimeLeftText(secondsLeft) + " sec";
}

inline std::string GetAfterburnerText(float speed, float secondsLeft)
{
    return GetRowNumber(speed) + "mps / " + GetTimeLeftText(secondsLeft);
}

inline std::string GetCashText(int amount)
{
    return "$" + std::to_string(amount);
}

inline std::string GetObserversText(int cObservers)
{
    return "Observers: " + std::to_string(cObservers);
}

// A turret without a gunner. The place is the hull's own short word for it, such as "Right", and can be empty.
inline std::string GetUnmannedText(const std::string& strPlace)
{
    return strPlace.empty() ? "<unmanned>" : strPlace + " <unmanned>";
}

// Reads the ship that the player flies or sits in, from top to bottom (src/WinTrek/weaponrows.cpp). Empty without a ship.
ShipRows ReadWeaponRows();

#endif
