#ifndef _PODCALLRULES_H_
#define _PODCALLRULES_H_

#include <vector>
#include <algorithm>
#include <cmath>

constexpr float c_secondsPodCall = 10.0f;       // between two calls of one player
constexpr float c_secondsPodCallMost = 3600.0f; // no pod lasts longer, so a longer time is wrong

struct PodCaller
{
    bool inMatch = false, inPod = false, inSpace = false, alone = false;
    float secondsLeft = 0;
    float sinceLast = -1;
};

struct PodHearer
{
    bool human = false, sameShip = false, friendly = false, sameSector = false;
    bool seesPod = false, seenByPod = false, canRescue = false, alone = false;
};

inline bool MayCallPodHelp(const PodCaller& caller)
{
    return caller.inMatch && caller.inPod && caller.inSpace && caller.alone &&
           caller.secondsLeft > 0 && (caller.sinceLast < 0 || caller.sinceLast >= c_secondsPodCall);
}

inline bool HearsPodCall(const PodHearer& hearer)
{
    return hearer.human && !hearer.sameShip && hearer.friendly && hearer.sameSector &&
           hearer.seesPod && hearer.seenByPod && hearer.canRescue && hearer.alone;
}

struct HeardPodCall
{
    unsigned int serial = 0;
    int caller = -1;
    float until = 0;
};

class HeardPodCalls
{
public:
    bool Add(unsigned int serial, int caller, float secondsLeft, float now)
    {
        if (serial == 0 || caller < 0 || !std::isfinite(now) ||
            !(secondsLeft > 0 && secondsLeft <= c_secondsPodCallMost))
            return false;

        for (const HeardPodCall& call : m_calls)
            if (call.serial == serial && call.caller != caller)
                return false;

        Forget(caller);
        if (m_calls.size() >= 100)
            return false;
        m_calls.push_back({ serial, caller, now + secondsLeft });
        return true;
    }

    void End(unsigned int serial)
    {
        m_calls.erase(std::remove_if(m_calls.begin(), m_calls.end(),
            [serial](const HeardPodCall& call) { return call.serial == serial; }), m_calls.end());
    }

    void Forget(int caller)
    {
        m_calls.erase(std::remove_if(m_calls.begin(), m_calls.end(),
            [caller](const HeardPodCall& call) { return call.caller == caller; }), m_calls.end());
    }

    void Clear() { m_calls.clear(); }

    bool First(float now, unsigned int& serial, int& caller, float& secondsLeft)
    {
        if (!std::isfinite(now))
            return false;
        m_calls.erase(std::remove_if(m_calls.begin(), m_calls.end(),
            [now](const HeardPodCall& call) { return call.until <= now; }), m_calls.end());
        if (m_calls.empty())
            return false;

        const HeardPodCall& first = m_calls.front();
        serial = first.serial;
        caller = first.caller;
        secondsLeft = first.until - now;
        return true;
    }

    // The next one is the first then. For a caller who can't be seen at the moment
    void PutLast(unsigned int serial)
    {
        std::stable_partition(m_calls.begin(), m_calls.end(), [serial](const HeardPodCall& call) { return call.serial != serial; });
    }

    int Count() const { return static_cast<int>(m_calls.size()); }

private:
    std::vector<HeardPodCall> m_calls;
};

#endif
