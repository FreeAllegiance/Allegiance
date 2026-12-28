// The Direct3D calls the engine makes to create, fill, change and release textures, against a log of the same work done by the code
// before it moved into BackendDX9 (logs/texturecalls-*.txt, recorded at db89f797). A pretend device takes the calls.
//
// Two things may differ from that log:
//   - The two read-backs, which are meant to go. Both are in the loading of an animated picture, and both lock a texture only to read
//     what the game itself put there:
//       1. Surface::CopySubsetFromSrc locks the picture under the animation, once for each frame it is copied to.
//       2. FrameImage's constructor locks frame 0 again, after that copy, to get the pixels all frames start from.
//     Each may be there every time or never. Anywhere else, reading a texture has to look as before.
//   - Questions about a texture's size, and whether it is locked itself or by way of its largest surface. Neither changes a texture.
//
// If a change here is meant to change the calls: see meshcalls_tests.cpp.
#include <D3DDevice9.h>
#include <VRAMManager.h>
#include <base.h>
#include <enginep.h>
#include <frameimage.h>
#include <image.h>
#include <model.h>
#include <namespace.h>
#include <pixelformat.h>
#include <shrinkbatch.h>
#include <FileLoader.h>
#include "calllog.h"
#include "enginedevice.h"
#include "fakedevice9.h"
#include "surfaceengine.h"
#include "doctest/doctest.h"

