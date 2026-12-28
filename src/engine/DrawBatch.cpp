#include "DrawBatch.h"

#include <cstdlib>
#include <cstring>

#include "BackendDX9.h"
#include "D3DDevice9.h"
#include "surface.h"
#include "VertexGenerator.h"
#include "VRAMManager.h"

//////////////////////////////////////////////////////////////////////////////
//
// Waiting
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    template<class T>
    void Grow(T*& p, uint32_t& cRoom, uint32_t cNeeded)
    {
        if (cNeeded <= cRoom)
            return;
        cRoom = (std::max)(cNeeded, 2 * cRoom);
        T* const pnew = (T*)realloc(p, cRoom * sizeof(T));
        if (!pnew)
            throw std::bad_alloc();
        p = pnew;
    }

    bool IsSame(const BatchState& a, const BatchState& b)
    {
        return a.texture == b.texture && memcmp(&a, &b, sizeof(BatchState)) == 0;
    }
}

bool DrawBatch::s_bWaiting = false;
bool DrawBatch::s_bOn = true;
int  DrawBatch::s_cLookBack = DrawBatch::c_cLookBack;

void DrawBatch::SetOn(bool bOn)
{
    Finish();
    s_bOn = bOn;
}

DrawBatch& DrawBatch::Get()
{
    static DrawBatch batch;
    return batch;
}

BatchCorner* DrawBatch::Open(uint32_t count)
{
    Grow(m_pcorners, m_cCornerRoom, m_cCorners + count);
    return m_pcorners + m_cCorners;
}

void DrawBatch::Close(const BatchState& state, Surface* psurface, uint32_t count, const BatchBounds& bounds)
{
    if (count == 0)
        return;
    Grow(m_pparts, m_cPartRoom, m_cParts + 1);
    const int32_t iPart = (int32_t)m_cParts++;
    BatchPart& part = m_pparts[iPart];
    part.state = state;
    part.bounds = bounds;
    part.psurface = psurface;
    part.first = m_cCorners;
    part.count = count;
    part.next = -1;
    m_cCorners += count;
    s_bWaiting = true;

    // Join a draw with the same settings, unless something between it and this one is in the same place. Not with a depth buffer.
    if (!state.bDepthTest && !state.bDepthWrite) {
        const int iLast = (int)m_cRuns - 1;
        for (int i = iLast; i >= 0 && i > iLast - s_cLookBack; --i) {
            Run& run = m_pruns[i];
            if (IsSame(m_pparts[run.firstPart].state, state)) {
                m_pparts[run.lastPart].next = iPart;
                run.lastPart = iPart;
                run.count += count;
                run.bounds.Add(bounds);
                return;
            }
            if (run.bounds.Touches(bounds))
                break;
        }
    }

    Grow(m_pruns, m_cRunRoom, m_cRuns + 1);
    Run& run = m_pruns[m_cRuns++];
    run.firstPart = iPart;
    run.lastPart = iPart;
    run.count = count;
    run.bounds = bounds;
}

void DrawBatch::Clear()
{
    m_cCorners = 0;
    m_cParts = 0;
    m_cRuns = 0;
    ++m_cDrawn;
    s_bWaiting = false;
}

