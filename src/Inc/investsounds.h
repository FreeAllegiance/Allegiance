#ifndef _INVESTSOUNDS_H_
#define _INVESTSOUNDS_H_

#include <algorithm>
#include <vector>

constexpr bool c_bInvestSounds = true;

inline bool InvestTick(int pointed, int next, bool entering, bool sounds, bool on = c_bInvestSounds)
{
    return on && sounds && entering && next >= 0 && next != pointed;
}

inline bool InvestCoins(int spent, bool sounds, bool on = c_bInvestSounds)
{
    return on && sounds && spent > 0;
}

// A base that is paid for comes from its constructor, and it can appear a moment after that has gone. If none does, the constructor was
// destroyed, and a base of the same kind that comes later was captured.
class ConstructorWatch
{
private:
    bool m_seen = false;
    bool m_gone = false;

public:
    static constexpr float c_wait = 2.0f;   // seconds

    // Every time that the panel reads the game. True once, when the constructor goes: note the time then.
    bool Follow(bool there)
    {
        const bool goes = m_seen && !there && !m_gone;
        m_seen = m_seen || there;
        m_gone = m_seen && !there;
        return goes;
    }

    // secondsGone: since Follow returned true
    bool IsOver(float secondsGone) const { return m_gone && secondsGone > c_wait; }
};

// Our paid base, from its constructor to the base itself. The constructor always goes first, and its base comes a moment later.
class BaseArrival
{
private:
    enum class State { First, Waiting, Building, Gone, Done };
    State m_state = State::First;
    std::vector<int> m_ids;
    float m_timeGone = 0.0f;

public:
    enum class News { Wait, Ready, Over };
    static constexpr float c_wait = 2.0f;   // seconds after the constructor has gone
    // Every time that the panel reads the game. there: the base is paid for or its constructor flies. ids: the team's bases of the paid type, or of
    // one that research made of it. seconds: the time now, from any start.
    News Follow(bool there, const std::vector<int>& ids, float seconds)
    {
        // Keep the first ids until we see the constructor, then the last ids while it is there.
        if (there || m_state == State::First) {
            m_ids = ids;
            m_state = there ? State::Building : State::Waiting;
            return News::Wait;
        }
        if (m_state == State::Building) {
            m_state = State::Gone;
            m_timeGone = seconds;
        }
        if (m_state == State::Gone && seconds - m_timeGone > c_wait)
            m_state = State::Done;
        if (m_state == State::Done)
            return News::Over;
        for (int id : ids) {
            if (std::find(m_ids.begin(), m_ids.end(), id) == m_ids.end()) {
                m_state = State::Done;
                return News::Ready;
            }
        }
        return News::Wait;
    }
};

inline bool InvestFinished(int previousCount, int currentCount, bool watching, bool research)
{
    return watching && !research && previousCount >= 0 && currentCount > previousCount;
}

inline bool InvestVoice(bool finished, bool sounds, bool on = c_bInvestSounds)
{
    return on && sounds && finished;
}

#endif
