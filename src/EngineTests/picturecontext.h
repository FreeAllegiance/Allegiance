// A context that paints a script's image into a picture file, with GDI+ and without a window or a card. To look at a screen that a
// script draws, and to see that it draws at all. Colors blend as the game's normal ones do; whatever is 3D is left out.
// Painting takes most of the time. Without it only the texts are collected, and where they are.
#pragma once

#include <enginep.h>
#include <font.h>
#include <VRAMManager.h>

#include <windows.h>
#include <objidl.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

class PictureContext : public Context {
public:
    // What was written, and where: the place of its box in pixels, y going down
    struct Text { std::string str; float x, y, width, height; };

private:
    ULONG_PTR                          m_token = 0;
    std::unique_ptr<Gdiplus::Bitmap>   m_pbitmap;
    std::unique_ptr<Gdiplus::Graphics> m_pgraphics;
    std::vector<Matrix2>               m_matrices;
    std::vector<Gdiplus::RectF>        m_scissors;
    int                                m_height;
    bool                               m_bYAxisInversion = true;
    std::vector<Text>                  m_texts;

    Matrix2& Mat() { return m_matrices.back(); }

    Gdiplus::PointF ToPicture(float x, float y)
    {
        const Point point = Mat().Transform(Point(x, y));
        return Gdiplus::PointF(point.X(), m_bYAxisInversion ? m_height - point.Y() : point.Y());
    }

    static BYTE ToByte(float value) { return (BYTE)(std::max(0.0f, std::min(1.0f, value)) * 255 + 0.5f); }
    static Gdiplus::Color ToColor(const Color& color)
    {
        return Gdiplus::Color(ToByte(color.A()), ToByte(color.R()), ToByte(color.G()), ToByte(color.B()));
    }

    static std::unique_ptr<Gdiplus::Bitmap> ReadSurface(Surface* psurface)
    {
        PrivateSurface* pprivate;
        CastTo(pprivate, psurface);
        const TEXHANDLE handle = pprivate->GetTexHandle();
        const WinPoint size = psurface->GetSize();
        D3DLOCKED_RECT locked;
        if (handle == INVALID_TEX_HANDLE || CVRAMManager::Get()->LockTextureToRead(handle, &locked) != D3D_OK)
            return nullptr;
        const D3DFORMAT format = CVRAMManager::Get()->GetTextureFormat(handle);
        std::unique_ptr<Gdiplus::Bitmap> pbitmap(new Gdiplus::Bitmap(size.X(), size.Y(), PixelFormat32bppARGB));
        Gdiplus::BitmapData data;
        const Gdiplus::Rect area(0, 0, size.X(), size.Y());
        pbitmap->LockBits(&area, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &data);
        for (int y = 0; y < size.Y(); y++) {
            const BYTE* pfrom = (const BYTE*)locked.pBits + y * locked.Pitch;
            DWORD* pto = (DWORD*)((BYTE*)data.Scan0 + y * data.Stride);
            for (int x = 0; x < size.X(); x++) {
                if (format == D3DFMT_A8R8G8B8)
                    pto[x] = ((const DWORD*)pfrom)[x];
                else if (format == D3DFMT_X8R8G8B8)
                    pto[x] = ((const DWORD*)pfrom)[x] | 0xFF000000;
                else {
                    const DWORD c = ((const WORD*)pfrom)[x];
                    pto[x] = format == D3DFMT_R5G6B5
                        ? 0xFF000000 | (c >> 11) << 19 | ((c >> 5) & 63) << 10 | (c & 31) << 3
                        : ((c >> 15) ? 0xFF000000 : 0) | ((c >> 10) & 31) << 19 | ((c >> 5) & 31) << 11 | (c & 31) << 3;
                }
            }
        }
        pbitmap->UnlockBits(&data);
        CVRAMManager::Get()->UnlockTexture(handle);
        return pbitmap;
    }

public:
    PictureContext(int width, int height, bool bPaints = true) :
        m_height(height)
    {
        m_matrices.push_back(Matrix2::GetIdentity());
        if (!bPaints)
            return;
        Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&m_token, &input, nullptr);
        m_pbitmap.reset(new Gdiplus::Bitmap(width, height, PixelFormat32bppARGB));
        m_pgraphics.reset(new Gdiplus::Graphics(m_pbitmap.get()));
        m_pgraphics->Clear(Gdiplus::Color(255, 0, 0, 0));
        m_pgraphics->SetSmoothingMode(Gdiplus::SmoothingModeNone);
        m_pgraphics->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
        m_pgraphics->SetInterpolationMode(Gdiplus::InterpolationModeBilinear);
        m_pgraphics->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    }
    ~PictureContext()
    {
        m_pgraphics.reset();
        m_pbitmap.reset();
        if (m_token)
            Gdiplus::GdiplusShutdown(m_token);
    }

    const std::vector<Text>& GetTexts() const { return m_texts; }

    // Millions of pixels, so the compiler makes it quick, unlike the rest of these tests