//////////////////////////////////////////////////////////////////////////////
//
// Drawing
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    const D3DRENDERSTATETYPE c_renderStates[] = {
        D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_SHADEMODE, D3DRS_CULLMODE, D3DRS_WRAP0, D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND,
        D3DRS_DESTBLEND, D3DRS_ALPHAFUNC, D3DRS_ALPHAREF, D3DRS_ALPHATESTENABLE, D3DRS_MULTISAMPLEANTIALIAS
    };
    const D3DTEXTURESTAGESTATETYPE c_stageStates[] = { D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2 };
    const D3DSAMPLERSTATETYPE c_samplerStates[] = { D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER };

    // These don't matter for corners that are where they go on the screen, with their colors
    const D3DRENDERSTATETYPE c_lightStates[] = {
        D3DRS_LIGHTING, D3DRS_AMBIENT, D3DRS_COLORVERTEX, D3DRS_LOCALVIEWER, D3DRS_NORMALIZENORMALS, D3DRS_DIFFUSEMATERIALSOURCE,
        D3DRS_SPECULARMATERIALSOURCE, D3DRS_AMBIENTMATERIALSOURCE, D3DRS_EMISSIVEMATERIALSOURCE
    };

    template<class T, int count>
    bool Has(const T (&list)[count], T value)
    {
        for (T each : list) {
            if (each == value)
                return true;
        }
        return false;
    }

    // The settings of the device that Draw changes
    struct SettingsBefore {
        DWORD                   format = 0;
        DWORD                   renderStates[_countof(c_renderStates)];
        DWORD                   stageStates[_countof(c_stageStates)];
        DWORD                   samplerStates[_countof(c_samplerStates)];
        LPDIRECT3DBASETEXTURE9  ptexture = nullptr;
        DrawingArea             area;
        bool                    bCutOff;
        PixelRect               cutOff;

        SettingsBefore(CD3DDevice9* pDev, BackendDX9* pbackend)
        {
            for (int i = 0; i < _countof(c_renderStates); ++i)
                pDev->GetRenderState(c_renderStates[i], &renderStates[i]);
            for (int i = 0; i < _countof(c_stageStates); ++i)
                pDev->GetTextureStageState(0, c_stageStates[i], &stageStates[i]);
            for (int i = 0; i < _countof(c_samplerStates); ++i)
                pDev->GetSamplerState(0, c_samplerStates[i], &samplerStates[i]);
            pDev->GetTexture(0, &ptexture);
            pDev->GetFVF(&format);
            area = pbackend->GetDrawingArea();
            bCutOff = pbackend->GetCutOff(cutOff);
        }

        void PutBack(CD3DDevice9* pDev, BackendDX9* pbackend)
        {
            for (int i = 0; i < _countof(c_renderStates); ++i)
                pDev->SetRenderState(c_renderStates[i], renderStates[i]);
            for (int i = 0; i < _countof(c_stageStates); ++i)
                pDev->SetTextureStageState(0, c_stageStates[i], stageStates[i]);
            for (int i = 0; i < _countof(c_samplerStates); ++i)
                pDev->SetSamplerState(0, c_samplerStates[i], samplerStates[i]);
            pDev->SetTexture(0, ptexture);
            if (ptexture)
                ptexture->Release();
            pDev->SetFVF(format);
            pbackend->SetDrawingArea(area);
            pbackend->SetCutOff(bCutOff ? &cutOff : nullptr);
        }
    };

    // Only what is different from the draw before. pbefore: null for the first
    void ApplyState(const BatchState& state, const BatchState* pbefore)
    {
        CD3DDevice9* const pDev = CD3DDevice9::Get();
        BackendDX9* const pbackend = BackendDX9::Get();

        if (!pbefore || pbefore->texture != state.texture)
            CVRAMManager::Get()->SetTexture(state.texture, 0);
        if (!pbefore || pbefore->blend != state.blend)
            SetBlendStates((BlendMode)state.blend);
        if (!pbefore || pbefore->filter != state.filter) {
            if (state.filter == BatchFilter::Letters) {
                pDev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                pDev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
            } else {
                const DWORD filter = state.filter == BatchFilter::Smooth ? D3DTEXF_LINEAR : D3DTEXF_POINT;
                pDev->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
                pDev->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
                pDev->SetSamplerState(0, D3DSAMP_MIPFILTER, filter);
            }
        }
        if (!pbefore) {
            pDev->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
            pDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        }
        if (!pbefore || pbefore->wrap != state.wrap)
            SetWrapStates((WrapMode)state.wrap);
        pDev->SetRenderState(D3DRS_ZENABLE, state.bDepthTest);
        pDev->SetRenderState(D3DRS_ZWRITEENABLE, state.bDepthWrite);
        pDev->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, state.bSmoothEdges);

        if (!pbefore || memcmp(&pbefore->x, &state.x, 4 * sizeof(int32_t)) != 0) {
            const DrawingArea area = { (uint32_t)state.x, (uint32_t)state.y, (uint32_t)state.width, (uint32_t)state.height, 0.0f, 1.0f };
            pbackend->SetDrawingArea(area);
        }
        if (!pbefore || memcmp(&pbefore->bCutOff, &state.bCutOff, 5 * sizeof(int32_t)) != 0) {
            const PixelRect cutOff = { state.left, state.top, state.right, state.bottom };
            pbackend->SetCutOff(state.bCutOff ? &cutOff : nullptr);
        }
    }
}

bool DrawBatch::DependsOn(D3DRENDERSTATETYPE state)
{
    return state != D3DRS_SCISSORTESTENABLE && !Has(c_renderStates, state) && !Has(c_lightStates, state);
}

bool DrawBatch::DependsOn(DWORD stage, D3DTEXTURESTAGESTATETYPE type)
{
    return stage != 0 || !Has(c_stageStates, type);
}

bool DrawBatch::DependsOn(DWORD sampler, D3DSAMPLERSTATETYPE type)
{
    return sampler != 0 || !Has(c_samplerStates, type);
}

