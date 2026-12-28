#include "MeshLimits.h"

#include <cstdio>

#include <zassert.h>

#include "enginep.h"

MeshModelScope* MeshModelScope::s_pscope = NULL;

MeshModelScope::MeshModelScope(const ZString& strModel, bool bLogCounts) :
    m_pscopeOuter(s_pscope),
    m_strModel(strModel),
    m_bLogCounts(bLogCounts),
    m_cMeshes(0),
    m_cTriangles(0),
    m_cCorners(0)
{
    s_pscope = this;
}

MeshModelScope::~MeshModelScope()
{
    s_pscope = m_pscopeOuter;

    #ifdef _DEBUG
        const bool bWanted = m_bLogCounts;
    #else
        const bool bWanted = m_bLogCounts && g_bMDLLog;
    #endif

    if (bWanted && m_cMeshes != 0) {
        retailf("Model '%s': %u triangles, %u corners, %u meshes\n", (PCC)m_strModel, m_cTriangles, m_cCorners, m_cMeshes);
    }
}

ZString MeshModelScope::GetModelName()
{
    return s_pscope != NULL ? s_pscope->m_strModel : ZString();
}

void MeshModelScope::CountMesh(uint32_t cCorners, uint32_t cIndices)
{
    if (s_pscope != NULL) {
        s_pscope->m_cMeshes++;
        s_pscope->m_cTriangles += cIndices / 3;
        s_pscope->m_cCorners   += cCorners;
    }
}

void LogRefusedMesh(const char* szWhy)
{
    ZString strModel = MeshModelScope::GetModelName();
    if (strModel.IsEmpty()) {
        strModel = "(made by the game, no file)";
    }
    retailf("Mesh refused, it won't be drawn: model '%s': %s\n", (PCC)strModel, szWhy);
}

void LogTooManyCorners(uint32_t cCorners)
{
    char szWhy[100];
    snprintf(szWhy, sizeof(szWhy), "it has %u corners, and the most is %u", cCorners, c_cMaxMeshCorners);
    LogRefusedMesh(szWhy);
}
