// The picture loader (src/engine/PictureLoader.h) and the textures made from it (PictureTexture.h) beside D3DX, which they
// replaced: the same bytes and options go to both.
//
// How far apart they may be:
// - Size, number of small versions, format, and which pixels are see-through: not at all.
// - Colors of a picture that keeps its size: not at all.
// - Colors of a resized picture: one step of the format (1 of 255, or 1 of 31 or 63 with 16 bits), in at most 2% of the pixels.
//   D3DX rounds each color to the format after adding one of 16 fixed amounts. Shrinking by half or a quarter often ends exactly
//   on the edge between two steps, and there the last digit of D3DX's own arithmetic decides. Only such pixels differ.
#include "d3dxpictures.h"
#include <D3DDevice9.h>
#include <PictureLoader.h>
#include <PictureTexture.h>
#include <VRAMManager.h>
#include <base.h>
#include <enginep.h>
#include <shrinkbatch.h>
#include "enginedevice.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <stdlib.h>
#include <string>
#include <thread>

static const char* const c_files[] = {
  "square24.png", "square32.png", "odd24.png", "odd32.png", "odd-interlaced.png", "uneven24.png", "uneven32.png", "onerow.png",
  "gamma45.png", "gamma45-alpha.png", "gamma45-gray-alpha.png", "gamma45-palette.png", "gamma45-palette-clear.png",
  "gamma45-clearcolor.png", "gamma100.png", "gamma100-alpha.png", "gamma100-palette.png", "clearcolor.png",
  "palette.png", "palette-clear.png", "palette16.png", "gray.png", "gray-alpha.png",
  "odd24.bmp", "odd24-topdown.bmp", "odd32.bmp", "odd16.bmp", "palette.bmp",
  "oddA8R8G8B8.dds", "oddX8R8G8B8.dds", "oddR8G8B8.dds", "oddR5G6B5.dds", "oddA1R5G5B5.dds", "squareR5G6B5.dds", "levels.dds",
  "odd.jpg",
};

