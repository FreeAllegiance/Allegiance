// What a call log says (src/engine/DeviceLogReport.cpp): the combinations of settings, and whether two frames drew the same.
#include <DeviceLogReport.h>
#include <LoggingDevice9.h>
#include "fakedevice9.h"
#include "doctest/doctest.h"

#include <sstream>

namespace {
    class TextLog : public DeviceLogOutput {
    public:
        std::string str;
        void Write(const std::string& strLine) { str += strLine + "\n"; }
    };

    const float c_corners[] = { 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0 };

    // Logs a few frames of a screen that stands still. Another run may show it from another frame on, with other names.
    std::string LogScreen(int cFramesBefore, DWORD zenable = 1, DWORD color = 0xFF102030, float corner = 0, unsigned int every = 1)
    {
        std::shared_ptr<TextLog> poutput = std::make_shared<TextLog>();
        FakeDevice9 fake;
        DeviceLog log(poutput, every);
        IDirect3DDevice9* pdevice = log.Wrap(&fake, FakeDevice9::GetParameters());
        std::vector<IDirect3DTexture9*> textures;
        for (int i = 0; i <= cFramesBefore; ++i) {      // more pictures were made before, so the numbers in names differ
            IDirect3DTexture9* p = nullptr;
            pdevice->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &p, nullptr);
            textures.push_back(p);
        }
        IDirect3DVertexBuffer9* pring = nullptr;
        pdevice->CreateVertexBuffer(10 * sizeof(c_corners), D3DUSAGE_DYNAMIC, D3DFVF_XYZ, D3DPOOL_DEFAULT, &pring, nullptr);
        pdevice->SetFVF(D3DFVF_XYZ);
        for (int frame = 0; frame < cFramesBefore + 3; ++frame) {
            pdevice->SetRenderState(D3DRS_ZENABLE, frame < cFramesBefore ? 0 : zenable);
            pdevice->Clear(0, nullptr, D3DCLEAR_TARGET, frame < cFramesBefore ? 0xFFFFFFFF : color, 1.0f, 0);
            const UINT place = frame % 10;
            float* pdata = nullptr;
            pring->Lock(place * sizeof(c_corners), sizeof(c_corners), (void**)&pdata, D3DLOCK_NOOVERWRITE);
            memcpy(pdata, c_corners, sizeof(c_corners));
            pdata[0] = corner;
            pring->Unlock();
            pdevice->SetTexture(0, textures.back());
            pdevice->SetStreamSource(0, pring, 0, 12);
            pdevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, place * 4, 2);
            pdevice->SetTexture(0, nullptr);
            pdevice->DrawPrimitiveUP(D3DPT_LINELIST, 2, c_corners, 12);
            pdevice->Present(nullptr, nullptr, nullptr, nullptr);
        }
        for (IDirect3DTexture9* p : textures)
            p->Release();
        pring->Release();
        pdevice->Release();
        return poutput->str;
    }

    DeviceLogComparison CompareFrames(const std::string& strA, const std::string& strB)
    {
        std::istringstream a(strA), b(strB);
        return CompareDeviceLogFrames(a, b);
    }

    DeviceLogComparison Compare(const std::string& strA, const std::string& strB)
    {
        std::istringstream a(strA), b(strB);
        return CompareDeviceLogs(a, b);
    }

    std::string Summarize(const std::string& str)
    {
        std::istringstream log(str);
        return SummarizeDeviceLog(log);
    }

    bool Contains(const std::string& str, const char* szPart) { return str.find(szPart) != std::string::npos; }
}

