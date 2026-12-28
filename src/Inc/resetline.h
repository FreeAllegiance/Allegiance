#ifndef _RESETLINE_H_
#define _RESETLINE_H_

#include <cmath>
#include <string>
#include <vector>

constexpr bool c_bResetLines = true;
struct ResetStart { double value = 0; std::string label; };

inline ResetStart GetLineStart(const std::string& name)
{
    if (name == "Sound effects") return { -31, "23%" };
    if (name == "Voices") return { -20, "44%" };
    if (name == "Sound quality") return { 1, "Default" };
    if (name == "Use the sound card's own mixing") return { 0, "Off" };
    if (name == "Sound system") return { 1, "New" };
    if (name == "Mouse speed") return { 0.6, "26%" };
    if (name == "Force feedback strength") return { 10000, "100%" };
    if (name == "Dead zone of a joystick") return { 10, "10%" };
    if (name == "Mouse acceleration") return { 0, "Off" };
    if (name == "Mouse and keys on the map") return { 1, "Keys fly" };
    if (name == "Throttle delay") return { 2, "Med" };
    if (name == "Fly with the mouse") return { 1, "On" };
    if (name == "Show where the stick is") return { 1, "On" };
    if (name == "Force feedback") return { 1, "On" };
    if (name == "Upside down") return { 0, "Off" };
    if (name == "Even stick response") return { 0, "Off" };
    if (name == "Stick returns to the middle") return { 0, "Off" };
    if (name == "Give found cash to the commander") return { 1, "On" };
    if (name == "Cash setting in the hangar") return { 1, "On" };
    if (name == "Hide swearing") return { 1, "On" };
    if (name == "Hide unknown voice commands") return { 1, "On" };
    if (name == "Start in the chase view") return { 0, "Off" };
    if (name == "Hide chat sent to everyone") return { 0, "Off" };
    if (name == "Mute voice commands") return { 0, "Off" };
    if (name == "Chat text size") return { 2, "Large" };
    if (name == "Lines of chat") return { 3, "3" };
    if (name == "Chat from the waiting room") return { 3, "Show" };
    return {};
}

inline bool HasResetArrow(const ResetStart& start, double now, bool enabled = c_bResetLines)
{
    return enabled && !start.label.empty() && std::abs(now - start.value) > 0.00001;
}

inline std::vector<int> ResetPageRows(const std::vector<std::string>& sections, const std::vector<bool>& changed,
                                     const std::string& page, bool searching, bool enabled = c_bResetLines)
{
    std::vector<int> rows;
    if (enabled && !searching && !page.empty())
        for (int i = 0; i < (int)sections.size() && i < (int)changed.size(); ++i)
            if (sections[i] == page && changed[i])
                rows.push_back(i);
    return rows;
}

#endif
