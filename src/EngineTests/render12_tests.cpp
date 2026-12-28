// The DirectX 12 library (src\render12), drawing offscreen on Microsoft's software graphics card.
// Every picture is checked twice: against what it should be, worked out here pixel by pixel, and against a saved picture.
// To save them again after a change that is meant to be seen, set RENDER12_SAVE to a folder and run the tests; look at each one
// before it replaces the old one in src\EngineTests\pictures.
#include "doctest/doctest.h"
#include "../render12/Render12.h"

#include <windows.h>
#include <psapi.h>
#include <d3d12.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

using namespace render12;

namespace {

const uint32_t c_background = 0xff203040;

// Windows' 32-bit debug layer crashes as soon as any texture is created (src\render12\README.md), so only the 64-bit run has it.
// The suite's name says so in every report.
#ifdef _WIN64
const bool c_debugLayer = true;
#define SUITE_NAME "DirectX 12"
#else
const bool c_debugLayer = false;
#define SUITE_NAME "DirectX 12, WITHOUT the debug layer (it crashes in 32-bit; run tools\\render12-tests-64bit.cmd too)"
#endif

std::wstring ProgramFolder()
{
  wchar_t path[1024] = {};
  GetModuleFileNameW(NULL, path, 1024);
  const std::wstring result = path;
  return result.substr(0, result.find_last_of(L'\\') + 1);
}

// All the tests share one, because starting it with the debug layer takes a second or more
Renderer* Start()
{
  static std::unique_ptr<Renderer> renderer;
  if (!renderer)
  {
    Options options;
    options.warpPath = ProgramFolder() + L"WARP\\d3d10warp.dll";
    options.debugLayer = c_debugLayer;
    renderer = Renderer::Create(options);
  }
  renderer->TakeDebugMessages();    // what an earlier test already reported
  return renderer.get();
}

// The checks below compare texts, not true or false, because the test report shows only the two sides of a failed check

// The debug layer, where it is on, must have nothing to say, not even a warning
void CheckNoComplaints(Renderer& renderer)
{
  std::string debugLayerSays;
  for (const DebugMessage& message : renderer.TakeDebugMessages())
    debugLayerSays += message.text + " ";
  CHECK(debugLayerSays == "");
}

int Channel(uint32_t color, int shift) { return (color >> shift) & 0xff; }

// The largest difference in any channel
int Difference(uint32_t a, uint32_t b)
{
  int result = 0;
  for (int shift = 0; shift < 32; shift += 8)
    result = std::max(result, abs(Channel(a, shift) - Channel(b, shift)));
  return result;
}

// How many pixels differ by more than allowed, and where the first one is
int CountDifferent(const Picture& a, const Picture& b, int allowed, std::string& first)
{
  REQUIRE(a.width == b.width);
  REQUIRE(a.height == b.height);
  int count = 0;
  for (int y = 0; y < a.height; y++)
    for (int x = 0; x < a.width; x++)
      if (Difference(a.At(x, y), b.At(x, y)) > allowed && count++ == 0)
      {
        char text[100];
        sprintf_s(text, "first at %d,%d: %08X and %08X", x, y, a.At(x, y), b.At(x, y));
        first = text;
      }
  return count;
}

void CheckSame(const char* what, const Picture& got, const Picture& expected, int allowed)
{
  std::string first;
  const int count = CountDifferent(got, expected, allowed, first);
  const std::string wrong = count == 0 ? "" : std::string(what) + ": " + std::to_string(count) + " pixels differ, " + first;
  CHECK(wrong == "");
}

// 32-bit .bmp files, top row first
const DWORD c_bitmapHeader = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

bool SaveBitmap(const std::wstring& path, const Picture& picture)
{
  const DWORD size = (DWORD)picture.pixels.size() * 4;
  BITMAPFILEHEADER file = {};
  file.bfType = 0x4d42;
  file.bfOffBits = c_bitmapHeader;
  file.bfSize = c_bitmapHeader + size;
  BITMAPINFOHEADER info = {};
  info.biSize = sizeof(info);
  info.biWidth = picture.width;
  info.biHeight = -picture.height;
  info.biPlanes = 1;
  info.biBitCount = 32;
  info.biSizeImage = size;
  FILE* out = NULL;
  if (_wfopen_s(&out, path.c_str(), L"wb") != 0)
    return false;
  const bool ok = fwrite(&file, sizeof(file), 1, out) == 1 && fwrite(&info, sizeof(info), 1, out) == 1
    && fwrite(picture.pixels.data(), 1, size, out) == size;
  return fclose(out) == 0 && ok;
}

bool LoadSaved(const std::wstring& name, Picture& picture)
{
  const HRSRC resource = FindResourceW(NULL, name.c_str(), MAKEINTRESOURCEW(10));   // RT_RCDATA
  if (!resource)
    return false;
  const BYTE* bytes = (const BYTE*)LockResource(LoadResource(NULL, resource));
  const DWORD size = SizeofResource(NULL, resource);
  BITMAPINFOHEADER info;
  if (!bytes || size < c_bitmapHeader)
    return false;
  memcpy(&info, bytes + sizeof(BITMAPFILEHEADER), sizeof(info));
  if (info.biBitCount != 32 || info.biWidth <= 0 || info.biHeight >= 0
      || size != c_bitmapHeader + (ULONGLONG)info.biWidth * -info.biHeight * 4)
    return false;
  picture.width = info.biWidth;
  picture.height = -info.biHeight;
  picture.pixels.resize((size_t)picture.width * picture.height);
  memcpy(picture.pixels.data(), bytes + c_bitmapHeader, picture.pixels.size() * 4);
  return true;
}

// allowed: 0 where every pixel is one flat color or one texel; 1 where the card works out in-between colors, which another
// processor may round the other way
void CheckSaved(const wchar_t* name, const Picture& got, int allowed)
{
  const std::wstring file = std::wstring(name) + L".bmp";
  wchar_t folder[1024] = {};
  if (GetEnvironmentVariableW(L"RENDER12_SAVE", folder, 1024) != 0)
    CHECK(SaveBitmap(std::wstring(folder) + L"\\" + file, got));

  Picture saved;
  std::string first, wrong;
  if (!LoadSaved(name, saved))
    wrong = "there is no usable saved picture";
  else if (saved.width != got.width || saved.height != got.height)
    wrong = "the saved picture has another size";
  else if (const int count = CountDifferent(got, saved, allowed, first))
    wrong = std::to_string(count) + " pixels differ from the saved picture, " + first;
  CHECK(wrong == "");
  if (wrong != "")
    SaveBitmap(ProgramFolder() + file, got);    // this run's, beside the program
}

// Two triangles, from the top left corner to the bottom right one
void AddRectangle(std::vector<FlatVertex>& triangles, float x0, float y0, float x1, float y1,
                  float u0, float v0, float u1, float v1, uint32_t color)
{
  const FlatVertex corners[] =
  {
    { x0, y0, 0, 1, color, u0, v0 }, { x1, y0, 0, 1, color, u1, v0 }, { x0, y1, 0, 1, color, u0, v1 }, { x1, y1, 0, 1, color, u1, v1 },
  };
  const int order[] = { 0, 1, 2, 2, 1, 3 };
  for (int i : order)
    triangles.push_back(corners[i]);
}

Picture Filled(int width, int height, uint32_t color)
{
  Picture picture;
  picture.width = width;
  picture.height = height;
  picture.pixels.assign((size_t)width * height, color);
  return picture;
}

}

