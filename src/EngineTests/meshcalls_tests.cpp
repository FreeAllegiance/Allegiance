// The Direct3D calls the engine makes to store and draw meshes and one-frame vertices, against a log of the same work done by the
// code before it moved into BackendDX9 (logs/meshcalls-*.txt, recorded at e6279ed3). A pretend device takes the calls.
//
// If a change here is meant to change the calls: the test leaves what it saw in logs\meshcalls-*-now.txt beside the program.
// EngineTests.exe -logcompare shows the first difference. Look at every one before copying the new log over the old.
#include <D3DDevice9.h>
#include <VBIBManager.h>
#include <VRAMManager.h>
#include <VertexGenerator.h>
#include <UIVertexDefn.h>
#include <geometry.h>
#include "calllog.h"
#include "enginedevice.h"
#include "fakedevice9.h"
#include "doctest/doctest.h"

#include <memory>
#include <string>
#include <vector>

namespace {
    typedef CVBIBManager::SVBIBHandle Handle;

    // The engine with a pretend device, and a log of the calls that reach it
    class Work {
    public:
        std::shared_ptr<MemoryLog>  poutput = std::make_shared<MemoryLog>();
        FakeDevice9                 fake;
        DeviceLog                   log;
        IDirect3DDevice9*           pdevice;

        Work(bool bHardware) : log(poutput, 1)
        {
            pdevice = log.Wrap(&fake, FakeDevice9::GetParameters());
            UseEngineDevice(pdevice, bHardware);
            CVBIBManager::Get()->Shutdown();        // whatever another test left
            CVRAMManager::Get()->Initialise();
            CVBIBManager::Get()->Initialise();
        }
        ~Work()
        {
            CVBIBManager::Get()->Shutdown();
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
        }

        void Say(const std::string& str) { poutput->Write("-- " + str); }

        void Say(const char* szWhat, bool bDone, const Handle& handle)
        {
            Say(std::string(szWhat) + (bDone ? ": yes" : ": no") + ", first " + std::to_string(handle.dwFirstElementOffset) +
                ", count " + std::to_string(handle.dwNumElements) + ", format " + std::to_string(bDone ? handle.dwBufferFormat : 0));
        }

        // As Device3D::DrawTriangles draws a mesh
        void DrawMesh(const Handle& hVB, const Handle& hIB)
        {
            CD3DDevice9* pdev = CD3DDevice9::Get();
            CHECK(CVBIBManager::Get()->SetVertexAndIndexStreams(&hVB, &hIB) == S_OK);
            CHECK(pdev->SetFVF(hVB.dwBufferFormat) == S_OK);
            CHECK(pdev->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, hVB.dwNumElements, hIB.dwFirstElementOffset / 2, hIB.dwNumElements / 3) == S_OK);
        }

        // As the text, the buttons and the fills draw theirs
        void DrawFrameVertices(CVertexGenerator::EPredefinedDynamicBufferType which, D3DPRIMITIVETYPE type, UINT primitives)
        {
            const Handle* phandle = CVertexGenerator::Get()->GetPredefinedDynamicBuffer(which);
            CHECK(CVBIBManager::Get()->SetVertexStream(phandle) == S_OK);
            CHECK(CD3DDevice9::Get()->SetFVF(phandle->dwBufferFormat) == S_OK);
            CHECK(CD3DDevice9::Get()->DrawPrimitive(type, phandle->dwFirstElementOffset, primitives) == S_OK);
        }