#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {
    template<class T>
    T& Changeable(const T* p) { return const_cast<T&>(*p); }

    // A file that is only in memory
    class MemoryFile : public ZFile {
    public:
        std::vector<BYTE> bytes;

        MemoryFile(const std::vector<BYTE>& bytesArg) : bytes(bytesArg) {}
        bool     IsValid() { return true; }
        int      GetLength() { return (int)bytes.size(); }
        uint8_t* GetPointer(bool, bool) { return bytes.data(); }
    };

    class MemoryLoader : public IFileLoader {
    public:
        TRef<ZFile> pfile;

        bool        HasFile(const ZString&) { return true; }
        ZString     FindFilePath(const ZString& path) { return path; }
        ZString     GetFilePath(const ZString& path) { return path; }
        TRef<ZFile> GetFile(const ZString&) { return pfile; }
    };

    // The engine with a pretend device, and a log of the calls that reach it
    class Work {
    public:
        std::shared_ptr<MemoryLog>    poutput = std::make_shared<MemoryLog>();
        FakeDevice9                   fake;
        DeviceLog                     log;
        std::shared_ptr<MemoryLoader> ploader = std::make_shared<MemoryLoader>();
        TRef<PrivateEngine>           pengine = new SurfaceEngine();
        TRef<Modeler>                 pmodeler;
        bool                          bSmallVersions;
        DWORD                         dwMaxTextureSizeOld;

        Work(bool bSmallVersionsArg) : log(poutput, 1), bSmallVersions(bSmallVersionsArg)
        {
            fake.m_caps.MaxTextureWidth = fake.m_caps.MaxTextureHeight = 4096;
            // Its default font is drawn by Windows, so not the same everywhere: before the log starts
            UseEngineDevice(&fake, true);
            CVRAMManager::Get()->Initialise();
            pmodeler = Modeler::Create(pengine);
            pmodeler->SetFileLoader(ploader);

            UseEngineDevice(log.Wrap(&fake, FakeDevice9::GetParameters()), true);
            auto& flags = Changeable(CD3DDevice9::Get()->GetDevFlags());
            flags.bCanAutoGenMipMaps = true;
            flags.bSupportsA1R5G6B6Format = true;
            CVRAMManager::Get()->SetEnableMipMapGeneration(bSmallVersions);
            dwMaxTextureSizeOld = CD3DDevice9::Get()->GetDeviceSetupParams()->dwMaxTextureSize;
            CD3DDevice9::Get()->GetDeviceSetupParams()->dwMaxTextureSize = 256;
        }
        ~Work()
        {
            CD3DDevice9::Get()->GetDeviceSetupParams()->dwMaxTextureSize = dwMaxTextureSizeOld;
            CVRAMManager::Get()->SetEnableMipMapGeneration(false);
            pmodeler->Terminate();
            pmodeler = nullptr;
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
        }

        void Say(const std::string& str) { poutput->Write("-- " + str); }

        void SayInfo(TEXHANDLE htexture)
        {
            uint32_t width, height, widthStored, heightStored;
            CVRAMManager::Get()->GetOriginalDimensions(htexture, &width, &height);
            CVRAMManager::Get()->GetActualDimensions(htexture, &widthStored, &heightStored);
            Say(std::to_string(width) + "x" + std::to_string(height) + " in " + std::to_string(widthStored) + "x" + std::to_string(heightStored) +
                ", format " + std::to_string(CVRAMManager::Get()->GetTextureFormat(htexture)));
        }
        void SayInfo(Surface* psurface)
        {
            const WinPoint size = psurface->GetSize();
            Say("surface " + std::to_string(size.X()) + "x" + std::to_string(size.Y()) + ", " +
                std::to_string(psurface->GetPixelFormat()->PixelBytes()) + " bytes a pixel");
            SayInfo(psurface->GetTexHandle());
        }
    };

    // Pixels of 16 or 32 bits with some black among them
    std::vector<BYTE> Pixels(int width, int height, int bytes, int pitch, unsigned int random = 1)
    {
        std::vector<BYTE> pixels(pitch * height + 4, 0xCD);     // two at a time are read of an odd row
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                random = random * 1103515245 + 12345;
                const uint32_t color = (random >> 8) % 5 == 0 ? 0 : random >> 7;
                memcpy(&pixels[y * pitch + x * bytes], &color, bytes);
            }
        }
        return pixels;
    }

    void Fill(TEXHANDLE htexture, const RECT* prect, int cbRow, int rows, BYTE value)
    {
        D3DLOCKED_RECT locked;
        REQUIRE(SUCCEEDED(CVRAMManager::Get()->LockTexture(htexture, &locked, 0, 0, prect)));
        for (int y = 0; y < rows; ++y) {
            for (int i = 0; i < cbRow; ++i)
                ((BYTE*)locked.pBits)[y * locked.Pitch + i] = (BYTE)(value + 7 * i + 31 * y);
        }
        CHECK(SUCCEEDED(CVRAMManager::Get()->UnlockTexture(htexture)));
    }

    TRef<PixelFormat> Format565()   { return new PixelFormat(16, 0xF800, 0x07E0, 0x001F, 0); }
    TRef<PixelFormat> Format1555()  { return new PixelFormat(16, 0x7C00, 0x03E0, 0x001F, 0x8000); }
    TRef<PixelFormat> Format8888()  { return new PixelFormat(32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000); }
    TRef<PixelFormat> Format888()   { return new PixelFormat(32, 0xFF0000, 0xFF00, 0xFF, 0); }

    // A surface of pixels in memory, as from a compiled picture (.mdl)
    TRef<Surface> FromMemory(Work& work, PixelFormat* pformat, const WinPoint& size, bool bColorKey, bool bMemoryOnly = false, unsigned int random = 1)
    {
        const int bytes = pformat->PixelBytes(), pitch = (size.X() * bytes + 3) & ~3;
        TRef<MemoryFile> pfile = new MemoryFile(Pixels(size.X(), size.Y(), bytes, pitch, random));
        TRef<Surface> psurface = work.pengine->CreateSurface(size, pformat, pitch, pfile->bytes.data(), pfile, bColorKey, Color(0, 0, 0),
                                                             "a name of more than thirty-one characters", bMemoryOnly);
        work.SayInfo(psurface);
        return psurface;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // The work
    //
    //////////////////////////////////////////////////////////////////////////////

    void UseTheManager(Work& work)
    {
        CVRAMManager* pmanager = CVRAMManager::Get();

        work.Say("a texture of each format");
        std::vector<TEXHANDLE> textures;
        for (D3DFORMAT format : { D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_A8L8 }) {
            const TEXHANDLE htexture = pmanager->AllocateHandle();
            CHECK_FALSE(pmanager->IsTextureValid(htexture));
            CHECK(pmanager->CreateTexture(htexture, format, 40, 24, false, "a test") == S_OK);
            CHECK(pmanager->IsTextureValid(htexture));
            work.SayInfo(htexture);
            const int bytes = format == D3DFMT_X8R8G8B8 || format == D3DFMT_A8R8G8B8 ? 4 : 2;
            Fill(htexture, nullptr, 40 * bytes, 24, (BYTE)format);
            const RECT part = { 4, 2, 20, 9 };
            Fill(htexture, &part, 16 * bytes, 7, 3);
            CHECK(pmanager->SetTexture(htexture, 1) == S_OK);
            textures.push_back(htexture);
        }

        work.Say("the other ways to lock");
        D3DLOCKED_RECT locked;
        CHECK(pmanager->LockTexture(textures[2], &locked, D3DLOCK_READONLY) == S_OK);
        CHECK(pmanager->UnlockTexture(textures[2]) == S_OK);
        work.fake.m_calls.failures["LockRect"] = D3DERR_INVALIDCALL;
        CHECK(FAILED(pmanager->LockTexture(textures[2], &locked)));
        work.fake.m_calls.failures.clear();
        Fill(textures[2], nullptr, 80, 24, 1);

        work.Say("released, and the place given to the next");
        CHECK(pmanager->ReleaseHandle(textures[1]));
        CHECK_FALSE(pmanager->ReleaseHandle(textures[1]));
        CHECK_FALSE(pmanager->IsTextureValid(textures[1]));
        const TEXHANDLE hagain = pmanager->AllocateHandle();
        CHECK(hagain == textures[1]);
        CHECK(pmanager->AllocateHandle() == hagain);        // until it has a texture
        CHECK(pmanager->CreateTexture(hagain, D3DFMT_R5G6B5, 256, 128, false) == S_OK);
        work.SayInfo(hagain);
        for (TEXHANDLE htexture : textures)
            CHECK(pmanager->ReleaseHandle(htexture));

        work.Say("only in memory");
        const TEXHANDLE hmemory = pmanager->AllocateHandle();
        CHECK(pmanager->CreateTexture(hmemory, D3DFMT_R5G6B5, 300, 10, false, nullptr, 0, D3DPOOL_SCRATCH) == S_OK);
        work.SayInfo(hmemory);
        Fill(hmemory, nullptr, 600, 10, 5);
        CHECK(pmanager->ReleaseHandle(hmemory));

        work.Say("the card doesn't have the format");
        work.fake.m_calls.refusedFormats = { D3DFMT_R5G6B5, D3DFMT_R8G8B8, D3DFMT_A8R8G8B8 };
        const TEXHANDLE hother = pmanager->AllocateHandle();
        CHECK(pmanager->CreateTexture(hother, D3DFMT_R5G6B5, 16, 16, false) == S_OK);
        work.fake.m_calls.refusedFormats.clear();
        work.SayInfo(hother);
        Fill(hother, nullptr, 32, 16, 9);
        CHECK(pmanager->ReleaseHandle(hother));
    }

    void UseManyTextures(Work& work)
    {
        CVRAMManager* pmanager = CVRAMManager::Get();
        work.Say("more textures than a bank has");
        const int count = pmanager->GetTotalTextureCount();
        std::vector<TEXHANDLE> textures;
        for (int i = 0; i < 150; ++i) {
            const TEXHANDLE htexture = pmanager->AllocateHandle();
            for (TEXHANDLE hother : textures)
                REQUIRE(htexture != hother);
            REQUIRE(htexture != INVALID_TEX_HANDLE);
            REQUIRE(pmanager->CreateTexture(htexture, D3DFMT_R5G6B5, 1 + i, 4, false) == S_OK);
            textures.push_back(htexture);
        }
        CHECK(pmanager->GetTotalTextureCount() == count + 150);
        for (int i = 0; i < 150; ++i) {
            uint32_t width, height;
            pmanager->GetOriginalDimensions(textures[i], &width, &height);
            CHECK(width == 1 + i);
        }
        for (TEXHANDLE htexture : textures)
            CHECK(pmanager->ReleaseHandle(htexture));
        CHECK(pmanager->GetTotalTextureCount() == count);
    }

    void UseTargets(Work& work)
    {
        CVRAMManager* pmanager = CVRAMManager::Get();

        work.Say("targets go and come back when the screen changes");
        const TEXHANDLE htarget = pmanager->AllocateHandle(), hpicture = pmanager->AllocateHandle();
        REQUIRE(pmanager->CreateRenderTarget(htarget, 200, 100) == S_OK);
        const TEXHANDLE hbeside = pmanager->AllocateHandle();
        REQUIRE(pmanager->CreateTexture(hbeside, D3DFMT_X8R8G8B8, 8, 8, false) == S_OK);
        CHECK(hpicture == htarget);         // no place is taken before there is a texture
        CHECK(hbeside != htarget);
        work.SayInfo(htarget);
        for (int i = 0; i < 2; ++i) {
            CHECK(pmanager->PushRenderTarget(htarget) == S_OK);
            pmanager->PopRenderTarget();
            CHECK(pmanager->SetTexture(htarget, 0) == S_OK);
            pmanager->EvictDefaultPoolResources();
            pmanager->EvictDefaultPoolResources();
        }
        CHECK(pmanager->PushRenderTarget(htarget) == S_OK);
        pmanager->EvictDefaultPoolResources();              // while it is drawn on
        CHECK(pmanager->PushRenderTarget(htarget) == S_OK);
        pmanager->PopRenderTarget();
        CHECK(pmanager->ReleaseHandle(htarget));
        CHECK(pmanager->ReleaseHandle(hbeside));

        work.Say("a surface to draw on");
        TRef<Surface> psurface = work.pengine->CreateRenderTargetSurface(WinPoint(120, 60));
        work.SayInfo(psurface);
        psurface->FillSurface(Pixel::Create(0));
        psurface->Offset(WinPoint(5, 6));
        psurface->FillRect(WinRect(1, 2, 30, 40), Pixel::Create(0xFF000000));
        psurface->FillRect(WinRect(100, 2, 300, 40), Pixel::Create(0));
    }

    void LoadPictureFiles(Work& work)
    {
        const auto load = [&](const char* szName, const WinPoint& size, bool bBlackIsClear, size_t cbKept) {
            std::ifstream stream(LogBesideProgram(std::string("..\\pictures\\") + szName), std::ios::binary);
            std::vector<BYTE> bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            REQUIRE_FALSE(bytes.empty());
            bytes.resize(std::min(bytes.size(), cbKept));
            TRef<ZFile> pfile = new MemoryFile(bytes);
            return work.pengine->CreateSurfaceFromFile(&size, pfile, bBlackIsClear, Color(0, 0, 0), szName);
        };

        work.Say("picture files");
        work.SayInfo(load("odd32.png", WinPoint(37, 23), false, 100000));
        work.SayInfo(load("odd32.png", WinPoint(37, 23), true, 100000));
        work.SayInfo(load("odd24.png", WinPoint(64, 41), false, 100000));
        work.SayInfo(load("oddR5G6B5.dds", WinPoint(37, 23), false, 100000));

        work.Say("a damaged one");
        work.SayInfo(load("odd32.png", WinPoint(37, 23), false, 300));

        work.Say("no memory for any texture");
        work.fake.m_calls.failures["CreateTexture"] = E_OUTOFMEMORY;
        TRef<Surface> pnone = load("odd32.png", WinPoint(37, 23), false, 100000);
        work.fake.m_calls.failures.clear();
        work.SayInfo(pnone);
        D3DLOCKED_RECT locked;
        CHECK(CVRAMManager::Get()->IsTextureValid(pnone->GetTexHandle()));
        CHECK(FAILED(CVRAMManager::Get()->LockTexture(pnone->GetTexHandle(), &locked)));
        CHECK(CVRAMManager::Get()->SetTexture(pnone->GetTexHandle(), 0) == S_OK);
        TRef<Surface> pordinary = FromMemory(work, Format565(), WinPoint(8, 8), false);
        pnone->CopySubsetFromSrc(WinPoint(0, 0), pordinary, WinRect(0, 0, 8, 8));
    }

    void MakeSurfaces(Work& work)
    {
        work.Say("pixels from memory");
        FromMemory(work, Format565(), WinPoint(33, 9), false);
        FromMemory(work, Format1555(), WinPoint(32, 9), false);
        FromMemory(work, Format8888(), WinPoint(32, 9), false);
        FromMemory(work, Format888(), WinPoint(31, 9), false);
        FromMemory(work, Format565(), WinPoint(33, 9), false, true);

        work.Say("see-through black");
        FromMemory(work, Format565(), WinPoint(33, 9), true);
        FromMemory(work, Format565(), WinPoint(33, 9), true, true);
        auto& flags = Changeable(CD3DDevice9::Get()->GetDevFlags());
        flags.bSupportsA1R5G6B6Format = false;
        FromMemory(work, Format565(), WinPoint(33, 9), true);
        flags.bSupportsA1R5G6B6Format = true;

        work.Say("larger than the video settings allow");
        FromMemory(work, Format565(), WinPoint(1024, 512), false);
        FromMemory(work, Format1555(), WinPoint(512, 512), false);
        FromMemory(work, Format565(), WinPoint(512, 512), true);
        FromMemory(work, Format8888(), WinPoint(512, 512), false);
        FromMemory(work, Format565(), WinPoint(512, 512), false, true);
        FromMemory(work, Format565(), WinPoint(512, 300), false);

        work.Say("one that can't be shrunk");
        work.fake.m_calls.failures["GetDesc"] = D3DERR_INVALIDCALL;
        FromMemory(work, Format565(), WinPoint(512, 512), false);
        work.fake.m_calls.failures.clear();

        work.Say("several shrunk at once");
        {
            std::vector<TRef<Surface>> surfaces;
            {
                ShrinkBatch batch;
                for (int i = 0; i < 5; ++i)
                    surfaces.push_back(FromMemory(work, i % 2 ? Format1555() : Format565(), WinPoint(512 << i % 3, 512), false, false, i + 1));
                surfaces.push_back(FromMemory(work, Format565(), WinPoint(64, 512), false));
                surfaces.push_back(FromMemory(work, Format565(), WinPoint(512, 512), true));
                surfaces.push_back(FromMemory(work, Format565(), WinPoint(512, 512), false, true));
                surfaces.push_back(FromMemory(work, Format8888(), WinPoint(512, 512), false));
                work.fake.m_calls.refusedFormats = { D3DFMT_R5G6B5 };
                surfaces.push_back(FromMemory(work, Format565(), WinPoint(512, 512), false));
                work.fake.m_calls.refusedFormats.clear();
                work.Say("the batch ends");
            }
            work.Say("it has ended");
        }

        work.Say("empty ones");
        TRef<Surface> pempty = work.pengine->CreateSurface(WinPoint(20, 10), Format565());
        work.SayInfo(pempty);
        TRef<Surface> pdot = work.pengine->CreateSurface(WinPoint(1, 1), Format565());
        CHECK_FALSE(CVRAMManager::Get()->IsTextureValid(pdot->GetTexHandle()));
    }

    void ChangeSurfaces(Work& work)
    {
        work.Say("filled");
        for (int i = 0; i < 4; ++i) {
            TRef<PixelFormat> pformat = i == 0 ? Format565() : i == 1 ? Format1555() : i == 2 ? Format888() : Format8888();
            TRef<Surface> psurface = work.pengine->CreateSurface(WinPoint(24, 16), pformat);
            psurface->FillSurface(Pixel::Create(0));
            psurface->FillSurface(Color(1, 0.5f, 0.25f));
            psurface->FillRect(WinRect(3, 2, 90, 7), Pixel::Create(0x00204060));
        }

        work.Say("copied");
        for (int i = 0; i < 3; ++i) {
            TRef<PixelFormat> pformat = i == 0 ? Format565() : i == 1 ? Format1555() : Format8888();
            TRef<Surface> pfrom = FromMemory(work, pformat, WinPoint(40, 30), false);
            TRef<Surface> pto = pfrom->CreateCompatibleSurface(WinPoint(16, 16), SurfaceType2D());
            pto->CopySubsetFromSrc(WinPoint(0, 0), pfrom, WinRect(8, 4, 24, 20));
            pto->SetClipRect(WinRect(2, 3, 12, 13));
            pto->CopySubsetFromSrc(WinPoint(0, 0), pfrom, WinRect(0, 0, 40, 30));
            pto->CopySubsetFromSrc(WinPoint(50, 0), pfrom, WinRect(0, 0, 40, 30));
            TRef<Surface> pwhole = pfrom->Copy();
            work.SayInfo(pwhole);
        }

        work.Say("copied from one that is only in memory");
        TRef<Surface> pmemory = FromMemory(work, Format565(), WinPoint(64, 32), true, true);
        TRef<Surface> pframe = pmemory->CreateCompatibleSurface(WinPoint(32, 32), SurfaceType2D());
        pframe->CopySubsetFromSrc(WinPoint(0, 0), pmemory, WinRect(32, 0, 64, 32));

        work.Say("a lock that fails");
        work.fake.m_calls.failures["LockRect"] = D3DERR_INVALIDCALL;
        pframe->CopySubsetFromSrc(WinPoint(0, 0), pmemory, WinRect(0, 0, 32, 32));
        work.fake.m_calls.failures.clear();
    }

    class FontReader : public IBinaryReaderSite {
    public:
        std::vector<BYTE> bytes;
        size_t            place = 0;

        template<class T>
        void Add(const T& value) { bytes.insert(bytes.end(), (const BYTE*)&value, (const BYTE*)(&value + 1)); }

        DWORD    GetDWORD() { DWORD value; memcpy(&value, GetPointer(), 4); place += 4; return value; }
        ZString  GetString() { return ZString(); }
        BYTE*    GetPointer() { return bytes.data() + place; }
        void     MovePointer(int count) { place += count; }
        IObject* GetMemoryObject() { return nullptr; }
        IObject* GetObject() { return nullptr; }
        ZString  GetCurrentFile() { return ZString(); }
    };

    void MakeLetters(Work& work)
    {
        for (int side : { 8, 24 }) {
            work.Say("letters");
            TRef<FontReader> preader = new FontReader();
            const int cbLetter = side / 8 * side;
            preader->Add<DWORD>(side);
            preader->Add<DWORD>(side);
            preader->Add<DWORD>(256 * cbLetter);
            for (int i = 0; i < 256; ++i) {
                preader->Add(WinPoint(side - i % 5, side));
                preader->Add<int>(i * cbLetter);
            }
            for (int i = 0; i < 256 * cbLetter; ++i)
                preader->Add((BYTE)(i * 37 + i / 11));
            TRef<IEngineFont> pfont = CreateEngineFont(preader);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Animated pictures
    //
    //////////////////////////////////////////////////////////////////////////////

    const char* const c_szAnimated = "an animated picture";
    const char* const c_szUnpacked = "it is unpacked";
    const int         c_cFrames = 3;
    const int         c_cbAnimated = 10 * 6 * 2;

    // A compiled model file (.mdl) with a picture and what changes in each frame, as animlaunch.mdl is
    class AnimationFile {
    public:
        std::vector<BYTE>              bytes;
        std::vector<std::vector<BYTE>> frames;      // what they should come out as, if there is no see-through color

        AnimationFile(bool bColorKey)
        {
            const std::vector<BYTE> pixels = Pixels(10, 6, 2, 20);
            std::vector<BYTE> frame(pixels.begin(), pixels.begin() + c_cbAnimated);

            // The changes: which bytes to flip, in runs. The first two are empty: the start of the first frame's is also taken for the
            // end of the last one's, which here has none.
            const DWORD offset0 = Changes();
            Run(frame, RLEMaskFill, {}, 0);
            Run(frame, RLEMaskFill, {}, 0);
            Run(frame, RLEMaskFill, { 1, 2, 3, 0x80, 0xFF }, 5);
            Run(frame, RLEMaskBYTE, { 0x11 }, 7);
            Run(frame, RLEMaskWORD, { 0x34, 0x12 }, 10);
            Run(frame, RLEMaskDWORD, { 0x78, 0x56, 0x34, 0x12 }, 3);
            frames.push_back(frame);
            const DWORD offset1 = Changes();
            m_place = 0;
            Run(frame, RLEMaskWORD, { 0xE0, 0x07 }, 60);
            frames.push_back(frame);
            frames.push_back(frame);
            const DWORD offset2 = Changes();

            for (uint32_t value : { MDLMagic, MDLVersion, 1u, 3u, 2u, 0u })     // one library, three of its names, two of our own
                Add(value);
            AddString("model");
            for (const char* sz : { "ModifiableNumber", "FrameImage", "ImportImage" }) {
                Add(0u);
                AddString(sz);
            }
            AddString("frame");
            AddString("image");

            Add(0u);
            Add(ObjectFloat);
            Add(0.0f);
            Add(ObjectImport);
            Add(0u);
            Add(ObjectApply);
            Add(ObjectEnd);

            Add(1u);
            Add(ObjectImport);
            Add(2u);
            Add(ObjectBinary);
            BinarySurfaceInfo info;
            memset((void*)&info, 0, sizeof(info));
            info.m_size = WinPoint(10, 6);
            info.m_pitch = 20;
            info.m_bitCount = 16;
            info.m_redMask = 0xF800;
            info.m_greenMask = 0x07E0;
            info.m_blueMask = 0x001F;
            info.m_bColorKey = bColorKey;
            Add(info);
            bytes.insert(bytes.end(), pixels.begin(), pixels.begin() + c_cbAnimated);
            Add(ObjectReference);
            Add(0u);
            Add(ObjectImport);
            Add(1u);
            Add(ObjectBinary);
            for (uint32_t value : { (uint32_t)c_cFrames, (uint32_t)offset0, (uint32_t)offset1, (uint32_t)offset2 })
                Add(value);
            bytes.insert(bytes.end(), m_changes.begin(), m_changes.end());
            Add(ObjectEnd);
        }

    private:
        std::vector<BYTE> m_changes;
        size_t            m_place = 0;

        DWORD Changes() const { return (DWORD)m_changes.size(); }

        void Run(std::vector<BYTE>& frame, WORD kind, const std::vector<BYTE>& pattern, WORD count)
        {
            const WORD word = kind | count;
            m_changes.push_back((BYTE)word);
            m_changes.push_back((BYTE)(word >> 8));
            m_changes.insert(m_changes.end(), pattern.begin(), pattern.end());
            const size_t cb = kind == RLEMaskFill ? pattern.size() : pattern.size() * count;
            for (size_t i = 0; i < cb; ++i)
                frame[m_place++] ^= pattern[i % pattern.size()];
        }

        template<class T>
        void Add(const T& value) { bytes.insert(bytes.end(), (const BYTE*)&value, (const BYTE*)(&value + 1)); }

        void AddString(const char* sz)
        {
            const size_t cb = strlen(sz) + 1;
            bytes.insert(bytes.end(), sz, sz + cb);
            bytes.resize(bytes.size() + (4 - cb % 4) % 4);
        }
    };

    void UnpackAnimation(Work& work, const char* szNameSpace, bool bColorKey)
    {
        const AnimationFile file(bColorKey);
        work.ploader->pfile = new MemoryFile(file.bytes);
        work.Say(c_szAnimated);
        INameSpace* pns = work.pmodeler->GetNameSpace(szNameSpace);
        work.Say(c_szUnpacked);
        work.ploader->pfile = nullptr;
        REQUIRE(pns);
        TRef<Image> pimage = Image::Cast((Value*)pns->FindMember("image"));
        ModifiableNumber* pframe = (ModifiableNumber*)(Value*)pns->FindMember("frame");
        REQUIRE(pimage);
        REQUIRE(pframe);
        for (int i = 0; i < c_cFrames; ++i) {
            pframe->SetValue((i + 0.5f) / c_cFrames);
            TRef<Surface> psurface = pimage->GetSurface();
            CAPTURE(i);
            CHECK(psurface->GetSize() == WinPoint(10, 6));
            D3DLOCKED_RECT locked;
            REQUIRE(CVRAMManager::Get()->LockTexture(psurface->GetTexHandle(), &locked, D3DLOCK_READONLY) == S_OK);
            std::vector<BYTE> pixels;
            for (int y = 0; y < 6; ++y)
                pixels.insert(pixels.end(), (BYTE*)locked.pBits + y * locked.Pitch, (BYTE*)locked.pBits + y * locked.Pitch + 20);
            CVRAMManager::Get()->UnlockTexture(psurface->GetTexHandle());
            if (!bColorKey)
                CHECK(pixels == file.frames[i]);
        }
        pimage = nullptr;
        work.pmodeler->UnloadNameSpace(szNameSpace);
        work.Say("it is gone");
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // The comparison
    //
    //////////////////////////////////////////////////////////////////////////////

    bool Contains(const std::string& str, const char* sz) { return str.find(sz) != std::string::npos; }

    // Leaves out the questions, and says "texture3.LockRect(rect=" for both ways to lock the largest size of texture 3
    std::vector<std::string> WithoutQuestions(const std::vector<std::string>& lines)
    {
        std::vector<std::string> result;
        for (std::string str : lines) {
            if (Contains(str, ".GetSurfaceLevel(") || Contains(str, ".GetLevelDesc(") || Contains(str, ".GetDesc(") || Contains(str, ".GetDeviceCaps("))
                continue;
            if (str.compare(0, 7, "texture") == 0) {
                const size_t surface = str.find(".level0.");
                if (surface != std::string::npos)
                    str.erase(surface, 7);
                const size_t level = str.find("Rect(level=0, ");
                if (level != std::string::npos)
                    str.erase(level + 5, 9);
            }
            result.push_back(str);
        }
        return result;
    }

    // Takes out the locks from first on, count of them, that this texture has between the lines begin and end
    void TakeOutLocks(std::vector<std::string>& lines, size_t begin, size_t& end, const std::string& strTexture, int first, int count)
    {
        int lock = -1;
        for (size_t i = begin; i < end; ) {
            if (Contains(lines[i], (strTexture + ".LockRect(").c_str()))
                ++lock;
            const bool bOfLock = Contains(lines[i], (strTexture + ".LockRect(").c_str()) || Contains(lines[i], (strTexture + ".UnlockRect(").c_str()) ||
                                 Contains(lines[i], (strTexture + ".GenerateMipSubLevels(").c_str());
            if (bOfLock && lock >= first && lock < first + count) {
                lines.erase(lines.begin() + i);
                --end;
            } else {
                ++i;
            }
        }
    }

    // See the top of this file
    std::vector<std::string> WithoutReadBacks(const std::vector<std::string>& all)
    {
        std::vector<std::string> lines = WithoutQuestions(all);
        int cAnimations = 0;
        for (size_t begin = 0; begin < lines.size(); ++begin) {
            if (lines[begin] != std::string("-- ") + c_szAnimated)
                continue;
            ++cAnimations;
            size_t end = begin;
            std::vector<std::string> made;          // the picture under the animation, then the frames
            while (end < lines.size() && lines[end] != std::string("-- ") + c_szUnpacked) {
                const size_t name = lines[end].find("made texture");
                if (name != std::string::npos)
                    made.push_back(lines[end].substr(name + 5, lines[end].find(')', name) - name - 5));
                ++end;
            }
            REQUIRE(made.size() == 1 + c_cFrames);
            const auto countLocks = [&](const std::string& strTexture) {
                return (int)std::count_if(lines.begin() + begin, lines.begin() + end, [&](const std::string& str) { return Contains(str, (strTexture + ".LockRect(").c_str()); });
            };
            // 1. Filled once. Then a read-back for each frame
            if (countLocks(made[0]) == 1 + c_cFrames)
                TakeOutLocks(lines, begin, end, made[0], 1, c_cFrames);
            // 2. Copied to, then the read-back, then unpacked
            if (countLocks(made[1]) == 3)
                TakeOutLocks(lines, begin, end, made[1], 1, 1);
        }
        CHECK(cAnimations == 2);
        return lines;
    }

    void CompareCalls(const char* szName, bool bSmallVersions)
    {
        std::shared_ptr<MemoryLog> poutput;
        {
            Work work(bSmallVersions);
            poutput = work.poutput;
            try {
                UseTheManager(work);
                UseManyTextures(work);
                UseTargets(work);
                LoadPictureFiles(work);
                MakeSurfaces(work);
                ChangeSurfaces(work);
                MakeLetters(work);
                UnpackAnimation(work, "animated", false);
                UnpackAnimation(work, "animatedclear", true);
                work.Say("the end");
            } catch (...) {
                SaveLogLines(szName, poutput->lines);       // shows how far it came
                throw;
            }
        }
        CheckAgainstLog(szName, poutput->lines, WithoutReadBacks);
    }
}

TEST_SUITE_BEGIN("Texture calls");

TEST_CASE("the calls are those of the code before it moved")
{
    CompareCalls("texturecalls", false);
}

TEST_CASE("the calls are those of the code before it moved, with small versions of each texture")
{
    CompareCalls("texturecalls-smallversions", true);
}

TEST_CASE("only the two read-backs may be missing from the calls, and only all of one")
{
    const std::vector<std::string> whole = {
        "-- an animated picture", "device1.CreateTexture(10x6, made texture7) -> S_OK", "texture7.LockRect(level=0, rect=all) -> S_OK", "texture7.UnlockRect(level=0, #1) -> S_OK",
        "device1.CreateTexture(10x6, made texture8) -> S_OK",
        "texture8.LockRect(level=0, rect=all) -> S_OK", "texture7.LockRect(level=0, rect=a) -> S_OK", "texture8.UnlockRect(level=0, #1) -> S_OK", "texture7.UnlockRect(level=0, #1) -> S_OK",
        "texture8.LockRect(level=0, rect=all) -> S_OK", "texture8.UnlockRect(level=0, #1) -> S_OK", "texture8.LockRect(level=0, rect=all) -> S_OK", "texture8.UnlockRect(level=0, #2) -> S_OK",
        "device1.CreateTexture(10x6, made texture9) -> S_OK", "texture7.LockRect(level=0, rect=a) -> S_OK", "texture7.UnlockRect(level=0, #1) -> S_OK",
        "device1.CreateTexture(10x6, made texture10) -> S_OK", "texture7.LockRect(level=0, rect=a) -> S_OK", "texture7.UnlockRect(level=0, #1) -> S_OK",
        "-- it is unpacked", "texture7.Release() -> 0",
        "-- an animated picture", "made texture1)", "made texture2)", "made texture3)", "made texture4)", "-- it is unpacked",
    };
    const auto without = [&](std::vector<size_t> lines) {
        std::vector<std::string> result = whole;
        for (size_t i = lines.size(); i-- > 0; )
            result.erase(result.begin() + lines[i]);
        return WithoutReadBacks(result);
    };
    const std::vector<std::string> before = WithoutReadBacks(whole);
    CHECK(before.size() == whole.size() - 8);
    CHECK(without({ 6, 8, 14, 15, 17, 18 }) == before);
    CHECK(without({ 9, 10 }) == before);
    CHECK(without({ 6, 8, 9, 10, 14, 15, 17, 18 }) == before);
    CHECK(without({ 6, 8 }) != before);                 // one frame of three
    CHECK(without({ 2, 3 }) != before);                 // the filling
    CHECK(without({ 9, 10, 11, 12 }) != before);        // the unpacking as well
    CHECK(without({ 20 }) != before);
}

// A drawing starts as small as this when its size isn't known yet
TEST_CASE("a picture of one pixel has a texture with that pixel")
{
    Work work(false);
    for (bool bBlackIsClear : { false, true }) {
        for (bool b32 : { false, true }) {
            if (b32 && bBlackIsClear)
                continue;       // only 16 bits can have it
            CAPTURE(bBlackIsClear);
            CAPTURE(b32);
            const uint32_t pixel = b32 ? 0x80402010 : 0x00001234;
            TRef<Surface> psurface = work.pengine->CreateSurface(WinPoint(1, 1), b32 ? Format8888() : Format565(), 4, (BYTE*)&pixel, nullptr,
                                                                 bBlackIsClear, Color(0, 0, 0), "", false);
            CHECK(psurface->GetSize() == WinPoint(1, 1));
            REQUIRE(CVRAMManager::Get()->IsTextureValid(psurface->GetTexHandle()));
            D3DLOCKED_RECT locked;
            REQUIRE(CVRAMManager::Get()->LockTexture(psurface->GetTexHandle(), &locked, D3DLOCK_READONLY) == S_OK);
            if (b32)
                CHECK(*(const uint32_t*)locked.pBits == pixel);
            else if (!bBlackIsClear)
                CHECK(*(const uint16_t*)locked.pBits == pixel);
            else
                CHECK((*(const uint16_t*)locked.pBits & 0x8000) != 0);
            CVRAMManager::Get()->UnlockTexture(psurface->GetTexHandle());
        }
    }
}

TEST_CASE("a picture that gets no texture, or can't be written to, is empty and leaves the others alone")
{
    Work work(false);
    const std::vector<BYTE> pixels = Pixels(20, 10, 4, 80);
    const auto make = [&](bool bBlackIsClear) {
        return work.pengine->CreateSurface(WinPoint(20, 10), bBlackIsClear ? Format565() : Format8888(), 80, (BYTE*)pixels.data(), nullptr,
                                           bBlackIsClear, Color(0, 0, 0), "", false);
    };
    for (const char* szCall : { "CreateTexture", "LockRect" }) {
        for (bool bBlackIsClear : { false, true }) {
            CAPTURE(szCall);
            CAPTURE(bBlackIsClear);
            work.fake.m_calls.failures[szCall] = E_OUTOFMEMORY;
            TRef<Surface> pempty = make(bBlackIsClear);
            work.fake.m_calls.failures.clear();
            CHECK(pempty->GetSize() == WinPoint(0, 0));
            CHECK(pempty->GetTexHandle() == INVALID_TEX_HANDLE);

            TRef<Surface> pnext = make(bBlackIsClear);
            CHECK(pnext->GetSize() == WinPoint(20, 10));
            pempty->CopySubsetFromSrc(WinPoint(0, 0), pnext, WinRect(0, 0, 20, 10));
            const size_t cBefore = work.poutput->lines.size();
            pnext->CopySubsetFromSrc(WinPoint(0, 0), pempty, WinRect(0, 0, 20, 10));
            int cLocks = 0, cUnlocks = 0;
            for (size_t i = cBefore; i < work.poutput->lines.size(); ++i) {
                cLocks += Contains(work.poutput->lines[i], ".LockRect(");
                cUnlocks += Contains(work.poutput->lines[i], ".UnlockRect(");
            }
            CHECK(cLocks == 1);
            CHECK(cUnlocks == 1);
            pempty = nullptr;
            CHECK(CVRAMManager::Get()->IsTextureValid(pnext->GetTexHandle()));
        }
    }

    // A picture of several frames, made from one that is empty or can't be written to
    const AnimationFile file(false);
    for (const char* szCall : { "CreateTexture", "LockRect" }) {
        CAPTURE(szCall);
        work.ploader->pfile = new MemoryFile(file.bytes);
        work.fake.m_calls.failures[szCall] = E_OUTOFMEMORY;
        TRef<INameSpace> pns = work.pmodeler->GetNameSpace(szCall);
        TRef<Surface> pempty = make(false);
        TRef<Image> panimated = new AnimatedImage(new Number(0.0f), pempty);
        work.fake.m_calls.failures.clear();
        work.ploader->pfile = nullptr;
        REQUIRE(pns);
        TRef<Image> pimage = Image::Cast((Value*)pns->FindMember("image"));
        REQUIRE(pimage);
        CHECK(pimage->GetSurface()->GetSize() == WinPoint(0, 0));
        panimated->Update();
        pimage = nullptr;
        pns = nullptr;
        work.pmodeler->UnloadNameSpace(szCall);
    }

    // One pixel without anything for it has no texture to fill
    TRef<Surface> pdot = work.pengine->CreateSurface(WinPoint(1, 1), Format8888());
    pdot->FillSurface(Color(1, 0.5f, 0.25f));
    CHECK_FALSE(CVRAMManager::Get()->IsTextureValid(pdot->GetTexHandle()));

    // and doesn't take the next one's with it
    TRef<Surface> pnext = make(false);
    CHECK_FALSE(CVRAMManager::Get()->IsTextureValid(pdot->GetTexHandle()));
    pdot = nullptr;
    CHECK(CVRAMManager::Get()->IsTextureValid(pnext->GetTexHandle()));
}

TEST_SUITE_END();