TEST_SUITE_BEGIN(SUITE_NAME);

TEST_CASE("it draws on Microsoft's software card, the pinned one, and on no other")
{
  Renderer* const renderer = Start();
  CHECK(renderer->IsSoftware());
  CHECK(renderer->CardName() == "Microsoft Basic Render Driver");
  const std::wstring expected = ProgramFolder() + L"WARP\\d3d10warp.dll";
  CHECK(_wcsicmp(renderer->WarpPath().c_str(), expected.c_str()) == 0);

  // Windows has one too; it must not be the one drawing
  const Target target = renderer->CreateTarget(4, 4, 1, c_background);
  renderer->Clear(target);
  renderer->Read(target);
  HMODULE modules[1024];
  DWORD size = 0;
  REQUIRE(EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &size));
  int warps = 0;
  for (DWORD i = 0; i < std::min<DWORD>(size / sizeof(HMODULE), 1024); i++)
  {
    wchar_t name[MAX_PATH] = {};
    GetModuleBaseNameW(GetCurrentProcess(), modules[i], name, MAX_PATH);
    if (_wcsicmp(name, L"d3d10warp.dll") == 0)
      warps++;
  }
  CHECK(warps == 1);
  CheckNoComplaints(*renderer);
}

TEST_CASE("a WARP that doesn't load is an error, never a quiet switch to another")
{
  Options options;
  options.warpPath = ProgramFolder() + L"WARP\\missing.dll";
  CHECK_THROWS_AS(Renderer::Create(options), Error);
}

