#include "FrameTimes.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>

#include <zassert.h>

#include "BackendDX9.h"
#include "D3DDevice9.h"

bool FrameTimes::s_bOn = false;

namespace {
    double GetMilliseconds()
    {
        LARGE_INTEGER count, frequency;
        QueryPerformanceCounter(&count);
        QueryPerformanceFrequency(&frequency);
        return 1000.0 * (double)count.QuadPart / (double)frequency.QuadPart;
    }

    struct Counts { int draws = 0, triangles = 0, settings = 0, textures = 0; };

    Counts GetCounts()
    {
        Counts counts;
#ifdef EnablePerformanceCounters
        CD3DDevice9* const pDev = CD3DDevice9::Get();
        counts.draws = pDev->GetPerformanceCounter(CD3DDevice9::eD9S_NumDrawPrims);
        counts.triangles = pDev->GetPerformanceCounter(CD3DDevice9::eD9S_NumPrimsRendered);
        counts.settings = pDev->GetPerformanceCounter(CD3DDevice9::eD9S_NumStateChanges);
        counts.textures = pDev->GetPerformanceCounter(CD3DDevice9::eD9S_NumTextureChanges);
#endif
        return counts;
    }

    // Since the last line
    double  g_msLine = 0;
    double  g_msSteps[FrameTimes::c_cSteps] = {};
    double  g_msLongest = 0;
    int     g_cFrames = 0;
    int     g_cClock = 0;
    Counts  g_counts;

    double  g_msFrame = 0;      // when the frame before this one started, 0 for none
    double  g_msLast = 0;       // when the step before this one was done
    DWORD   g_clock = 0;        // Time's clock then

    void StartLine(double now)
    {
        g_msLine = now;
        std::fill_n(g_msSteps, (int)FrameTimes::c_cSteps, 0.0);
        g_msLongest = 0;
        g_cFrames = 0;
        g_cClock = 0;
        g_counts = GetCounts();
    }
}

void FrameTimes::SetOn(bool bOn)
{
    s_bOn = bOn;
    g_msFrame = 0;
}

void FrameTimes::DoStart()
{
    const double now = GetMilliseconds();
    if (g_msFrame == 0) {
        StartLine(now);
    } else {
        ++g_cFrames;
        g_msLongest = (std::max)(g_msLongest, now - g_msFrame);
    }
    const DWORD clock = timeGetTime();
    if (clock != g_clock)
        ++g_cClock;
    g_clock = clock;
    g_msFrame = now;

    if (g_cFrames > 0 && now - g_msLine >= 1000) {
        double msSteps = 0;
        for (double ms : g_msSteps)
            msSteps += ms;
        const double msAll = now - g_msLine;
        const Counts counts = GetCounts();
        double msCard = 0;
        int cCard = 0;
        BackendDX9::Get()->TakeCardTime(msCard, cCard);
        char szCard[40];
        if (cCard > 0)
            sprintf_s(szCard, "card %.2f ms", msCard / cCard);
        else
            strcpy_s(szCard, "card unknown");
        const double c = g_cFrames;
        debugf("Frame times: %d frames, average %.2f ms, longest %.2f ms | update %.2f, clear %.2f, render %.2f, show %.2f, rest %.2f ms | clock %d | %s | "
            "a frame has %.0f draws, %.0f triangles, %.0f settings, %.0f textures\n",
            g_cFrames, msAll / c, g_msLongest, g_msSteps[Update] / c, g_msSteps[Clear] / c, g_msSteps[Render] / c, g_msSteps[Show] / c,
            (msAll - msSteps) / c, g_cClock, szCard,
            // somebody else can start the counts over
            (std::max)(0, counts.draws - g_counts.draws) / c, (std::max)(0, counts.triangles - g_counts.triangles) / c,
            (std::max)(0, counts.settings - g_counts.settings) / c, (std::max)(0, counts.textures - g_counts.textures) / c);
        StartLine(now);
    }
    g_msLast = now;
}

void FrameTimes::DoDone(Step step)
{
    const double now = GetMilliseconds();
    g_msSteps[step] += now - g_msLast;
    g_msLast = now;
    if (step == Update)
        BackendDX9::Get()->StartCardTime();
    else if (step == Render)
        BackendDX9::Get()->StopCardTime();
}

void FrameTimes::DoFinish()
{
    BackendDX9::Get()->StopCardTime();
}
