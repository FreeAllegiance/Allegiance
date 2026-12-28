#ifndef _FLYINGTEXT_H_
#define _FLYINGTEXT_H_

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

// The words and numbers on the panels of the Modern flying screen (src/WinTrek/flyingpanels.cpp).
// They take plain values and need only the standard library, so tests can call them.

// To the nearest whole number, as NumberString in src/engine/modeler.cpp does it for the old panels.
inline int RoundFlyingNumber(float value)
{
    return (int)(value + 0.5);
}

// How much of a bar is full: 0 to 1, in whole percents. The bar is laid out again only when this changes.
inline float GetBarFraction(float fraction)
{
    return std::floor(std::min(std::max(fraction, 0.0f), 1.0f) * 100.0f + 0.5f) / 100.0f;
}

// The same for a value that was divided by a maximum, which is 0 for some hulls: empty if the result isn't a number.
inline float GetGaugeFraction(float fraction)
{
    return std::isfinite(fraction) ? GetBarFraction(fraction) : 0.0f;
}

// A range below zero means that the target is out of sight or in another sector.
inline std::string GetRangeText(float range, const std::string& strSector)
{
    return range < 0.0f ? "Location: " + strSector : "Range: " + std::to_string(RoundFlyingNumber(range));
}

// Empty for a speed below zero, which a ship out of sight has.
inline std::string GetSpeedText(float speed)
{
    return speed < 0.0f ? std::string() : "Speed: " + std::to_string(RoundFlyingNumber(speed));
}

// The line at the target itself in the live hangar, where no box shows it: the words of the box, with the distance from the base. A range or a
// speed below zero is left out.
inline std::string GetTargetLine(float range, float speed)
{
    const std::string strRange = range < 0.0f ? std::string() : GetRangeText(range, "");
    const std::string strSpeed = GetSpeedText(speed);
    return strRange + (strRange.empty() || strSpeed.empty() ? "" : "  ") + strSpeed;
}

// The same text with a 0 for each digit. A line that is laid out by the width of this one stays in place while its numbers change.
inline std::string GetSteadyText(std::string str)
{
    std::replace_if(str.begin(), str.end(), [](char c) { return c >= '0' && c <= '9'; }, '0');
    return str;
}

// The time to intercept as m:ss, by the rules of the GlassHUD style (the GHTTI names in ../Artwork/dialog.mdl): in brackets
// when the target is faster, and "infinite" at the same speed or from 30 minutes on. New here: a dash for a range below zero.
inline std::string GetInterceptText(float range, float speedMine, float speedTarget)
{
    if (range < 0.0f)
        return "-";

    const float speedCloser = speedMine - speedTarget;
    if (speedCloser == 0.0f)
        return "infinite";
    const float seconds = std::fabs(range / speedCloser);
    if (seconds >= 1800.0f)
        return "infinite";

    const float rest = std::fmod(seconds, 60.0f);
    const int cMinutes = RoundFlyingNumber((seconds - rest) / 60.0f);
    const int cSeconds = RoundFlyingNumber(std::min(rest, 59.0f));
    const std::string strTime = std::to_string(cMinutes) + (cSeconds < 10 ? ":0" : ":") + std::to_string(cSeconds);
    return speedCloser < 0.0f ? "(" + strTime + ")" : strTime;
}

enum class TargetKind
{
    Fighter,
    LargeShip,
    Pod,
    Base,
    Asteroid,
    Probe,
    Mine,
    Other
};

// What the ring says for a target without a picture.
inline std::string GetTargetKindText(TargetKind kind)
{
    switch (kind)
    {
        case TargetKind::Fighter:   return "Fighter";
        case TargetKind::LargeShip: return "Large ship";
        case TargetKind::Pod:       return "Pod";
        case TargetKind::Base:      return "Base";
        case TargetKind::Asteroid:  return "Asteroid";
        case TargetKind::Probe:     return "Probe";
        case TargetKind::Mine:      return "Mine";
        default:                    return "Object";
    }
}

// Which bars the target panel has. Cash, a waypoint, an aleph and a minefield can't be damaged, and an empty bar would look as if they
// were nearly dead. So it would for something that isn't in sight, such as a base in another sector: nobody tells us how that one is.
// Only ships and bases have a shield.
struct TargetBars
{
    bool bArmor;
    bool bShield;
};

