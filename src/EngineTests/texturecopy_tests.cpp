// The copy in memory of a texture that will be read (TextureOptions::bKeepCopy): always the same as the texture, read without a call to
// Direct3D, and gone with the texture. A pretend device takes the calls.
#include <BackendDX9.h>
#include <BackendFake.h>
#include <D3DDevice9.h>
#include <PictureLoader.h>
#include <VRAMManager.h>
#include <base.h>
#include <shrinkbatch.h>
#include "enginedevice.h"
#include "fakedevice9.h"
#include "doctest/doctest.h"

#include <string>
#include <vector>

namespace {
    // The backend on a pretend device
    struct Pretend {
        FakeDevice9 fake;
        BackendDX9& backend = *BackendDX9::Get();

        Pretend()
        {
            fake.m_caps.MaxTextureWidth = fake.m_caps.MaxTextureHeight = 4096;
            UseEngineDevice(&fake, true);
        }
        ~Pretend() { UseEngineDevice(nullptr, false); }
    };

    TextureOptions KeepCopy()
    {
        TextureOptions options;
        options.bKeepCopy = true;
        return options;
    }

    // Writes to an area of a texture. T is a pixel
    template<class T = uint16_t>
    void Write(TextureBackend& backend, TextureHandle texture, const PixelRect* parea, int width, int height, uint32_t first)
    {
        void* p = nullptr;
        int pitch = 0;
        REQUIRE(backend.OpenTexture(texture, TextureAccess::Write, parea, p, pitch));
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x)
                ((T*)((BYTE*)p + y * pitch))[x] = (T)(first + y * 100 + x);
        }
        backend.CloseTexture(texture);
    }

    template<class T = uint16_t>
    std::vector<T> Take(const void* pbits, int pitch, int width, int height)
    {
        std::vector<T> result;
        for (int y = 0; y < height; ++y) {
            const T* prow = (const T*)((const BYTE*)pbits + y * pitch);
            result.insert(result.end(), prow, prow + width);
        }
        return result;
    }

    // From the copy
    template<class T = uint16_t>
    std::vector<T> Read(TextureBackend& backend, TextureHandle texture, int width, int height, const PixelRect* parea = nullptr)
    {
        void* p = nullptr;
        int pitch = 0;
        REQUIRE(backend.OpenTexture(texture, TextureAccess::Read, parea, p, pitch));
        const std::vector<T> result = Take<T>(p, pitch, width, height);
        backend.CloseTexture(texture);
        return result;
    }

    // From Direct3D
    template<class T = uint16_t>
    std::vector<T> ReadTexture(BackendDX9& backend, TextureHandle texture, int width, int height)
    {
        D3DLOCKED_RECT locked;
        REQUIRE(backend.Lock(texture, nullptr, D3DLOCK_READONLY, locked) == D3D_OK);
        const std::vector<T> result = Take<T>(locked.pBits, locked.Pitch, width, height);
        backend.Unlock(texture);
        return result;
    }
}

