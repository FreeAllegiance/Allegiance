#ifndef _FRAMESTEPS_H_
#define _FRAMESTEPS_H_

#include <algorithm>

// What must look the same however many frames a second there are.
// The rules take plain values and need only the standard library, so tests can call them.

// The clock for smoke, fire and sparks (SmokeTime in src/WinTrek/trekigc.cpp). Each thing adds them once for every step of its clock, and all
// of them share a place for 1280 at most, where the newest push out the oldest. With a step in every frame, at 750 frames a second the
// smoke is far too thick near the engine and the trail behind it is gone.
class SmokeSteps
{
public:
    static constexpr float c_secondsStep = 1.0f / 160.0f;   // the frame rate that the new flying screen had with its first build

    // What the clock shows now: it moves in every frame up to 160 frames a second, and above that 160 times a second.
    float GetTime(float now)
    {
        if (now < m_shown) {
            m_shown = now;
            m_next  = now;
        } else if (now >= m_next) {
            m_shown = now;
            m_next  = std::max(m_next + c_secondsStep, (double)now);
        }
        return m_shown;
    }

private:
    float  m_shown = 0;
    double m_next  = 0;     // hours after the start a float is too coarse for these steps
};

// The outside view behind the ship follows its turns a little later (ComputeExternalChase in src/WinTrek/WinTrek.cpp). The turns of the last
// frames are in a ring of samples. This finds the newest one that is at least that old, or the oldest there is.
template<class Sample>
int FindOlderSample(const Sample* samples, int count, int newest, float seconds)
{
    int index = (newest + count - 1) % count;
    for (int left = count - 2; left > 0 && samples[index].time + seconds > samples[newest].time; left--)
        index = (index + count - 1) % count;
    return index;
}

// Which part of the time from this sample to the one after it still counts, from the end: 0 to 1. The clock counts whole milliseconds, so two
// frames can have the same time.
inline float GetSamplePart(float secondsTooOld, float secondsToNext)
{
    return secondsToNext > 0 ? std::min(1.0f - secondsTooOld / secondsToNext, 1.0f) : 1.0f;
}

#endif
