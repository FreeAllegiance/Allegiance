#include "CardTimer.h"

namespace {
    void Drop(IDirect3DQuery9*& pquery)
    {
        if (pquery)
            pquery->Release();
        pquery = nullptr;
    }
}

bool CardTimer::Collect(Frame& frame)
{
    if (!frame.bWaiting)
        return true;
    BOOL bDisjoint = TRUE;
    UINT64 frequency = 0, start = 0, end = 0;
    const HRESULT results[] = {
        frame.pdisjoint->GetData(&bDisjoint, sizeof(bDisjoint), 0),
        frame.pfrequency->GetData(&frequency, sizeof(frequency), 0),
        frame.pstart->GetData(&start, sizeof(start), 0),
        frame.pend->GetData(&end, sizeof(end), 0)
    };
    for (HRESULT hr : results) {
        if (hr == S_FALSE)
            return false;
    }
    frame.bWaiting = false;
    for (HRESULT hr : results) {
        if (hr != S_OK)
            return true;
    }
    // Disjoint: the card changed its own clock on the way, so the numbers don't fit together
    if (!bDisjoint && frequency != 0 && end >= start) {
        m_ms += 1000.0 * (double)(end - start) / (double)frequency;
        ++m_cBack;
    }
    return true;
}

void CardTimer::Start(IDirect3DDevice9* pdevice)
{
    m_bRunning = false;
    Frame& frame = m_frames[m_iNext];
    if (!pdevice || !Collect(frame))
        return;     // this frame isn't timed
    if (!frame.pend) {
        if (FAILED(pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMPDISJOINT, &frame.pdisjoint))
            || FAILED(pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMPFREQ, &frame.pfrequency))
            || FAILED(pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &frame.pstart))
            || FAILED(pdevice->CreateQuery(D3DQUERYTYPE_TIMESTAMP, &frame.pend))) {
            Drop(frame.pdisjoint);
            Drop(frame.pfrequency);
            Drop(frame.pstart);
            Drop(frame.pend);
            return;
        }
    }
    frame.pdisjoint->Issue(D3DISSUE_BEGIN);
    frame.pfrequency->Issue(D3DISSUE_END);
    frame.pstart->Issue(D3DISSUE_END);
    m_bRunning = true;
}

void CardTimer::Stop()
{
    if (!m_bRunning)
        return;
    m_bRunning = false;
    Frame& frame = m_frames[m_iNext];
    frame.pend->Issue(D3DISSUE_END);
    frame.pdisjoint->Issue(D3DISSUE_END);
    frame.bWaiting = true;
    m_iNext = (m_iNext + 1) % c_cFrames;
}

void CardTimer::Take(double& ms, int& cFrames)
{
    for (Frame& frame : m_frames)
        Collect(frame);
    ms = m_ms;
    cFrames = m_cBack;
    m_ms = 0;
    m_cBack = 0;
}

void CardTimer::Release()
{
    m_bRunning = false;
    for (Frame& frame : m_frames) {
        Drop(frame.pdisjoint);
        Drop(frame.pfrequency);
        Drop(frame.pstart);
        Drop(frame.pend);
        frame.bWaiting = false;
    }
}