static std::vector<BYTE> ReadBytes(const std::string& strPath)
{
  std::ifstream stream(strPath, std::ios::binary);
  return std::vector<BYTE>(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

// The build copies the pictures folder beside the program
static std::vector<BYTE> ReadTestPicture(const char* szName)
{
  char szExe[MAX_PATH];
  GetModuleFileNameA(NULL, szExe, MAX_PATH);
  const std::string strExe = szExe;
  const std::vector<BYTE> bytes = ReadBytes(strExe.substr(0, strExe.rfind('\\') + 1) + "pictures\\" + szName);
  REQUIRE_MESSAGE(!bytes.empty(), "missing test picture: ", szName);
  return bytes;
}

static PictureOptions MakeOptions(int width, int height, bool bBlackIsClear = false, int cMipLevels = 1)
{
  PictureOptions options;
  options.width = width;
  options.height = height;
  options.bBlackIsClear = bBlackIsClear;
  options.cMipLevels = cMipLevels;
  return options;
}

// Blue, green, red and alpha, each in the format's own steps. alpha is 0 or 1 if it has a single bit, and most if it has none.
struct Pixel4 { int c[4]; };

static Pixel4 GetPixel4(D3DFORMAT format, const BYTE* prow, int x)
{
  if (format == D3DFMT_L8)
    return { prow[x], prow[x], prow[x], 255 };
  if (format == D3DFMT_A8L8)
    return { prow[2 * x], prow[2 * x], prow[2 * x], prow[2 * x + 1] };
  if (GetOldPixelBytes(format) == 4)
    return { prow[4 * x], prow[4 * x + 1], prow[4 * x + 2], format == D3DFMT_A8R8G8B8 ? prow[4 * x + 3] : 255 };
  const int pixel = ((const WORD*)prow)[x];
  if (format == D3DFMT_R5G6B5)
    return { pixel & 31, (pixel >> 5) & 63, pixel >> 11, 1 };
  return { pixel & 31, (pixel >> 5) & 31, (pixel >> 10) & 31, format == D3DFMT_A1R5G5B5 ? pixel >> 15 : 1 };
}

struct Difference
{
  int cPixels      = 0;
  int cChanged     = 0;   // pixels with another color or alpha
  int most         = 0;   // steps, of any of the four
  int cClear       = 0;   // pixels that are see-through in only one of them
  int mostOneBit   = 0;   // for a format with one bit of alpha: is any pixel's another?
};

static Difference Compare(const OldPicture& before, const Picture& picture, size_t level)
{
  Difference difference;
  const PictureLevel& size = picture.levels[level];
  const int pitchBefore = size.width * GetOldPixelBytes(before.format);
  for (int y = 0; y < size.height; y++)
  {
    for (int x = 0; x < size.width; x++)
    {
      const Pixel4 a = GetPixel4(before.format, before.levels[level].pixels.data() + y * pitchBefore, x);
      const Pixel4 b = GetPixel4(picture.format, picture.GetPixels(level) + y * size.pitch, x);
      int most = 0;
      for (int i = 0; i < 4; i++)
        most = std::max(most, abs(a.c[i] - b.c[i]));
      difference.cPixels++;
      difference.cChanged += most != 0;
      difference.most = std::max(difference.most, most);
      difference.cClear += (a.c[3] == 0) != (b.c[3] == 0);
      if (picture.format == D3DFMT_A1R5G5B5)
        difference.mostOneBit = std::max(difference.mostOneBit, abs(a.c[3] - b.c[3]));
    }
  }
  return difference;
}

// D3DX keeps gray pictures and .bmp files with 5 bits a color in formats the game's PixelFormat class doesn't know
static D3DFORMAT GetExpectedFormat(D3DFORMAT format)
{
  return format == D3DFMT_L8       ? D3DFMT_X8R8G8B8
       : format == D3DFMT_A8L8     ? D3DFMT_A8R8G8B8
       : format == D3DFMT_X1R5G5B5 ? D3DFMT_A1R5G5B5
       :                             format;
}

static void CheckSame(const OldPicture& before, const Picture& picture, bool bResized)
{
  REQUIRE(before.hr == D3D_OK);
  CHECK(picture.format == GetExpectedFormat(before.format));
  REQUIRE(picture.levels.size() == before.levels.size());
  size_t offset = 0;
  for (size_t i = 0; i < picture.levels.size(); i++)
  {
    CAPTURE(i);
    const PictureLevel& level = picture.levels[i];
    REQUIRE(level.width == before.levels[i].width);
    REQUIRE(level.height == before.levels[i].height);
    CHECK(level.offset == offset);
    offset += level.pitch * level.height;

    const Difference difference = Compare(before, picture, i);
    CHECK(difference.cClear == 0);
    CHECK(difference.mostOneBit == 0);
    // A row of single pixels is averaged two by two, where D3DX's arithmetic isn't exact either
    const bool bExact = !bResized && (i == 0 || (level.width > 1 && level.height > 1));
    CHECK(difference.most <= (bExact ? 0 : 1));
    if (i == 0)
      CHECK(difference.cChanged <= (bResized ? difference.cPixels / 50 : 0));
  }
  CHECK(picture.pixels.size() == offset);
}

// The options at the place in VRAMManager.cpp, for one file
static void CheckFile(const std::vector<BYTE>& file)
{
  D3DXIMAGE_INFO info;
  PictureInfo infoNew;
  REQUIRE(GetOldInfo(file, info) == D3D_OK);
  REQUIRE(ReadPictureInfo(file.data(), file.size(), infoNew) == S_OK);
  CHECK(infoNew.width == (int)info.Width);
  CHECK(infoNew.height == (int)info.Height);
  CHECK(infoNew.cMipLevels == (int)info.MipLevels);
  CHECK(infoNew.bDDS == (info.ImageFileFormat == D3DXIFF_DDS));

  // The game halves a picture until it fits; a .dds with small versions switched on gets a number that means "all"
  const UINT cAll = info.ImageFileFormat == D3DXIFF_DDS ? D3DX_SKIP_DDS_MIP_LEVELS(info.MipLevels, D3DX_FILTER_BOX) : 0;
  for (int shift = 0; shift < 3; shift++)
  {
    const int width = info.Width >> shift, height = info.Height >> shift;
    if (width == 0 || height == 0)
      break;
    for (UINT cMipLevels : { 1u, cAll })
    {
      for (bool bBlackIsClear : { false, true })
      {
        CAPTURE(width);
        CAPTURE(height);
        CAPTURE(cMipLevels);
        CAPTURE(bBlackIsClear);
        Picture picture;
        REQUIRE(LoadPicture(file.data(), file.size(), MakeOptions(width, height, bBlackIsClear, (int)cMipLevels), picture) == S_OK);
        CheckSame(LoadOldPicture(file, width, height, bBlackIsClear, cMipLevels), picture, shift != 0);
        if (!bBlackIsClear)
          CHECK(infoNew.format == picture.format);
      }
    }
  }
}

// Slopes, noise, black and almost black, with some of it see-through
static std::vector<BYTE> MakePixels(D3DFORMAT format, int width, int height, int pitch)
{
  std::vector<BYTE> pixels(pitch * height, 0xCD);
  unsigned int random = 1;
  for (int y = 0; y < height; y++)
  {
    for (int x = 0; x < width; x++)
    {
      random = random * 1103515245 + 12345;
      const int noise = random >> 8;
      int r = x * 255 / width, g = y * 255 / height, b = (x + y) & 255;
      const int part = (x / 16 + y / 16) % 4;
      if (part == 0) r = g = b = 0;
      if (part == 1) { r = noise & 255; g = (noise >> 8) & 255; b = (noise >> 4) & 255; }
      if (part == 2 && (noise & 3) == 0) { r = noise & 8; g = (noise >> 1) & 8; b = (noise >> 2) & 8; }
      const int a = (x / 8 + y / 5) % 4 != 0 ? 255 : (noise >> 12) & 255;
      BYTE* prow = &pixels[y * pitch];
      if (format == D3DFMT_R5G6B5)
        ((WORD*)prow)[x] = (WORD)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
      else if (format == D3DFMT_A1R5G5B5)
        ((WORD*)prow)[x] = (WORD)((a >> 7) << 15 | (r >> 3) << 10 | (g >> 3) << 5 | b >> 3);
      else
        ((DWORD*)prow)[x] = (DWORD)(a << 24 | r << 16 | g << 8 | b);
    }
  }
  return pixels;
}

static Picture LoadPixels(DWORD pixel, bool bBlackIsClear, D3DFORMAT format)
{
  Picture picture;
  const RawPicture raw = { format, 1, 1, 4, (const BYTE*)&pixel };
  CHECK(LoadPicture(raw, MakeOptions(0, 0, bBlackIsClear), picture) == S_OK);
  return picture;
}

TEST_SUITE("Picture loader")
{
  TEST_CASE("every test picture loads as D3DX loads it: size, format, see-through black and small versions")
  {
    for (const char* szName : c_files)
    {
      CAPTURE(std::string(szName));
      CheckFile(ReadTestPicture(szName));
    }
  }

  TEST_CASE("without a size a picture keeps its own, and a larger one is allowed")
  {
    const std::vector<BYTE> file = ReadTestPicture("odd32.png");
    Picture picture;
    REQUIRE(LoadPicture(file.data(), file.size(), PictureOptions(), picture) == S_OK);
    REQUIRE(picture.levels.size() == 1);
    CHECK(picture.levels[0].width == 37);
    CHECK(picture.levels[0].height == 23);

    REQUIRE(LoadPicture(file.data(), file.size(), MakeOptions(64, 41), picture) == S_OK);
    CheckSame(LoadOldPicture(file, 64, 41, false, 1), picture, true);
  }

  TEST_CASE("any number of small versions can be asked for")
  {
    const std::vector<BYTE> file = ReadTestPicture("levels.dds");
    for (UINT cMipLevels = 1; cMipLevels < 9; cMipLevels++)
    {
      CAPTURE(cMipLevels);
      Picture picture;
      REQUIRE(LoadPicture(file.data(), file.size(), MakeOptions(32, 32, true, (int)cMipLevels), picture) == S_OK);
      CHECK(picture.levels.size() == std::min(cMipLevels, 6u));
      CheckSame(LoadOldPicture(file, 32, 32, true, cMipLevels), picture, false);
    }
  }

  TEST_CASE("pixels in memory shrink as D3DX shrinks them")
  {
    const struct { int width, height, extra, widthTo, heightTo; } sizes[] = {
      { 512, 512, 0, 256, 256 }, { 512, 512, 0, 128, 128 }, { 512, 256, 0, 128, 64 }, { 256, 256, 6, 32, 32 },
      { 300, 200, 4, 150, 100 }, { 301, 199, 2, 150, 99 }, { 37, 23, 2, 18, 11 }, { 33, 64, 0, 21, 5 }, { 40, 30, 0, 53, 47 },
      { 16, 1, 0, 4, 1 },
    };
    for (const auto& size : sizes)
    {
      for (D3DFORMAT format : { D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8 })
      {
        const int pitch = (size.width + size.extra) * GetOldPixelBytes(format);
        const std::vector<BYTE> pixels = MakePixels(format, size.width, size.height, pitch);
        const RawPicture raw = { format, size.width, size.height, pitch, pixels.data() };
        CAPTURE(format);
        CAPTURE(size.width);
        CAPTURE(size.height);
        CAPTURE(size.widthTo);
        CAPTURE(size.heightTo);

        // shrinkbatch.cpp
        Picture picture;
        REQUIRE(LoadPicture(raw, MakeOptions(size.widthTo, size.heightTo), picture) == S_OK);
        CheckSame(ShrinkOldPicture(format, size.width, size.height, pitch, pixels.data(), size.widthTo, size.heightTo, format, false),
                  picture, true);

        // surface.cpp. With a color key the game's texture has alpha already.
        const bool bBlackIsClear = format == D3DFMT_A1R5G5B5 || format == D3DFMT_A8R8G8B8;
        REQUIRE(LoadPicture(raw, MakeOptions(size.widthTo, size.heightTo, bBlackIsClear), picture) == S_OK);
        CheckSame(ShrinkOldTexture(format, size.width, size.height, pitch, pixels.data(), size.widthTo, size.heightTo, bBlackIsClear),
                  picture, true);

        // with a color key for a format without alpha, which gets one
        if (!bBlackIsClear)
        {
          REQUIRE(LoadPicture(raw, MakeOptions(size.widthTo, size.heightTo, true), picture) == S_OK);
          CheckSame(ShrinkOldPicture(format, size.width, size.height, pitch, pixels.data(), size.widthTo, size.heightTo,
                                     D3DFMT_A8R8G8B8, true), picture, true);
        }
      }
    }
  }

  TEST_CASE("only exact black becomes see-through, and only when asked")
  {
    for (DWORD color : { 0x000000u, 0x010000u, 0x000100u, 0x000001u, 0x010101u, 0x080808u, 0xFFFFFFu })
    {
      CAPTURE(color);
      const DWORD opaque = 0xFF000000 | color;
      const DWORD expected = color == 0 ? 0 : opaque;
      CHECK(*(const DWORD*)LoadPixels(color, true, D3DFMT_X8R8G8B8).GetPixels() == expected);
      CHECK(*(const DWORD*)LoadPixels(opaque, true, D3DFMT_A8R8G8B8).GetPixels() == expected);
      CHECK(*(const DWORD*)LoadPixels(color, false, D3DFMT_X8R8G8B8).GetPixels() == opaque);
      CHECK(*(const DWORD*)LoadPixels(opaque, false, D3DFMT_A8R8G8B8).GetPixels() == opaque);
    }
    // black that is partly see-through isn't D3DX's color key, so it stays as it is
    CHECK(*(const DWORD*)LoadPixels(0x80000000, true, D3DFMT_A8R8G8B8).GetPixels() == 0x80000000);
    CHECK(*(const DWORD*)LoadPixels(0xFE000000, true, D3DFMT_A8R8G8B8).GetPixels() == 0xFE000000);

    CHECK(*(const DWORD*)LoadPixels(0x0000, true, D3DFMT_R5G6B5).GetPixels() == 0);
    CHECK(*(const DWORD*)LoadPixels(0x0020, true, D3DFMT_R5G6B5).GetPixels() != 0);
    CHECK(*(const WORD*)LoadPixels(0x8000, true, D3DFMT_A1R5G5B5).GetPixels() == 0);
    CHECK(*(const WORD*)LoadPixels(0x8001, true, D3DFMT_A1R5G5B5).GetPixels() == 0x8001);
    CHECK(*(const WORD*)LoadPixels(0x8000, false, D3DFMT_A1R5G5B5).GetPixels() == 0x8000);
  }

  TEST_CASE("a file that is cut off is refused, and leaves nothing")
  {
    // D3DX refuses these too. It accepts a .png without its last 12 bytes, the end mark; the new loader wants the whole file.
    for (const char* szName : { "odd24.png", "odd32.png", "palette-clear.png", "odd24.bmp", "odd32.bmp", "odd16.bmp", "palette.bmp",
                                "oddA8R8G8B8.dds", "oddR5G6B5.dds", "levels.dds" })
    {
      const std::vector<BYTE> whole = ReadTestPicture(szName);
      const bool bPNG = whole[0] == 0x89;
      for (size_t cb = 1; cb < whole.size(); cb += cb + 1 < whole.size() && cb > 200 ? std::min(whole.size() / 20, whole.size() - 1 - cb) : 1)
      {
        CAPTURE(std::string(szName));
        CAPTURE(cb);
        const std::vector<BYTE> file(whole.begin(), whole.begin() + cb);
        Picture picture;
        CHECK(FAILED(LoadPicture(file.data(), file.size(), PictureOptions(), picture)));
        CHECK(picture.levels.empty());
        CHECK(picture.pixels.empty());
        if (!bPNG || cb + 16 < whole.size())
          CHECK(FAILED(LoadOldPicture(file, 37, 23, false, 1).hr));
      }
    }
  }

  TEST_CASE("a .png with one wrong bit is refused")
  {
    const std::vector<BYTE> whole = ReadTestPicture("odd32.png");
    for (size_t i = 0; i < whole.size(); i += i < 60 ? 1 : 97)
    {
      CAPTURE(i);
      std::vector<BYTE> file = whole;
      file[i] ^= 0x10;
      Picture picture;
      CHECK(FAILED(LoadPicture(file.data(), file.size(), PictureOptions(), picture)));
    }
  }

  TEST_CASE("a header that promises more than there is, or too much, is refused")
  {
    PictureInfo info;
    Picture picture;
    for (DWORD side : { 0u, 0x4001u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu })
    {
      CAPTURE(side);
      for (int offset : { 18, 22 })
      {
        std::vector<BYTE> bmp = ReadTestPicture("odd24.bmp");
        memcpy(&bmp[offset], &side, 4);
        if (offset == 22 && side == 0xFFFFFFFF)
          continue;   // -1 is one row, top first
        CHECK(FAILED(ReadPictureInfo(bmp.data(), bmp.size(), info)));
        CHECK(FAILED(LoadPicture(bmp.data(), bmp.size(), PictureOptions(), picture)));
      }
      for (int offset : { 12, 16 })
      {
        std::vector<BYTE> dds = ReadTestPicture("oddA8R8G8B8.dds");
        memcpy(&dds[offset], &side, 4);
        CHECK(FAILED(LoadPicture(dds.data(), dds.size(), PictureOptions(), picture)));
      }
    }
    // the pixels' place in the file
    std::vector<BYTE> bmp = ReadTestPicture("odd32.bmp");
    const DWORD offset = 0xFFFFFFF0;
    memcpy(&bmp[10], &offset, 4);
    CHECK(FAILED(LoadPicture(bmp.data(), bmp.size(), PictureOptions(), picture)));
  }

  TEST_CASE("what isn't a picture is refused, and so are options that make no sense")
  {
    PictureInfo info;
    Picture picture;
    const char szText[] = "This is a text, and no picture at all. It is long enough to hold any header.";
    CHECK(FAILED(ReadPictureInfo(szText, sizeof(szText), info)));
    CHECK(FAILED(LoadPicture(szText, sizeof(szText), PictureOptions(), picture)));
    CHECK(FAILED(LoadPicture(szText, 0, PictureOptions(), picture)));
    CHECK(FAILED(LoadPicture(NULL, 0, PictureOptions(), picture)));
    CHECK(FAILED(ReadPictureInfo(NULL, 0, info)));

    const std::vector<BYTE> file = ReadTestPicture("odd24.png");
    CHECK(FAILED(LoadPicture(file.data(), file.size(), MakeOptions(-1, 23), picture)));
    CHECK(FAILED(LoadPicture(file.data(), file.size(), MakeOptions(37, 20000), picture)));

    const DWORD pixels[4] = { 0 };
    const BYTE* pdata = (const BYTE*)pixels;
    CHECK(SUCCEEDED(LoadPicture(RawPicture{ D3DFMT_A8R8G8B8, 2, 2, 8, pdata }, PictureOptions(), picture)));
    CHECK(FAILED(LoadPicture(RawPicture{ D3DFMT_A8R8G8B8, 2, 2, 8, NULL }, PictureOptions(), picture)));
    CHECK(FAILED(LoadPicture(RawPicture{ D3DFMT_A8R8G8B8, 2, 2, 4, pdata }, PictureOptions(), picture)));
    CHECK(FAILED(LoadPicture(RawPicture{ D3DFMT_A8R8G8B8, 0, 2, 8, pdata }, PictureOptions(), picture)));
    CHECK(FAILED(LoadPicture(RawPicture{ D3DFMT_DXT1, 2, 2, 8, pdata }, PictureOptions(), picture)));
  }

  TEST_CASE("several threads can load at once, with or without COM")
  {
    const char* const names[] = { "odd32.png", "odd.jpg", "palette.bmp", "squareR5G6B5.dds" };
    std::vector<std::vector<BYTE>> files, expected;
    for (const char* szName : names)
    {
      Picture picture;
      files.push_back(ReadTestPicture(szName));
      REQUIRE(LoadPicture(files.back().data(), files.back().size(), MakeOptions(18, 11, true, 0), picture) == S_OK);
      expected.push_back(picture.pixels);
    }

    int cWrong[4] = { 0 };
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; i++)
    {
      threads.emplace_back([&, i] {
        if (i == 1) CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        if (i == 2) CoInitializeEx(NULL, COINIT_MULTITHREADED);
        for (int j = 0; j < 40; j++)
        {
          Picture picture;
          const int file = (i + j) % 4;
          if (LoadPicture(files[file].data(), files[file].size(), MakeOptions(18, 11, true, 0), picture) != S_OK ||
              picture.pixels != expected[file])
            cWrong[i]++;
        }
        if (i == 1 || i == 2) CoUninitialize();
      });
    }
    for (std::thread& thread : threads)
      thread.join();
    for (int i = 0; i < 4; i++)
      CHECK(cWrong[i] == 0);
  }

  TEST_CASE("a compressed .dds comes out as plain pixels, without the DLL for several threads")
  {
    // DXT1, one block of 4 x 4: red (F800), blue (001F), and the two mixed, one row each
    std::vector<BYTE> file = ReadTestPicture("oddA8R8G8B8.dds");
    file.resize(128);
    const DWORD side = 4, flags = 4;
    const BYTE block[8] = { 0x00, 0xF8, 0x1F, 0x00, 0x00, 0x55, 0xAA, 0xFF };
    memset(&file[20], 0, 4);
    memcpy(&file[12], &side, 4);
    memcpy(&file[16], &side, 4);
    memcpy(&file[80], &flags, 4);
    memcpy(&file[84], "DXT1", 4);
    file.insert(file.end(), block, block + 8);

    D3DXIMAGE_INFO info;
    REQUIRE(GetOldInfo(file, info) == D3D_OK);
    CHECK(info.Format == D3DFMT_DXT1);
    Picture picture;
    REQUIRE(LoadPicture(file.data(), file.size(), PictureOptions(), picture) == S_OK);
    REQUIRE(picture.levels.size() == 1);
    REQUIRE(picture.levels[0].width == 4);
    const DWORD expected[4] = { 0xFFFF0000, 0xFF0000FF, 0xFFAA0055, 0xFF5500AA };
    for (int i = 0; i < 16; i++)
      CHECK(((const DWORD*)picture.GetPixels())[i] == expected[i / 4]);

    // See DirectXTex.props: this one must not become necessary
    CHECK(GetModuleHandleA("vcomp140.dll") == NULL);
  }

  // Not a part of the normal run: see README.md
  TEST_CASE("every picture in the folder HELIUM_PICTURES loads as D3DX loads it" * doctest::skip())
  {
    const char* szFolder = getenv("HELIUM_PICTURES");
    REQUIRE_MESSAGE(szFolder != NULL, "set HELIUM_PICTURES to a folder first");
    std::vector<std::string> folders(1, szFolder);
    int cFiles = 0;
    while (!folders.empty())
    {
      const std::string strFolder = folders.back();
      folders.pop_back();
      WIN32_FIND_DATAA found;
      const HANDLE hfind = FindFirstFileA((strFolder + "\\*").c_str(), &found);
      REQUIRE(hfind != INVALID_HANDLE_VALUE);
      do
      {
        const std::string strPath = strFolder + "\\" + found.cFileName;
        const char* szEnding = strrchr(found.cFileName, '.');
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
          if (found.cFileName[0] != '.')
            folders.push_back(strPath);
        }
        else if (szEnding != NULL && (!_stricmp(szEnding, ".png") || !_stricmp(szEnding, ".jpg") || !_stricmp(szEnding, ".bmp") ||
                                      !_stricmp(szEnding, ".dds")))
        {
          CAPTURE(strPath);
          CheckFile(ReadBytes(strPath));
          cFiles++;
        }
      } while (FindNextFileA(hfind, &found));
      FindClose(hfind);
    }
    MESSAGE(cFiles, " pictures");
    CHECK(cFiles > 0);
  }
}

