#ifndef _RINGPICK_H_
#define _RINGPICK_H_

#include <string>

constexpr bool c_bTeleportRings = true;

enum class RingUse { Ordinary, Clear, Select, Go };

inline RingUse GetRingUse(bool paired, bool ready, int baseId, int selectedBaseId, bool second,
                          bool enabled = c_bTeleportRings)
{
    if (!enabled || !paired)
        return RingUse::Ordinary;
    if (!ready || baseId < 0)
        return RingUse::Clear;
    return second && baseId == selectedBaseId ? RingUse::Go : RingUse::Select;
}

inline std::string RingButton(const std::string& sector, const std::string& oldText, bool enabled = c_bTeleportRings)
{
    return enabled && !sector.empty() ? "Move to " + sector : oldText;
}

#endif
