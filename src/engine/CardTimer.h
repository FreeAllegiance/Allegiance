#pragma once

#include <cstdint>

#include <d3d9.h>

//////////////////////////////////////////////////////////////////////////////
//
// How long the graphics card itself works on a frame
//
// The card is asked to note the time when it gets to the start and to the end. The answers come some frames later, and nobody waits for
// them. BackendDX9 has one, for the setting Debug.FrameTimes (FrameTimes.h).
//
//////////////////////////////////////////////////////////////////////////////

class CardTimer {
public:
    CardTimer() = default;
    ~CardTimer() { Release(); }
    CardTimer(const CardTimer&) = delete;
    CardTimer& operator=(const CardTimer&) = delete;

    void Start(IDirect3DDevice9* pdevice);
    void Stop();

    // The milliseconds of all frames that came back since the last call, and how many. Both 0 if the card can't tell
    void Take(double& ms, int& cFrames);

    // Before the device is reset or gone
    void Release();

private:
    static const int c_cFrames = 8;         // so many can be on their way

    struct Frame {
        IDirect3DQuery9* pdisjoint = nullptr;
        IDirect3DQuery9* pfrequency = nullptr;
        IDirect3DQuery9* pstart = nullptr;
        IDirect3DQuery9* pend = nullptr;
        bool             bWaiting = false;
    };

    Frame   m_frames[c_cFrames];
    int     m_iNext = 0;
    bool    m_bRunning = false;
    double  m_ms = 0;
    int     m_cBack = 0;

    // False if it is still on its way
    bool Collect(Frame& frame);
};
