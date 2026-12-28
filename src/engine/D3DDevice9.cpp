#include "D3DDevice9.h"

#include "DrawBatch.h"

#include <zassert.h>

#include "BackendDX9.h"
#include "EngineSettings.h"
#include "FrameCapture.h"
#include "GameScreen.h"
#include "LogFile.h"
#include "LoggingDevice9.h"

////////////////////////////////////////////////////////////////////////////////////////////////////
// Class implemented as a singleton (mSingleInstance).
// Use static function Get() to get access to the single instance of this class.

CD3DDevice9 CD3DDevice9::mSingleInstance;

// Set by the launch options -d3dlog, -d3dpictures and -d3devery. Without them, both stay empty and the device is used directly.
static std::unique_ptr<DeviceLog>	g_pdeviceLog;
static std::string					g_strPictures;
static unsigned int					g_everyPicture = 1;
static unsigned int					g_framePicture = 0;

////////////////////////////////////////////////////////////////////////////////////////////////////
// CD3DDevice9()
// Constructor. Note: should not be called explicitly. This class uses a single static
// instance of itself.
////////////////////////////////////////////////////////////////////////////////////////////////////
CD3DDevice9::CD3DDevice9()
{
	memset( &m_sD3DDev9, 0, sizeof( SD3DDevice9State ) );
}