        template<class T>
        bool Fill(CVertexGenerator::EPredefinedDynamicBufferType which, DWORD count, float start)
        {
            Handle* phandle = CVertexGenerator::Get()->GetPredefinedDynamicBuffer(which);
            T* p = nullptr;
            const bool bLocked = CVBIBManager::Get()->LockDynamicVertexBuffer(phandle, count, (void**)&p);
            Say("one-frame vertices", bLocked, *phandle);
            if (!bLocked)
                return false;
            float* pf = (float*)p;
            for (size_t i = 0; i < count * sizeof(T) / 4; ++i)
                pf[i] = start + (float)i;
            CHECK(CVBIBManager::Get()->UnlockDynamicVertexBuffer(phandle));
            return true;
        }
    };

    std::vector<MeshIndex> Indices(int count, int corners)
    {
        std::vector<MeshIndex> indices(count);
        for (int i = 0; i < count; ++i)
            indices[i] = (MeshIndex)((i * 7 + i / 3) % corners);
        return indices;
    }

    std::vector<D3DVertex> Points(int count, float start = 0)
    {
        std::vector<D3DVertex> points;
        for (int i = 0; i < count; ++i)
            points.push_back(D3DVertex(start + i, 1.5f, -2.0f * i, 0, 0.6f, 0.8f, i / 16.0f, 0.25f));
        return points;
    }

    struct Mesh {
        Handle  hVB, hIB;
        bool    bStored;

        Mesh(Work& work, int corners, int indices, float start = 0)
        {
            std::vector<D3DVertex> points = Points(corners, start);
            std::vector<MeshIndex> order = Indices(indices, corners ? corners : 1);
            bStored = CVBIBManager::Get()->AddVerticesToBuffer(&hVB, (BYTE*)points.data(), corners, sizeof(D3DVertex), D3DFVF_VERTEX);
            work.Say("vertices", bStored, hVB);
            if (bStored) {
                bStored = CVBIBManager::Get()->AddIndicesToBuffer(&hIB, (BYTE*)order.data(), indices, D3DFMT_INDEX16);
                work.Say("indices", bStored, hIB);
            }
        }
    };

    void StoreAndDrawMeshes(Work& work)
    {
        work.Say("meshes that share a buffer");
        Mesh a(work, 5, 12), b(work, 100, 300, 9), empty(work, 0, 0);
        work.DrawMesh(a.hVB, a.hIB);
        work.DrawMesh(b.hVB, b.hIB);
        work.DrawMesh(a.hVB, a.hIB);

        work.Say("the kinds the engine converts first");
        std::vector<Vertex> plain;
        std::vector<VertexL> lit;
        for (int i = 0; i < 40; ++i) {
            plain.push_back(Vertex(1.0f * i, 2, 3, 0, 1, 0, i / 8.0f, 0.5f));
            lit.push_back(VertexL(1.0f * i, 2, 3, i / 40.0f, 0.5f, 1, 0.75f, i / 8.0f, 0.5f));
        }
        std::vector<MeshIndex> order = Indices(60, 40);
        Handle hPlain, hPlainOrder, hLit, hLitOrder;
        work.Say("plain", CVBIBManager::Get()->AddLegacyVerticesToBuffer(&hPlain, (BYTE*)plain.data(), 40, sizeof(Vertex), D3DFVF_VERTEX), hPlain);
        work.Say("order", CVBIBManager::Get()->AddIndicesToBuffer(&hPlainOrder, (BYTE*)order.data(), 60, D3DFMT_INDEX16), hPlainOrder);
        work.Say("lit", CVBIBManager::Get()->AddLegacyLitVerticesToBuffer(&hLit, (BYTE*)lit.data(), 40, sizeof(VertexL), D3DFVF_LVERTEX), hLit);
        work.Say("order", CVBIBManager::Get()->AddIndicesToBuffer(&hLitOrder, (BYTE*)order.data(), 60, D3DFMT_INDEX16), hLitOrder);
        work.DrawMesh(hPlain, hPlainOrder);
        work.DrawMesh(hLit, hLitOrder);

        work.Say("as a model file makes them");
        std::vector<D3DVertex> points = Points(24);
        TRef<Geo> pgeo = Geo::CreateMesh(points.data(), 24, order.data(), 36, nullptr);
        TRef<Geo> pgeoPlain = Geo::CreateMesh(plain.data(), 40, order.data(), 60, nullptr);
        TRef<Geo> pgeoLit = Geo::CreateMesh(TVector<VertexL>(40, lit.data(), false), TVector<MeshIndex>(60, order.data(), false));

        work.Say("too big for what is left, then too big for any shared buffer");
        Mesh most(work, 30000, 30000), rest(work, 40000, 40000), whole(work, 65536, 90000), little(work, 5, 12);
        work.DrawMesh(rest.hVB, rest.hIB);
        work.DrawMesh(whole.hVB, whole.hIB);

        work.Say("too many corners");
        Mesh tooMany(work, 65537, 3);
        CHECK_FALSE(tooMany.bStored);
    }

    void DrawOneFrameVertices(Work& work)
    {
        CVertexGenerator* pgenerator = CVertexGenerator::Get();
        pgenerator->Initialise();
        CVRAMManager* ptextures = CVRAMManager::Get();
        const TEXHANDLE htexture = ptextures->AllocateHandle();
        REQUIRE(ptextures->CreateTexture(htexture, D3DFMT_X8R8G8B8, 64, 32, false) == S_OK);

        work.Say("fills and pictures");
        for (int i = 0; i < 3; ++i) {
            pgenerator->GenerateFillVertices(WinRect(i, 2, 30, 40), true, Color(0.5f, 0.25f, 1.0f));
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UIFillVB, D3DPT_TRIANGLESTRIP, 2);
            pgenerator->GenerateFillVerticesD3DColor(WinRect(i, 2, 30, 40), i != 1, 0x80102030);
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UIFillVB, D3DPT_TRIANGLESTRIP, 2);
            pgenerator->GenerateUITexturedVertices(htexture, WinRect(0, i, 50, 40), i != 1);
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UITexVB, D3DPT_TRIANGLESTRIP, 2);
        }

        work.Say("around the end of the buffers");
        for (int i = 0; i < 5; ++i) {
            work.Fill<UIVERTEX>(CVertexGenerator::ePDBT_UITexVB, 1500, 1.0f * i);
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UITexVB, D3DPT_TRIANGLELIST, 500);
            work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 6000, 2.0f * i);
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UIFontVB, D3DPT_TRIANGLELIST, 2000);
            work.Fill<UIFONTVERTEX2>(CVertexGenerator::ePDBT_UIFont2VB, 4095, 3.0f * i);
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UIFont2VB, D3DPT_TRIANGLELIST, 1365);
            work.Fill<UIVERTEX>(CVertexGenerator::ePDBT_D3DVB, 100, 4.0f * i);
            work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_D3DLitVB, 4096, 5.0f * i);
        }

        work.Say("the screen changes size: the buffers go and come back");
        for (int i = 0; i < 2; ++i) {
            CVBIBManager::Get()->EvictDefaultPoolResources();
            work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 6, 1);
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UIFontVB, D3DPT_TRIANGLELIST, 2);
            pgenerator->GenerateFillVertices(WinRect(0, 0, 8, 8), true, Color(1, 1, 1));
            work.DrawFrameVertices(CVertexGenerator::ePDBT_UIFillVB, D3DPT_TRIANGLESTRIP, 2);
            work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 6, 1);
        }
        CVBIBManager::Get()->EvictDefaultPoolResources();
        CVBIBManager::Get()->EvictDefaultPoolResources();

        work.Say("a lock that fails");
        work.fake.m_calls.failures["Lock"] = D3DERR_INVALIDCALL;
        work.Fill<UIVERTEX>(CVertexGenerator::ePDBT_UITexVB, 4, 0);
        work.fake.m_calls.failures.clear();
        work.Fill<UIVERTEX>(CVertexGenerator::ePDBT_UITexVB, 4, 0);
        ptextures->ReleaseHandle(htexture);
    }

    void FailToStoreMeshes(Work& work)
    {
        work.Say("Direct3D refuses");
        for (const char* szCall : { "CreateVertexBuffer", "CreateIndexBuffer", "Lock" }) {
            work.fake.m_calls.failures[szCall] = E_OUTOFMEMORY;
            Mesh refused(work, 60000, 60000);
            CHECK_FALSE(refused.bStored);
            work.fake.m_calls.failures.clear();
            Mesh stored(work, 60000, 60000);
            CHECK(stored.bStored);
        }

        work.Say("every buffer in use");
        int cStored = 0;
        while (cStored < 300 && Mesh(work, 3, 65535 + 3 * cStored).bStored)
            ++cStored;
        CHECK(cStored < 300);
        Handle hdynamic;
        work.Say("one-frame vertices", CVBIBManager::Get()->AllocateDynamicVertexBuffer(&hdynamic, 64, sizeof(UIVERTEX), D3DFVF_UIVERTEX), hdynamic);
        void* p = nullptr;
        CHECK_FALSE(CVBIBManager::Get()->LockDynamicVertexBuffer(&hdynamic, 4, &p));
        Mesh fits(work, 5, 12);
        work.DrawMesh(fits.hVB, fits.hIB);
    }
}