TEST_CASE("the debug layer is on, and reports a mistake made on purpose" * doctest::skip(!c_debugLayer))
{
  Renderer* const renderer = Start();
  const std::string debugLayer = renderer->DebugLayerOn() ? "on"
    : "NOT AVAILABLE on this PC, so none of these tests could look for DirectX 12 mistakes. It comes with Windows' optional Graphics Tools";
  REQUIRE(debugLayer == "on");
  CheckNoComplaints(*renderer);

  // A buffer can't be two rows high
  D3D12_HEAP_PROPERTIES heap = {};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC desc = {};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  desc.Width = 256;
  desc.Height = 2;
  desc.DepthOrArraySize = 1;
  desc.MipLevels = 1;
  desc.SampleDesc.Count = 1;
  desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  ID3D12Resource* resource = NULL;
  CHECK(FAILED(renderer->Device()->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, NULL,
                                                           __uuidof(ID3D12Resource), (void**)&resource)));
  const std::vector<DebugMessage> messages = renderer->TakeDebugMessages();
  REQUIRE(!messages.empty());
  CHECK(messages[0].error);
  CHECK(renderer->TakeDebugMessages().empty());
}

TEST_CASE("clearing fills every pixel with the color")
{
  Renderer* const renderer = Start();
  const uint32_t color = 0x80ff4010;    // four different channels, so none can be swapped
  for (int samples : { 1, 4 })
  {
    const Target target = renderer->CreateTarget(37, 16, samples, color);
    renderer->Clear(target);
    const Picture picture = renderer->Read(target);
    CheckSame("cleared", picture, Filled(37, 16, color), 0);
    CheckSaved(L"render12_clear", picture, 0);
  }
  // A new target needs no clearing: its memory may be some earlier picture's, and none of that may show
  CheckSame("new", renderer->Read(renderer->CreateTarget(37, 16, 1, color)), Filled(37, 16, color), 0);
  CheckNoComplaints(*renderer);
}

TEST_CASE("a triangle covers the pixels DirectX 9 would, with its corner colors blended across")
{
  Renderer* const renderer = Start();
  const Target target = renderer->CreateTarget(64, 64, 1, c_background);
  renderer->Clear(target);
  renderer->Draw(target, DrawSettings(), {
    {  8,  8, 0, 1, 0xffff0000, 0, 0 },
    { 56,  8, 0, 1, 0xff00ff00, 0, 0 },
    {  8, 56, 0, 1, 0xff0000ff, 0, 0 } });
  const Picture picture = renderer->Read(target);

  // In DirectX 9 a pixel's middle is a whole number. The top and left edges belong to the triangle; the slanted one doesn't.
  Picture expected = Filled(64, 64, c_background);
  for (int y = 8; y < 64; y++)
    for (int x = 8; x + y < 64; x++)
    {
      const float green = (x - 8) / 48.0f, blue = (y - 8) / 48.0f, red = 1 - green - blue;
      expected.pixels[y * 64 + x] = 0xff000000 | (uint32_t)(red * 255 + 0.5f) << 16 | (uint32_t)(green * 255 + 0.5f) << 8
        | (uint32_t)(blue * 255 + 0.5f);
    }
  CheckSame("triangle", picture, expected, 1);
  CheckSaved(L"render12_triangle", picture, 1);
  CheckNoComplaints(*renderer);
}

