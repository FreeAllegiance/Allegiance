#pragma once

#include <windows.h>

// Adds up where the time goes while a core loads. WinTrekClient::ResetStaticData clears these and logs them.
// Main thread only. Pictures include their part of reading the file, because files are mapped and read on first use.
struct LoadTimes {
    double secondsFlush;                    // clearing the old game
    double secondsFiles;    int cFiles;     // finding, opening and mapping model and picture files
    double secondsPictures; int cPictures;  // creating and filling textures
    double secondsHulls;    int cHulls;     // collision hulls (.cvh)
    double secondsModels;                   // everything in IIgcSite::Preload and LoadRadarIcon, so includes the first two
};

extern LoadTimes g_loadTimes;

// Logs "Startup: <step> after <s> s", counted from when Windows started this program.
void LogStartupStep(const char* szStep);

class LoadTimer {
    LARGE_INTEGER m_start;
    double*       m_pseconds;

public:
    LoadTimer(double* pseconds = nullptr) : m_pseconds(pseconds) { QueryPerformanceCounter(&m_start); }
    ~LoadTimer() { if (m_pseconds) *m_pseconds += GetSeconds(); }

    double GetSeconds() const
    {
        LARGE_INTEGER now, frequency;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&frequency);
        return (double)(now.QuadPart - m_start.QuadPart) / (double)frequency.QuadPart;
    }
};