// A texture of the game, to compare as if the loader had given it
static Picture GetPictureOf(IDirect3DTexture9* ptexture)
{
  const OldPicture taken = TakeTexture(ptexture);
  Picture picture;
  picture.format = taken.format;
  for (const OldLevel& level : taken.levels)
  {
    PictureLevel size = {};
    size.width  = level.width;
    size.height = level.height;
    size.pitch  = level.width * GetOldPixelBytes(taken.format);
    size.offset = picture.pixels.size();
    picture.levels.push_back(size);
    picture.pixels.insert(picture.pixels.end(), level.pixels.begin(), level.pixels.end());
  }
  return picture;
}

static void Fill(IDirect3DTexture9* ptexture, const std::vector<BYTE>& pixels, int pitch)
{
  D3DSURFACE_DESC desc;
  D3DLOCKED_RECT locked;
  REQUIRE(ptexture->GetLevelDesc(0, &desc) == D3D_OK);
  REQUIRE(ptexture->LockRect(0, &locked, NULL, 0) == D3D_OK);
  for (UINT y = 0; y < desc.Height; y++)
    memcpy((BYTE*)locked.pBits + y * locked.Pitch, &pixels[y * pitch], desc.Width * GetOldPixelBytes(desc.Format));
  ptexture->UnlockRect(0);
}