void DrawBatch::Draw()
{
    // Everything below uses the device, and must not come back here.
    s_bWaiting = false;

    CD3DDevice9* const pDev = CD3DDevice9::Get();
    BackendDX9* const pbackend = BackendDX9::Get();
    CVBIBManager::SVBIBHandle* const pspace = CVertexGenerator::Get()->GetPredefinedDynamicBuffer(CVertexGenerator::ePDBT_UIFontVB);
    const uint32_t cMost = pspace->dwNumElements / 3 * 3;

    SettingsBefore before(pDev, pbackend);
    pDev->SetFVF(BackendDX9::GetVertexFormat(VertexLayout::ScreenLetter));

    const BatchState* pstateBefore = nullptr;
    uint32_t iRun = 0;          // where the next piece starts: a draw, a part of it, and a corner of that
    int32_t iPart = m_cRuns > 0 ? m_pruns[0].firstPart : -1;
    uint32_t iCorner = 0;
    uint32_t cLeft = m_cCorners;

    while (cLeft > 0) {
        // As many as the buffer has room for: nearly always all of them
        const uint32_t cPiece = (std::min)(cLeft, cMost);
        void* pbuffer = nullptr;
        if (!CVBIBManager::Get()->LockDynamicVertexBuffer(pspace, cPiece, &pbuffer))
            break;

        const uint32_t iRunStart = iRun;
        const uint32_t cRunDoneBefore = [this, iRun, iPart, iCorner]() {
            uint32_t c = iCorner;
            for (int32_t i = m_pruns[iRun].firstPart; i != iPart; i = m_pparts[i].next)
                c += m_pparts[i].count;
            return c;
        }();

        BatchCorner* pto = (BatchCorner*)pbuffer;
        uint32_t cRoom = cPiece;
        while (cRoom > 0) {
            const BatchPart& part = m_pparts[iPart];
            const uint32_t count = (std::min)(part.count - iCorner, cRoom);
            memcpy(pto, m_pcorners + part.first + iCorner, count * sizeof(BatchCorner));
            pto += count;
            cRoom -= count;
            iCorner += count;
            if (iCorner == part.count) {
                iCorner = 0;
                iPart = part.next;
                if (iPart == -1 && ++iRun < m_cRuns)
                    iPart = m_pruns[iRun].firstPart;
            }
        }
        CVBIBManager::Get()->UnlockDynamicVertexBuffer(pspace);
        CVBIBManager::Get()->SetVertexStream(pspace);

        uint32_t first = pspace->dwFirstElementOffset;
        uint32_t cToDraw = cPiece;
        for (uint32_t i = iRunStart; cToDraw > 0; ++i) {
            const uint32_t count = (std::min)(m_pruns[i].count - (i == iRunStart ? cRunDoneBefore : 0), cToDraw);
            const BatchState& state = m_pparts[m_pruns[i].firstPart].state;
            ApplyState(state, pstateBefore);
            pstateBefore = &state;
            pDev->DrawPrimitive(D3DPT_TRIANGLELIST, first, count / 3);
            first += count;
            cToDraw -= count;
        }
        cLeft -= cPiece;
    }

    before.PutBack(pDev, pbackend);
    Clear();
}

//////////////////////////////////////////////////////////////////////////////
//
// Kept drawings
//
//////////////////////////////////////////////////////////////////////////////

void KeptDrawing::Fill(const DrawBatch& batch, uint32_t firstPart, uint32_t firstCorner)
{
    const uint32_t cParts = batch.GetPartCount() - firstPart;
    const uint32_t cCorners = batch.GetCornerCount() - firstCorner;
    corners.resize(cCorners);
    parts.clear();
    surfaces.clear();

    // The same as DrawBatch::Close does, once and for all: the parts that can be one draw, one behind the other
    std::vector<uint32_t> owner(cParts);        // which of the new parts each one is in
    for (uint32_t i = 0; i < cParts; ++i) {
        const BatchPart& part = batch.GetPart(firstPart + i);
        int found = -1;
        if (!part.state.bDepthTest && !part.state.bDepthWrite) {
            const int iLast = (int)parts.size() - 1;
            for (int j = iLast; j >= 0 && j > iLast - DrawBatch::GetLookBack(); --j) {
                if (IsSame(parts[j].state, part.state)) {
                    found = j;
                    break;
                }
                if (parts[j].bounds.Touches(part.bounds))
                    break;
            }
        }
        if (found == -1) {
            found = (int)parts.size();
            parts.push_back(part);
            parts.back().next = -1;
            if (part.psurface) {
                bool bHeld = false;
                for (size_t j = 0; j < surfaces.size() && !bHeld; ++j)
                    bHeld = surfaces[j].psurface == part.psurface && surfaces[j].texture == part.state.texture;
                if (!bHeld)
                    surfaces.push_back({ part.psurface, part.state.texture });
            }
        } else {
            parts[found].count += part.count;
            parts[found].bounds.Add(part.bounds);
        }
        owner[i] = (uint32_t)found;
    }

    uint32_t first = 0;
    std::vector<uint32_t> places(parts.size());
    for (size_t i = 0; i < parts.size(); ++i) {
        parts[i].first = first;
        places[i] = first;
        first += parts[i].count;
    }
    for (uint32_t i = 0; i < cParts; ++i) {
        const BatchPart& part = batch.GetPart(firstPart + i);
        memcpy(corners.data() + places[owner[i]], batch.GetCorners() + part.first, part.count * sizeof(BatchCorner));
        places[owner[i]] += part.count;
    }
}

bool KeptDrawing::IsGood() const
{
    for (const HeldSurface& held : surfaces) {
        if (held.psurface->GetTexHandle() != held.texture)
            return false;
    }
    return true;
}

void KeptDrawing::Draw(DrawBatch& batch) const
{
    batch.CountKept();
    const BatchCorner* const pfrom = corners.data();
    for (const BatchPart& part : parts) {
        memcpy(batch.Open(part.count), pfrom + part.first, part.count * sizeof(BatchCorner));
        batch.Close(part.state, part.psurface, part.count, part.bounds);
    }
}