TEST_CASE("a textured square shows each texel where it belongs")
{
  Renderer* const renderer = Start();
  std::vector<uint32_t> texels(8 * 8);
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++)
      texels[y * 8 + x] = 0xff000000 | (x * 32 + 16) << 16 | (y * 32 + 16) << 8 | ((x + y) % 2 ? 0xe0 : 0x20);
  const Texture texture = renderer->CreateTexture(8, 8, texels.data());

  // Once at its own size and once 4 times larger, moved half a pixel up and left as the game's own code does for DirectX 9
  std::vector<FlatVertex> square;
  AddRectangle(square, 4 - 0.5f, 5 - 0.5f, 12 - 0.5f, 13 - 0.5f, 0, 0, 1, 1, 0xffffffff);
  AddRectangle(square, 20 - 0.5f, 6 - 0.5f, 52 - 0.5f, 38 - 0.5f, 0, 0, 1, 1, 0xffffffff);
  DrawSettings settings;
  settings.fill = Fill::Nearest;
  settings.texture = texture;
  const Target target = renderer->CreateTarget(60, 44, 1, c_background);
  renderer->Clear(target);
  renderer->Draw(target, settings, square);
  const Picture picture = renderer->Read(target);

  Picture expected = Filled(60, 44, c_background);
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++)
    {
      if (x < 8 && y < 8)
        expected.pixels[(y + 5) * 60 + x + 4] = texels[y * 8 + x];
      expected.pixels[(y + 6) * 60 + x + 20] = texels[y / 4 * 8 + x / 4];
    }
  CheckSame("square", picture, expected, 0);
  CheckSaved(L"render12_square", picture, 0);

  // At its own size, blending between texels must change nothing: each pixel is in the middle of one texel
  settings.fill = Fill::Smooth;
  square.resize(6);
  const Target smooth = renderer->CreateTarget(60, 44, 1, c_background);
  renderer->Clear(smooth);
  renderer->Draw(smooth, settings, square);
  const Picture blended = renderer->Read(smooth);
  int wrong = 0;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++)
      wrong += Difference(blended.At(x + 4, y + 5), texels[y * 8 + x]) > 1;
  CHECK(wrong == 0);
  CheckNoComplaints(*renderer);
}

namespace {

// A small letter sheet. '#' is solid and '+' half solid, as at the edge of a rounded letter. The ink reaches the left and top edge
// of its cell, where a letter in the wrong place would show.
const int c_letterRows = 7;
struct Letter { char name; const char* rows[c_letterRows]; };
const Letter c_letters[] =
{
  { 'H', { "#   # ", "#   # ", "#   # ", "##### ", "#   # ", "#   # ", "#   # " } },
  { 'E', { "##### ", "#     ", "#     ", "####  ", "#     ", "#     ", "##### " } },
  { 'L', { "#     ", "#     ", "#     ", "#     ", "#     ", "#     ", "##### " } },
  { 'I', { "# ", "# ", "# ", "# ", "# ", "# ", "# " } },
  { 'U', { "#   # ", "#   # ", "#   # ", "#   # ", "#   # ", "#+ +# ", "+###+ " } },
  { 'M', { "#   # ", "## ## ", "#+#+# ", "# # # ", "#   # ", "#   # ", "#   # " } },
  { 'R', { "####+ ", "#  +# ", "#  +# ", "####+ ", "# #+  ", "#  #+ ", "#  +# " } },
  { 'N', { "#   # ", "##  # ", "#+# # ", "# #+# ", "#  ## ", "#   # ", "#   # " } },
  { ' ', { "   ", "   ", "   ", "   ", "   ", "   ", "   " } },
};
const int c_sheetWidth = 64, c_sheetHeight = 8;

struct LetterSheet
{
  std::vector<uint8_t> solidness = std::vector<uint8_t>(c_sheetWidth * c_sheetHeight);
  int                  left[256] = {}, width[256] = {};