TEST_SUITE("Textures with a copy")
{
    TEST_CASE("the copy follows every write, and reading it asks nothing of Direct3D")
    {
        Pretend pretend;
        BackendDX9& backend = pretend.backend;
        TextureHandle texture;
        REQUIRE(backend.CreateTexture(7, 5, TextureFormat::X8R8G8B8, KeepCopy(), texture));
        Write<uint32_t>(backend, texture, nullptr, 7, 5, 1000);
        CHECK(Read<uint32_t>(backend, texture, 7, 5) == ReadTexture<uint32_t>(backend, texture, 7, 5));

        const PixelRect part = { 2, 1, 6, 4 };
        Write<uint32_t>(backend, texture, &part, 4, 3, 5000);
        const std::vector<uint32_t> now = ReadTexture<uint32_t>(backend, texture, 7, 5);
        CHECK(now[0] == 1000);
        CHECK(now[1 * 7 + 2] == 5000);
        CHECK(now[3 * 7 + 5] == 5203);
        CHECK(now[3 * 7 + 6] == 1306);

        const size_t cCalls = pretend.fake.m_calls.calls.size();
        CHECK(Read<uint32_t>(backend, texture, 7, 5) == now);
        CHECK(Read<uint32_t>(backend, texture, 1, 1, &part) == std::vector<uint32_t>{ 5000 });
        CHECK(pretend.fake.m_calls.calls.size() == cCalls);
        backend.ReleaseTexture(texture);
    }

    TEST_CASE("the copy follows a picture that is put in whole, and one that is resized into it")
    {
        Pretend pretend;
        BackendDX9& backend = pretend.backend;
        std::vector<uint16_t> pixels(16 * 8);
        for (size_t i = 0; i < pixels.size(); ++i)
            pixels[i] = (uint16_t)(i * 517 + 3);
        const RawPicture raw = { D3DFMT_R5G6B5, 16, 8, 32, (const BYTE*)pixels.data() };
        Picture picture;
        REQUIRE(SUCCEEDED(LoadPicture(raw, PictureOptions(), picture)));

        TextureHandle large, smaller;
        REQUIRE(backend.CreateTexture(16, 8, TextureFormat::R5G6B5, KeepCopy(), large));
        REQUIRE(SUCCEEDED(backend.FillTexture(large, picture)));
        CHECK(Read(backend, large, 16, 8) == pixels);
        CHECK(ReadTexture(backend, large, 16, 8) == pixels);

        REQUIRE(backend.CreateTexture(8, 4, TextureFormat::R5G6B5, KeepCopy(), smaller));
        REQUIRE(SUCCEEDED(backend.ResizeTexture(large, false, smaller)));
        CHECK(Read(backend, smaller, 8, 4) == ReadTexture(backend, smaller, 8, 4));
        CHECK(Read(backend, smaller, 8, 4) != std::vector<uint16_t>(32));
        backend.ReleaseTexture(large);
        backend.ReleaseTexture(smaller);
    }

    TEST_CASE("the copy goes with its texture: the next one in the same place starts without")
    {
        Pretend pretend;
        BackendDX9& backend = pretend.backend;
        TextureHandle texture, next;
        REQUIRE(backend.CreateTexture(4, 4, TextureFormat::R5G6B5, KeepCopy(), texture));
        Write(backend, texture, nullptr, 4, 4, 9);
        backend.ReleaseTexture(texture);
        void* p = nullptr;
        int pitch = 0;
        CHECK_FALSE(backend.OpenTexture(texture, TextureAccess::Read, nullptr, p, pitch));

        REQUIRE(backend.CreateTexture(4, 4, TextureFormat::R5G6B5, TextureOptions(), next));
        CHECK(next == texture);
        const size_t cCalls = pretend.fake.m_calls.calls.size();
        Read(backend, next, 4, 4);
        CHECK(pretend.fake.m_calls.calls.size() > cCalls);      // Direct3D's own
        backend.ReleaseTexture(next);
    }

    TEST_CASE("an area outside the picture, or a texture being written to, can't be read")
    {
        Pretend pretend;
        BackendDX9& backend = pretend.backend;
        TextureHandle texture;
        REQUIRE(backend.CreateTexture(4, 4, TextureFormat::R5G6B5, KeepCopy(), texture));
        void *p = nullptr, *pother = nullptr;
        int pitch = 0;
        for (const PixelRect& area : { PixelRect{ 0, 0, 5, 4 }, PixelRect{ 0, 0, 4, 5 }, PixelRect{ -1, 0, 4, 4 }, PixelRect{ 2, 2, 2, 3 } })
            CHECK_FALSE(backend.OpenTexture(texture, TextureAccess::Read, &area, p, pitch));
        REQUIRE(backend.OpenTexture(texture, TextureAccess::Write, nullptr, p, pitch));
        CHECK_FALSE(backend.OpenTexture(texture, TextureAccess::Read, nullptr, pother, pitch));
        backend.CloseTexture(texture);
        backend.ReleaseTexture(texture);
    }

    TEST_CASE("the manager keeps copies only while it is asked to")
    {
        Pretend pretend;
        CVRAMManager* pmanager = CVRAMManager::Get();
        const auto readsFromCopy = [&] {
            const TEXHANDLE htexture = pmanager->AllocateHandle();
            REQUIRE(pmanager->CreateTexture(htexture, D3DFMT_R5G6B5, 4, 4, false) == S_OK);
            const size_t cCalls = pretend.fake.m_calls.calls.size();
            D3DLOCKED_RECT locked;
            REQUIRE(pmanager->LockTextureToRead(htexture, &locked) == S_OK);
            pmanager->UnlockTexture(htexture);
            const bool bCopy = pretend.fake.m_calls.calls.size() == cCalls;
            CHECK(pmanager->ReleaseHandle(htexture));
            return bCopy;
        };
        CHECK_FALSE(readsFromCopy());
        {
            CVRAMManager::CKeepCopies keep(true);
            CHECK(readsFromCopy());
            {
                CVRAMManager::CKeepCopies keepNone(false);
                CHECK_FALSE(readsFromCopy());
            }
            CHECK(readsFromCopy());
        }
        CHECK_FALSE(readsFromCopy());
    }

    TEST_CASE("a texture released while it waits to be shrunk doesn't give its place to another one")
    {
        Pretend pretend;
        CVRAMManager* pmanager = CVRAMManager::Get();
        const std::vector<BYTE> pixels(64 * 64 * 2, 0x55);
        const TEXHANDLE htexture = pmanager->AllocateHandle();
        REQUIRE(pmanager->CreateTexture(htexture, D3DFMT_R5G6B5, 32, 32, false) == S_OK);
        TEXHANDLE hnext;
        {
            ShrinkBatch batch;
            REQUIRE(ShrinkBatch::Add(htexture, D3DFMT_R5G6B5, WinPoint(64, 64), 128, pixels.data(), nullptr));
            CHECK_FALSE(pmanager->ReleaseHandle(htexture));
            hnext = pmanager->AllocateHandle();
            CHECK(hnext != htexture);
            REQUIRE(pmanager->CreateTexture(hnext, D3DFMT_R5G6B5, 32, 32, false) == S_OK);
            Write(pretend.backend, hnext, nullptr, 32, 32, 7);
        }
        CHECK(ReadTexture(pretend.backend, hnext, 32, 32)[33] == 108);
        CHECK(pmanager->ReleaseHandle(hnext));
    }

    TEST_CASE("the pretend renderer refuses to read a texture that has no copy")
    {
        BackendFake backend;
        TextureHandle plain, readable;
        REQUIRE(backend.CreateTexture(4, 4, TextureFormat::R5G6B5, TextureOptions(), plain));
        REQUIRE(backend.CreateTexture(4, 4, TextureFormat::R5G6B5, KeepCopy(), readable));
        Write(backend, readable, nullptr, 4, 4, 7);
        CHECK(Read(backend, readable, 4, 4)[5] == 108);
        void* p = nullptr;
        int pitch = 0;
        CHECK_FALSE(backend.OpenTexture(plain, TextureAccess::Read, nullptr, p, pitch));
        backend.ReleaseTexture(plain);
        backend.ReleaseTexture(readable);
    }
}