#pragma runtime_checks("", off)
#pragma optimize("gt", on)
    static unsigned int AddUp(const DWORD* pfrom, int count)
    {
        unsigned int sum = 0;
        for (int i = 0; i < count; i++)
            sum += ((pfrom[i] >> 16) & 255) + ((pfrom[i] >> 8) & 255) + (pfrom[i] & 255);
        return sum;
    }
#pragma optimize("", on)
#pragma runtime_checks("", restore)

    // How bright the picture is on the average, from 0 to 1
    float GetBrightness()
    {
        if (!m_pbitmap)
            return -1;
        const Gdiplus::Rect area(0, 0, m_pbitmap->GetWidth(), m_pbitmap->GetHeight());
        Gdiplus::BitmapData data;
        if (m_pbitmap->LockBits(&area, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok)
            return -1;
        double sum = 0;
        for (int y = 0; y < area.Height; y++)
            sum += AddUp((const DWORD*)((const BYTE*)data.Scan0 + y * data.Stride), area.Width);
        m_pbitmap->UnlockBits(&data);
        return (float)(sum / (3 * 255.0 * area.Width * area.Height));
    }

    // As a .png
    bool Save(const std::wstring& path)
    {
        const CLSID png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
        return m_pbitmap && m_pbitmap->Save(path.c_str(), &png) == Gdiplus::Ok;
    }

    void PushState() override { m_matrices.push_back(m_matrices.back()); }
    void PopState() override { m_matrices.pop_back(); }

    void SetMatrix(const Matrix2& mat) override { Mat() = mat; }
    void Multiply(const Matrix2& mat) override { Mat().PreMultiply(mat); }
    void Multiply(const Matrix& mat) override {}
    void Rotate(float angle) override { Mat().PreRotate(angle); }
    void Translate(const Point& point) override { Mat().PreTranslate(point); }
    void Translate(const Vector& vec) override { Mat().PreTranslate(Point(vec.X(), vec.Y())); }
    void Scale(const Point& point) override { Mat().PreScale(point); }
    void Scale(const Vector& vec) override { Mat().PreScale(Point(vec.X(), vec.Y())); }
    void Scale2(float scale) override { Mat().PreScale(scale); }
    void Scale3(float scale) override { Mat().PreScale(scale); }

    void SetYAxisInversion(bool bValue) override { m_bYAxisInversion = bValue; }
    bool GetYAxisInversion() override { return m_bYAxisInversion; }
    void SetBlendMode(BlendMode, bool) override {}
    BlendMode GetBlendMode() const override { return BlendModeSourceAlpha; }

    void Clip(const Rect& rect) override {}     // it doesn't stop 2D images and text in the game either
    void BeginScissor(const Rect& rect) override
    {
        const Gdiplus::PointF a = ToPicture(rect.XMin(), rect.YMin()), b = ToPicture(rect.XMax(), rect.YMax());
        Gdiplus::RectF area(std::min(a.X, b.X), std::min(a.Y, b.Y), fabsf(a.X - b.X), fabsf(a.Y - b.Y));
        if (!m_scissors.empty())
            Gdiplus::RectF::Intersect(area, area, m_scissors.back());
        m_scissors.push_back(area);
        if (m_pgraphics)
            m_pgraphics->SetClip(area);
    }
    void EndScissor() override
    {
        m_scissors.pop_back();
        if (!m_pgraphics)
            return;
        if (m_scissors.empty())
            m_pgraphics->ResetClip();
        else
            m_pgraphics->SetClip(m_scissors.back());
    }

    void FillRect(const Rect& rect, const Color& color) override
    {
        if (!m_pgraphics)
            return;
        const Gdiplus::PointF points[] = { ToPicture(rect.XMin(), rect.YMin()), ToPicture(rect.XMax(), rect.YMin()),
                                           ToPicture(rect.XMax(), rect.YMax()), ToPicture(rect.XMin(), rect.YMax()) };
        Gdiplus::SolidBrush brush(ToColor(color));
        m_pgraphics->FillPolygon(&brush, points, 4);
    }
    void FillInfinite(const Color& color) override
    {
        if (m_pgraphics)
            m_pgraphics->Clear(ToColor(color));
    }
    void DrawRectangle(const Rect& rect, const Color& color) override
    {
        if (!m_pgraphics)
            return;
        const Gdiplus::PointF points[] = { ToPicture(rect.XMin(), rect.YMin()), ToPicture(rect.XMax(), rect.YMin()),
                                           ToPicture(rect.XMax(), rect.YMax()), ToPicture(rect.XMin(), rect.YMax()) };
        Gdiplus::Pen pen(ToColor(color));
        m_pgraphics->DrawPolygon(&pen, points, 4);
    }

    void DrawImage3D(Surface* psurface, const Rect& rect, const Color& color, bool bCentered, const Point& point) override
    {
        const std::unique_ptr<Gdiplus::Bitmap> pbitmap = m_pgraphics ? ReadSurface(psurface) : nullptr;
        if (!pbitmap)
            return;
        const float x = point.X() - (bCentered ? rect.XSize() / 2 : 0), y = point.Y() - (bCentered ? rect.YSize() / 2 : 0);
        // The top left, top right and bottom left of the pixels. y goes down in a script, and up in the older images.
        const float top = m_bYAxisInversion ? y + rect.YSize() : y, bottom = m_bYAxisInversion ? y : y + rect.YSize();
        const Gdiplus::PointF corners[] = { ToPicture(x, top), ToPicture(x + rect.XSize(), top), ToPicture(x, bottom) };
        const Gdiplus::ColorMatrix matrix = { { { color.R(), 0, 0, 0, 0 }, { 0, color.G(), 0, 0, 0 }, { 0, 0, color.B(), 0, 0 },
                                                { 0, 0, 0, color.A(), 0 }, { 0, 0, 0, 0, 1 } } };
        Gdiplus::ImageAttributes attributes;
        attributes.SetColorMatrix(&matrix);
        attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
        m_pgraphics->DrawImage(pbitmap.get(), corners, 3, rect.XMin(), rect.YMin(), rect.XSize(), rect.YSize(), Gdiplus::UnitPixel, &attributes);
    }
    void DrawImage3D(Surface* psurface, const Color& color, bool bCentered, const Point& point) override
    {
        DrawImage3D(psurface, Rect(Point(0, 0), Point::Cast(psurface->GetSize())), color, bCentered, point);
    }
    void DrawImage(Surface* psurface, const Rect& rect, bool bCentered, const Point& point) override
    {
        DrawImage3D(psurface, rect, Color(1, 1, 1), bCentered, point);
    }
    void DrawImage(Surface* psurface, bool bCentered, const Point& point) override
    {
        DrawImage3D(psurface, Color(1, 1, 1), bCentered, point);
    }

    // Every letter in the place the game gives it. Its face isn't known here, so they are all in the one the scripts use most.
    void DrawString(IEngineFont* pfont, const Color& color, const Point& point, const ZString& str) override
    {
        const std::string text = (const char*)(PCC)str;
        const float height = (float)pfont->GetHeight();
        const Gdiplus::PointF place = ToPicture(point.X(), point.Y());
        const float top = m_bYAxisInversion ? place.Y - height : place.Y;
        float x = floorf(place.X + 0.5f);
        m_texts.push_back({ text, x, top, (float)pfont->GetTextExtent(str).X(), height });
        if (!m_pgraphics)
            return;

        Gdiplus::Font font(L"Bahnschrift", height / 1.2f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush brush(ToColor(color));
        for (char c : text) {
            const char sz[] = { c, 0 };
            wchar_t wsz[4] = {};
            MultiByteToWideChar(1252, 0, sz, 1, wsz, 3);
            m_pgraphics->DrawString(wsz, 1, &font, Gdiplus::PointF(x, floorf(top + 0.5f)), Gdiplus::StringFormat::GenericTypographic(), &brush);
            x += pfont->GetTextExtent(sz).X();
        }
    }

    // The rest does nothing: a script's image doesn't use it
    bool Has3DAcceleration() override { return false; }
    void Begin3DLayer(Camera* pcamera, bool bZBuffer) override {}
    void End3DLayer() override {}
    void SetLOD(float lod) override {}
    float GetLOD() override { return 0; }
    void UpdateState() override {}
    void ForceState() override {}
    void SetGlobalColor(const Color& color, bool bOverride) override {}
    void SetZTest(bool b, bool bOverride) override {}
    void SetZWrite(bool b, bool bOverride) override {}
    void SetPerspectiveCorrection(bool b, bool bOverride) override {}
    void SetDither(bool b, bool bOverride) override {}
    void SetColorKey(bool b, bool bOverride) override {}
    void SetLinearFilter(bool b, bool bOverride) override {}
    void SetShadeMode(ShadeMode shadeMode, bool bOverride) override {}
    void SetWrapMode(WrapMode wrapMode, bool bOverride) override {}
    void SetCullMode(CullMode cullMode, bool bOverride) override {}
    void SetMaterial(Material* pmaterial, bool bOverride) override {}
    void SetTexture(Surface* psurface, bool bOverride) override {}
    void SetLineWidth(float width, bool bOverride) override {}
    void SetDeformation(Deformation* pdeform, bool bOverride) override {}
    const Color& GetGlobalColor() const override { static const Color s_color(1, 1, 1); return s_color; }
    bool GetZTest() const override { return false; }
    bool GetZWrite() const override { return false; }
    bool GetPerspectiveCorrection() const override { return false; }
    bool GetDither() const override { return false; }
    bool GetColorKey() const override { return false; }
    bool GetLinearFilter() const override { return false; }
    ShadeMode GetShadeMode() const override { return (ShadeMode)0; }
    CullMode GetCullMode() const override { return (CullMode)0; }
    Material* GetMaterial() const override { return nullptr; }
    Surface* GetTexture() const override { return nullptr; }
    Deformation* GetDeformation() const override { return nullptr; }
    void DirectionalLight(const Vector& direction, const Color& color) override {}
    void BidirectionalLight(const Vector& direction, const Color& color, const Color& colorAlt) override {}
    void SetAmbientLevel(float ambientLevel) override {}
    void SetPerspectiveMatrix( Camera * pcamera) override {}
    void SetViewMatrix(Camera * pcamera) override {}
    void SetTransform(const Matrix& mat, const Matrix& matWorldTM) override {}
    void Rotate(const Vector& vec, float angle) override {}
    const Matrix& GetLocalToEyeMatrix() override { return Matrix::GetIdentity(); }
    Vector TransformDirectionToEye(const Vector& vec) override { return Vector(0, 0, 0); }
    bool TransformDirectionToImage(const Vector& vec, Point& point) override { return false; }
    Vector TransformLocalToEye(const Vector& vec) override { return Vector(0, 0, 0); }
    bool TransformLocalToImage(const Vector& vec, Point& point) override { return false; }
    bool TransformEyeToImage(const Vector& vec, Point& point) override { return false; }
    float GetImageRadius(const Vector& vec, float radius) override { return 0; }
    Vector TransformEyeToLocal(const Vector& vec) override { return Vector(0, 0, 0); }
    void AddClipPlane(const Plane& plane) override {}
    bool IsCulled(const Vector& vecEye, float radius, bool& bOnScreen) override { return false; }
    bool GetClipping() override { return false; }
    void SetClipping(bool bClip) override {}
    Vertex* GetVertexBuffer(int count) override { return nullptr; }
    VertexL* GetVertexLBuffer(int count) override { return nullptr; }
    VertexScreen* GetVertexScreenBuffer(int count) override { return nullptr; }
    MeshIndex* GetIndexBuffer(int count) override { return nullptr; }
    void SetDrawListener(IDrawListener* plistener) override {}
    void DrawCallbackGeo(IGeoCallback* pgeo, bool bSortObject) override {}
    void DrawPoints(const D3DVertex* pvertex, int vcount) override {}
    void DrawPoints(const Vertex* pvertex, int vcount) override {}
    void DrawPoints(const VertexL* pvertex, int vcount) override {}
    void DrawPoints(const VertexScreen* pvertex, int vcount) override {}
    void DrawLineStrip(const D3DVertex* pvertex, int vcount) override {}
    void DrawLineStrip(const Vertex* pvertex, int vcount) override {}
    void DrawLineStrip(const VertexL* pvertex, int vcount) override {}
    void DrawLineStrip(const VertexScreen* pvertex, int vcount) override {}
    void DrawLines(const D3DVertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawLines(const Vertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawLines(const VertexL* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawLines(const VertexScreen* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawTriangles(const D3DVertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawTriangles(const Vertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawTriangles(const VertexL* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawTriangles(const VertexScreen* pvertex, int vcount, const MeshIndex* pindex, int icount) override {}
    void DrawPoints(const TVector<VertexL>& vertices) override {}
    void DrawLines(const TVector<D3DVertex>& vertices, const TVector<MeshIndex>& indices) override {}
    void DrawLines(const TVector<Vertex>& vertices, const TVector<MeshIndex>& indices) override {}
    void DrawLines(const TVector<VertexL>& vertices, const TVector<MeshIndex>& indices) override {}
    void DrawTriangles(const TVector<D3DVertex>& vertices, const TVector<MeshIndex>& indices) override {}
    void DrawTriangles(const TVector<Vertex>& vertices, const TVector<MeshIndex>& indices) override {}
    void DrawTriangles(const TVector<VertexL>& vertices, const TVector<MeshIndex>& indices) override {}
    void DrawTriangles( const CVBIBManager::SVBIBHandle * phVB, const CVBIBManager::SVBIBHandle * phIB ) override {}
    float DrawDecal( Surface* psurface, const Color& color, const Vector& position, const Vector& forward, const Vector& right, float scale, float angle, BlendMode blendMode ) override { return 0; }
#ifdef EnablePerformanceCounters
    int GetPerformanceCounter(Counter counter) override { return 0; }
    void ResetPerformanceCounters() override {}
#endif
};