TEST_SUITE("Call log: comparing")
{
    TEST_CASE("two runs with the same calls are the same line by line")
    {
        CHECK(Compare(LogScreen(2), LogScreen(2)).bSame);
        const DeviceLogComparison result = Compare(LogScreen(2), LogScreen(2, 1, 0xFF102031));
        CHECK_FALSE(result.bSame);
        CHECK(Contains(result.strReport, "(frame 2, every call)"));
        CHECK(Contains(result.strReport, "0xff102030"));
        CHECK(Contains(result.strReport, "0xff102031"));
        CHECK_FALSE(Compare(LogScreen(2), LogScreen(2) + "more\n").bSame);
        CHECK_FALSE(Compare("", "").bSame);
    }

    TEST_CASE("a still screen is the same though it came later, with other names and places")
    {
        const std::string strA = LogScreen(2), strB = LogScreen(9);
        CHECK_FALSE(Compare(strA, strB).bSame);
        const DeviceLogComparison result = CompareFrames(strA, strB);
        CHECK(result.bSame);
        CHECK(Contains(result.strReport, "SAME: frame 4 of A drew the same as frame 11 of B"));
        CHECK(Contains(result.strReport, "The last 3 whole frames of A are the same"));
        CHECK(CompareFrames(strA, LogScreen(10, 1, 0xFF102030, 0, 4)).bSame);    // one frame in four: 12 is logged, and still
    }

    TEST_CASE("one other setting, color or corner is found and named")
    {
        const std::string strA = LogScreen(2);
        DeviceLogComparison result = CompareFrames(strA, LogScreen(9, 2));
        CHECK_FALSE(result.bSame);
        CHECK(Contains(result.strReport, "  states: A has "));
        result = CompareFrames(strA, LogScreen(9, 1, 0xFF102031));
        CHECK_FALSE(result.bSame);
        CHECK(Contains(result.strReport, "0xff102031"));
        result = CompareFrames(strA, LogScreen(9, 1, 0xFF102030, 0.001f));
        CHECK_FALSE(result.bSame);
        CHECK(Contains(result.strReport, "  stream0: A has "));
    }

    TEST_CASE("what is no log, or has no whole frame, is never the same")
    {
        CHECK_FALSE(CompareFrames("", "").bSame);
        CHECK_FALSE(CompareFrames("hello\n", "hello\n").bSame);
        const std::string strStart = "# Direct3D 9 call log, format 1, every call of 1 frame in 1\nframe 0, every call\ndevice1.Clear() -> S_OK\n";
        CHECK_FALSE(CompareFrames(strStart, strStart).bSame);
    }
}

TEST_SUITE("Call log: combinations")
{
    TEST_CASE("each combination is counted once, with its shape, formats and smoothing")
    {
        const std::string str = Summarize(LogScreen(2));
        CAPTURE(str);
        // a triangle strip with a picture and lines without one, each with ZENABLE off and on
        CHECK(Contains(str, "4 combinations of settings, 4 without the sampler settings"));
        CHECK(Contains(str, "Combinations by shape: line 2, triangle 2\n"));
        CHECK(Contains(str, "Combinations by formats drawn to: X8R8G8B8 with depth D24X8 4\n"));
        CHECK(Contains(str, "Combinations by smoothing: level 4 4\n"));
        CHECK(Contains(str, "Draws in the 5 frames logged call by call, 10: LINELIST 5, TRIANGLESTRIP 5\n"));
        CHECK(Contains(str, "1. shape=triangle target=X8R8G8B8 depth=D24X8 smoothing=4 stride=12 pictures=0 lights=0\n"));
        CHECK(Contains(str, "ZENABLE=0x"));
        CHECK_FALSE(Contains(str, "WARNING"));
    }

    TEST_CASE("sampler settings are apart, and constants make no combination")
    {
        std::shared_ptr<TextLog> poutput = std::make_shared<TextLog>();
        FakeDevice9 fake;
        DeviceLog log(poutput, 1);
        IDirect3DDevice9* pdevice = log.Wrap(&fake, FakeDevice9::GetParameters());
        for (DWORD i = 1; i <= 2; ++i) {
            pdevice->SetSamplerState(0, D3DSAMP_MAGFILTER, i);
            for (DWORD factor = 0; factor < 3; ++factor) {
                pdevice->SetRenderState(D3DRS_TEXTUREFACTOR, factor);
                pdevice->DrawPrimitiveUP(D3DPT_POINTLIST, 4, c_corners, 12);
            }
        }
        pdevice->Release();
        const std::string str = Summarize(poutput->str);
        CHECK(Contains(str, "2 combinations of settings, 1 without the sampler settings"));
        CHECK(Contains(str, "sampler0.MAGFILTER=0x2"));
    }

    TEST_CASE("it warns when the log can't be complete")
    {
        std::shared_ptr<TextLog> poutput = std::make_shared<TextLog>();
        FakeDevice9 fake;
        DeviceLog log(poutput, 1);
        IDirect3DDevice9* pdevice = log.Wrap(&fake, FakeDevice9::GetParameters());
        IDirect3DStateBlock9* pblock = nullptr;
        pdevice->CreateStateBlock(D3DSBT_ALL, &pblock);
        pblock->Release();
        pdevice->Release();
        CHECK(Contains(Summarize(poutput->str), "WARNING, the log is not complete: device.CreateStateBlock"));
        CHECK(Summarize("hello\n") == "This is not a log of -d3dlog.\n");
    }
}