TEST_SUITE_BEGIN("Mesh and one-frame vertex calls");

TEST_CASE("the calls are those of the code before it moved, with a card that transforms the corners")
{
    std::shared_ptr<MemoryLog> poutput;
    {
        Work work(true);
        poutput = work.poutput;
        StoreAndDrawMeshes(work);
        DrawOneFrameVertices(work);
        FailToStoreMeshes(work);
        work.Say("the end");
    }
    CheckAgainstLog("meshcalls-hardware", poutput->lines);
}

TEST_CASE("the calls are those of the code before it moved, with a card that leaves the corners to the processor")
{
    std::shared_ptr<MemoryLog> poutput;
    {
        Work work(false);
        poutput = work.poutput;
        DrawOneFrameVertices(work);
        StoreAndDrawMeshes(work);
        FailToStoreMeshes(work);
        work.Say("the end");
    }
    CheckAgainstLog("meshcalls-software", poutput->lines);
}

TEST_CASE("one-frame vertices: while the device can't make them there are none, and later they come by themselves")
{
    for (const bool bHardware : { true, false }) {
        CAPTURE(bHardware);
        Work work(bHardware);
        CVertexGenerator::Get()->Initialise();
        const auto refuse = [&](bool bRefuse) {
            work.fake.m_calls.failures.clear();
            if (bRefuse)
                work.fake.m_calls.failures["CreateVertexBuffer"] = D3DERR_DEVICELOST;
        };

        // After a reset that failed, and another try
        for (int i = 0; i < 2; ++i) {
            CVBIBManager::Get()->EvictDefaultPoolResources();
            refuse(true);
            CHECK_FALSE(work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 3, 1));
            CHECK_FALSE(work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 3, 1));
            CHECK_FALSE(CVertexGenerator::Get()->GenerateFillVertices(WinRect(0, 0, 8, 8), true, Color(1, 1, 1)));
        }
        refuse(false);
        CHECK(CVertexGenerator::Get()->GenerateFillVertices(WinRect(0, 0, 8, 8), true, Color(1, 1, 1)));
        CHECK(work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 3, 1));

        // From the start
        CVBIBManager::Get()->Shutdown();
        refuse(true);
        CVBIBManager::Get()->Initialise();
        CVertexGenerator::Get()->Initialise();
        CHECK_FALSE(work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 3, 1));
        refuse(false);
        CHECK(work.Fill<UIFONTVERTEX>(CVertexGenerator::ePDBT_UIFontVB, 3, 1));
    }
}

TEST_SUITE_END();
