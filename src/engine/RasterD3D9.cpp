#include "enginep.h"

#include "BackendDX9.h"
#include "D3DDevice9.h"

// What Direct3D needs for a way to mix colors, and for a way to repeat a picture. Also for the DrawBatch

void SetBlendStates(BlendMode blendMode)
{
    CD3DDevice9* const pDev = CD3DDevice9::Get();
    switch (blendMode) {
 
        case BlendModeSource:
            pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            pDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, true);
            pDev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCCOLOR);
            pDev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
            break;

        case BlendModeAdd:
            pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            pDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            pDev->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, true);
            pDev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            pDev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
            break;

        case BlendModeSourceAlpha:
            pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            pDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            pDev->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, true);
            pDev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            pDev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            break;

        case BlendModeSourceAlphaPreMultiplied:
            pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            pDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, true);
            pDev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
            pDev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            break;

        default:

            ZError("Invalid BlendMode");
    }

    //Rock: We use a trick so that so that transparent pixels do not affect the z buffer: Ignore the pixel if it has a low alpha.
    //Previously imago only had this enabled for rendering mines. Trying for everything right now and see if we get any problems.
    pDev->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
    pDev->SetRenderState(D3DRS_ALPHAREF, (DWORD)8);
    pDev->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
}

void SetWrapStates(WrapMode wrapMode)
{
    CD3DDevice9* const pDev = CD3DDevice9::Get();
    switch (wrapMode) {
        case WrapModeNone:
            pDev->SetRenderState(D3DRS_WRAP0, 0);
            break;

        case WrapModeUCylinder:
            pDev->SetRenderState(D3DRS_WRAP0, D3DWRAPCOORD_0);
            break;

        case WrapModeVCylinder:
            pDev->SetRenderState(D3DRS_WRAP0, D3DWRAPCOORD_1);
            break;

        case WrapModeTorus:
            pDev->SetRenderState(D3DRS_WRAP0, D3DWRAPCOORD_0 | D3DWRAPCOORD_1);
            break;

        default:
            ZError("Invalid WrapMode");
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// 
//
//////////////////////////////////////////////////////////////////////////////

class D3D9RasterizerImpl : public D3D9Rasterizer
{
private:
    PrivateSurface *		m_psurface;
    D3DVIEWPORT9			m_Viewport;
//	Point					m_Size;
    DWORD					m_dwDrawPrimitiveFlags;
    Rect					m_rectClip;
	bool					m_bValid;
    ShadeMode               m_shadeMode;
    BlendMode               m_blendMode;

    #ifdef _DEBUG
        bool m_bSurfaceLost;

        void InitializeD3DCall()
        {
            m_bSurfaceLost = false;
        }

        void D3DError(HRESULT hr, const char* pszCall, const char* pszFile, int line, const char* pszModule)
        {
            if (m_bSurfaceLost) 
			{
                // ignore all errors if the surface is lost
            } 
			else 
			{
                if ( 0
//                       hr == DDERR_SURFACELOST
            //        || hr == D3DERR_SCENE_BEGIN_FAILED
                ) {
                    m_bSurfaceLost = true;
                } else {
                    DDError(hr, pszCall, pszFile, line, pszModule);
                }
            } 
        }

        #define D3DCall(hr) D3DError(hr, #hr, __FILE__, __LINE__, __MODULE__)
    #else
        void InitializeD3DCall() {}
        void D3DCall(HRESULT hr) {}
    #endif

public:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Constructor
    //
    //////////////////////////////////////////////////////////////////////////////

    D3D9RasterizerImpl(PrivateSurface* psurface) :
        m_psurface(psurface),
		m_dwDrawPrimitiveFlags( 0 )
    {
        InitializeD3DCall();

		// Create the D3D viewport
		memset( &m_Viewport, 0, sizeof( D3DVIEWPORT9 ) );
        UpdateViewport();

        // default rendering states
		D3DCall( CD3DDevice9::Get()->SetRenderState( D3DRS_ZFUNC, D3DCMP_LESSEQUAL ) );

		m_bValid = true;
    }

    bool IsValid()
    {
		return m_bValid;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Destructor
    //
    //////////////////////////////////////////////////////////////////////////////

    ~D3D9RasterizerImpl()
    {
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Termination
    //
    //////////////////////////////////////////////////////////////////////////////

    void Terminate()
    {
		m_bValid = false;
    }

/*    TRef<IDirect3DDevice9> GetD3DDeviceX()
    {
        ZAssert( false );
        return NULL;
    }

    TRef<IDirect3DX> GetD3D()
    {
		return CD3DDevice9::GetD3D9();
    }*/

    D3DVIEWPORT9 * GetViewport()
    {
        return &m_Viewport;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Scene
    //
    //////////////////////////////////////////////////////////////////////////////

    void BeginScene()
	{
		// Clear out the last texture.
		CVRAMManager::Get()->SetTexture( INVALID_TEX_HANDLE, 0 );
	}

    void EndScene()
    {
        //   11/16/99 not checking return codes here since the Permedia 2
        //     driver on Win2K returns error every once in a while
//		m_pD3DDevice->EndScene();
  //      m_pdddevice->EndScene();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Viewport
    //
    //////////////////////////////////////////////////////////////////////////////

    void SetDrawingArea()
    {
        const DrawingArea area = {
            m_Viewport.X, m_Viewport.Y, m_Viewport.Width, m_Viewport.Height, m_Viewport.MinZ, m_Viewport.MaxZ
        };
        BackendDX9::Get()->SetDrawingArea(area);
    }

    void UpdateViewport()
    {
        const WinPoint& size = m_psurface->GetSize();
//		const WinPoint& size = WinPoint::Cast( m_Size );
        float aspect = (float)size.X() / (float)size.Y();

		m_Viewport.X		= 0;
		m_Viewport.Y		= 0;
		m_Viewport.Width	= (int) size.X();
		m_Viewport.Height	= (int) size.Y();
		m_Viewport.MinZ		= 0.0f;
		m_Viewport.MaxZ		= 1.0f;

		SetDrawingArea();
    }

    void SetClipRect(const Rect& rectClip)
    {
        m_rectClip = rectClip;

        m_Viewport.X = m_rectClip.XMin();
        m_Viewport.Y = m_rectClip.YMin();
        m_Viewport.Width = (int)(m_rectClip.XMax() - m_rectClip.XMin());
        m_Viewport.Height = (int)(m_rectClip.YMax() - m_rectClip.YMin());
        m_Viewport.MinZ = 0.0f;
        m_Viewport.MaxZ = 1.0f;
        SetDrawingArea();
    }

    void ClearZBuffer()
    {
        ZTrace(
              "Clearing ZBuffer (" 
            + ZString(m_rectClip.XMin()) + ", "
            + ZString(m_rectClip.YMin()) + ", "
            + ZString(m_rectClip.XMax()) + ", "
            + ZString(m_rectClip.YMax()) + ")"
        );

        const PixelRect area = {
            (int)m_rectClip.XMin(),
            (int)m_rectClip.YMin(),
            (int)m_rectClip.XMax(),
            (int)m_rectClip.YMax()
        };
        BackendDX9::Get()->Clear(ClearDepth, &area, 0, 1.0f);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Attributes
    //
    //////////////////////////////////////////////////////////////////////////////

    bool HasZBuffer()
    {
        return true;
    }

    Point GetSurfaceSize()
    {
        return Point::Cast(m_psurface->GetSize());
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // State
    //
    //////////////////////////////////////////////////////////////////////////////

    void SetTexture(Surface* psurfaceTextureArg)
    {
        if (psurfaceTextureArg != NULL) 
		{
			D3DCall( CVRAMManager::Get()->SetTexture( psurfaceTextureArg->GetTexHandle(), 0 ) );
        } 
		else 
		{
			CVRAMManager::Get()->SetTexture( INVALID_TEX_HANDLE, 0 );
        }
    }

    void SetShadeMode(ShadeMode shadeMode)
    {
        m_shadeMode = shadeMode;
        switch (m_shadeMode)
		{
            case ShadeModeNone:
            case ShadeModeCopy:
                break;

            case ShadeModeFlat:
                D3DCall(CD3DDevice9::Get()->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_FLAT));
                break;

            case ShadeModeGlobalColor:
				// KG- dx9 fix
				// DX7 globalcolor mode uses the material diffuse color to blend but DX9 doesnt
				// instead we use D3DTOP_BLENDFACTORALPHA to set the origin of the alpha.
				// That value is set in Device3D::UpdateLighting() and is the same as
				// the current material diffuse color.
				// TODO: check that D3DTSS_ALPHAOP is reset to default value if not ShadeModeGlobalColor ?
            case ShadeModeGouraud:
                D3DCall(CD3DDevice9::Get()->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD));
                break;

            default:
                ZError("Invalid ShadeMode");
        }

        if (m_blendMode >= 0) { //only if initialized
            SetBlendMode(m_blendMode);
        }
    }

    void SetBlendMode(BlendMode blendMode)
    {
        m_blendMode = blendMode;
        SetBlendStates(blendMode);

        if (m_shadeMode == ShadeModeGlobalColor) {
            CD3DDevice9::Get()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            CD3DDevice9::Get()->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            CD3DDevice9::Get()->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
        }
    }

    void SetWrapMode(WrapMode wrapMode)
    {
        SetWrapStates(wrapMode);
    }

    void SetCullMode(CullMode cullMode)
    {
        switch (cullMode) {
            case CullModeNone:
                D3DCall(CD3DDevice9::Get()->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE));
                break;

            case CullModeCW:
                D3DCall(CD3DDevice9::Get()->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW));
                break;

            case CullModeCCW:
                D3DCall(CD3DDevice9::Get()->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW));
                break;

            case CullModeBoth:
                ZUnimplemented();
                break;

            default:
                ZError("Invalid CullMode");
        }
    }

	bool Has3DAcceleration( )
	{
		return true;
	}

    void SetZTest(bool bZTest)
    {
        D3DCall(CD3DDevice9::Get()->SetRenderState( D3DRS_ZENABLE, HasZBuffer() && bZTest ));
    }

    void SetZWrite(bool bZWrite)
    {
        D3DCall( CD3DDevice9::Get()->SetRenderState( D3DRS_ZWRITEENABLE, HasZBuffer() && bZWrite ) );
    }

    void SetLinearFilter(bool bLinearFilter)
    {
        if( bLinearFilter ) 
		{
			D3DCall( CD3DDevice9::Get()->SetSamplerState( 0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR ) );
			D3DCall( CD3DDevice9::Get()->SetSamplerState( 0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR ) );
        } 
		else 
		{
			D3DCall( CD3DDevice9::Get()->SetSamplerState( 0, D3DSAMP_MAGFILTER, D3DTEXF_POINT ) );
			D3DCall( CD3DDevice9::Get()->SetSamplerState( 0, D3DSAMP_MINFILTER, D3DTEXF_POINT ) );
        }
    }

    void SetPerspectiveCorrection(bool bPerspectiveCorrection)
    {
    }

    void SetDither(bool bDither)
    {
		// Dither disabled. Looks rubbish anyway.
        //D3DCall(CD3DDevice9::Get()->SetRenderState(D3DRS_DITHERENABLE,bDither));
    }

    void SetColorKey(bool bColorKey)
	{
		// No longer supported - it's configured via the texture sampler now.
//        D3DCall(m_pD3DDevice->SetRenderState(D3DRS_COLORKEYENABLE, bColorKey));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Debug
    //
    //////////////////////////////////////////////////////////////////////////////

    void CheckVertices(const VertexScreen* pvertex, int vcount)
    {
        VertexScreen* pcheck = (VertexScreen*)pvertex;

        for (int index = 0; index < vcount; index++) {
            if (pcheck[index].x < m_rectClip.XMin()) {
                pcheck[index].x = m_rectClip.XMin();
            } else if (pcheck[index].x > m_rectClip.XMax()) {
                pcheck[index].x = m_rectClip.XMax();
            }

            if (pcheck[index].y < m_rectClip.YMin()) {
                pcheck[index].y = m_rectClip.YMin();
            } else if (pcheck[index].y > m_rectClip.YMax()) {
                pcheck[index].y = m_rectClip.YMax();
            }

            if (pcheck[index].z < 0) {
                pcheck[index].z = 0;
            } else if (pcheck[index].z > 1) {
                pcheck[index].z = 1;
            }
        }
    }

    void CheckIndices(const MeshIndex* pindex, int icount, int vcount)
    {
        #ifdef _DEBUG
            for (int index = 0; index < icount; index++) {
                ZAssert(pindex[index] >= 0 && pindex[index] < vcount);
            }
        #endif
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Rendering
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawTrianglesD3D(const D3DLVertex* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        ZAssert( false );
		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_LVERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawIndexedPrimitiveUP(	
													D3DPT_TRIANGLELIST,
													0,
													vcount,
													icount / 3,
													pindex,
													D3DFMT_INDEX16,
													pvertex,
													sizeof( D3DLVertex ) ) );
    }

    void DrawLinesD3D(const D3DLVertex* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        ZAssert( false );
 		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_LVERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawIndexedPrimitiveUP(	
													D3DPT_LINELIST,
													0,
													vcount,
													icount / 2,
													pindex,
													D3DFMT_INDEX16,
													pvertex,
													sizeof( D3DLVertex ) ) );
    }

    void DrawPointsD3D(const D3DLVertex* pvertex, int vcount)
    {
        ZAssert( false );
 		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_LVERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawPrimitiveUP(	D3DPT_POINTLIST,
													vcount,
													pvertex,
													sizeof( D3DLVertex ) ) );
    }

    void DrawTrianglesD3D(const D3DVertex* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
  		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_VERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawIndexedPrimitiveUP(	D3DPT_TRIANGLELIST,
													0,
													vcount,
													icount / 3,
													pindex,
													D3DFMT_INDEX16,
													pvertex,
													sizeof( D3DVertex ) ) );
    }

    void DrawLinesD3D(const D3DVertex* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
 		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_VERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawIndexedPrimitiveUP(	D3DPT_LINELIST,
													0,
													vcount,
													icount / 2,
													pindex,
													D3DFMT_INDEX16,
													pvertex,
													sizeof( D3DVertex ) ) );
    }

    void DrawPointsD3D(const D3DVertex* pvertex, int vcount)
    {
 		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_VERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawPrimitiveUP(	D3DPT_POINTLIST,
											vcount,
											pvertex,
											sizeof( D3DVertex ) ) );
    }


    void DrawTriangles(const VertexScreen* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        CheckVertices(pvertex, vcount);
        CheckIndices(pindex, icount, vcount);

  		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_TLVERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawIndexedPrimitiveUP(	D3DPT_TRIANGLELIST,
													0,
													vcount,
													icount / 3,
													pindex,
													D3DFMT_INDEX16,
													pvertex,
													sizeof( VertexScreen ) ) );
    }

    void DrawLines(const VertexScreen* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        CheckVertices(pvertex, vcount);
        CheckIndices(pindex, icount, vcount);

 		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_TLVERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawIndexedPrimitiveUP(	D3DPT_LINELIST,
													0,
													vcount,
													icount / 2,
													pindex,
													D3DFMT_INDEX16,
													pvertex,
													sizeof( VertexScreen ) ) );
    }

	void DrawPoints(const VertexScreen* pvertex, int vcount)
	{
		CheckVertices(pvertex, vcount);
		D3DCall( CD3DDevice9::Get()->SetFVF( D3DFVF_TLVERTEX ) );
		D3DCall( CD3DDevice9::Get()->DrawPrimitiveUP(	D3DPT_POINTLIST,
											vcount,
											pvertex,
											sizeof( VertexScreen ) ) );
	}
};


////////////////////////////////////////////////////////////////////////////////////////////////////
// CreateD3D9Rasterizer()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
TRef<D3D9Rasterizer> CreateD3D9Rasterizer(PrivateSurface* psurface)
{
	TRef<D3D9Rasterizer> pRasterizer = new D3D9RasterizerImpl(psurface);
	return pRasterizer->IsValid() ? pRasterizer : NULL;
}
