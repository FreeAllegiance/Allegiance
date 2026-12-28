// The size and limit rules for meshes (src/engine/MeshLimits.h), and what the engine does with a mesh that breaks one.
#include <geometry.h>
#include <MeshLimits.h>
#include "doctest/doctest.h"

#include <string>
#include <vector>

static const uint32_t c_cShared = 65536;   // a shared buffer's corners or indices, with hardware vertex processing

// Collects what the engine logs, for as long as this lives
class LogCatcher : public ILogger
{
public:
  LogCatcher() : m_ploggerBefore(g_pDebugLogger) { g_pDebugLogger = this; }
  ~LogCatcher()                                  { g_pDebugLogger = m_ploggerBefore; }
  void Log(std::string line) override            { m_text += line; }

  bool Has(const char* sz) const                 { return m_text.find(sz) != std::string::npos; }
  std::string m_text;

private:
  ILogger* m_ploggerBefore;
};

// The way CVBIBManager fills its buffers of one kind: the first with room, or else a new one
struct Buffers
{
  struct Buffer { uint32_t cbUsed, cbSize; };
  std::vector<Buffer> m_buffers;
  uint32_t            m_cbElement;

  explicit Buffers(uint32_t cbElement) : m_cbElement(cbElement) {}

  // The buffer it went into, or -1 if it is refused
  int Add(uint32_t cElements)
  {
    size_t i = 0;
    while (i < m_buffers.size() && !FitsInMeshBuffer(m_buffers[i].cbUsed, m_buffers[i].cbSize, cElements, m_cbElement))
      i++;
    if (i == m_buffers.size())
    {
      const uint32_t cb = GetMeshBufferBytes(cElements, c_cShared, m_cbElement);
      if (!CanAddMeshBuffer((uint32_t)m_buffers.size()) || cb == 0)
        return -1;
      m_buffers.push_back({ 0, cb });
    }
    m_buffers[i].cbUsed += cElements * m_cbElement;
    CHECK(m_buffers[i].cbUsed <= m_buffers[i].cbSize);   // nothing is written past the end
    return (int)i;
  }
};

// cCorners corners that all differ, from the number first on, and one triangle on the last three
static void MakeMesh(int first, int cCorners, TVector<Vertex>& vertices, TVector<WORD>& indices)
{
  vertices.SetCount(cCorners);
  for (int i = 0; i < cCorners; i++)
    vertices.Set(i, Vertex((float)(first + i), 0, 0, 0, 0, 1, 0, 0));
  indices.SetCount(3);
  for (int i = 0; i < 3; i++)
    indices.Set(i, (WORD)(cCorners - 3 + i));
}

TEST_SUITE("Mesh limits")
{
  TEST_CASE("21,845 triangles fit a shared index buffer; 21,846 get their own, sized to fit")
  {
    CHECK(GetMeshBufferBytes(21845 * 3, c_cShared, 2) == 131072);
    CHECK(GetMeshBufferBytes(21846 * 3, c_cShared, 2) == 21846 * 3 * 2);
    CHECK(GetMeshBufferBytes(65536 * 3, c_cShared, 2) == 65536 * 3 * 2);
    CHECK(GetMeshBufferBytes(65537 * 3, c_cShared, 2) == 65537 * 3 * 2);
  }

  TEST_CASE("up to 65,536 corners are allowed, 65,537 are not")
  {
    CHECK(IsCornerCountAllowed(21845));
    CHECK(IsCornerCountAllowed(21846));
    CHECK(IsCornerCountAllowed(65536));
    CHECK_FALSE(IsCornerCountAllowed(65537));
    CHECK(GetMeshBufferBytes(65536, c_cShared, 32) == 65536 * 32);
  }

  TEST_CASE("without hardware vertex processing a shared buffer is half the size, and a bigger mesh still fits its own")
  {
    CHECK(GetMeshBufferBytes(32768, 32768, 32) == 32768 * 32);
    CHECK(GetMeshBufferBytes(32769, 32768, 32) == 32769 * 32);
    CHECK(GetMeshBufferBytes(65536, 32768, 32) == 65536 * 32);
  }

  TEST_CASE("nothing is written past a buffer's end, and small meshes share as before")
  {
    Buffers indices(2);
    CHECK(indices.Add(300) == 0);
    CHECK(indices.Add(21845 * 3) == 1);
    CHECK(indices.Add(21846 * 3) == 2);
    CHECK(indices.Add(65537 * 3) == 3);
    CHECK(indices.Add(300) == 0);       // big meshes don't move the small ones
    CHECK(indices.Add(1) == 0);

    Buffers corners(32);
    CHECK(corners.Add(1) == 0);
    CHECK(corners.Add(65536) == 1);
    CHECK(corners.Add(65535) == 0);     // exactly fills it
    CHECK(corners.Add(1) == 2);
  }

  TEST_CASE("the 256th buffer is allowed, a 257th is refused")
  {
    CHECK(CanAddMeshBuffer(255));
    CHECK_FALSE(CanAddMeshBuffer(256));

    Buffers indices(2);
    for (int i = 0; i < 256; i++)
      CHECK(indices.Add(65536) == i);
    CHECK(indices.Add(65536) == -1);
  }

  TEST_CASE("sizes too big for 32 bits are refused, not wrapped around")
  {
    CHECK(GetMeshBufferBytes(0x80000001u, c_cShared, 2) == 0);
    CHECK(GetMeshBufferBytes(0xFFFFFFFFu, c_cShared, 4) == 0);
    CHECK_FALSE(FitsInMeshBuffer(131072, 131072, 0x80000000u, 2));
  }
}