  LetterSheet()
  {
    int x = 0;
    for (const Letter& letter : c_letters)
    {
      const int columns = (int)strlen(letter.rows[0]);
      REQUIRE(x + columns <= c_sheetWidth);
      left[letter.name] = x;
      width[letter.name] = columns;
      for (int row = 0; row < c_letterRows; row++)
        for (int column = 0; column < columns; column++)
          solidness[row * c_sheetWidth + x + column] = letter.rows[row][column] == '#' ? 255 : letter.rows[row][column] == '+' ? 128 : 0;
      x += columns;
    }
  }
};

// One line of letters with its corner at x,y, drawn as the game's font code does (src\engine\font.cpp)
Picture DrawLetters(Renderer& renderer, const LetterSheet& sheet, const char* text, int x, int y, uint32_t color,
                    int width, int height, int samples, Placement placement)
{
  DrawSettings settings;
  settings.fill = Fill::Letters;
  settings.blend = Blend::SourceAlpha;
  settings.placement = placement;
  settings.texture = renderer.CreateLetterSheet(c_sheetWidth, c_sheetHeight, sheet.solidness.data());

  std::vector<FlatVertex> triangles;
  for (const char* letter = text; *letter; letter++)
  {
    const int left = sheet.left[(BYTE)*letter], columns = sheet.width[(BYTE)*letter];
    // The game's own texture positions for its sharp fonts: half a texel in, because of where DirectX 9 has a pixel's middle
    AddRectangle(triangles, (float)x, (float)y, (float)(x + columns), (float)(y + c_letterRows),
                 (left + 0.5f) / c_sheetWidth, 0.5f / c_sheetHeight,
                 (left + columns + 0.5f) / c_sheetWidth, (c_letterRows + 0.5f) / c_sheetHeight, color);
    x += columns;
  }
  const Target target = renderer.CreateTarget(width, height, samples, c_background);
  renderer.Clear(target);
  renderer.Draw(target, settings, triangles);
  return renderer.Read(target);
}

Picture ExpectedLetters(const LetterSheet& sheet, const char* text, int x, int y, uint32_t color, int width, int height)
{
  Picture picture = Filled(width, height, c_background);
  for (const char* letter = text; *letter; letter++)
    for (int column = 0; column < sheet.width[(BYTE)*letter]; column++, x++)
      for (int row = 0; row < c_letterRows; row++)
      {
        const float solid = sheet.solidness[row * c_sheetWidth + sheet.left[(BYTE)*letter] + column] / 255.0f * Channel(color, 24) / 255;
        uint32_t& pixel = picture.pixels[(size_t)(y + row) * width + x];
        uint32_t blended = 0;
        for (int shift = 0; shift < 32; shift += 8)
        {
          const float source = shift == 24 ? solid * 255 : (float)Channel(color, shift);
          blended |= (uint32_t)(source * solid + Channel(pixel, shift) * (1 - solid) + 0.5f) << shift;
        }
        pixel = blended;
      }
  return picture;
}

}

TEST_CASE("letters with 4x edge smoothing are identical to letters without")
{
  Renderer* const renderer = Start();
  const LetterSheet sheet;
  const char* text = "HELIUM RUN";
  const uint32_t color = 0xe0ffd040;    // slightly see-through

  // A small target, then the far corner of a large one, where rounding is at its worst. Neither is a round number.
  const struct { int width, height, x, y; } places[] = { { 67, 19, 5, 6 }, { 2563, 1441, 2505, 1433 } };
  for (const auto& place : places)
  {
    CAPTURE(place.width);
    const auto draw = [&](int samples, Placement placement)
    {
      return DrawLetters(*renderer, sheet, text, place.x, place.y, color, place.width, place.height, samples, placement);
    };
    const Picture off = draw(1, Placement::WholePixels);
    const Picture on = draw(4, Placement::WholePixels);
    CheckSame("4x against off", on, off, 0);
    CheckSame("off against worked out", off, ExpectedLetters(sheet, text, place.x, place.y, color, place.width, place.height), 1);

    // Without smoothing, moving the texture back gives what moving the letters forward does: DirectX 9's letters
    CheckSame("whole pixels against shifted", off, draw(1, Placement::Shifted), 0);

    // The comparison can fail: letters moved half a pixel, as everything else is, do change at 4x
    std::string first;
    CHECK(CountDifferent(draw(4, Placement::Shifted), off, 8, first) > 20);

    if (place.width == places[0].width)
      CheckSaved(L"render12_letters", on, 1);
  }
  CheckNoComplaints(*renderer);
}