inline TargetBars GetTargetBars(bool bCanBeDamaged, bool bShipOrBase, bool bInSight = true)
{
    return { bCanBeDamaged && bInSight, bCanBeDamaged && bShipOrBase && bInSight };
}

// A vote comes as "Kestrel has proposed resigning.  Press [Y] to vote yes, [N] to vote no." This gives the question and the keys, so
// that a narrow window can put each on its own line. Without the keys, all of it is the question.
inline std::pair<std::string, std::string> SplitVoteText(const std::string& strVote)
{
    const size_t iKeys = strVote.rfind("Press [");
    std::string strQuestion = strVote.substr(0, iKeys);
    strQuestion.erase(strQuestion.find_last_not_of(' ') + 1);
    return { strQuestion, iKeys == std::string::npos ? std::string() : strVote.substr(iKeys) };
}

// Under the crosshair: the player's own speed, and the signature in percent. Unlike a target's, this speed always shows something.
inline std::string GetMySpeedText(float speed)
{
    return std::to_string(RoundFlyingNumber(speed)) + " mps";
}

inline std::string GetSignatureText(float percent)
{
    return "Sig: " + std::to_string(RoundFlyingNumber(percent)) + "%";
}

// A number with a percent sign, such as the signature and the kill bonus in the command view.
inline std::string GetPercentText(float percent)
{
    return std::to_string(RoundFlyingNumber(percent)) + "%";
}

// The heading over the player's own ship in the command view, for the three states of BoardState in ../Artwork/dialog.mdl: a pilot, a
// passenger who watches, and a gunner.
inline std::string GetOwnShipText(int boardState, const std::string& strShipType)
{
    if (boardState == 1)
        return "Watching";
    return "Your ship: " + (strShipType.empty() ? std::string("none") : strShipType) + (boardState == 2 ? " (turret)" : "");
}

// What the line over the order buttons says while an order waits for a rock. The left button only picks ships then, so a click with it on
// a rock does nothing. A ship that lays its base anywhere in space needs no rock, and there both buttons work. Empty for no line.
inline std::string GetRockHint(bool bBuild, bool bMine, bool bAnywhere)
{
    if (bMine)
        return "Right click the rock to mine it";
    return bBuild && !bAnywhere ? "Right click the rock to build there" : "";
}

// The same for orders whose target is hardly ever a ship of ours. Empty for the others: a left click picks one of our ships for those.
inline std::string GetTargetHint(bool bAttack, bool bCapture, bool bPickup)
{
    if (bAttack)
        return "Right click what to attack";
    if (bCapture)
        return "Right click the base to capture";
    return bPickup ? "Right click what to pick up" : "";
}

// What the box under the round gauges says in an escape pod. The keys are the player's own: the one that targets the nearest friendly base
// and the one for the autopilot. Without both of them it doesn't say how.
inline std::string GetPodText(const std::string& strBaseKey, const std::string& strAutopilotKey)
{
    if (strBaseKey.empty() || strAutopilotKey.empty())
        return "You are in an escape pod";
    return "You are in an escape pod. Press " + strBaseKey + ", then " + strAutopilotKey + ", to autopilot to base";
}

// What the big line says when the player picks another target and the autopilot keeps its own. The key is the player's own one for the
// autopilot, which turns it off and then on again, to the new target.
inline std::string GetAutopilotText(const std::string& strTarget, const std::string& strKey)
{
    const std::string strText = "Autopilot still flies to " + (strTarget.empty() ? std::string("the old target") : strTarget) + ".";
    return strKey.empty() ? strText : strText + " Press " + strKey + " twice for the new target";
}

// The same when the player takes an order while the autopilot is on without a target: it has arrived, or its target is gone.
inline std::string GetIdleAutopilotText(const std::string& strKey)
{
    const std::string strText = "Autopilot isn't flying anywhere.";
    return strKey.empty() ? strText : strText + " Press " + strKey + " twice for the new target";
}

// The seconds until the ripcord takes us. ModelData::GetRipcordTimeLeft has added a half already, as for the old panel.
inline std::string GetRipcordText(float seconds)
{
    return "Ripcord in: " + std::to_string(RoundFlyingNumber(seconds));
}

// What the two pills under the orders say.
inline std::string GetLivesText(int cLives)
{
    return std::to_string(cLives) + (cLives == 1 ? " life" : " lives");
}

inline std::string GetKillsText(int cKills)
{
    return std::to_string(cKills) + (cKills == 1 ? " kill" : " kills");
}

#endif
