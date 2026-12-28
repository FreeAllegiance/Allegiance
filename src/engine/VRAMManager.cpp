#include "VRAMManager.h"

#include <base.h>
#include <zassert.h>

#include "BackendDX9.h"
#include "D3DDevice9.h"

////////////////////////////////////////////////////////////////////////////////////////////////////
// Class implemented as a singleton (mSingleInstance).
// Use static function Get() to get access to the single instance of this class.

CVRAMManager CVRAMManager::mSingleInstance;

////////////////////////////////////////////////////////////////////////////////////////////////////
#ifdef CREATE_TEST_TEXTURE
TEXHANDLE g_TestTextureHandle = INVALID_TEX_HANDLE;
#endif // CREATE_TEST_TEXTURE


////////////////////////////////////////////////////////////////////////////////////////////////////
// CVRAMManager()
// Constructor.
////////////////////////////////////////////////////////////////////////////////////////////////////
CVRAMManager::CVRAMManager()
{
	memset(&m_sVRAM, 0, sizeof(CVRAMManager::SVRAMManagerState));
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// ~CVRAMManager()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
CVRAMManager::~CVRAMManager()
{
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Initialise()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVRAMManager::Initialise()
{
	if (m_sVRAM.bInitialised == false)
	{
		// Now valid for use.
		m_sVRAM.bInitialised = true;
	}

#ifdef CREATE_TEST_TEXTURE
	g_TestTextureHandle = AllocateHandle();
	HRESULT hr = CreateTexture(g_TestTextureHandle,
		D3DFMT_A8R8G8B8,
		32,
		32,
		false,
		"Test Texture");
    ZAssert(hr == D3D_OK);
	D3DLOCKED_RECT lockRect;
	hr = LockTexture(g_TestTextureHandle, &lockRect);
    ZAssert(hr == D3D_OK);

	// Fill in data - blue and black solid texture.
    uint32_t dwX, dwY;
    uint32_t * pData;
	for (dwY = 0; dwY<32; dwY++)
	{
        pData = (uint32_t*)((BYTE*)lockRect.pBits + (dwY * lockRect.Pitch));
		for (dwX = 0; dwX<32; dwX += 4)
		{
			if ((dwY & 0x1) == 0)
			{
				*pData++ = 0xFF000000;
				*pData++ = 0xFF000000;
				*pData++ = 0xFF4040FF;
				*pData++ = 0xFF4040FF;
			}
			else
			{
				*pData++ = 0xFF4040FF;
				*pData++ = 0xFF4040FF;
				*pData++ = 0xFF000000;
				*pData++ = 0xFF000000;
			}
		}
	}

	UnlockTexture(g_TestTextureHandle);
#endif // CREATE_TEST_TEXTURE
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// Shutdown()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVRAMManager::Shutdown()
{
	if (m_sVRAM.bInitialised == true)
	{
        uint32_t i;

#ifdef CREATE_TEST_TEXTURE
		if (g_TestTextureHandle != INVALID_TEX_HANDLE)
		{
			ReleaseHandle(g_TestTextureHandle);
		}
#endif // CREATE_TEST_TEXTURE

		// Clear out any additional render target if currently pushed.
		BackendDX9::Get()->PopTarget();

		// Clear each assigned texture.
		for (i = 0; i<CD3DDevice9::Get()->GetDevCaps()->MaxSimultaneousTextures; i++)
		{
			SetTexture(INVALID_TEX_HANDLE, i);
		}
	}
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// EvictDefaultPoolResources()
// Release any resources in the DEFAULT pool. Currently only render targets.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVRAMManager::EvictDefaultPoolResources()
{
    ZAssert(m_sVRAM.bInitialised);
    uint32_t i;

	if (m_sVRAM.bInitialised == true)
	{
		// Clear out any additional render target if currently pushed.
		BackendDX9::Get()->PopTarget();

		// Clear each assigned texture.
		for (i = 0; i<CD3DDevice9::Get()->GetDevCaps()->MaxSimultaneousTextures; i++)
		{
			SetTexture(INVALID_TEX_HANDLE, i);
		}

		BackendDX9::Get()->ReleaseTargetsForReset();
	}
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetTotalTextureCount()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
int CVRAMManager::GetTotalTextureCount()
{
	return BackendDX9::Get()->GetTextureCount();
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// AllocateHandle()
// The handle is taken once it has a texture. Until then, the next call returns the same one.
////////////////////////////////////////////////////////////////////////////////////////////////////
TEXHANDLE CVRAMManager::AllocateHandle()
{
	return BackendDX9::Get()->ReserveTexture();
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// CreateTexture()
// Physically allocate a D3D resource for the given texture handle. No special usage is ever asked for,
// and the only pool other than D3DPOOL_MANAGED is D3DPOOL_SCRATCH, for textures that stay in memory.
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::CreateTexture(TEXHANDLE	texHandle,
    D3DFORMAT	texFormat,
    uint32_t		dwWidth,
    uint32_t		dwHeight,
    bool		bSystemMemory,
    const char *szTextureName /*= NULL*/,
    uint32_t		dwUsageFlags /*= 0*/,
    D3DPOOL		texPool /*= D3DPOOL_MANAGED*/)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
    ZAssert(dwUsageFlags == 0);

	TextureOptions options;
	options.bSmallVersions = m_sVRAM.bMipMapGenerationEnabled;
	options.bMemoryOnly = bSystemMemory || texPool == D3DPOOL_SCRATCH;
	options.bKeepCopy = m_sVRAM.bKeepCopies;
	return BackendDX9::Get()->CreateTextureAt(texHandle, dwWidth, dwHeight, texFormat, options) ? D3D_OK : E_FAIL;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// CreateTextureFromFile()
// Color key is always black.
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::CreateTextureFromFile(TEXHANDLE	texHandle,
	const WinPoint *	pTargetSize,
	IObject *			pobjectMemory,
	const bool			bColorKey,
	const char *		szTextureName /*= NULL*/)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);

	TextureOptions options;
	options.bSmallVersions = m_sVRAM.bMipMapGenerationEnabled;
	options.bKeepCopy = m_sVRAM.bKeepCopies;

	ZFile * pFile = (ZFile*)pobjectMemory;
	HRESULT hr = BackendDX9::Get()->CreatePictureAt(texHandle, pFile->GetPointer(), pFile->GetLength(),
		pTargetSize->x, pTargetSize->y, bColorKey, options);
	if (FAILED(hr))
	{
		debugf("CVRAMManager: picture %s can't be loaded, so it stays empty, hr=0x%08x\n",
			(szTextureName != NULL) ? szTextureName : "(no name)", hr);
	}
    ZAssert(hr == D3D_OK);
	return hr;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// CreateRenderTarget()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::CreateRenderTarget(TEXHANDLE	texHandle,
    uint32_t		dwWidth,
    uint32_t		dwHeight)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
	return BackendDX9::Get()->CreateTargetAt(texHandle, dwWidth, dwHeight) ? D3D_OK : E_FAIL;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// ReleaseHandle()
// Function returns true if resource ref count reaches zero.
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVRAMManager::ReleaseHandle(TEXHANDLE texHandle)
{
	if (BackendDX9::Get()->HasTexture(texHandle) == false)
	{
		return false;
	}
	BackendDX9::Get()->ReleaseTexture(texHandle);
	return BackendDX9::Get()->HasTexture(texHandle) == false;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// LockTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CVRAMManager::LockTexture(TEXHANDLE			texHandle,
	D3DLOCKED_RECT *	pLocked,
    uint32_t				dwFlags /*= 0*/,
    uint32_t				dwLevel /*= 0*/,
	CONST RECT *		pAreaToLock /*= NULL*/)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
    ZAssert(dwLevel == 0);
	return BackendDX9::Get()->Lock(texHandle, pAreaToLock, dwFlags, *pLocked);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// LockTextureToRead()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT	CVRAMManager::LockTextureToRead(TEXHANDLE	texHandle,
	D3DLOCKED_RECT *	pLocked,
	CONST RECT *		pAreaToLock /*= NULL*/)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
	PixelRect area = {};
	if (pAreaToLock != NULL)
	{
		area = { pAreaToLock->left, pAreaToLock->top, pAreaToLock->right, pAreaToLock->bottom };
	}
	return BackendDX9::Get()->OpenTexture(texHandle, TextureAccess::Read, (pAreaToLock != NULL) ? &area : NULL,
		pLocked->pBits, pLocked->Pitch) ? D3D_OK : D3DERR_NOTAVAILABLE;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// UnlockTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::UnlockTexture(TEXHANDLE	texHandle,
    uint32_t		dwLevel /*= 0*/)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
    ZAssert(dwLevel == 0);
	return BackendDX9::Get()->Unlock(texHandle);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::SetTexture(TEXHANDLE texHandle, uint32_t dwTextureStage)
{
	HRESULT hr;

	if (texHandle == INVALID_TEX_HANDLE)
	{
		hr = CD3DDevice9::Get()->Device()->SetTexture(dwTextureStage, NULL);
	}
	else
	{
		hr = CD3DDevice9::Get()->Device()->SetTexture(dwTextureStage, BackendDX9::Get()->GetD3DTexture(texHandle));
	}

	return hr;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// IsTextureValid()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVRAMManager::IsTextureValid(TEXHANDLE texHandle)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
	return BackendDX9::Get()->HasTexture(texHandle);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetOriginalDimensions()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVRAMManager::GetOriginalDimensions(TEXHANDLE texHandle, uint32_t * pdwWidth, uint32_t * pdwHeight)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
	TextureInfo info;
	BackendDX9::Get()->GetTextureInfo(texHandle, info);
	*pdwWidth = info.width;
	*pdwHeight = info.height;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetActualDimensions()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVRAMManager::GetActualDimensions(TEXHANDLE texHandle, uint32_t * pdwWidth, uint32_t * pdwHeight)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
	TextureInfo info;
	BackendDX9::Get()->GetTextureInfo(texHandle, info);
	*pdwWidth = info.storedWidth;
	*pdwHeight = info.storedHeight;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetTextureFormat()
// The format that was asked for.
////////////////////////////////////////////////////////////////////////////////////////////////////
D3DFORMAT CVRAMManager::GetTextureFormat(TEXHANDLE texHandle)
{
    ZAssert(texHandle != INVALID_TEX_HANDLE);
	return BackendDX9::Get()->GetD3DTextureFormat(texHandle);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetPower2()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
uint32_t CVRAMManager::GetPower2(uint32_t dwInitialValue)
{
	return BackendDX9::GetStoredSide(dwInitialValue);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// GetTextureDesc()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVRAMManager::GetTextureDesc(TEXHANDLE texHandle, D3DSURFACE_DESC * pDesc)
{
	return BackendDX9::Get()->GetTextureDesc(texHandle, *pDesc);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// HoldTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::HoldTexture(TEXHANDLE texHandle, IDirect3DSurface9 ** ppHeld)
{
	return BackendDX9::Get()->HoldTexture(texHandle, ppHeld);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// FillTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::FillTexture(TEXHANDLE texHandle, const Picture & picture)
{
	return BackendDX9::Get()->FillTexture(texHandle, picture);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// ResizeTexture()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::ResizeTexture(TEXHANDLE hSource, bool bBlackIsClear, TEXHANDLE hTarget)
{
	return BackendDX9::Get()->ResizeTexture(hSource, bBlackIsClear, hTarget);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// FillRenderTarget()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVRAMManager::FillRenderTarget(TEXHANDLE texHandle, const RECT & rect, D3DCOLOR color)
{
	const PixelRect area = { rect.left, rect.top, rect.right, rect.bottom };
	BackendDX9::Get()->FillTarget(texHandle, area, color);
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// PushRenderTarget()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::PushRenderTarget(TEXHANDLE texHandle, uint32_t dwTargetIndex /*=0*/)
{
    ZAssert(dwTargetIndex == 0);			// Only support target index zero for now.
	return BackendDX9::Get()->PushD3DTarget(texHandle);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// PopRenderTarget()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVRAMManager::PopRenderTarget(uint32_t dwTargetIndex /*=0*/)
{
    ZAssert(dwTargetIndex == 0);				// Only support target index zero for now.
	return BackendDX9::Get()->PopD3DTarget();
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetEnableMipMapGeneration()
// If bMipMapGenerationEnabled is true, any textures created will also generate mipmaps.
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVRAMManager::SetEnableMipMapGeneration(bool bEnable)
{
	// Don't allow set to true if the device doesn't support auto mipmap generation.
	//	m_sVRAM.bMipMapGenerationEnabled = false;
	m_sVRAM.bMipMapGenerationEnabled = bEnable && CD3DDevice9::Get()->GetDevFlags()->bCanAutoGenMipMaps;
}