TEST_CASE("a flattened triangle keeps its perspective, on two target sizes in one frame")
{
  Renderer* const renderer = Start();
  // Each texel holds its own position: across in red, down in green. Blue is a checkerboard, to look at.
  std::vector<uint32_t> texels(256 * 256);
  for (int y = 0; y < 256; y++)
    for (int x = 0; x < 256; x++)
      texels[y * 256 + x] = 0xff000000 | x << 16 | y << 8 | ((x / 32 + y / 32) % 2 ? 0xff : 0);

  // The texture positions keep every pixel's middle clear of the checkerboard's lines, where rounding could pick either side.
  // The first corner is near, the second 4 times as far away
  const std::vector<FlatVertex> triangle =
  {
    {  4,  6, 0.1f, 1.0f,  0xffffffff, 0.01f, 0.01f },
    { 60, 20, 0.8f, 0.25f, 0xffffffff, 0.98f, 0.01f },
    { 14, 58, 0.5f, 0.5f,  0xffffffff, 0.01f, 0.98f },
  };
  DrawSettings settings;
  settings.fill = Fill::Nearest;
  settings.texture = renderer->CreateTexture(256, 256, texels.data());
  const Target targets[] = { renderer->CreateTarget(64, 64, 1, c_background), renderer->CreateTarget(163, 90, 1, c_background) };
  // Large, small, large: the third draw must not use the second one's size
  renderer->Clear(targets[1]);
  renderer->Clear(targets[0]);
  renderer->Draw(targets[1], settings, triangle);
  renderer->Draw(targets[0], settings, triangle);
  std::vector<FlatVertex> lower = triangle;
  for (FlatVertex& corner : lower)
  {
    corner.x += 90;
    corner.y += 25;
  }
  renderer->Draw(targets[1], settings, lower);
  renderer->EndFrame();
  const Picture pictures[] = { renderer->Read(targets[0]), renderer->Read(targets[1]) };

  const auto check = [&](const Picture& picture, const std::vector<FlatVertex>& corners, int left, int top)
  {
    const auto side = [&](int a, int b, int x, int y)
    {
      return (corners[b].x - corners[a].x) * (y - corners[a].y) - (corners[b].y - corners[a].y) * (x - corners[a].x);
    };
    const float whole = side(0, 1, (int)corners[2].x, (int)corners[2].y);
    int inside = 0, wrong = 0, needPerspective = 0;
    for (int y = top; y < top + 64; y++)
      for (int x = left; x < left + 64; x++)
      {
        const float part[] = { side(1, 2, x, y) / whole, side(2, 0, x, y) / whole, side(0, 1, x, y) / whole };
        const float least = std::min(part[0], std::min(part[1], part[2]));
        if (fabsf(least) < 0.001f)
          continue;     // on an edge
        const uint32_t pixel = picture.At(x, y);
        if (least < 0)
        {
          wrong += pixel != c_background;
          continue;
        }
        float u = 0, v = 0, w = 0, flatU = 0;
        for (int i = 0; i < 3; i++)
        {
          u += part[i] * corners[i].rhw * corners[i].u;
          v += part[i] * corners[i].rhw * corners[i].v;
          w += part[i] * corners[i].rhw;
          flatU += part[i] * corners[i].u;
        }
        inside++;
        wrong += abs(Channel(pixel, 16) - (int)(u / w * 256)) > 1 || abs(Channel(pixel, 8) - (int)(v / w * 256)) > 1;
        needPerspective += fabsf(u / w - flatU) * 256 > 20;
      }
    CHECK(wrong == 0);
    CHECK(inside > 1200);
    CHECK(needPerspective > inside / 2);    // or a triangle without perspective would pass too
  };
  check(pictures[0], triangle, 0, 0);
  check(pictures[1], triangle, 0, 0);
  check(pictures[1], lower, 90, 25);
  CheckSaved(L"render12_perspective", pictures[1], 1);
  CheckNoComplaints(*renderer);
}

TEST_CASE("all graphics memory is given back at the end")
{
  Options options;
  options.warpPath = ProgramFolder() + L"WARP\\d3d10warp.dll";
  options.debugLayer = c_debugLayer;
  SUBCASE("from AMD's allocator") {}
  SUBCASE("straight from Windows") { options.plainMemory = true; }
  const std::unique_ptr<Renderer> renderer = Renderer::Create(options);
  // One of everything that takes memory: both kinds of texture, corners, targets with and without smoothing, and reading back
  const LetterSheet sheet;
  for (int samples : { 1, 4 })
    CheckSame("letters", DrawLetters(*renderer, sheet, "HELIUM", 2, 2, 0xffffffff, 64, 16, samples, Placement::WholePixels),
              ExpectedLetters(sheet, "HELIUM", 2, 2, 0xffffffff, 64, 16), 1);
  const uint32_t texel = 0xff00ff00;
  DrawSettings settings;
  settings.fill = Fill::Nearest;
  settings.texture = renderer->CreateTexture(1, 1, &texel);
  std::vector<FlatVertex> square;
  AddRectangle(square, 0, 0, 8, 8, 0, 0, 1, 1, 0xffffffff);
  const Target target = renderer->CreateTarget(8, 8, 1, c_background);
  renderer->Draw(target, settings, square);
  CHECK(renderer->Read(target).At(4, 4) == texel);
  renderer->Draw(target, settings, square);   // and one left unfinished

  CHECK(renderer->ReleaseAll() == 0);
  CheckNoComplaints(*renderer);
}

TEST_SUITE_END();