static IDirect3DSurface9* GetSurface(IDirect3DTexture9* ptexture)
{
  IDirect3DSurface9* psurface = NULL;
  REQUIRE(ptexture->GetSurfaceLevel(0, &psurface) == D3D_OK);
  return psurface;
}

struct TestCard { const char* szName; DWORD widthMost, heightMost, textureCaps, aspectRatioMost; };
static const TestCard c_cards[] = {
  { "today's cards",                 16384, 16384, 0, 0 },
  { "small and not square",          2048,  1024,  0, 0 },
  { "power of 2",                    4096,  4096,  D3DPTEXTURECAPS_POW2, 0 },
  { "power of 2 for small versions", 4096,  4096,  D3DPTEXTURECAPS_POW2 | D3DPTEXTURECAPS_NONPOW2CONDITIONAL, 0 },
  { "square",                        4096,  4096,  D3DPTEXTURECAPS_SQUAREONLY, 0 },
  { "not narrow",                    4096,  4096,  0, 8 },
  { "power of 2 and not narrow",     4096,  4096,  D3DPTEXTURECAPS_POW2, 8 },
  { "power of 2, odd limit",         4000,  4000,  D3DPTEXTURECAPS_POW2, 0 },
};

TEST_SUITE("Picture textures")
{
  TEST_CASE("a texture gets the size D3DX gives it, on any card")
  {
    const int sizes[][2] = { { 300, 200 }, { 5000, 300 }, { 5000, 6000 }, { 3000, 3000 }, { 4096, 4096 }, { 1, 5000 }, { 256, 16 },
                             { 1024, 7 }, { 8192, 2048 }, { 4097, 1 }, { 1, 1 }, { 20000, 20000 } };
    for (const TestCard& card : c_cards)
    {
      PretendCard pretend(card.widthMost, card.heightMost, card.textureCaps, card.aspectRatioMost);
      D3DCAPS9 caps;
      REQUIRE(GetTestDevice()->GetDeviceCaps(&caps) == D3D_OK);
      REQUIRE(caps.MaxTextureWidth == card.widthMost);
      for (const auto& size : sizes)
      {
        for (UINT cMipLevels : { 1u, 0u })
        {
          CAPTURE(std::string(card.szName));
          CAPTURE(size[0]);
          CAPTURE(size[1]);
          CAPTURE(cMipLevels);
          UINT widthOld = size[0], heightOld = size[1], cLevelsOld = cMipLevels;
          D3DFORMAT format = D3DFMT_A8R8G8B8;
          REQUIRE(D3DXCheckTextureRequirements(GetTestDevice(), &widthOld, &heightOld, &cLevelsOld, 0, &format, D3DPOOL_MANAGED) == D3D_OK);
          int width = size[0], height = size[1];
          FitTextureSize(caps, cMipLevels != 1, width, height);
          CHECK(width == (int)widthOld);
          CHECK(height == (int)heightOld);
        }
      }
    }
  }

  TEST_CASE("the size rule itself")
  {
    D3DCAPS9 caps = {};
    int width = 5000, height = 300;
    FitTextureSize(caps, false, width, height);   // a card that names no limit
    CHECK(width == 5000);
    CHECK(height == 300);
    caps.MaxTextureWidth = caps.MaxTextureHeight = 4096;
    FitTextureSize(caps, false, width, height);
    CHECK(width == 4096);
    CHECK(height == 300);
    caps.TextureCaps = D3DPTEXTURECAPS_POW2 | D3DPTEXTURECAPS_NONPOW2CONDITIONAL;
    FitTextureSize(caps, false, width, height);
    CHECK(height == 300);
    FitTextureSize(caps, true, width, height);
    CHECK(height == 512);
    caps.MaxTextureAspectRatio = 4;
    FitTextureSize(caps, false, width, height);
    CHECK(width == 2048);
    CHECK(height == 512);
  }

  TEST_CASE("a texture from a file is the one D3DX makes: pool, usage, format, size, small versions and pixels")
  {
    for (const char* szName : c_files)
    {
      const std::vector<BYTE> file = ReadTestPicture(szName);
      D3DXIMAGE_INFO info;
      REQUIRE(GetOldInfo(file, info) == D3D_OK);
      for (int shift = 0; shift < 2; shift++)
      {
        const int width = std::max(1u, info.Width >> shift), height = std::max(1u, info.Height >> shift);
        for (UINT cMipLevels : { 1u, 0u })
        {
          for (bool bBlackIsClear : { false, true })
          {
            CAPTURE(std::string(szName));
            CAPTURE(width);
            CAPTURE(height);
            CAPTURE(cMipLevels);
            CAPTURE(bBlackIsClear);
            IDirect3DTexture9* pold = MakeOldTexture(file, width, height, bBlackIsClear, cMipLevels);
            IDirect3DTexture9* pnew = NULL;
            REQUIRE(pold != NULL);
            REQUIRE(CreatePictureTexture(GetTestDevice(), file.data(), file.size(),
                                         MakeOptions(width, height, bBlackIsClear, (int)cMipLevels), &pnew) == S_OK);
            D3DSURFACE_DESC descOld, descNew;
            REQUIRE(pold->GetLevelDesc(0, &descOld) == D3D_OK);
            REQUIRE(pnew->GetLevelDesc(0, &descNew) == D3D_OK);
            CHECK(descNew.Pool == descOld.Pool);
            CHECK(descNew.Usage == descOld.Usage);
            CHECK(descNew.Type == descOld.Type);
            CHECK(descNew.Format == GetExpectedFormat(descOld.Format));
            CHECK(pnew->GetLevelCount() == pold->GetLevelCount());
            CheckSame(TakeTexture(pold), GetPictureOf(pnew), shift != 0);
            CHECK(pold->Release() == 0);
            CHECK(pnew->Release() == 0);
          }
        }
      }
    }
  }

  TEST_CASE("16 bits with see-through black become 32 bits")
  {
    const std::vector<BYTE> file = ReadTestPicture("oddR5G6B5.dds");
    for (bool bBlackIsClear : { false, true })
    {
      IDirect3DTexture9* pold = MakeOldTexture(file, 37, 23, bBlackIsClear, 1);
      IDirect3DTexture9* pnew = NULL;
      REQUIRE(pold != NULL);
      REQUIRE(CreatePictureTexture(GetTestDevice(), file.data(), file.size(), MakeOptions(37, 23, bBlackIsClear), &pnew) == S_OK);
      const D3DFORMAT format = bBlackIsClear ? D3DFMT_A8R8G8B8 : D3DFMT_R5G6B5;
      CHECK(TakeTexture(pold).format == format);
      CHECK(TakeTexture(pnew).format == format);
      pold->Release();
      pnew->Release();
    }
  }

  TEST_CASE("a picture that is too large for the card is made to fit, as D3DX does it")
  {
    const std::vector<BYTE> file = ReadTestPicture("odd32.png");   // 37 x 23
    const TestCard cards[] = { { "tiny", 16, 16, 0, 0 }, { "tiny power of 2", 32, 32, D3DPTEXTURECAPS_POW2, 0 },
                               { "power of 2 for small versions", 64, 64, D3DPTEXTURECAPS_POW2 | D3DPTEXTURECAPS_NONPOW2CONDITIONAL, 0 },
                               { "square", 64, 64, D3DPTEXTURECAPS_SQUAREONLY, 0 } };
    for (const TestCard& card : cards)
    {
      CAPTURE(std::string(card.szName));
      PretendCard pretend(card.widthMost, card.heightMost, card.textureCaps, card.aspectRatioMost);
      for (UINT cMipLevels : { 1u, 0u })
      {
        CAPTURE(cMipLevels);
        const OldPicture before = LoadOldPicture(file, 37, 23, true, cMipLevels);
        IDirect3DTexture9* pnew = NULL;
        REQUIRE(CreatePictureTexture(GetTestDevice(), file.data(), file.size(), MakeOptions(37, 23, true, (int)cMipLevels), &pnew) == S_OK);
        CheckSame(before, GetPictureOf(pnew), true);
        pnew->Release();
      }
    }
  }

  TEST_CASE("a damaged file gives an error and no texture")
  {
    std::vector<BYTE> file = ReadTestPicture("odd32.png");
    file.resize(file.size() / 2);
    IDirect3DTexture9* ptexture = (IDirect3DTexture9*)1;
    CHECK(FAILED(CreatePictureTexture(GetTestDevice(), file.data(), file.size(), MakeOptions(37, 23), &ptexture)));
    CHECK(ptexture == NULL);
    ptexture = (IDirect3DTexture9*)1;
    CHECK(FAILED(CreatePictureTexture(GetTestDevice(), NULL, 0, MakeOptions(37, 23), &ptexture)));
    CHECK(ptexture == NULL);
    CHECK(FAILED(CreatePictureTexture(GetTestDevice(), file.data(), file.size(), MakeOptions(-1, 23), &ptexture)));
  }

  TEST_CASE("the texture in place of a damaged picture has its size and is see-through all over")
  {
    for (const auto& size : { WinPoint(37, 23), WinPoint(1, 1), WinPoint(0, 0) })
    {
      IDirect3DTexture9* ptexture = NULL;
      REQUIRE(CreateBlankTexture(GetTestDevice(), size.X(), size.Y(), &ptexture) == S_OK);
      const OldPicture blank = TakeTexture(ptexture);
      CHECK(blank.format == D3DFMT_A8R8G8B8);
      REQUIRE(blank.levels.size() == 1);
      CHECK(blank.levels[0].width == std::max(1, (int)size.X()));
      CHECK(blank.levels[0].height == std::max(1, (int)size.Y()));
      CHECK(std::count(blank.levels[0].pixels.begin(), blank.levels[0].pixels.end(), 0) == (int)blank.levels[0].pixels.size());
      ptexture->Release();
    }
  }

  TEST_CASE("a texture shrinks into another as with D3DX")
  {
    for (D3DFORMAT format : { D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8 })
    {
      const bool bBlackIsClear = format == D3DFMT_A1R5G5B5 || format == D3DFMT_A8R8G8B8;
      const int pitch = 300 * GetOldPixelBytes(format);
      const std::vector<BYTE> pixels = MakePixels(format, 300, 200, pitch);
      IDirect3DTexture9* pfrom = MakeEmptyTexture(format, 300, 200);
      IDirect3DTexture9* pto   = MakeEmptyTexture(format, 75, 50);
      Fill(pfrom, pixels, pitch);
      IDirect3DSurface9* psurfaceFrom = GetSurface(pfrom);
      IDirect3DSurface9* psurfaceTo   = GetSurface(pto);
      CAPTURE(format);
      CHECK(ResizeSurface(psurfaceFrom, bBlackIsClear, psurfaceTo) == S_OK);
      CheckSame(ShrinkOldTexture(format, 300, 200, pitch, pixels.data(), 75, 50, bBlackIsClear), GetPictureOf(pto), true);

      // Nothing stays locked, and a target of another format is refused
      D3DLOCKED_RECT locked;
      CHECK(psurfaceFrom->LockRect(&locked, NULL, 0) == D3D_OK);
      CHECK(psurfaceFrom->UnlockRect() == D3D_OK);
      IDirect3DTexture9* pother = MakeEmptyTexture(format == D3DFMT_R5G6B5 ? D3DFMT_A8R8G8B8 : D3DFMT_R5G6B5, 75, 50);
      IDirect3DSurface9* psurfaceOther = GetSurface(pother);
      CHECK(FAILED(ResizeSurface(psurfaceFrom, bBlackIsClear, psurfaceOther)));
      psurfaceOther->Release();
      psurfaceFrom->Release();
      psurfaceTo->Release();
      pother->Release();
      pfrom->Release();
      pto->Release();
    }
  }

  TEST_CASE("many pictures shrunk on several threads come out as with D3DX")
  {
    // The surfaces decide themselves what goes to the ShrinkBatch: here the ones of 16 bits, and not every tenth, of 32.
    TRef<IObject> pmemory = new IObject();
    const D3DFORMAT formats[] = { D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_A8R8G8B8 };
    std::vector<BYTE> pixels[3];
    for (int i = 0; i < 3; i++)
      pixels[i] = MakePixels(formats[i], 1024, 512, 1024 * GetOldPixelBytes(formats[i]));

    UseEngineDevice(GetTestDevice(), true);
    CVRAMManager::Get()->Initialise();
    DWORD& dwMaxTextureSize = CD3DDevice9::Get()->GetDeviceSetupParams()->dwMaxTextureSize;
    const DWORD dwMaxTextureSizeOld = dwMaxTextureSize;
    std::vector<TRef<PrivateSurface>> surfaces;
    const auto getFormat = [&](int i) { return i % 10 == 9 ? 2 : i % 2; };
    {
      ShrinkBatch batch;
      for (int i = 0; i < 40; i++)
      {
        const D3DFORMAT format = formats[getFormat(i)];
        dwMaxTextureSize = 512 >> (i % 3);
        surfaces.push_back(CreatePrivateSurface(NULL, new PixelFormat(format), WinPoint(1024, 512), 1024 * GetOldPixelBytes(format),
                                                pixels[getFormat(i)].data(), pmemory, false, Color(0, 0, 0)));
      }
    }
    dwMaxTextureSize = dwMaxTextureSizeOld;
    for (int i = 0; i < 40; i++)
    {
      CAPTURE(i);
      const D3DFORMAT format = formats[getFormat(i)];
      const int shift = i % 3 + 1, width = 1024 >> shift, height = 512 >> shift, bytes = GetOldPixelBytes(format);
      REQUIRE(surfaces[i]->GetSize() == WinPoint(width, height));
      D3DLOCKED_RECT locked;
      REQUIRE(CVRAMManager::Get()->LockTexture(surfaces[i]->GetTexHandle(), &locked, D3DLOCK_READONLY) == D3D_OK);
      Picture picture;
      picture.format = CVRAMManager::Get()->GetTextureFormat(surfaces[i]->GetTexHandle());
      picture.levels.push_back(PictureLevel{ width, height, width * bytes, 0 });
      for (int y = 0; y < height; y++)
        picture.pixels.insert(picture.pixels.end(), (BYTE*)locked.pBits + y * locked.Pitch, (BYTE*)locked.pBits + y * locked.Pitch + width * bytes);
      CVRAMManager::Get()->UnlockTexture(surfaces[i]->GetTexHandle());
      CheckSame(ShrinkOldTexture(format, 1024, 512, 1024 * bytes, pixels[getFormat(i)].data(), width, height, false), picture, true);
    }
    surfaces.clear();
    CVRAMManager::Get()->Shutdown();
    UseEngineDevice(NULL, false);
  }
}
