#ifndef _MeshLimits_h_
#define _MeshLimits_h_

#include <cstdint>
#include <vector>

#include <tvector.h>
#include <zstring.h>

//////////////////////////////////////////////////////////////////////////////
//
// The size and limit rules for meshes, as plain functions: none of them needs a graphics card.
//
//////////////////////////////////////////////////////////////////////////////

// A mesh's index is 16 bits, so it can name this many corners (vertices).
const uint32_t c_cMaxMeshCorners = 65536;

// BackendDX9 keeps this many vertex and index buffers at most.
const uint32_t c_cMaxMeshBuffers = 256;

// The most bytes one buffer may have.
const uint32_t c_cbMaxMeshBuffer = 0x7FFFFFFF;

inline bool IsCornerCountAllowed(uint32_t cCorners)
{
    return cCorners <= c_cMaxMeshCorners;
}

inline bool CanAddMeshBuffer(uint32_t cBuffers)
{
    return cBuffers < c_cMaxMeshBuffers;
}

// Is there room for cElements more after the first cbUsed bytes of a buffer?
inline bool FitsInMeshBuffer(uint32_t cbUsed, uint32_t cbBuffer, uint32_t cElements, uint32_t cbElement)
{
    return (uint64_t)cbUsed + (uint64_t)cElements * cbElement <= cbBuffer;
}

// The bytes of a new buffer for a mesh with cElements corners or indices: the shared size, or a buffer of the mesh's own, sized
// to fit, if it needs more. 0 means no buffer can hold it.
inline uint32_t GetMeshBufferBytes(uint32_t cElements, uint32_t cSharedElements, uint32_t cbElement)
{
    const uint64_t cb = (uint64_t)(cElements > cSharedElements ? cElements : cSharedElements) * cbElement;
    return cb <= c_cbMaxMeshBuffer ? (uint32_t)cb : 0;
}

//////////////////////////////////////////////////////////////////////////////
//
// Merging
//
//////////////////////////////////////////////////////////////////////////////

// Adds the second mesh to a copy of the first one, sharing the corners they have in common. False, with the results unusable, if
// the merged mesh would have more corners than an index can name: then the two have to stay apart.
template<class VertexType>
bool MergeMeshes(
    const TVector<VertexType>& vertices1, const TVector<uint16_t>& indices1,
    const TVector<VertexType>& vertices2, const TVector<uint16_t>& indices2,
    TVector<VertexType>& verticesMerged, TVector<uint16_t>& indicesMerged
) {
    if (!IsCornerCountAllowed(vertices1.GetCount()) || !IsCornerCountAllowed(vertices2.GetCount())) {
        return false;
    }

    verticesMerged = vertices1;
    indicesMerged  = indices1;

    const int count2 = vertices2.GetCount();
    TVector<uint16_t> indexMap(count2, count2);

    for (int index2 = 0; index2 < count2; index2++) {
        const int count = verticesMerged.GetCount();
        int index = 0;
        while (index < count && !(vertices2[index2] == verticesMerged[index])) {
            index++;
        }
        if (index == count) {
            if (!IsCornerCountAllowed(count + 1)) {
                return false;
            }
            verticesMerged.PushEnd(vertices2[index2]);
        }
        indexMap.Set(index2, (uint16_t)index);
    }

    for (int index2 = 0; index2 < indices2.GetCount(); index2++) {
        indicesMerged.PushEnd(indexMap[indices2[index2]]);
    }

    return true;
}

// Merges the meshes of a group from first to last. combine(a, b) gives the merged mesh, or NULL if the two have to stay apart:
// then a is finished, and merging goes on from b. The order is kept.
template<class MeshRef, class CombineFunction>
std::vector<MeshRef> MergeMeshList(const std::vector<MeshRef>& meshes, CombineFunction combine)
{
    std::vector<MeshRef> merged;
    for (const MeshRef& mesh : meshes) {
        if (!merged.empty()) {
            MeshRef both = combine(merged.back(), mesh);
            if (both != NULL) {
                merged.back() = both;
                continue;
            }
        }
        merged.push_back(mesh);
    }
    return merged;
}

//////////////////////////////////////////////////////////////////////////////
//
// MeshModelScope: which model the meshes made while it lives belong to, so a message about one can name it.
//
// With bLogCounts, it writes the model's triangle and corner counts to the log at its end: always in a debug build, and in the
// game's normal build when the setting Debug.Mdl is on.
//
//////////////////////////////////////////////////////////////////////////////

class MeshModelScope {
private:
    static MeshModelScope* s_pscope;

    MeshModelScope* m_pscopeOuter;
    ZString         m_strModel;
    bool            m_bLogCounts;
    uint32_t        m_cMeshes;
    uint32_t        m_cTriangles;
    uint32_t        m_cCorners;

    MeshModelScope(const MeshModelScope&);
    void operator=(const MeshModelScope&);

public:
    MeshModelScope(const ZString& strModel, bool bLogCounts);
    ~MeshModelScope();

    // The current model's name, or "" if no model is being loaded.
    static ZString GetModelName();

    static void CountMesh(uint32_t cCorners, uint32_t cIndices);
};

// Logs that a mesh of the current model can't be drawn, and why.
void LogRefusedMesh(const char* szWhy);

// Logs that a mesh of the current model has more corners than an index can name.
void LogTooManyCorners(uint32_t cCorners);

#endif