////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
CD3DDevice9::~CD3DDevice9()
{
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Initialise()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::Initialise( CLogFile * pLogFile )
{
    ZAssert( m_sD3DDev9.bInitialised == false );

	// Should only be called once, but on the off chance it isn't, we don't want to destroy
	// valid interfaces.
	if( m_sD3DDev9.bInitialised == false )
	{
		memset( &m_sD3DDev9, 0, sizeof( CD3DDevice9::SD3DDevice9State ) );
		m_sD3DDev9.bInitialised = true;
	}

	pLogFile->OutputString( "CD3DDevice9 initialised.\n" );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// Shutdown()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::Shutdown( )
{
	BackendDX9::Get()->Stop( );
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// ResetReferencedResources()
// Clear out a bunch of state. Anything assigned to the device will keep a reference
// until released. D3D9 won't shut down properly until all references released.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::ResetReferencedResources( )
{
	BackendDX9::Get()->ReleaseUsed( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseD3D9()
// Initialise the D3D9 interface.
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::CreateD3D9( CLogFile * pLogFile )
{
	return BackendDX9::Get()->CreateD3D9( *pLogFile );
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseDevice()
// Create a new D3D9 device, given a window.
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::CreateDevice( HWND hParentWindow, CLogFile * pLogFile )
{
	return BackendDX9::Get()->StartD3D( hParentWindow, GetStartSettings( ), *pLogFile );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// UpdateCurrentMode()
// Called after initial settings have been made. Sets up the current pointer.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::UpdateCurrentMode( )
{
	if( m_sDevSetupParams.bRunWindowed == true )
	{
		m_sD3DDev9.pCurrentMode = &m_sDevSetupParams.sWindowedMode;
	}
	else
	{
		m_sD3DDev9.pCurrentMode = &m_sDevSetupParams.sFullScreenMode;
	}
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// CreateAADepthStencilBuffer()
// If needed create the additional non-aa depthstencil buffer for render targets.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::CreateAADepthStencilBuffer()
{
	BackendDX9::Get()->CreateTargetDepth( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// ResetDevice()
// Reset the device, switching from full screen to windowed.
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::ResetDevice(	bool	bWindowed, 
									DWORD	dwWidth /*=0*/, 
									DWORD	dwHeight /*=0*/, 
									int 	iRate) // =60 imago added iRate 7/1/09
{
	return BackendDX9::Get()->ResizeD3D( GetResizeSettings( bWindowed, dwWidth, dwHeight, iRate ) );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// ClearScreen()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::ClearScreen( )
{
	return BackendDX9::Get()->ClearD3DScreen( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// TestCooperativeLevel()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::TestCooperativeLevel( )
{
	return BackendDX9::Get()->TestD3D( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// RenderFinished()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::RenderFinished( )
{
	return BackendDX9::Get()->ShowD3DFrame( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// LogCallsTo()
// Every device made after this is used through a stand-in that logs its calls. See LoggingDevice9.h. NULL ends that.
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CD3DDevice9::LogCallsTo( const char * szFile, unsigned int every )
{
	g_pdeviceLog.reset( );
	if( szFile == NULL )
	{
		return true;
	}
	std::shared_ptr<DeviceLogOutput> poutput = CreateDeviceLogFile( szFile );
	if( poutput == nullptr )
	{
		return false;
	}
	g_pdeviceLog.reset( new DeviceLog( poutput, every ) );
	return true;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// AddLog()
// The device to use: the one given, or with -d3dlog a stand-in for it.
////////////////////////////////////////////////////////////////////////////////////////////////////
IDirect3DDevice9 * CD3DDevice9::AddLog( IDirect3DDevice9 * pDevice, const D3DPRESENT_PARAMETERS & params )
{
	if( ( g_pdeviceLog == nullptr ) || ( pDevice == NULL ) )
	{
		return pDevice;
	}
	return g_pdeviceLog->Wrap( pDevice, params );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SavePicturesTo()
// Saves one frame in that many as <szStart><number>.bmp, just before it is shown. The numbers are those of the frames in the log.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::SavePicturesTo( const char * szStart, unsigned int every )
{
	g_strPictures = szStart;
	g_everyPicture = ( every != 0 ) ? every : 1;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SaveFramePicture()
// With -d3dpictures, before each frame is shown.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::SaveFramePicture( )
{
	if( g_strPictures.empty() )
	{
		return;
	}
	const unsigned int frame = g_framePicture++;
	if( frame % g_everyPicture == 0 )
	{
		FrameCaptureResult result;
		const std::string strFile = g_strPictures + std::to_string( frame ) + ".bmp";
		if( SavePicture( strFile.c_str(), result ) == false )
		{
			debugf( "Picture %s not saved, as %s failed (0x%08x), format %d\n", strFile.c_str(), result.szCall, result.hr, result.desc.Format );
		}
	}
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SavePicture()
// What is in the back buffer. Its own calls don't go in the log.
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CD3DDevice9::SavePicture( const char * szFile, FrameCaptureResult & result )
{
	DrawBatch::Finish();
	Device();
	return SaveBackBuffer( m_sD3DDev9.pRealDevice, szFile, result );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetCurrentResolution()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
WinPoint CD3DDevice9::GetCurrentResolution( )
{
	return WinPoint( m_sD3DDev9.d3dPresParams.BackBufferWidth, m_sD3DDev9.d3dPresParams.BackBufferHeight );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// IsDeviceValid()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CD3DDevice9::IsDeviceValid( )
{
	return m_sD3DDev9.bInitialised && ( m_sD3DDev9.pD3DDevice != NULL );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// IsInScene()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CD3DDevice9::IsInScene( )
{
	return m_sD3DDev9.bInScene;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// IsWindowed()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CD3DDevice9::IsWindowed( )
{
	return m_sD3DDev9.bIsWindowed;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetBackBufferDepthStencil()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::SetBackBufferDepthStencil( )
{
    ZAssert( m_sDevSetupParams.bAntiAliased == true );
    ZAssert( m_sD3DDev9.pBackBufferDepthStencilSurface != NULL );

	return m_sD3DDev9.pD3DDevice->SetDepthStencilSurface( m_sD3DDev9.pBackBufferDepthStencilSurface );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetRTDepthStencil()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::SetRTDepthStencil( )
{
    ZAssert( m_sDevSetupParams.bAntiAliased == true );
    ZAssert( m_sD3DDev9.pRTDepthStencilSurface != NULL );

	return m_sD3DDev9.pD3DDevice->SetDepthStencilSurface( m_sD3DDev9.pRTDepthStencilSurface);
}

// BT - 10/17 - If the D3D device becomes null, re-create it to get it up and rolling again.
const LPDIRECT3DDEVICE9 CD3DDevice9::Device()
{ 
	if (m_sD3DDev9.pD3DDevice == nullptr)
	{
		CLogFile logfile("D3DDevice9_Reinitialize.log");

		for (int i = 0; i < 10 && m_sD3DDev9.pD3DDevice == nullptr; i++)
		{
			CreateDevice(m_sD3DDev9.hParentWindow, &logfile);
			Sleep(100);
		}

		// If the window couldn't be created in the current mode, try to create it windowed instead.
		for (int i = 0; i < 10 && m_sD3DDev9.pD3DDevice == nullptr; i++)
		{
			m_sD3DDev9.bIsWindowed = true;

			CreateDevice(m_sD3DDev9.hParentWindow, &logfile);
			Sleep(100);
		}
		
		logfile.CloseLogFile();
	}

	return m_sD3DDev9.pD3DDevice; 
}


////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
// STATE CACHING ROUTINES
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseDeviceStateCache()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::InitialiseDeviceStateCache( SD3D9DeviceStateCache * pCache )
{
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );

	DWORD i;

	// Reset the render states.
	InitialiseRenderStateCache( pCache->pRenderState );

	// Reset the texture stage states.
	for( i=0; i<dwMaxTextureStages; i++ )
	{
		InitialiseTextureStageCache( i, pCache->pTextureStageStates[i] );
	}

	// Reset the sampler states.
	pCache->dwNumSamplers = m_sD3DDev9.sD3DDevCaps.MaxSimultaneousTextures;
	pCache->pSamplerState = new DWORD* [ pCache->dwNumSamplers ]; //Fix memory leak -Imago 8/2/09

	for( i=0; i<pCache->dwNumSamplers; i++ )
	{
		pCache->pSamplerState[i] = new DWORD[ dwMaxSamplerStatesAllowed ]; //Fix memory leak -Imago 8/2/09
		InitialiseSamplerStateCache( i, pCache->pSamplerState[i] );
	}

	// Reset remaining cached values.
	pCache->dwFVF = 0;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
#define RESET_STATE_CACHE_VALUE( state, value ) pRenderStateCache[state] = value;\
	m_sD3DDev9.pD3DDevice->SetRenderState( state, value );

////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseRenderStateCache()
// Clear out a state cache and reset to defaults.
// Default values taken from Oct '06 SDK documentation.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::InitialiseRenderStateCache( DWORD * pRenderStateCache )
{
	float fOne = 1.0f;
	float fSixtyFour = 64.0f;
	memset( pRenderStateCache, 0xFF, dwMaxRenderStatesAllowed * sizeof( DWORD ) );

	RESET_STATE_CACHE_VALUE( D3DRS_ZENABLE, D3DZB_TRUE );
	RESET_STATE_CACHE_VALUE( D3DRS_FILLMODE, D3DFILL_SOLID );
	RESET_STATE_CACHE_VALUE( D3DRS_SHADEMODE, D3DSHADE_GOURAUD );
	RESET_STATE_CACHE_VALUE( D3DRS_ZWRITEENABLE, TRUE );
	RESET_STATE_CACHE_VALUE( D3DRS_ALPHATESTENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_LASTPIXEL, TRUE );
	RESET_STATE_CACHE_VALUE( D3DRS_SRCBLEND, D3DBLEND_ONE );
	RESET_STATE_CACHE_VALUE( D3DRS_DESTBLEND, D3DBLEND_ZERO );
	RESET_STATE_CACHE_VALUE( D3DRS_CULLMODE, D3DCULL_CCW );
	RESET_STATE_CACHE_VALUE( D3DRS_ZFUNC, D3DCMP_LESSEQUAL );
	RESET_STATE_CACHE_VALUE( D3DRS_ALPHAREF, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_ALPHAFUNC, D3DCMP_ALWAYS );
	RESET_STATE_CACHE_VALUE( D3DRS_DITHERENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_ALPHABLENDENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_FOGENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_SPECULARENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_FOGCOLOR, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_FOGTABLEMODE, D3DFOG_NONE );
	RESET_STATE_CACHE_VALUE( D3DRS_FOGSTART, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_FOGEND, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_FOGDENSITY, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_RANGEFOGENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILPASS, D3DSTENCILOP_KEEP );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILFUNC, D3DCMP_ALWAYS );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILREF, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILMASK, 0xFFFFFFFF );
	RESET_STATE_CACHE_VALUE( D3DRS_STENCILWRITEMASK, 0xFFFFFFFF );
	RESET_STATE_CACHE_VALUE( D3DRS_TEXTUREFACTOR, 0xFFFFFFFF );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP0, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP1, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP2, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP3, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP4, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP5, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP6, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP7, 0 );
    if (m_sD3DDev9.sD3DDevCaps.MaxVertexW < 2) { //8/8/09 11/09 Imago
        RESET_STATE_CACHE_VALUE( D3DRS_CLIPPING, TRUE );
    } else {
	    RESET_STATE_CACHE_VALUE( D3DRS_CLIPPING, FALSE );
    }
	RESET_STATE_CACHE_VALUE( D3DRS_LIGHTING, TRUE );
	RESET_STATE_CACHE_VALUE( D3DRS_AMBIENT, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_FOGVERTEXMODE, D3DFOG_NONE );
	RESET_STATE_CACHE_VALUE( D3DRS_COLORVERTEX, TRUE );
	RESET_STATE_CACHE_VALUE( D3DRS_LOCALVIEWER, TRUE );
	RESET_STATE_CACHE_VALUE( D3DRS_NORMALIZENORMALS, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1 );
	RESET_STATE_CACHE_VALUE( D3DRS_SPECULARMATERIALSOURCE, D3DMCS_COLOR2 );
	RESET_STATE_CACHE_VALUE( D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL );
	RESET_STATE_CACHE_VALUE( D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL );
	RESET_STATE_CACHE_VALUE( D3DRS_VERTEXBLEND, D3DVBF_DISABLE );
	RESET_STATE_CACHE_VALUE( D3DRS_CLIPPLANEENABLE, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSIZE, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSIZE_MIN, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSPRITEENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSCALEENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSCALE_A, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSCALE_B, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSCALE_C, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_MULTISAMPLEANTIALIAS, TRUE );
	RESET_STATE_CACHE_VALUE( D3DRS_MULTISAMPLEMASK, 0xFFFFFFFF );
	RESET_STATE_CACHE_VALUE( D3DRS_PATCHEDGESTYLE, D3DPATCHEDGE_DISCRETE );
	RESET_STATE_CACHE_VALUE( D3DRS_DEBUGMONITORTOKEN, D3DDMT_ENABLE );
	RESET_STATE_CACHE_VALUE( D3DRS_POINTSIZE_MAX, *((DWORD*) (&fSixtyFour)));
	RESET_STATE_CACHE_VALUE( D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_COLORWRITEENABLE, 0x0000000F );
	RESET_STATE_CACHE_VALUE( D3DRS_TWEENFACTOR, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_BLENDOP, D3DBLENDOP_ADD );
	RESET_STATE_CACHE_VALUE( D3DRS_POSITIONDEGREE, D3DDEGREE_CUBIC );
	RESET_STATE_CACHE_VALUE( D3DRS_NORMALDEGREE, D3DDEGREE_LINEAR );
	RESET_STATE_CACHE_VALUE( D3DRS_SCISSORTESTENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_SLOPESCALEDEPTHBIAS, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_ANTIALIASEDLINEENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_MINTESSELLATIONLEVEL, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_MAXTESSELLATIONLEVEL, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_ADAPTIVETESS_X, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_ADAPTIVETESS_Y, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_ADAPTIVETESS_Z, *((DWORD*) (&fOne)));
	RESET_STATE_CACHE_VALUE( D3DRS_ADAPTIVETESS_W, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_ENABLEADAPTIVETESSELLATION, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_TWOSIDEDSTENCILMODE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_CCW_STENCILFAIL, D3DSTENCILOP_KEEP );
	RESET_STATE_CACHE_VALUE( D3DRS_CCW_STENCILZFAIL, D3DSTENCILOP_KEEP );
	RESET_STATE_CACHE_VALUE( D3DRS_CCW_STENCILPASS, D3DSTENCILOP_KEEP );
	RESET_STATE_CACHE_VALUE( D3DRS_CCW_STENCILFUNC, D3DCMP_ALWAYS );
	RESET_STATE_CACHE_VALUE( D3DRS_COLORWRITEENABLE1, 0x0000000F );
	RESET_STATE_CACHE_VALUE( D3DRS_COLORWRITEENABLE2, 0x0000000F );
	RESET_STATE_CACHE_VALUE( D3DRS_COLORWRITEENABLE3, 0x0000000F );
	RESET_STATE_CACHE_VALUE( D3DRS_BLENDFACTOR, 0xFFFFFFFF );
	RESET_STATE_CACHE_VALUE( D3DRS_SRGBWRITEENABLE, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_DEPTHBIAS, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP8, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP9, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP10, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP11, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP12, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP13, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP14, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_WRAP15, 0 );
	RESET_STATE_CACHE_VALUE( D3DRS_SEPARATEALPHABLENDENABLE, FALSE );
	RESET_STATE_CACHE_VALUE( D3DRS_SRCBLENDALPHA, D3DBLEND_ONE );
	RESET_STATE_CACHE_VALUE( D3DRS_DESTBLENDALPHA, D3DBLEND_ZERO );
	RESET_STATE_CACHE_VALUE( D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
#define RESET_TEXTURE_STATE_CACHE_VALUE( stage, state, value ) pTextureStateCache[state] = value;\
	m_sD3DDev9.pD3DDevice->SetTextureStageState( stage, state, value );

////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseTextureStageCache()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::InitialiseTextureStageCache(DWORD dwStageIndex, DWORD *pTextureStateCache)
{
	memset( pTextureStateCache, 0xFF, dwMaxTextureStageStatesAllowed * sizeof( DWORD ) );

	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_COLOROP, (dwStageIndex == 0) ? D3DTOP_MODULATE : D3DTOP_DISABLE );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_COLORARG1, D3DTA_TEXTURE );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_COLORARG2, D3DTA_CURRENT );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_ALPHAOP, (dwStageIndex == 0) ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_ALPHAARG2, D3DTA_CURRENT );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_BUMPENVMAT00, 0 );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_BUMPENVMAT01, 0 );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_BUMPENVMAT10, 0 );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_BUMPENVMAT11, 0 );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_TEXCOORDINDEX, dwStageIndex );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_BUMPENVLSCALE, 0 );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_BUMPENVLOFFSET, 0 );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_COLORARG0, D3DTA_CURRENT );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_ALPHAARG0, D3DTA_CURRENT );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_RESULTARG, D3DTA_CURRENT );
	RESET_TEXTURE_STATE_CACHE_VALUE( dwStageIndex, D3DTSS_CONSTANT, D3DTA_CURRENT );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
#define RESET_SAMPLER_STATE_CACHE_VALUE( sampler, state, value ) pSamplerStateCache[state] = value;\
	m_sD3DDev9.pD3DDevice->SetSamplerState( sampler, state, value );

////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseSamplerStateCache()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::InitialiseSamplerStateCache( DWORD dwSamplerIndex, DWORD * pSamplerStateCache )
{
	memset( pSamplerStateCache, 0xFF, dwMaxSamplerStatesAllowed * sizeof( DWORD ) );

	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_BORDERCOLOR, 0 );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_MAGFILTER, D3DTEXF_POINT );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_MINFILTER, D3DTEXF_POINT );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_MIPFILTER, D3DTEXF_NONE );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_MIPMAPLODBIAS, 0 );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_MAXMIPLEVEL, 0 );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_MAXANISOTROPY, 1 );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_SRGBTEXTURE, 0 );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_ELEMENTINDEX, 0 );
	RESET_SAMPLER_STATE_CACHE_VALUE( dwSamplerIndex, D3DSAMP_DMAPOFFSET, 0 );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseTransformCache()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::InitialiseTransformCache( SD3D9TransformCache * pCache )
{
	// No need to clear, already reset.
//	memset( pCache, 0, sizeof( SD3D9TransformCache ) );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseMaterialCache()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::InitialiseMaterialCache( SD3D9MaterialCache * pCache )
{
	// No need to clear already reset.
//	memset( pCache, 0, sizeof( SD3D9MaterialCache ) );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// InitialiseLightCache()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::InitialiseLightCache( SD3D9LightCache * pCache )
{
	pCache->dwNumLights = m_sD3DDev9.sD3DDevCaps.MaxActiveLights;

	if( pCache->dwNumLights == 0xFFFFFFFF )
	{
		// Software VP supports any number of lights, so returns -1. We'll limit it to 8,
		// even though we don't use that many.
        ZAssert( m_sD3DDev9.bHardwareVP == false );
		pCache->dwNumLights = 8;
	}

	pCache->pLightsActive = new BOOL[ pCache->dwNumLights ]; //Fix memory leak -Imago 8/2/09
	pCache->pLights = new D3DLIGHT9[ pCache->dwNumLights ]; //Fix memory leak -Imago 8/2/09

	memset( pCache->pLightsActive, 0, pCache->dwNumLights * sizeof( BOOL ) );
	memset( pCache->pLights, 0, pCache->dwNumLights * sizeof( D3DLIGHT9 ) );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
// Cache access function.
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////
// SetRenderState()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetRenderState( D3DRENDERSTATETYPE State, DWORD Value )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( State < dwMaxRenderStatesAllowed );
	if( m_sD3DDev9.sDeviceStateCache.pRenderState[ State ] == Value )
	{
		return D3D_OK;
	}
	if( DrawBatch::Needs( State ) )
	{
		DrawBatch::Finish();
	}
#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumStateChanges ] ++;
#endif // EnablePerformanceCounters

	m_sD3DDev9.sDeviceStateCache.pRenderState[ State ] = Value;
	return m_sD3DDev9.pD3DDevice->SetRenderState( State, Value );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetRenderState()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetRenderState( D3DRENDERSTATETYPE State, DWORD * pValue )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( State < dwMaxRenderStatesAllowed );
	*pValue = m_sD3DDev9.sDeviceStateCache.pRenderState[ State ];
	return D3D_OK;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetTextureStageState()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetTextureStageState( DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( Stage < dwMaxTextureStages );
    ZAssert( Type < dwMaxTextureStageStatesAllowed );
	if( m_sD3DDev9.sDeviceStateCache.pTextureStageStates[Stage][Type] == Value )
	{
		return D3D_OK;
	}
	if( DrawBatch::Needs( Stage, Type ) )
	{
		DrawBatch::Finish();
	}
#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumStateChanges ] ++;
#endif // EnablePerformanceCounters

	m_sD3DDev9.sDeviceStateCache.pTextureStageStates[Stage][Type] = Value;
	return m_sD3DDev9.pD3DDevice->SetTextureStageState( Stage, Type, Value );
}

	

////////////////////////////////////////////////////////////////////////////////////////////////////
// GetTextureStageState()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::GetTextureStageState( DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD * pValue )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( Stage < dwMaxTextureStages );
    ZAssert( Type < dwMaxTextureStageStatesAllowed );
	*pValue = m_sD3DDev9.sDeviceStateCache.pTextureStageStates[Stage][Type];
	return D3D_OK;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetSamplerState()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetSamplerState( DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( Sampler < m_sD3DDev9.sDeviceStateCache.dwNumSamplers );
    ZAssert( Type < dwMaxSamplerStatesAllowed );
	
	if( m_sD3DDev9.sDeviceStateCache.pSamplerState[Sampler][Type] == Value )
	{
		return D3D_OK;
	}
	if( DrawBatch::Needs( Sampler, Type ) )
	{
		DrawBatch::Finish();
	}
#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumStateChanges ] ++;
#endif // EnablePerformanceCounters

	m_sD3DDev9.sDeviceStateCache.pSamplerState[Sampler][Type] = Value;
	return m_sD3DDev9.pD3DDevice->SetSamplerState( Sampler, Type, Value );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetSamplerState()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetSamplerState( DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD * pValue )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( Sampler < m_sD3DDev9.sDeviceStateCache.dwNumSamplers );
    ZAssert( Type < dwMaxSamplerStatesAllowed );

	*pValue = m_sD3DDev9.sDeviceStateCache.pSamplerState[Sampler][Type];
	return D3D_OK;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetTransform()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::SetTransform( D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX * pMatrix )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert(	( State == D3DTS_PROJECTION ) ||
				( State == D3DTS_VIEW ) ||
				( State == D3DTS_WORLD ) );

	HRESULT hr;
	switch( State )
	{
	case D3DTS_PROJECTION:
		memcpy( &m_sD3DDev9.sTransformCache.matProjection, pMatrix, sizeof( D3DMATRIX ) );
		hr = m_sD3DDev9.pD3DDevice->SetTransform( D3DTS_PROJECTION, pMatrix );
		break;

	case D3DTS_VIEW:
		memcpy( &m_sD3DDev9.sTransformCache.matView, pMatrix, sizeof( D3DMATRIX ) );
		hr = m_sD3DDev9.pD3DDevice->SetTransform( D3DTS_VIEW, pMatrix );
		break;

	case D3DTS_WORLD:
		memcpy( &m_sD3DDev9.sTransformCache.matWorld, pMatrix, sizeof( D3DMATRIX ) );
		hr = m_sD3DDev9.pD3DDevice->SetTransform( D3DTS_WORLD, pMatrix );
		break;

	default:
        ZAssert( false );
		hr = D3DERR_INVALIDCALL;
	}
	return hr;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetTransform()
// 
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetTransform( D3DTRANSFORMSTATETYPE State, D3DMATRIX * pMatrix )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert(	( State == D3DTS_PROJECTION ) ||
				( State == D3DTS_VIEW ) ||
				( State == D3DTS_WORLD ) );
	HRESULT hr = D3D_OK;
	switch( State )
	{
	case D3DTS_PROJECTION:
		memcpy( pMatrix, &m_sD3DDev9.sTransformCache.matProjection, sizeof( D3DMATRIX ) );
		break;

	case D3DTS_VIEW:
		memcpy( pMatrix, &m_sD3DDev9.sTransformCache.matView, sizeof( D3DMATRIX ) );
		break;

	case D3DTS_WORLD:
		memcpy( pMatrix, &m_sD3DDev9.sTransformCache.matWorld, sizeof( D3DMATRIX ) );
		break;

	default:
        ZAssert( false );
		hr = D3DERR_INVALIDCALL;
	}
	return hr;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetMaterial()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetMaterial( CONST D3DMATERIAL9 * pMaterial )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( pMaterial != NULL );

	memcpy( &m_sD3DDev9.sMaterialCache.currentMaterial, pMaterial, sizeof( D3DMATERIAL9 ) );
	return m_sD3DDev9.pD3DDevice->SetMaterial( pMaterial );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetMaterial()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetMaterial( D3DMATERIAL9 * pMaterial )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( pMaterial != NULL );
	memcpy( pMaterial, &m_sD3DDev9.sMaterialCache.currentMaterial, sizeof( D3DMATERIAL9 ) );
	return D3D_OK;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetLight()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::SetLight( DWORD Index, CONST D3DLIGHT9 * pLight )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( pLight != NULL );
    ZAssert( Index < m_sD3DDev9.sLightCache.dwNumLights );

	memcpy( &m_sD3DDev9.sLightCache.pLights[ Index ], pLight, sizeof( D3DLIGHT9 ) );
	return m_sD3DDev9.pD3DDevice->SetLight( Index, pLight );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetLight()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::GetLight( DWORD Index, D3DLIGHT9 * pLight )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( pLight != NULL );
    ZAssert( Index < m_sD3DDev9.sLightCache.dwNumLights );

	memcpy( pLight, &m_sD3DDev9.sLightCache.pLights[ Index ], sizeof( D3DLIGHT9 ) );
	return D3D_OK;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// LightEnable()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::LightEnable( DWORD Index, BOOL bEnable )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( Index < m_sD3DDev9.sLightCache.dwNumLights );

	HRESULT hr = D3D_OK;
	if( m_sD3DDev9.sLightCache.pLightsActive[ Index ] != bEnable )
	{
		m_sD3DDev9.sLightCache.pLightsActive[ Index ] = bEnable;
		hr = m_sD3DDev9.pD3DDevice->LightEnable( Index, bEnable );
	}
	return hr;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetLightEnable()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetLightEnable( DWORD Index, BOOL * pEnable )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( Index < m_sD3DDev9.sLightCache.dwNumLights );

	*pEnable = m_sD3DDev9.sLightCache.pLightsActive[Index];
	return D3D_OK;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetFVF()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetFVF( DWORD FVF )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	
	if( m_sD3DDev9.sDeviceStateCache.dwFVF == FVF )
	{
		return D3D_OK;
	}

#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumShaderChanges ] ++;
#endif // EnablePerformanceCounters

	m_sD3DDev9.sDeviceStateCache.dwFVF = FVF;
	return m_sD3DDev9.pD3DDevice->SetFVF( FVF );  //Fix memory leak -Imago 8/2/09
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetFVF()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetFVF( DWORD * pFVF )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );

	*pFVF = m_sD3DDev9.sDeviceStateCache.dwFVF;
	return D3D_OK;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetTexture( DWORD Sampler, LPDIRECT3DBASETEXTURE9 pTexture )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );

#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumTextureChanges ] ++;
#endif // EnablePerformanceCounters

	return m_sD3DDev9.pD3DDevice->SetTexture( Sampler, pTexture );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetTexture( DWORD Sampler, LPDIRECT3DBASETEXTURE9 * ppTexture )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	return m_sD3DDev9.pD3DDevice->GetTexture( Sampler, ppTexture );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetViewport()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetViewport( CONST D3DVIEWPORT9 * pViewport )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	return m_sD3DDev9.pD3DDevice->SetViewport( pViewport );
}

// Used while D3DRS_SCISSORTESTENABLE is TRUE
HRESULT	CD3DDevice9::SetScissorRect( CONST RECT * pRect )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	return m_sD3DDev9.pD3DDevice->SetScissorRect( pRect );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetViewport()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetViewport( D3DVIEWPORT9 * pViewport )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	return m_sD3DDev9.pD3DDevice->GetViewport( pViewport );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetIndices()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetIndices( LPDIRECT3DINDEXBUFFER9 pIndexData )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	return m_sD3DDev9.pD3DDevice->SetIndices( pIndexData );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetIndices()
// 
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetIndices( LPDIRECT3DINDEXBUFFER9 * ppIndexData )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	return m_sD3DDev9.pD3DDevice->GetIndices( ppIndexData );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetStreamSource()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::SetStreamSource( UINT StreamNumber, LPDIRECT3DVERTEXBUFFER9 pStreamData, UINT OffsetInBytes, UINT Stride )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	DrawBatch::Finish();		// it draws from a buffer of its own
	return m_sD3DDev9.pD3DDevice->SetStreamSource( StreamNumber, pStreamData, OffsetInBytes, Stride );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetStreamSource()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::GetStreamSource( UINT StreamNumber, LPDIRECT3DVERTEXBUFFER9 * ppStreamData, UINT * pOffsetInBytes, UINT * pStride )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	return m_sD3DDev9.pD3DDevice->GetStreamSource( StreamNumber, ppStreamData, pOffsetInBytes, pStride );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// BeginScene()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::BeginScene()
{
	return BackendDX9::Get()->BeginD3DFrame( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// EndScene()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::EndScene()
{
	return BackendDX9::Get()->EndD3DFrame( );
}

	
	
////////////////////////////////////////////////////////////////////////////////////////////////////
// DrawPrimitive()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::DrawPrimitive(	D3DPRIMITIVETYPE Type,
									UINT StartVertex,
									UINT PrimitiveCount )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );

	DrawBatch::Finish();

#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumDrawPrims ] ++;
	m_pPerformanceCounters[ eD9S_NumPrimsRendered ] += (int)PrimitiveCount;
#endif // EnablePerformanceCounters

	return m_sD3DDev9.pD3DDevice->DrawPrimitive( Type, StartVertex, PrimitiveCount );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// DrawIndexedPrimitive()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::DrawIndexedPrimitive(	D3DPRIMITIVETYPE Type, 
											INT BaseVertexIndex, 
											UINT MinIndex, 
											UINT NumVertices, 
											UINT StartIndex, 
											UINT PrimitiveCount )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );

	DrawBatch::Finish();

#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumDrawPrims ] ++;
	m_pPerformanceCounters[ eD9S_NumPrimsRendered ] += (int)PrimitiveCount;
#endif // EnablePerformanceCounters

	return m_sD3DDev9.pD3DDevice->DrawIndexedPrimitive( 
				Type, BaseVertexIndex, MinIndex, NumVertices, StartIndex, PrimitiveCount );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// DrawIndexedPrimitiveUP()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CD3DDevice9::DrawIndexedPrimitiveUP( D3DPRIMITIVETYPE PrimitiveType, 
												UINT MinVertexIndex, 
												UINT NumVertices, 
												UINT PrimitiveCount, 
												CONST void * pIndexData, 
												D3DFORMAT IndexDataFormat, 
												CONST void * pVertexStreamZeroData,
												UINT VertexStreamZeroStride )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );

	DrawBatch::Finish();

#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumDrawPrims ] ++;
	m_pPerformanceCounters[ eD9S_NumPrimsRendered ] += (int)PrimitiveCount;
#endif // EnablePerformanceCounters

	return m_sD3DDev9.pD3DDevice->DrawIndexedPrimitiveUP( 
				PrimitiveType, MinVertexIndex, NumVertices, PrimitiveCount, 
				pIndexData, IndexDataFormat, pVertexStreamZeroData, VertexStreamZeroStride );  //Fix memory leak -Imago 8/2/09
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// DrawIndexedPrimitive()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::DrawPrimitiveUP(	D3DPRIMITIVETYPE PrimitiveType, 
										UINT PrimitiveCount,
										CONST void * pVertexStreamZeroData,
										UINT VertexStreamZeroStride )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );

	DrawBatch::Finish();

