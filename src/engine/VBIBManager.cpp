#include "VBIBManager.h"

#include <vector>

#include <zassert.h>

#include "BackendDX9.h"
#include "DrawBatch.h"
#include "MeshLimits.h"
#include "context.h"

////////////////////////////////////////////////////////////////////////////////////////////////////
// Class implemented as a singleton (mSingleInstance).
// Use static function Get() to get access to the single instance of this class.

CVBIBManager CVBIBManager::mSingleInstance;

////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
CVBIBManager::CVBIBManager()
{
}


////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
CVBIBManager::~CVBIBManager()
{
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Initialise()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVBIBManager::Initialise( )
{
	BackendDX9::Get();
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// Shutdown()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVBIBManager::Shutdown( )
{
	BackendDX9::Get()->Shutdown( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// EvictDefaultPoolResources()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void CVBIBManager::EvictDefaultPoolResources( )
{
	BackendDX9::Get()->ReleaseForReset( );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// AddVerticesToBuffer()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVBIBManager::AddVerticesToBuffer(	SVBIBHandle * pResult,
										BYTE * pVertices,
										DWORD dwNumVertices,
										DWORD dwVertexSize,
										DWORD dwFVF )
{
	VertexLayout layout;
	if( ( BackendDX9::GetVertexLayout( dwFVF, layout ) == false ) || ( GetVertexSize( layout ) != dwVertexSize ) )
	{
		LogRefusedMesh( "its vertex format isn't known" );
		return false;
	}

	MeshVertices vertices;
	if( BackendDX9::Get()->CreateVertices( layout, pVertices, dwNumVertices, vertices ) == false )
	{
		return false;
	}

	pResult->eType					= eBT_Vertex;
	pResult->dwBufferIndex			= vertices.block;
	pResult->dwBufferFormat			= dwFVF;
	pResult->dwNumElements			= vertices.count;
	pResult->dwFirstElementOffset	= vertices.offset;
	return true;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// AddIndicesToBuffer()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVBIBManager::AddIndicesToBuffer(	SVBIBHandle * pResult,
										BYTE * pIndices,
										DWORD dwNumIndices,
										D3DFORMAT d3dIndexFormat )
{
	if( d3dIndexFormat != D3DFMT_INDEX16 )
	{
		LogRefusedMesh( "its indices aren't 16 bits" );
		return false;
	}

	MeshIndices indices;
	if( BackendDX9::Get()->CreateIndices( (const uint16_t*) pIndices, dwNumIndices, indices ) == false )
	{
		return false;
	}

	pResult->eType					= eBT_Index;
	pResult->dwBufferIndex			= indices.block;
	pResult->dwBufferFormat			= d3dIndexFormat;
	pResult->dwNumElements			= indices.count;
	pResult->dwFirstElementOffset	= indices.offset;
	return true;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// AddLegacyVerticesToBuffer()
// Separate function for reordering vertex data to match FFP layout.
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVBIBManager::AddLegacyVerticesToBuffer(	SVBIBHandle * pResult,
												BYTE * pVertices,
												DWORD dwNumVertices,
												DWORD dwVertexSize,
												DWORD dwFVF )
{
	// Reorder the data. Too many corners are refused without looking at them.
	const Vertex * pSrcData = (const Vertex *) pVertices;
	std::vector<D3DVERTEX> d3dVertices( IsCornerCountAllowed( dwNumVertices ) ? dwNumVertices : 0 );
	for( size_t i=0; i<d3dVertices.size(); i++ )
	{
		d3dVertices[i].x = pSrcData[i].x;
		d3dVertices[i].y = pSrcData[i].y;
		d3dVertices[i].z = pSrcData[i].z;
		d3dVertices[i].nx = pSrcData[i].nx;
		d3dVertices[i].ny = pSrcData[i].ny;
		d3dVertices[i].nz = pSrcData[i].nz;
		d3dVertices[i].tu = pSrcData[i].u;
		d3dVertices[i].tv = pSrcData[i].v;
	}
	return AddVerticesToBuffer( pResult, (BYTE*) d3dVertices.data(), dwNumVertices, sizeof( D3DVERTEX ), dwFVF );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// AddLegacyLitVerticesToBuffer()
// Separate function for reordering vertex data to match FFP layout.
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVBIBManager::AddLegacyLitVerticesToBuffer(	SVBIBHandle * pResult,
													BYTE * pVertices,
													DWORD dwNumVertices,
													DWORD dwVertexSize,
													DWORD dwFVF )
{
	// Reorder the data. Too many corners are refused without looking at them.
	const VertexL * pSrcData = (const VertexL *) pVertices;
	std::vector<D3DLVERTEX> litVertices( IsCornerCountAllowed( dwNumVertices ) ? dwNumVertices : 0 );
	for( size_t i=0; i<litVertices.size(); i++ )
	{
		litVertices[i].x = pSrcData[i].x;
		litVertices[i].y = pSrcData[i].y;
		litVertices[i].z = pSrcData[i].z;
		litVertices[i].dcSpecular = 0;
		litVertices[i].dwReserved = 0;
		litVertices[i].dcColor = D3DCOLOR_COLORVALUE( pSrcData[i].r, pSrcData[i].g, pSrcData[i].b, pSrcData[i].a );
		litVertices[i].tu = pSrcData[i].u;
		litVertices[i].tv = pSrcData[i].v;
	}
	return AddVerticesToBuffer( pResult, (BYTE*) litVertices.data(), dwNumVertices, sizeof( D3DLVERTEX ), dwFVF );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetVertexAndIndexStreams()
// Set the vertex and index streams.
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVBIBManager::SetVertexAndIndexStreams(	const SVBIBHandle * pVB,
												const SVBIBHandle * pIB )
{
	MeshVertices vertices;
	vertices.block	= pVB->dwBufferIndex;
	vertices.offset	= pVB->dwFirstElementOffset;
	vertices.count	= pVB->dwNumElements;

	MeshIndices indices;
	indices.block	= pIB->dwBufferIndex;
	indices.offset	= pIB->dwFirstElementOffset;
	indices.count	= pIB->dwNumElements;

	HRESULT hr = BackendDX9::Get()->UseMesh( vertices, indices );
    ZAssert( hr == S_OK );
	return hr;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// AllocateDynamicVertexBuffer()
// Acquire a buffer for adding dynamic vertices. An attempt is made to locate an
// existing dynamic vertex buffer. The corresponding LockDynamicVertexBuffer() function
// must be called to add vertex data to the stream.
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVBIBManager::AllocateDynamicVertexBuffer(	SVBIBHandle * pResult,
												DWORD dwMaxVertices,
												DWORD dwVertexSize,
												DWORD dwFVF )
{
	VertexLayout layout;
	FrameSpace space;
	if( ( BackendDX9::GetVertexLayout( dwFVF, layout ) == false ) ||
		( GetVertexSize( layout ) != dwVertexSize ) ||
		( BackendDX9::Get()->CreateFrameSpace( layout, dwMaxVertices, space ) == false ) )
	{
		*pResult = SVBIBHandle();
		return false;
	}

	pResult->eType					= eBT_VertexDynamic;
	pResult->dwBufferIndex			= space.block;
	pResult->dwBufferFormat			= dwFVF;
	pResult->dwNumElements			= dwMaxVertices;
	pResult->dwFirstElementOffset	= 0;
	return true;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// LockDynamicVertexBuffer()
// Store the offset in the handle.
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVBIBManager::LockDynamicVertexBuffer(	SVBIBHandle * pHandle,
											DWORD dwNumVertsRequired,	
											void ** ppbData )
{
	// What waits is drawn from the same space. If it were drawn between this and the caller's draw, the handle would have the wrong offset.
	DrawBatch::Finish();

	FrameSpace space;
	space.block = pHandle->dwBufferIndex;
	return BackendDX9::Get()->OpenFrameVertices( space, dwNumVertsRequired, *ppbData, pHandle->dwFirstElementOffset );
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// UnlockDynamicVertexBuffer()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
bool CVBIBManager::UnlockDynamicVertexBuffer( SVBIBHandle * pHandle )
{
	FrameSpace space;
	space.block = pHandle->dwBufferIndex;
	BackendDX9::Get()->CloseFrameVertices( space );
	return true;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// SetVertexStream()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CVBIBManager::SetVertexStream( const SVBIBHandle * pVB )
{
	FrameSpace space;
	space.block = pVB->dwBufferIndex;
	HRESULT hr = BackendDX9::Get()->UseFrameVertices( space );
    ZAssert( hr == S_OK );
	return hr;
}
