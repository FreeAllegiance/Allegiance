#ifndef _SHIPWARNING_H_
#define _SHIPWARNING_H_

#include <string>

// The warning for a pilot who looks at another sector while their own ship is seen or hit (job 11b). It takes plain values and needs only the
// standard library, so tests can call it. src/WinTrek/lookview.cpp gives it what the game knows, once per frame.
enum class ShipWarning
{
    None,
    Seen,       // an enemy sees the ship: a yellow edge and a line, without a sound
    Hit,        // under fire: a red edge, a sound, and a line on top
};

// How long each one stays, in seconds. The enemy's eye can blink from one moment to the next, and shots come in bursts.
const float c_secondsSeenStays = 1.5f;
const float c_secondsHitStays = 6.0f;

class ShipWarningWatch
{
private:
    ShipWarning m_warning = ShipWarning::None;
    double      m_timeSeen = -1.0e9;
    bool        m_bSound = false;

public:
    // Times are in seconds, from any moment on. timeHit is the last hit by somebody, however long ago. Without a ship in space there is
    // nothing to warn about.
    void Update(double now, bool bLooking, bool bInSpace, bool bSeen, double timeHit)
    {
        m_bSound = false;
        if (!bLooking || !bInSpace)
        {
            m_warning = ShipWarning::None;
            m_timeSeen = -1.0e9;
            return;
        }
        if (bSeen)
            m_timeSeen = now;
        // a little after now is a hit of this same frame
        const bool bHit = now - timeHit < c_secondsHitStays && timeHit - now < 1.0;
        const ShipWarning before = m_warning;
        m_warning = bHit ? ShipWarning::Hit : now - m_timeSeen < c_secondsSeenStays ? ShipWarning::Seen : ShipWarning::None;
        m_bSound = m_warning == ShipWarning::Hit && before != ShipWarning::Hit;
    }

    ShipWarning Get() const { return m_warning; }

    // Once, in the frame that brought the first hit. The next one is after some seconds without any.
    bool StartsSound() const { return m_bSound; }
};

// The line on top. Without a warning it is empty.
inline std::string GetWarningLine(ShipWarning warning, const std::string& strSector)
{
    switch (warning)
    {
        case ShipWarning::Seen: return "Someone sees you";
        case ShipWarning::Hit:  return strSector.empty() ? "You're under fire" : "You're under fire in " + strSector;
        default:                return "";
    }
}

// The title of the window
inline std::string GetWarningTitle(ShipWarning warning)
{
    switch (warning)
    {
        case ShipWarning::Seen: return "Someone sees you";
        case ShipWarning::Hit:  return "Your ship is being hit";
        default:                return "Your ship, live";
    }
}

#endif