#ifdef EnablePerformanceCounters
	m_pPerformanceCounters[ eD9S_NumDrawPrims ] ++;
	m_pPerformanceCounters[ eD9S_NumPrimsRendered ] += (int)PrimitiveCount;
#endif // EnablePerformanceCounters

	return m_sD3DDev9.pD3DDevice->DrawPrimitiveUP( PrimitiveType, PrimitiveCount, 
				pVertexStreamZeroData, VertexStreamZeroStride );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// ColorFill()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::ColorFill( LPDIRECT3DSURFACE9 pSurface, CONST RECT * pRect, D3DCOLOR color )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	DrawBatch::Finish();
	return m_sD3DDev9.pD3DDevice->ColorFill( pSurface, pRect, color );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetGammaRamp()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CD3DDevice9::Clear( DWORD Count, CONST D3DRECT * pRects, DWORD Flags, 
							D3DCOLOR Color, float Z, DWORD Stencil )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
	DrawBatch::Finish();
	return m_sD3DDev9.pD3DDevice->Clear( Count, pRects, Flags, Color, Z, Stencil );
}

	
	
////////////////////////////////////////////////////////////////////////////////////////////////////
// SetGammaRamp()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::SetGammaRamp( UINT iSwapChain, DWORD Flags, CONST D3DGAMMARAMP * pRamp )
{
    ZAssert( m_sD3DDev9.bInitialised == true );
    ZAssert( m_sD3DDev9.pD3DDevice != NULL );
    ZAssert( ( iSwapChain == 0 ) && ( Flags == D3DSGR_CALIBRATE ) );	// All that is ever used.
	BackendDX9::Get()->SetBrightness( pRamp->red );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// Performance statistics gathering.
////////////////////////////////////////////////////////////////////////////////////////////////////
#ifdef EnablePerformanceCounters

////////////////////////////////////////////////////////////////////////////////////////////////////
// ResetPerformanceCounters()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CD3DDevice9::ResetPerformanceCounters()
{
	m_pPerformanceCounters[ eD9S_NumDrawPrims ] = 0;
	m_pPerformanceCounters[ eD9S_NumPrimsRendered ] = 0;
	m_pPerformanceCounters[ eD9S_NumStateChanges ] = 0;
	m_pPerformanceCounters[ eD9S_NumTextureChanges ] = 0;
	m_pPerformanceCounters[ eD9S_NumShaderChanges ] = 0;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetPerformanceCounter()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
int CD3DDevice9::GetPerformanceCounter(EDevice9Stat stat)
{
	return m_pPerformanceCounters[ stat ];
}

#endif // EnablePerformanceCounters
