// Picture formats (src/engine/pixelformat.cpp): which bits of a pixel hold which color, for each format the game uses.
#include <pixelformat.h>
#include "doctest/doctest.h"

static void CheckMasks(D3DFORMAT format, uint32_t bits, uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha)
{
  TRef<PixelFormat> ppf = new PixelFormat(format);
  CHECK(ppf->PixelBits() == bits);
  CHECK(ppf->PixelBytes() == bits / 8);
  CHECK(ppf->RedMask() == red);
  CHECK(ppf->GreenMask() == green);
  CHECK(ppf->BlueMask() == blue);
  CHECK(ppf->AlphaMask() == alpha);
  CHECK(ppf->GetD3DFormat() == format);
}

TEST_SUITE("Picture formats")
{
  TEST_CASE("each format has its color masks")
  {
    CheckMasks(D3DFMT_X8R8G8B8, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0x00000000);
    CheckMasks(D3DFMT_A8R8G8B8, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    CheckMasks(D3DFMT_R5G6B5,   16, 0xF800,     0x07E0,     0x001F,     0x0000);
    CheckMasks(D3DFMT_A1R5G5B5, 16, 0x7C00,     0x03E0,     0x001F,     0x8000);
    CheckMasks(D3DFMT_A8L8,     16, 0x00FF,     0x00FF,     0x00FF,     0xFF00);
  }

  TEST_CASE("a format made from masks finds its Direct3D format")
  {
    TRef<PixelFormat> ppf565  = new PixelFormat(16, 0xF800, 0x07E0, 0x001F, 0);
    TRef<PixelFormat> ppf1555 = new PixelFormat(16, 0x7C00, 0x03E0, 0x001F, 0x8000);
    TRef<PixelFormat> ppf888  = new PixelFormat(32, 0xFF0000, 0xFF00, 0xFF, 0);
    TRef<PixelFormat> ppf8888 = new PixelFormat(32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000);
    CHECK(ppf565->GetD3DFormat() == D3DFMT_R5G6B5);
    CHECK(ppf1555->GetD3DFormat() == D3DFMT_A1R5G5B5);
    CHECK(ppf888->GetD3DFormat() == D3DFMT_X8R8G8B8);
    CHECK(ppf8888->GetD3DFormat() == D3DFMT_A8R8G8B8);
  }

  TEST_CASE("a pixel is put together at the right bits, and is never see-through")
  {
    TRef<PixelFormat> ppf565  = new PixelFormat(D3DFMT_R5G6B5);
    TRef<PixelFormat> ppf8888 = new PixelFormat(D3DFMT_A8R8G8B8);
    CHECK(ppf565->MakePixel(31, 0, 0).Value() == 0xF800);
    CHECK(ppf565->MakePixel(0, 63, 0).Value() == 0x07E0);
    CHECK(ppf565->MakePixel(0, 0, 31).Value() == 0x001F);
    CHECK(ppf8888->MakePixel(0x12, 0x34, 0x56).Value() == 0xFF123456);
  }
}
