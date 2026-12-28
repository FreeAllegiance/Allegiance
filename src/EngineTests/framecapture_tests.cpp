// Saving the picture in the back buffer (src/engine/FrameCapture.cpp), as the launch option -d3dpictures and -localtest do.
#include <FrameCapture.h>
#include "fakedevice9.h"
#include "doctest/doctest.h"

#include <stdio.h>

namespace {
    std::string GetTempFile()
    {
        char szFolder[MAX_PATH], szFile[MAX_PATH];
        REQUIRE(GetTempPathA(MAX_PATH, szFolder) != 0);
        REQUIRE(GetTempFileNameA(szFolder, "d3d", 0, szFile) != 0);
        return szFile;
    }

    std::vector<BYTE> ReadFileBytes(const std::string& strFile)
    {
        std::vector<BYTE> bytes;
        FILE* pfile = nullptr;
        REQUIRE(fopen_s(&pfile, strFile.c_str(), "rb") == 0);
        for (int c = fgetc(pfile); c != EOF; c = fgetc(pfile))
            bytes.push_back((BYTE)c);
        fclose(pfile);
        return bytes;
    }
}

TEST_SUITE("Saving the picture")
{
    TEST_CASE("the file has the back buffer's pixels, from the top, without what is between the rows")
    {
        FakeDevice9 fake;
        FakeSurface9* pback = fake.m_pbackBuffer;
        for (UINT y = 0; y < 48; ++y) {
            for (UINT x = 0; x < 64; ++x)
                ((DWORD*)(pback->m_bits.data() + y * pback->m_pitch))[x] = y * 1000 + x;
        }
        const std::string strFile = GetTempFile();
        FrameCaptureResult result;
        CHECK(SaveBackBuffer(&fake, strFile.c_str(), result));
        CHECK(result.hr == S_OK);
        const std::vector<BYTE> bytes = ReadFileBytes(strFile);
        DeleteFileA(strFile.c_str());

        REQUIRE(bytes.size() == 54 + 64 * 48 * 4);
        CHECK(bytes[0] == 'B');
        CHECK(bytes[1] == 'M');
        BITMAPINFOHEADER info;
        memcpy(&info, bytes.data() + 14, sizeof(info));
        CHECK(info.biWidth == 64);
        CHECK(info.biHeight == -48);
        CHECK(info.biBitCount == 32);
        int cWrong = 0;
        for (UINT i = 0; i < 64 * 48; ++i) {
            DWORD pixel;
            memcpy(&pixel, bytes.data() + 54 + i * 4, 4);
            cWrong += pixel != i / 64 * 1000 + i % 64;
        }
        CHECK(cWrong == 0);
        CHECK(fake.m_refs == 1);        // it kept nothing
        for (const std::string& strCall : fake.m_calls.calls)
            CHECK(strCall.find("Present") == std::string::npos);
    }

    TEST_CASE("a failure names the call, and keeps nothing")
    {
        for (const char* szCall : { "GetBackBuffer", "GetDesc", "CreateRenderTarget", "StretchRect", "CreateOffscreenPlainSurface", "GetRenderTargetData" }) {
            FakeDevice9 fake;
            fake.m_calls.failures[szCall] = D3DERR_DEVICELOST;
            FrameCaptureResult result;
            CHECK_FALSE(SaveBackBuffer(&fake, "never written.bmp", result));
            CHECK(std::string(result.szCall) == szCall);
            CHECK(result.hr == D3DERR_DEVICELOST);
            CHECK(fake.m_refs == 1);
        }
        CHECK(GetFileAttributesA("never written.bmp") == INVALID_FILE_ATTRIBUTES);
    }
}