TEST_SUITE("Merged meshes")
{
  TEST_CASE("two meshes share the corners they have in common")
  {
    TVector<Vertex> v1, v2, v;
    TVector<WORD>   i1, i2, i;
    MakeMesh(0, 3, v1, i1);
    MakeMesh(2, 3, v2, i2);       // its first corner is the other's last one
    REQUIRE(MergeMeshes(v1, i1, v2, i2, v, i));
    CHECK(v.GetCount() == 5);
    REQUIRE(i.GetCount() == 6);
    const WORD expected[] = { 0, 1, 2, 2, 3, 4 };
    for (int n = 0; n < 6; n++)
      CHECK(i[n] == expected[n]);
  }

  TEST_CASE("a merged group may reach 65,536 corners, and its last corner is still the right one")
  {
    TVector<Vertex> v1, v2, v;
    TVector<WORD>   i1, i2, i;
    MakeMesh(0, 65533, v1, i1);
    MakeMesh(65533, 3, v2, i2);
    REQUIRE(MergeMeshes(v1, i1, v2, i2, v, i));
    CHECK(v.GetCount() == 65536);
    CHECK(i[5] == 65535);
    CHECK(v[i[5]].x == 65535.0f);
  }

  TEST_CASE("with 65,537 corners together, they don't merge")
  {
    TVector<Vertex> v1, v2, v;
    TVector<WORD>   i1, i2, i;
    MakeMesh(0, 65533, v1, i1);
    MakeMesh(65533, 4, v2, i2);
    CHECK_FALSE(MergeMeshes(v1, i1, v2, i2, v, i));
  }

  TEST_CASE("a group merges what fits, keeps the rest apart, and keeps the order")
  {
    auto combine = [](int a, int b) { return a + b <= 65536 ? a + b : 0; };
    CHECK(MergeMeshList(std::vector<int>{ 100, 200, 300 }, combine) == std::vector<int>{ 600 });
    CHECK(MergeMeshList(std::vector<int>{ 40000, 30000, 20000, 60000 }, combine) == std::vector<int>{ 40000, 50000, 60000 });
    CHECK(MergeMeshList(std::vector<int>{ 65536, 1 }, combine) == std::vector<int>{ 65536, 1 });
    CHECK(MergeMeshList(std::vector<int>{}, combine).empty());
  }
}

// These stop before Direct3D is needed: the corner count is checked first
TEST_SUITE("Refused meshes")
{
  TEST_CASE("a mesh with 65,537 corners is refused with a message naming the model, and the game goes on")
  {
    TVector<Vertex> vertices;
    TVector<WORD>   indices;
    MakeMesh(0, 65537, vertices, indices);

    LogCatcher log;
    TRef<Geo> pgeo;
    {
      MeshModelScope scope("bigship", false);
      pgeo = Geo::CreateMesh(vertices, indices);
    }
    CHECK(log.Has("bigship"));
    CHECK(log.Has("65537"));
    REQUIRE(pgeo != NULL);
    CHECK(pgeo->GetTriangleCount() == 1);
    CHECK(pgeo->GetRadius(Matrix::GetIdentity()) == 65536.0f);   // the game still knows its size
    pgeo->Render(NULL);                                          // draws nothing, and never touches the NULL
  }

  TEST_CASE("a group of meshes that can't merge keeps them all")
  {
    TVector<Vertex> vertices;
    TVector<WORD>   indices;
    MakeMesh(0, 65537, vertices, indices);

    LogCatcher log;
    TRef<Geo> pgroup = GroupGeo::Create(Geo::CreateMesh(vertices, indices), Geo::CreateMesh(vertices, indices));
    CHECK_FALSE(pgroup->DoFold());
    CHECK(pgroup->GetTriangleCount() == 2);
  }

  TEST_CASE("an inner model's name gives way to the outer one's when it is done")
  {
    MeshModelScope outer("outer", false);
    {
      MeshModelScope inner("inner", false);
      CHECK(MeshModelScope::GetModelName() == ZString("inner"));
    }
    CHECK(MeshModelScope::GetModelName() == ZString("outer"));
  }
}
