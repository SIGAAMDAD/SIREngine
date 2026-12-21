// SPDX-License-Identifier: MPL-2.0
// Guardless procedure inventory. Include inside a class public section.
// Include <d3d9.h> first. Define SIR_D3D_PROC and the desired receiver macros.
#ifndef SIR_D3D_PROC
#error SIR_D3D_PROC must be defined
#endif

#ifdef SIR_D3D9_NATIVE_FACTORY
SIR_D3D_PROC( registerSoftwareDevice, RegisterSoftwareDevice, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( void *pInitializeFunction ), ( pInitializeFunction ) )
SIR_D3D_PROC( registerSoftwareDevice, RegisterSoftwareDevice, pFactory, HRESULT,
	( IDirect3D9 *pFactory, void *pInitializeFunction ), ( pInitializeFunction ) )
SIR_D3D_PROC( getAdapterCount, GetAdapterCount, SIR_D3D9_NATIVE_FACTORY, UINT,
	( void ), (  ) )
SIR_D3D_PROC( getAdapterCount, GetAdapterCount, pFactory, UINT,
	( IDirect3D9 *pFactory ), (  ) )
SIR_D3D_PROC( getAdapterIdentifier, GetAdapterIdentifier, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, DWORD nFlags, D3DADAPTER_IDENTIFIER9 *pIdentifier ), ( nAdapter, nFlags, pIdentifier ) )
SIR_D3D_PROC( getAdapterIdentifier, GetAdapterIdentifier, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, DWORD nFlags, D3DADAPTER_IDENTIFIER9 *pIdentifier ), ( nAdapter, nFlags, pIdentifier ) )
SIR_D3D_PROC( getAdapterModeCount, GetAdapterModeCount, SIR_D3D9_NATIVE_FACTORY, UINT,
	( UINT nAdapter, D3DFORMAT eFormat ), ( nAdapter, eFormat ) )
SIR_D3D_PROC( getAdapterModeCount, GetAdapterModeCount, pFactory, UINT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DFORMAT eFormat ), ( nAdapter, eFormat ) )
SIR_D3D_PROC( enumAdapterModes, EnumAdapterModes, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DFORMAT eFormat, UINT nMode, D3DDISPLAYMODE *pMode ), ( nAdapter, eFormat, nMode, pMode ) )
SIR_D3D_PROC( enumAdapterModes, EnumAdapterModes, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DFORMAT eFormat, UINT nMode, D3DDISPLAYMODE *pMode ), ( nAdapter, eFormat, nMode, pMode ) )
SIR_D3D_PROC( getAdapterDisplayMode, GetAdapterDisplayMode, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDISPLAYMODE *pMode ), ( nAdapter, pMode ) )
SIR_D3D_PROC( getAdapterDisplayMode, GetAdapterDisplayMode, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDISPLAYMODE *pMode ), ( nAdapter, pMode ) )
SIR_D3D_PROC( checkDeviceType, CheckDeviceType, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eAdapterFormat, D3DFORMAT eBackBufferFormat, BOOL bWindowed ), ( nAdapter, eType, eAdapterFormat, eBackBufferFormat, bWindowed ) )
SIR_D3D_PROC( checkDeviceType, CheckDeviceType, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eAdapterFormat, D3DFORMAT eBackBufferFormat, BOOL bWindowed ), ( nAdapter, eType, eAdapterFormat, eBackBufferFormat, bWindowed ) )
SIR_D3D_PROC( checkDeviceFormat, CheckDeviceFormat, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eAdapterFormat, DWORD nUsage, D3DRESOURCETYPE eResourceType, D3DFORMAT eFormat ), ( nAdapter, eType, eAdapterFormat, nUsage, eResourceType, eFormat ) )
SIR_D3D_PROC( checkDeviceFormat, CheckDeviceFormat, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eAdapterFormat, DWORD nUsage, D3DRESOURCETYPE eResourceType, D3DFORMAT eFormat ), ( nAdapter, eType, eAdapterFormat, nUsage, eResourceType, eFormat ) )
SIR_D3D_PROC( checkDeviceMultiSampleType, CheckDeviceMultiSampleType, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eFormat, BOOL bWindowed, D3DMULTISAMPLE_TYPE eSampleType, DWORD *pQualityLevels ), ( nAdapter, eType, eFormat, bWindowed, eSampleType, pQualityLevels ) )
SIR_D3D_PROC( checkDeviceMultiSampleType, CheckDeviceMultiSampleType, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eFormat, BOOL bWindowed, D3DMULTISAMPLE_TYPE eSampleType, DWORD *pQualityLevels ), ( nAdapter, eType, eFormat, bWindowed, eSampleType, pQualityLevels ) )
SIR_D3D_PROC( checkDepthStencilMatch, CheckDepthStencilMatch, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eAdapterFormat, D3DFORMAT eRenderTargetFormat, D3DFORMAT eDepthStencilFormat ), ( nAdapter, eType, eAdapterFormat, eRenderTargetFormat, eDepthStencilFormat ) )
SIR_D3D_PROC( checkDepthStencilMatch, CheckDepthStencilMatch, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eAdapterFormat, D3DFORMAT eRenderTargetFormat, D3DFORMAT eDepthStencilFormat ), ( nAdapter, eType, eAdapterFormat, eRenderTargetFormat, eDepthStencilFormat ) )
SIR_D3D_PROC( checkDeviceFormatConversion, CheckDeviceFormatConversion, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eSourceFormat, D3DFORMAT eTargetFormat ), ( nAdapter, eType, eSourceFormat, eTargetFormat ) )
SIR_D3D_PROC( checkDeviceFormatConversion, CheckDeviceFormatConversion, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDEVTYPE eType, D3DFORMAT eSourceFormat, D3DFORMAT eTargetFormat ), ( nAdapter, eType, eSourceFormat, eTargetFormat ) )
SIR_D3D_PROC( getDeviceCaps, GetDeviceCaps, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, D3DCAPS9 *pCaps ), ( nAdapter, eType, pCaps ) )
SIR_D3D_PROC( getDeviceCaps, GetDeviceCaps, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDEVTYPE eType, D3DCAPS9 *pCaps ), ( nAdapter, eType, pCaps ) )
SIR_D3D_PROC( getAdapterMonitor, GetAdapterMonitor, SIR_D3D9_NATIVE_FACTORY, HMONITOR,
	( UINT nAdapter ), ( nAdapter ) )
SIR_D3D_PROC( getAdapterMonitor, GetAdapterMonitor, pFactory, HMONITOR,
	( IDirect3D9 *pFactory, UINT nAdapter ), ( nAdapter ) )
SIR_D3D_PROC( createDevice, CreateDevice, SIR_D3D9_NATIVE_FACTORY, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, HWND hFocusWindow, DWORD nBehaviorFlags, D3DPRESENT_PARAMETERS *pParameters, IDirect3DDevice9 **ppDevice ), ( nAdapter, eType, hFocusWindow, nBehaviorFlags, pParameters, ppDevice ) )
SIR_D3D_PROC( createDevice, CreateDevice, pFactory, HRESULT,
	( IDirect3D9 *pFactory, UINT nAdapter, D3DDEVTYPE eType, HWND hFocusWindow, DWORD nBehaviorFlags, D3DPRESENT_PARAMETERS *pParameters, IDirect3DDevice9 **ppDevice ), ( nAdapter, eType, hFocusWindow, nBehaviorFlags, pParameters, ppDevice ) )
#endif

#ifdef SIR_D3D9_NATIVE_DEVICE
SIR_D3D_PROC( testCooperativeLevel, TestCooperativeLevel, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( void ), (  ) )
SIR_D3D_PROC( testCooperativeLevel, TestCooperativeLevel, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( getAvailableTextureMem, GetAvailableTextureMem, SIR_D3D9_NATIVE_DEVICE, UINT,
	( void ), (  ) )
SIR_D3D_PROC( getAvailableTextureMem, GetAvailableTextureMem, pDevice, UINT,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( evictManagedResources, EvictManagedResources, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( void ), (  ) )
SIR_D3D_PROC( evictManagedResources, EvictManagedResources, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( getDirect3D, GetDirect3D, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3D9 **ppDirect3D ), ( ppDirect3D ) )
SIR_D3D_PROC( getDirect3D, GetDirect3D, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3D9 **ppDirect3D ), ( ppDirect3D ) )
SIR_D3D_PROC( getDeviceCaps, GetDeviceCaps, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DCAPS9 *pCaps ), ( pCaps ) )
SIR_D3D_PROC( getDeviceCaps, GetDeviceCaps, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DCAPS9 *pCaps ), ( pCaps ) )
SIR_D3D_PROC( getDisplayMode, GetDisplayMode, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nSwapChain, D3DDISPLAYMODE *pMode ), ( nSwapChain, pMode ) )
SIR_D3D_PROC( getDisplayMode, GetDisplayMode, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nSwapChain, D3DDISPLAYMODE *pMode ), ( nSwapChain, pMode ) )
SIR_D3D_PROC( getCreationParameters, GetCreationParameters, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DDEVICE_CREATION_PARAMETERS *pParameters ), ( pParameters ) )
SIR_D3D_PROC( getCreationParameters, GetCreationParameters, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DDEVICE_CREATION_PARAMETERS *pParameters ), ( pParameters ) )
SIR_D3D_PROC( setCursorProperties, SetCursorProperties, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nX, UINT nY, IDirect3DSurface9 *pBitmap ), ( nX, nY, pBitmap ) )
SIR_D3D_PROC( setCursorProperties, SetCursorProperties, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nX, UINT nY, IDirect3DSurface9 *pBitmap ), ( nX, nY, pBitmap ) )
SIR_D3D_PROC( setCursorPosition, SetCursorPosition, SIR_D3D9_NATIVE_DEVICE, void,
	( int nX, int nY, DWORD nFlags ), ( nX, nY, nFlags ) )
SIR_D3D_PROC( setCursorPosition, SetCursorPosition, pDevice, void,
	( IDirect3DDevice9 *pDevice, int nX, int nY, DWORD nFlags ), ( nX, nY, nFlags ) )
SIR_D3D_PROC( showCursor, ShowCursor, SIR_D3D9_NATIVE_DEVICE, BOOL,
	( BOOL bShow ), ( bShow ) )
SIR_D3D_PROC( showCursor, ShowCursor, pDevice, BOOL,
	( IDirect3DDevice9 *pDevice, BOOL bShow ), ( bShow ) )
SIR_D3D_PROC( createAdditionalSwapChain, CreateAdditionalSwapChain, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DPRESENT_PARAMETERS *pParameters, IDirect3DSwapChain9 **ppSwapChain ), ( pParameters, ppSwapChain ) )
SIR_D3D_PROC( createAdditionalSwapChain, CreateAdditionalSwapChain, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DPRESENT_PARAMETERS *pParameters, IDirect3DSwapChain9 **ppSwapChain ), ( pParameters, ppSwapChain ) )
SIR_D3D_PROC( getSwapChain, GetSwapChain, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nSwapChain, IDirect3DSwapChain9 **ppSwapChain ), ( nSwapChain, ppSwapChain ) )
SIR_D3D_PROC( getSwapChain, GetSwapChain, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nSwapChain, IDirect3DSwapChain9 **ppSwapChain ), ( nSwapChain, ppSwapChain ) )
SIR_D3D_PROC( getNumberOfSwapChains, GetNumberOfSwapChains, SIR_D3D9_NATIVE_DEVICE, UINT,
	( void ), (  ) )
SIR_D3D_PROC( getNumberOfSwapChains, GetNumberOfSwapChains, pDevice, UINT,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( reset, Reset, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DPRESENT_PARAMETERS *pParameters ), ( pParameters ) )
SIR_D3D_PROC( reset, Reset, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DPRESENT_PARAMETERS *pParameters ), ( pParameters ) )
SIR_D3D_PROC( present, Present, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const RECT *pSource, const RECT *pDestination, HWND hOverride, const RGNDATA *pDirtyRegion ), ( pSource, pDestination, hOverride, pDirtyRegion ) )
SIR_D3D_PROC( present, Present, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const RECT *pSource, const RECT *pDestination, HWND hOverride, const RGNDATA *pDirtyRegion ), ( pSource, pDestination, hOverride, pDirtyRegion ) )
SIR_D3D_PROC( getBackBuffer, GetBackBuffer, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nSwapChain, UINT nBackBuffer, D3DBACKBUFFER_TYPE eType, IDirect3DSurface9 **ppSurface ), ( nSwapChain, nBackBuffer, eType, ppSurface ) )
SIR_D3D_PROC( getBackBuffer, GetBackBuffer, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nSwapChain, UINT nBackBuffer, D3DBACKBUFFER_TYPE eType, IDirect3DSurface9 **ppSurface ), ( nSwapChain, nBackBuffer, eType, ppSurface ) )
SIR_D3D_PROC( getRasterStatus, GetRasterStatus, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nSwapChain, D3DRASTER_STATUS *pStatus ), ( nSwapChain, pStatus ) )
SIR_D3D_PROC( getRasterStatus, GetRasterStatus, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nSwapChain, D3DRASTER_STATUS *pStatus ), ( nSwapChain, pStatus ) )
SIR_D3D_PROC( setDialogBoxMode, SetDialogBoxMode, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( BOOL bEnable ), ( bEnable ) )
SIR_D3D_PROC( setDialogBoxMode, SetDialogBoxMode, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, BOOL bEnable ), ( bEnable ) )
SIR_D3D_PROC( setGammaRamp, SetGammaRamp, SIR_D3D9_NATIVE_DEVICE, void,
	( UINT nSwapChain, DWORD nFlags, const D3DGAMMARAMP *pRamp ), ( nSwapChain, nFlags, pRamp ) )
SIR_D3D_PROC( setGammaRamp, SetGammaRamp, pDevice, void,
	( IDirect3DDevice9 *pDevice, UINT nSwapChain, DWORD nFlags, const D3DGAMMARAMP *pRamp ), ( nSwapChain, nFlags, pRamp ) )
SIR_D3D_PROC( getGammaRamp, GetGammaRamp, SIR_D3D9_NATIVE_DEVICE, void,
	( UINT nSwapChain, D3DGAMMARAMP *pRamp ), ( nSwapChain, pRamp ) )
SIR_D3D_PROC( getGammaRamp, GetGammaRamp, pDevice, void,
	( IDirect3DDevice9 *pDevice, UINT nSwapChain, D3DGAMMARAMP *pRamp ), ( nSwapChain, pRamp ) )
SIR_D3D_PROC( createTexture, CreateTexture, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nWidth, UINT nHeight, UINT nLevels, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DTexture9 **ppTexture, HANDLE *pSharedHandle ), ( nWidth, nHeight, nLevels, nUsage, eFormat, ePool, ppTexture, pSharedHandle ) )
SIR_D3D_PROC( createTexture, CreateTexture, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nWidth, UINT nHeight, UINT nLevels, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DTexture9 **ppTexture, HANDLE *pSharedHandle ), ( nWidth, nHeight, nLevels, nUsage, eFormat, ePool, ppTexture, pSharedHandle ) )
SIR_D3D_PROC( createVolumeTexture, CreateVolumeTexture, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nWidth, UINT nHeight, UINT nDepth, UINT nLevels, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DVolumeTexture9 **ppTexture, HANDLE *pSharedHandle ), ( nWidth, nHeight, nDepth, nLevels, nUsage, eFormat, ePool, ppTexture, pSharedHandle ) )
SIR_D3D_PROC( createVolumeTexture, CreateVolumeTexture, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nWidth, UINT nHeight, UINT nDepth, UINT nLevels, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DVolumeTexture9 **ppTexture, HANDLE *pSharedHandle ), ( nWidth, nHeight, nDepth, nLevels, nUsage, eFormat, ePool, ppTexture, pSharedHandle ) )
SIR_D3D_PROC( createCubeTexture, CreateCubeTexture, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nEdgeLength, UINT nLevels, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DCubeTexture9 **ppTexture, HANDLE *pSharedHandle ), ( nEdgeLength, nLevels, nUsage, eFormat, ePool, ppTexture, pSharedHandle ) )
SIR_D3D_PROC( createCubeTexture, CreateCubeTexture, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nEdgeLength, UINT nLevels, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DCubeTexture9 **ppTexture, HANDLE *pSharedHandle ), ( nEdgeLength, nLevels, nUsage, eFormat, ePool, ppTexture, pSharedHandle ) )
SIR_D3D_PROC( createVertexBuffer, CreateVertexBuffer, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nLength, DWORD nUsage, DWORD nFVF, D3DPOOL ePool, IDirect3DVertexBuffer9 **ppBuffer, HANDLE *pSharedHandle ), ( nLength, nUsage, nFVF, ePool, ppBuffer, pSharedHandle ) )
SIR_D3D_PROC( createVertexBuffer, CreateVertexBuffer, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nLength, DWORD nUsage, DWORD nFVF, D3DPOOL ePool, IDirect3DVertexBuffer9 **ppBuffer, HANDLE *pSharedHandle ), ( nLength, nUsage, nFVF, ePool, ppBuffer, pSharedHandle ) )
SIR_D3D_PROC( createIndexBuffer, CreateIndexBuffer, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nLength, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DIndexBuffer9 **ppBuffer, HANDLE *pSharedHandle ), ( nLength, nUsage, eFormat, ePool, ppBuffer, pSharedHandle ) )
SIR_D3D_PROC( createIndexBuffer, CreateIndexBuffer, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nLength, DWORD nUsage, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DIndexBuffer9 **ppBuffer, HANDLE *pSharedHandle ), ( nLength, nUsage, eFormat, ePool, ppBuffer, pSharedHandle ) )
SIR_D3D_PROC( createRenderTarget, CreateRenderTarget, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bLockable, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bLockable, ppSurface, pSharedHandle ) )
SIR_D3D_PROC( createRenderTarget, CreateRenderTarget, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bLockable, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bLockable, ppSurface, pSharedHandle ) )
SIR_D3D_PROC( createDepthStencilSurface, CreateDepthStencilSurface, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bDiscard, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bDiscard, ppSurface, pSharedHandle ) )
SIR_D3D_PROC( createDepthStencilSurface, CreateDepthStencilSurface, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bDiscard, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bDiscard, ppSurface, pSharedHandle ) )
SIR_D3D_PROC( updateSurface, UpdateSurface, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DSurface9 *pSource, const RECT *pSourceRect, IDirect3DSurface9 *pDestination, const POINT *pDestinationPoint ), ( pSource, pSourceRect, pDestination, pDestinationPoint ) )
SIR_D3D_PROC( updateSurface, UpdateSurface, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DSurface9 *pSource, const RECT *pSourceRect, IDirect3DSurface9 *pDestination, const POINT *pDestinationPoint ), ( pSource, pSourceRect, pDestination, pDestinationPoint ) )
SIR_D3D_PROC( updateTexture, UpdateTexture, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DBaseTexture9 *pSource, IDirect3DBaseTexture9 *pDestination ), ( pSource, pDestination ) )
SIR_D3D_PROC( updateTexture, UpdateTexture, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DBaseTexture9 *pSource, IDirect3DBaseTexture9 *pDestination ), ( pSource, pDestination ) )
SIR_D3D_PROC( getRenderTargetData, GetRenderTargetData, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DSurface9 *pSource, IDirect3DSurface9 *pDestination ), ( pSource, pDestination ) )
SIR_D3D_PROC( getRenderTargetData, GetRenderTargetData, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DSurface9 *pSource, IDirect3DSurface9 *pDestination ), ( pSource, pDestination ) )
SIR_D3D_PROC( getFrontBufferData, GetFrontBufferData, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nSwapChain, IDirect3DSurface9 *pDestination ), ( nSwapChain, pDestination ) )
SIR_D3D_PROC( getFrontBufferData, GetFrontBufferData, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nSwapChain, IDirect3DSurface9 *pDestination ), ( nSwapChain, pDestination ) )
SIR_D3D_PROC( stretchRect, StretchRect, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DSurface9 *pSource, const RECT *pSourceRect, IDirect3DSurface9 *pDestination, const RECT *pDestinationRect, D3DTEXTUREFILTERTYPE eFilter ), ( pSource, pSourceRect, pDestination, pDestinationRect, eFilter ) )
SIR_D3D_PROC( stretchRect, StretchRect, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DSurface9 *pSource, const RECT *pSourceRect, IDirect3DSurface9 *pDestination, const RECT *pDestinationRect, D3DTEXTUREFILTERTYPE eFilter ), ( pSource, pSourceRect, pDestination, pDestinationRect, eFilter ) )
SIR_D3D_PROC( colorFill, ColorFill, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DSurface9 *pSurface, const RECT *pRect, D3DCOLOR nColor ), ( pSurface, pRect, nColor ) )
SIR_D3D_PROC( colorFill, ColorFill, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DSurface9 *pSurface, const RECT *pRect, D3DCOLOR nColor ), ( pSurface, pRect, nColor ) )
SIR_D3D_PROC( createOffscreenPlainSurface, CreateOffscreenPlainSurface, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle ), ( nWidth, nHeight, eFormat, ePool, ppSurface, pSharedHandle ) )
SIR_D3D_PROC( createOffscreenPlainSurface, CreateOffscreenPlainSurface, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle ), ( nWidth, nHeight, eFormat, ePool, ppSurface, pSharedHandle ) )
SIR_D3D_PROC( setRenderTarget, SetRenderTarget, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, IDirect3DSurface9 *pSurface ), ( nIndex, pSurface ) )
SIR_D3D_PROC( setRenderTarget, SetRenderTarget, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, IDirect3DSurface9 *pSurface ), ( nIndex, pSurface ) )
SIR_D3D_PROC( getRenderTarget, GetRenderTarget, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, IDirect3DSurface9 **ppSurface ), ( nIndex, ppSurface ) )
SIR_D3D_PROC( getRenderTarget, GetRenderTarget, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, IDirect3DSurface9 **ppSurface ), ( nIndex, ppSurface ) )
SIR_D3D_PROC( setDepthStencilSurface, SetDepthStencilSurface, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DSurface9 *pSurface ), ( pSurface ) )
SIR_D3D_PROC( setDepthStencilSurface, SetDepthStencilSurface, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DSurface9 *pSurface ), ( pSurface ) )
SIR_D3D_PROC( getDepthStencilSurface, GetDepthStencilSurface, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DSurface9 **ppSurface ), ( ppSurface ) )
SIR_D3D_PROC( getDepthStencilSurface, GetDepthStencilSurface, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DSurface9 **ppSurface ), ( ppSurface ) )
SIR_D3D_PROC( beginScene, BeginScene, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( void ), (  ) )
SIR_D3D_PROC( beginScene, BeginScene, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( endScene, EndScene, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( void ), (  ) )
SIR_D3D_PROC( endScene, EndScene, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( clear, Clear, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nCount, const D3DRECT *pRects, DWORD nFlags, D3DCOLOR nColor, float fDepth, DWORD nStencil ), ( nCount, pRects, nFlags, nColor, fDepth, nStencil ) )
SIR_D3D_PROC( clear, Clear, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nCount, const D3DRECT *pRects, DWORD nFlags, D3DCOLOR nColor, float fDepth, DWORD nStencil ), ( nCount, pRects, nFlags, nColor, fDepth, nStencil ) )
SIR_D3D_PROC( setTransform, SetTransform, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DTRANSFORMSTATETYPE eState, const D3DMATRIX *pMatrix ), ( eState, pMatrix ) )
SIR_D3D_PROC( setTransform, SetTransform, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DTRANSFORMSTATETYPE eState, const D3DMATRIX *pMatrix ), ( eState, pMatrix ) )
SIR_D3D_PROC( getTransform, GetTransform, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DTRANSFORMSTATETYPE eState, D3DMATRIX *pMatrix ), ( eState, pMatrix ) )
SIR_D3D_PROC( getTransform, GetTransform, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DTRANSFORMSTATETYPE eState, D3DMATRIX *pMatrix ), ( eState, pMatrix ) )
SIR_D3D_PROC( multiplyTransform, MultiplyTransform, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DTRANSFORMSTATETYPE eState, const D3DMATRIX *pMatrix ), ( eState, pMatrix ) )
SIR_D3D_PROC( multiplyTransform, MultiplyTransform, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DTRANSFORMSTATETYPE eState, const D3DMATRIX *pMatrix ), ( eState, pMatrix ) )
SIR_D3D_PROC( setViewport, SetViewport, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const D3DVIEWPORT9 *pViewport ), ( pViewport ) )
SIR_D3D_PROC( setViewport, SetViewport, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const D3DVIEWPORT9 *pViewport ), ( pViewport ) )
SIR_D3D_PROC( getViewport, GetViewport, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DVIEWPORT9 *pViewport ), ( pViewport ) )
SIR_D3D_PROC( getViewport, GetViewport, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DVIEWPORT9 *pViewport ), ( pViewport ) )
SIR_D3D_PROC( setMaterial, SetMaterial, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const D3DMATERIAL9 *pMaterial ), ( pMaterial ) )
SIR_D3D_PROC( setMaterial, SetMaterial, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const D3DMATERIAL9 *pMaterial ), ( pMaterial ) )
SIR_D3D_PROC( getMaterial, GetMaterial, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DMATERIAL9 *pMaterial ), ( pMaterial ) )
SIR_D3D_PROC( getMaterial, GetMaterial, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DMATERIAL9 *pMaterial ), ( pMaterial ) )
SIR_D3D_PROC( setLight, SetLight, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, const D3DLIGHT9 *pLight ), ( nIndex, pLight ) )
SIR_D3D_PROC( setLight, SetLight, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, const D3DLIGHT9 *pLight ), ( nIndex, pLight ) )
SIR_D3D_PROC( getLight, GetLight, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, D3DLIGHT9 *pLight ), ( nIndex, pLight ) )
SIR_D3D_PROC( getLight, GetLight, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, D3DLIGHT9 *pLight ), ( nIndex, pLight ) )
SIR_D3D_PROC( lightEnable, LightEnable, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, BOOL bEnable ), ( nIndex, bEnable ) )
SIR_D3D_PROC( lightEnable, LightEnable, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, BOOL bEnable ), ( nIndex, bEnable ) )
SIR_D3D_PROC( getLightEnable, GetLightEnable, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, BOOL *pEnable ), ( nIndex, pEnable ) )
SIR_D3D_PROC( getLightEnable, GetLightEnable, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, BOOL *pEnable ), ( nIndex, pEnable ) )
SIR_D3D_PROC( setClipPlane, SetClipPlane, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, const float *pPlane ), ( nIndex, pPlane ) )
SIR_D3D_PROC( setClipPlane, SetClipPlane, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, const float *pPlane ), ( nIndex, pPlane ) )
SIR_D3D_PROC( getClipPlane, GetClipPlane, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nIndex, float *pPlane ), ( nIndex, pPlane ) )
SIR_D3D_PROC( getClipPlane, GetClipPlane, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nIndex, float *pPlane ), ( nIndex, pPlane ) )
SIR_D3D_PROC( setRenderState, SetRenderState, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DRENDERSTATETYPE eState, DWORD nValue ), ( eState, nValue ) )
SIR_D3D_PROC( setRenderState, SetRenderState, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DRENDERSTATETYPE eState, DWORD nValue ), ( eState, nValue ) )
SIR_D3D_PROC( getRenderState, GetRenderState, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DRENDERSTATETYPE eState, DWORD *pValue ), ( eState, pValue ) )
SIR_D3D_PROC( getRenderState, GetRenderState, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DRENDERSTATETYPE eState, DWORD *pValue ), ( eState, pValue ) )
SIR_D3D_PROC( createStateBlock, CreateStateBlock, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DSTATEBLOCKTYPE eType, IDirect3DStateBlock9 **ppBlock ), ( eType, ppBlock ) )
SIR_D3D_PROC( createStateBlock, CreateStateBlock, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DSTATEBLOCKTYPE eType, IDirect3DStateBlock9 **ppBlock ), ( eType, ppBlock ) )
SIR_D3D_PROC( beginStateBlock, BeginStateBlock, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( void ), (  ) )
SIR_D3D_PROC( beginStateBlock, BeginStateBlock, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( endStateBlock, EndStateBlock, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DStateBlock9 **ppBlock ), ( ppBlock ) )
SIR_D3D_PROC( endStateBlock, EndStateBlock, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DStateBlock9 **ppBlock ), ( ppBlock ) )
SIR_D3D_PROC( setClipStatus, SetClipStatus, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const D3DCLIPSTATUS9 *pStatus ), ( pStatus ) )
SIR_D3D_PROC( setClipStatus, SetClipStatus, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const D3DCLIPSTATUS9 *pStatus ), ( pStatus ) )
SIR_D3D_PROC( getClipStatus, GetClipStatus, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DCLIPSTATUS9 *pStatus ), ( pStatus ) )
SIR_D3D_PROC( getClipStatus, GetClipStatus, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DCLIPSTATUS9 *pStatus ), ( pStatus ) )
SIR_D3D_PROC( getTexture, GetTexture, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nStage, IDirect3DBaseTexture9 **ppTexture ), ( nStage, ppTexture ) )
SIR_D3D_PROC( getTexture, GetTexture, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nStage, IDirect3DBaseTexture9 **ppTexture ), ( nStage, ppTexture ) )
SIR_D3D_PROC( setTexture, SetTexture, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nStage, IDirect3DBaseTexture9 *pTexture ), ( nStage, pTexture ) )
SIR_D3D_PROC( setTexture, SetTexture, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nStage, IDirect3DBaseTexture9 *pTexture ), ( nStage, pTexture ) )
SIR_D3D_PROC( getTextureStageState, GetTextureStageState, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nStage, D3DTEXTURESTAGESTATETYPE eType, DWORD *pValue ), ( nStage, eType, pValue ) )
SIR_D3D_PROC( getTextureStageState, GetTextureStageState, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nStage, D3DTEXTURESTAGESTATETYPE eType, DWORD *pValue ), ( nStage, eType, pValue ) )
SIR_D3D_PROC( setTextureStageState, SetTextureStageState, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nStage, D3DTEXTURESTAGESTATETYPE eType, DWORD nValue ), ( nStage, eType, nValue ) )
SIR_D3D_PROC( setTextureStageState, SetTextureStageState, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nStage, D3DTEXTURESTAGESTATETYPE eType, DWORD nValue ), ( nStage, eType, nValue ) )
SIR_D3D_PROC( getSamplerState, GetSamplerState, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nSampler, D3DSAMPLERSTATETYPE eType, DWORD *pValue ), ( nSampler, eType, pValue ) )
SIR_D3D_PROC( getSamplerState, GetSamplerState, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nSampler, D3DSAMPLERSTATETYPE eType, DWORD *pValue ), ( nSampler, eType, pValue ) )
SIR_D3D_PROC( setSamplerState, SetSamplerState, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nSampler, D3DSAMPLERSTATETYPE eType, DWORD nValue ), ( nSampler, eType, nValue ) )
SIR_D3D_PROC( setSamplerState, SetSamplerState, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nSampler, D3DSAMPLERSTATETYPE eType, DWORD nValue ), ( nSampler, eType, nValue ) )
SIR_D3D_PROC( validateDevice, ValidateDevice, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD *pPasses ), ( pPasses ) )
SIR_D3D_PROC( validateDevice, ValidateDevice, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD *pPasses ), ( pPasses ) )
SIR_D3D_PROC( setPaletteEntries, SetPaletteEntries, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nPalette, const PALETTEENTRY *pEntries ), ( nPalette, pEntries ) )
SIR_D3D_PROC( setPaletteEntries, SetPaletteEntries, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nPalette, const PALETTEENTRY *pEntries ), ( nPalette, pEntries ) )
SIR_D3D_PROC( getPaletteEntries, GetPaletteEntries, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nPalette, PALETTEENTRY *pEntries ), ( nPalette, pEntries ) )
SIR_D3D_PROC( getPaletteEntries, GetPaletteEntries, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nPalette, PALETTEENTRY *pEntries ), ( nPalette, pEntries ) )
SIR_D3D_PROC( setCurrentTexturePalette, SetCurrentTexturePalette, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nPalette ), ( nPalette ) )
SIR_D3D_PROC( setCurrentTexturePalette, SetCurrentTexturePalette, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nPalette ), ( nPalette ) )
SIR_D3D_PROC( getCurrentTexturePalette, GetCurrentTexturePalette, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT *pPalette ), ( pPalette ) )
SIR_D3D_PROC( getCurrentTexturePalette, GetCurrentTexturePalette, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT *pPalette ), ( pPalette ) )
SIR_D3D_PROC( setScissorRect, SetScissorRect, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const RECT *pRect ), ( pRect ) )
SIR_D3D_PROC( setScissorRect, SetScissorRect, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const RECT *pRect ), ( pRect ) )
SIR_D3D_PROC( getScissorRect, GetScissorRect, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( RECT *pRect ), ( pRect ) )
SIR_D3D_PROC( getScissorRect, GetScissorRect, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, RECT *pRect ), ( pRect ) )
SIR_D3D_PROC( setSoftwareVertexProcessing, SetSoftwareVertexProcessing, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( BOOL bSoftware ), ( bSoftware ) )
SIR_D3D_PROC( setSoftwareVertexProcessing, SetSoftwareVertexProcessing, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, BOOL bSoftware ), ( bSoftware ) )
SIR_D3D_PROC( getSoftwareVertexProcessing, GetSoftwareVertexProcessing, SIR_D3D9_NATIVE_DEVICE, BOOL,
	( void ), (  ) )
SIR_D3D_PROC( getSoftwareVertexProcessing, GetSoftwareVertexProcessing, pDevice, BOOL,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( setNPatchMode, SetNPatchMode, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( float fSegments ), ( fSegments ) )
SIR_D3D_PROC( setNPatchMode, SetNPatchMode, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, float fSegments ), ( fSegments ) )
SIR_D3D_PROC( getNPatchMode, GetNPatchMode, SIR_D3D9_NATIVE_DEVICE, float,
	( void ), (  ) )
SIR_D3D_PROC( getNPatchMode, GetNPatchMode, pDevice, float,
	( IDirect3DDevice9 *pDevice ), (  ) )
SIR_D3D_PROC( drawPrimitive, DrawPrimitive, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DPRIMITIVETYPE eType, UINT nStartVertex, UINT nPrimitiveCount ), ( eType, nStartVertex, nPrimitiveCount ) )
SIR_D3D_PROC( drawPrimitive, DrawPrimitive, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DPRIMITIVETYPE eType, UINT nStartVertex, UINT nPrimitiveCount ), ( eType, nStartVertex, nPrimitiveCount ) )
SIR_D3D_PROC( drawIndexedPrimitive, DrawIndexedPrimitive, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DPRIMITIVETYPE eType, INT nBaseVertex, UINT nMinVertex, UINT nVertexCount, UINT nStartIndex, UINT nPrimitiveCount ), ( eType, nBaseVertex, nMinVertex, nVertexCount, nStartIndex, nPrimitiveCount ) )
SIR_D3D_PROC( drawIndexedPrimitive, DrawIndexedPrimitive, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DPRIMITIVETYPE eType, INT nBaseVertex, UINT nMinVertex, UINT nVertexCount, UINT nStartIndex, UINT nPrimitiveCount ), ( eType, nBaseVertex, nMinVertex, nVertexCount, nStartIndex, nPrimitiveCount ) )
SIR_D3D_PROC( drawPrimitiveUP, DrawPrimitiveUP, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DPRIMITIVETYPE eType, UINT nPrimitiveCount, const void *pVertices, UINT nStride ), ( eType, nPrimitiveCount, pVertices, nStride ) )
SIR_D3D_PROC( drawPrimitiveUP, DrawPrimitiveUP, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DPRIMITIVETYPE eType, UINT nPrimitiveCount, const void *pVertices, UINT nStride ), ( eType, nPrimitiveCount, pVertices, nStride ) )
SIR_D3D_PROC( drawIndexedPrimitiveUP, DrawIndexedPrimitiveUP, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DPRIMITIVETYPE eType, UINT nMinVertex, UINT nVertexCount, UINT nPrimitiveCount, const void *pIndices, D3DFORMAT eIndexFormat, const void *pVertices, UINT nStride ), ( eType, nMinVertex, nVertexCount, nPrimitiveCount, pIndices, eIndexFormat, pVertices, nStride ) )
SIR_D3D_PROC( drawIndexedPrimitiveUP, DrawIndexedPrimitiveUP, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DPRIMITIVETYPE eType, UINT nMinVertex, UINT nVertexCount, UINT nPrimitiveCount, const void *pIndices, D3DFORMAT eIndexFormat, const void *pVertices, UINT nStride ), ( eType, nMinVertex, nVertexCount, nPrimitiveCount, pIndices, eIndexFormat, pVertices, nStride ) )
SIR_D3D_PROC( processVertices, ProcessVertices, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nSourceStart, UINT nDestinationIndex, UINT nVertexCount, IDirect3DVertexBuffer9 *pBuffer, IDirect3DVertexDeclaration9 *pDeclaration, DWORD nFlags ), ( nSourceStart, nDestinationIndex, nVertexCount, pBuffer, pDeclaration, nFlags ) )
SIR_D3D_PROC( processVertices, ProcessVertices, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nSourceStart, UINT nDestinationIndex, UINT nVertexCount, IDirect3DVertexBuffer9 *pBuffer, IDirect3DVertexDeclaration9 *pDeclaration, DWORD nFlags ), ( nSourceStart, nDestinationIndex, nVertexCount, pBuffer, pDeclaration, nFlags ) )
SIR_D3D_PROC( createVertexDeclaration, CreateVertexDeclaration, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const D3DVERTEXELEMENT9 *pElements, IDirect3DVertexDeclaration9 **ppDeclaration ), ( pElements, ppDeclaration ) )
SIR_D3D_PROC( createVertexDeclaration, CreateVertexDeclaration, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const D3DVERTEXELEMENT9 *pElements, IDirect3DVertexDeclaration9 **ppDeclaration ), ( pElements, ppDeclaration ) )
SIR_D3D_PROC( setVertexDeclaration, SetVertexDeclaration, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DVertexDeclaration9 *pDeclaration ), ( pDeclaration ) )
SIR_D3D_PROC( setVertexDeclaration, SetVertexDeclaration, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DVertexDeclaration9 *pDeclaration ), ( pDeclaration ) )
SIR_D3D_PROC( getVertexDeclaration, GetVertexDeclaration, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DVertexDeclaration9 **ppDeclaration ), ( ppDeclaration ) )
SIR_D3D_PROC( getVertexDeclaration, GetVertexDeclaration, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DVertexDeclaration9 **ppDeclaration ), ( ppDeclaration ) )
SIR_D3D_PROC( setFVF, SetFVF, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD nFVF ), ( nFVF ) )
SIR_D3D_PROC( setFVF, SetFVF, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD nFVF ), ( nFVF ) )
SIR_D3D_PROC( getFVF, GetFVF, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( DWORD *pFVF ), ( pFVF ) )
SIR_D3D_PROC( getFVF, GetFVF, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, DWORD *pFVF ), ( pFVF ) )
SIR_D3D_PROC( createVertexShader, CreateVertexShader, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const DWORD *pFunction, IDirect3DVertexShader9 **ppShader ), ( pFunction, ppShader ) )
SIR_D3D_PROC( createVertexShader, CreateVertexShader, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const DWORD *pFunction, IDirect3DVertexShader9 **ppShader ), ( pFunction, ppShader ) )
SIR_D3D_PROC( setVertexShader, SetVertexShader, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DVertexShader9 *pShader ), ( pShader ) )
SIR_D3D_PROC( setVertexShader, SetVertexShader, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DVertexShader9 *pShader ), ( pShader ) )
SIR_D3D_PROC( getVertexShader, GetVertexShader, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DVertexShader9 **ppShader ), ( ppShader ) )
SIR_D3D_PROC( getVertexShader, GetVertexShader, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DVertexShader9 **ppShader ), ( ppShader ) )
SIR_D3D_PROC( setVertexShaderConstantF, SetVertexShaderConstantF, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, const float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setVertexShaderConstantF, SetVertexShaderConstantF, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, const float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getVertexShaderConstantF, GetVertexShaderConstantF, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getVertexShaderConstantF, GetVertexShaderConstantF, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setVertexShaderConstantI, SetVertexShaderConstantI, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, const int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setVertexShaderConstantI, SetVertexShaderConstantI, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, const int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getVertexShaderConstantI, GetVertexShaderConstantI, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getVertexShaderConstantI, GetVertexShaderConstantI, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setVertexShaderConstantB, SetVertexShaderConstantB, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, const BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( setVertexShaderConstantB, SetVertexShaderConstantB, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, const BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( getVertexShaderConstantB, GetVertexShaderConstantB, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( getVertexShaderConstantB, GetVertexShaderConstantB, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( setStreamSource, SetStreamSource, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStream, IDirect3DVertexBuffer9 *pBuffer, UINT nOffset, UINT nStride ), ( nStream, pBuffer, nOffset, nStride ) )
SIR_D3D_PROC( setStreamSource, SetStreamSource, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStream, IDirect3DVertexBuffer9 *pBuffer, UINT nOffset, UINT nStride ), ( nStream, pBuffer, nOffset, nStride ) )
SIR_D3D_PROC( getStreamSource, GetStreamSource, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStream, IDirect3DVertexBuffer9 **ppBuffer, UINT *pOffset, UINT *pStride ), ( nStream, ppBuffer, pOffset, pStride ) )
SIR_D3D_PROC( getStreamSource, GetStreamSource, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStream, IDirect3DVertexBuffer9 **ppBuffer, UINT *pOffset, UINT *pStride ), ( nStream, ppBuffer, pOffset, pStride ) )
SIR_D3D_PROC( setStreamSourceFreq, SetStreamSourceFreq, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStream, UINT nSetting ), ( nStream, nSetting ) )
SIR_D3D_PROC( setStreamSourceFreq, SetStreamSourceFreq, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStream, UINT nSetting ), ( nStream, nSetting ) )
SIR_D3D_PROC( getStreamSourceFreq, GetStreamSourceFreq, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStream, UINT *pSetting ), ( nStream, pSetting ) )
SIR_D3D_PROC( getStreamSourceFreq, GetStreamSourceFreq, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStream, UINT *pSetting ), ( nStream, pSetting ) )
SIR_D3D_PROC( setIndices, SetIndices, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DIndexBuffer9 *pBuffer ), ( pBuffer ) )
SIR_D3D_PROC( setIndices, SetIndices, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DIndexBuffer9 *pBuffer ), ( pBuffer ) )
SIR_D3D_PROC( getIndices, GetIndices, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DIndexBuffer9 **ppBuffer ), ( ppBuffer ) )
SIR_D3D_PROC( getIndices, GetIndices, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DIndexBuffer9 **ppBuffer ), ( ppBuffer ) )
SIR_D3D_PROC( createPixelShader, CreatePixelShader, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( const DWORD *pFunction, IDirect3DPixelShader9 **ppShader ), ( pFunction, ppShader ) )
SIR_D3D_PROC( createPixelShader, CreatePixelShader, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, const DWORD *pFunction, IDirect3DPixelShader9 **ppShader ), ( pFunction, ppShader ) )
SIR_D3D_PROC( setPixelShader, SetPixelShader, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DPixelShader9 *pShader ), ( pShader ) )
SIR_D3D_PROC( setPixelShader, SetPixelShader, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DPixelShader9 *pShader ), ( pShader ) )
SIR_D3D_PROC( getPixelShader, GetPixelShader, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( IDirect3DPixelShader9 **ppShader ), ( ppShader ) )
SIR_D3D_PROC( getPixelShader, GetPixelShader, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, IDirect3DPixelShader9 **ppShader ), ( ppShader ) )
SIR_D3D_PROC( setPixelShaderConstantF, SetPixelShaderConstantF, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, const float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setPixelShaderConstantF, SetPixelShaderConstantF, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, const float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getPixelShaderConstantF, GetPixelShaderConstantF, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getPixelShaderConstantF, GetPixelShaderConstantF, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, float *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setPixelShaderConstantI, SetPixelShaderConstantI, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, const int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setPixelShaderConstantI, SetPixelShaderConstantI, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, const int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getPixelShaderConstantI, GetPixelShaderConstantI, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( getPixelShaderConstantI, GetPixelShaderConstantI, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, int *pData, UINT nVectorCount ), ( nStartRegister, pData, nVectorCount ) )
SIR_D3D_PROC( setPixelShaderConstantB, SetPixelShaderConstantB, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, const BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( setPixelShaderConstantB, SetPixelShaderConstantB, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, const BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( getPixelShaderConstantB, GetPixelShaderConstantB, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nStartRegister, BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( getPixelShaderConstantB, GetPixelShaderConstantB, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nStartRegister, BOOL *pData, UINT nBoolCount ), ( nStartRegister, pData, nBoolCount ) )
SIR_D3D_PROC( drawRectPatch, DrawRectPatch, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nHandle, const float *pSegments, const D3DRECTPATCH_INFO *pInfo ), ( nHandle, pSegments, pInfo ) )
SIR_D3D_PROC( drawRectPatch, DrawRectPatch, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nHandle, const float *pSegments, const D3DRECTPATCH_INFO *pInfo ), ( nHandle, pSegments, pInfo ) )
SIR_D3D_PROC( drawTriPatch, DrawTriPatch, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nHandle, const float *pSegments, const D3DTRIPATCH_INFO *pInfo ), ( nHandle, pSegments, pInfo ) )
SIR_D3D_PROC( drawTriPatch, DrawTriPatch, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nHandle, const float *pSegments, const D3DTRIPATCH_INFO *pInfo ), ( nHandle, pSegments, pInfo ) )
SIR_D3D_PROC( deletePatch, DeletePatch, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( UINT nHandle ), ( nHandle ) )
SIR_D3D_PROC( deletePatch, DeletePatch, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, UINT nHandle ), ( nHandle ) )
SIR_D3D_PROC( createQuery, CreateQuery, SIR_D3D9_NATIVE_DEVICE, HRESULT,
	( D3DQUERYTYPE eType, IDirect3DQuery9 **ppQuery ), ( eType, ppQuery ) )
SIR_D3D_PROC( createQuery, CreateQuery, pDevice, HRESULT,
	( IDirect3DDevice9 *pDevice, D3DQUERYTYPE eType, IDirect3DQuery9 **ppQuery ), ( eType, ppQuery ) )
#endif

#ifdef SIR_D3D9_NATIVE_FACTORY_EX
SIR_D3D_PROC( getAdapterModeCountEx, GetAdapterModeCountEx, SIR_D3D9_NATIVE_FACTORY_EX, UINT,
	( UINT nAdapter, const D3DDISPLAYMODEFILTER *pFilter ), ( nAdapter, pFilter ) )
SIR_D3D_PROC( getAdapterModeCountEx, GetAdapterModeCountEx, pFactory, UINT,
	( IDirect3D9Ex *pFactory, UINT nAdapter, const D3DDISPLAYMODEFILTER *pFilter ), ( nAdapter, pFilter ) )
SIR_D3D_PROC( enumAdapterModesEx, EnumAdapterModesEx, SIR_D3D9_NATIVE_FACTORY_EX, HRESULT,
	( UINT nAdapter, const D3DDISPLAYMODEFILTER *pFilter, UINT nMode, D3DDISPLAYMODEEX *pMode ), ( nAdapter, pFilter, nMode, pMode ) )
SIR_D3D_PROC( enumAdapterModesEx, EnumAdapterModesEx, pFactory, HRESULT,
	( IDirect3D9Ex *pFactory, UINT nAdapter, const D3DDISPLAYMODEFILTER *pFilter, UINT nMode, D3DDISPLAYMODEEX *pMode ), ( nAdapter, pFilter, nMode, pMode ) )
SIR_D3D_PROC( getAdapterDisplayModeEx, GetAdapterDisplayModeEx, SIR_D3D9_NATIVE_FACTORY_EX, HRESULT,
	( UINT nAdapter, D3DDISPLAYMODEEX *pMode, D3DDISPLAYROTATION *pRotation ), ( nAdapter, pMode, pRotation ) )
SIR_D3D_PROC( getAdapterDisplayModeEx, GetAdapterDisplayModeEx, pFactory, HRESULT,
	( IDirect3D9Ex *pFactory, UINT nAdapter, D3DDISPLAYMODEEX *pMode, D3DDISPLAYROTATION *pRotation ), ( nAdapter, pMode, pRotation ) )
SIR_D3D_PROC( createDeviceEx, CreateDeviceEx, SIR_D3D9_NATIVE_FACTORY_EX, HRESULT,
	( UINT nAdapter, D3DDEVTYPE eType, HWND hFocusWindow, DWORD nBehaviorFlags, D3DPRESENT_PARAMETERS *pParameters, D3DDISPLAYMODEEX *pFullscreenMode, IDirect3DDevice9Ex **ppDevice ), ( nAdapter, eType, hFocusWindow, nBehaviorFlags, pParameters, pFullscreenMode, ppDevice ) )
SIR_D3D_PROC( createDeviceEx, CreateDeviceEx, pFactory, HRESULT,
	( IDirect3D9Ex *pFactory, UINT nAdapter, D3DDEVTYPE eType, HWND hFocusWindow, DWORD nBehaviorFlags, D3DPRESENT_PARAMETERS *pParameters, D3DDISPLAYMODEEX *pFullscreenMode, IDirect3DDevice9Ex **ppDevice ), ( nAdapter, eType, hFocusWindow, nBehaviorFlags, pParameters, pFullscreenMode, ppDevice ) )
SIR_D3D_PROC( getAdapterLUID, GetAdapterLUID, SIR_D3D9_NATIVE_FACTORY_EX, HRESULT,
	( UINT nAdapter, LUID *pLUID ), ( nAdapter, pLUID ) )
SIR_D3D_PROC( getAdapterLUID, GetAdapterLUID, pFactory, HRESULT,
	( IDirect3D9Ex *pFactory, UINT nAdapter, LUID *pLUID ), ( nAdapter, pLUID ) )
#endif

#ifdef SIR_D3D9_NATIVE_DEVICE_EX
SIR_D3D_PROC( setConvolutionMonoKernel, SetConvolutionMonoKernel, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT nWidth, UINT nHeight, float *pRows, float *pColumns ), ( nWidth, nHeight, pRows, pColumns ) )
SIR_D3D_PROC( setConvolutionMonoKernel, SetConvolutionMonoKernel, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT nWidth, UINT nHeight, float *pRows, float *pColumns ), ( nWidth, nHeight, pRows, pColumns ) )
SIR_D3D_PROC( composeRects, ComposeRects, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( IDirect3DSurface9 *pSource, IDirect3DSurface9 *pDestination, IDirect3DVertexBuffer9 *pSourceRects, UINT nRects, IDirect3DVertexBuffer9 *pDestinationRects, D3DCOMPOSERECTSOP eOperation, INT nXOffset, INT nYOffset ), ( pSource, pDestination, pSourceRects, nRects, pDestinationRects, eOperation, nXOffset, nYOffset ) )
SIR_D3D_PROC( composeRects, ComposeRects, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, IDirect3DSurface9 *pSource, IDirect3DSurface9 *pDestination, IDirect3DVertexBuffer9 *pSourceRects, UINT nRects, IDirect3DVertexBuffer9 *pDestinationRects, D3DCOMPOSERECTSOP eOperation, INT nXOffset, INT nYOffset ), ( pSource, pDestination, pSourceRects, nRects, pDestinationRects, eOperation, nXOffset, nYOffset ) )
SIR_D3D_PROC( presentEx, PresentEx, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( const RECT *pSource, const RECT *pDestination, HWND hOverride, const RGNDATA *pDirtyRegion, DWORD nFlags ), ( pSource, pDestination, hOverride, pDirtyRegion, nFlags ) )
SIR_D3D_PROC( presentEx, PresentEx, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, const RECT *pSource, const RECT *pDestination, HWND hOverride, const RGNDATA *pDirtyRegion, DWORD nFlags ), ( pSource, pDestination, hOverride, pDirtyRegion, nFlags ) )
SIR_D3D_PROC( getGPUThreadPriority, GetGPUThreadPriority, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( INT *pPriority ), ( pPriority ) )
SIR_D3D_PROC( getGPUThreadPriority, GetGPUThreadPriority, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, INT *pPriority ), ( pPriority ) )
SIR_D3D_PROC( setGPUThreadPriority, SetGPUThreadPriority, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( INT nPriority ), ( nPriority ) )
SIR_D3D_PROC( setGPUThreadPriority, SetGPUThreadPriority, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, INT nPriority ), ( nPriority ) )
SIR_D3D_PROC( waitForVBlank, WaitForVBlank, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT nSwapChain ), ( nSwapChain ) )
SIR_D3D_PROC( waitForVBlank, WaitForVBlank, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT nSwapChain ), ( nSwapChain ) )
SIR_D3D_PROC( checkResourceResidency, CheckResourceResidency, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( IDirect3DResource9 **ppResources, UINT32 nResources ), ( ppResources, nResources ) )
SIR_D3D_PROC( checkResourceResidency, CheckResourceResidency, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, IDirect3DResource9 **ppResources, UINT32 nResources ), ( ppResources, nResources ) )
SIR_D3D_PROC( setMaximumFrameLatency, SetMaximumFrameLatency, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT nLatency ), ( nLatency ) )
SIR_D3D_PROC( setMaximumFrameLatency, SetMaximumFrameLatency, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT nLatency ), ( nLatency ) )
SIR_D3D_PROC( getMaximumFrameLatency, GetMaximumFrameLatency, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT *pLatency ), ( pLatency ) )
SIR_D3D_PROC( getMaximumFrameLatency, GetMaximumFrameLatency, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT *pLatency ), ( pLatency ) )
SIR_D3D_PROC( checkDeviceState, CheckDeviceState, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( HWND hDestination ), ( hDestination ) )
SIR_D3D_PROC( checkDeviceState, CheckDeviceState, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, HWND hDestination ), ( hDestination ) )
SIR_D3D_PROC( createRenderTargetEx, CreateRenderTargetEx, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bLockable, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle, DWORD nUsage ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bLockable, ppSurface, pSharedHandle, nUsage ) )
SIR_D3D_PROC( createRenderTargetEx, CreateRenderTargetEx, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bLockable, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle, DWORD nUsage ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bLockable, ppSurface, pSharedHandle, nUsage ) )
SIR_D3D_PROC( createOffscreenPlainSurfaceEx, CreateOffscreenPlainSurfaceEx, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle, DWORD nUsage ), ( nWidth, nHeight, eFormat, ePool, ppSurface, pSharedHandle, nUsage ) )
SIR_D3D_PROC( createOffscreenPlainSurfaceEx, CreateOffscreenPlainSurfaceEx, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DPOOL ePool, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle, DWORD nUsage ), ( nWidth, nHeight, eFormat, ePool, ppSurface, pSharedHandle, nUsage ) )
SIR_D3D_PROC( createDepthStencilSurfaceEx, CreateDepthStencilSurfaceEx, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bDiscard, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle, DWORD nUsage ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bDiscard, ppSurface, pSharedHandle, nUsage ) )
SIR_D3D_PROC( createDepthStencilSurfaceEx, CreateDepthStencilSurfaceEx, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT nWidth, UINT nHeight, D3DFORMAT eFormat, D3DMULTISAMPLE_TYPE eSamples, DWORD nQuality, BOOL bDiscard, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle, DWORD nUsage ), ( nWidth, nHeight, eFormat, eSamples, nQuality, bDiscard, ppSurface, pSharedHandle, nUsage ) )
SIR_D3D_PROC( resetEx, ResetEx, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( D3DPRESENT_PARAMETERS *pParameters, D3DDISPLAYMODEEX *pFullscreenMode ), ( pParameters, pFullscreenMode ) )
SIR_D3D_PROC( resetEx, ResetEx, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, D3DPRESENT_PARAMETERS *pParameters, D3DDISPLAYMODEEX *pFullscreenMode ), ( pParameters, pFullscreenMode ) )
SIR_D3D_PROC( getDisplayModeEx, GetDisplayModeEx, SIR_D3D9_NATIVE_DEVICE_EX, HRESULT,
	( UINT nSwapChain, D3DDISPLAYMODEEX *pMode, D3DDISPLAYROTATION *pRotation ), ( nSwapChain, pMode, pRotation ) )
SIR_D3D_PROC( getDisplayModeEx, GetDisplayModeEx, pDevice, HRESULT,
	( IDirect3DDevice9Ex *pDevice, UINT nSwapChain, D3DDISPLAYMODEEX *pMode, D3DDISPLAYROTATION *pRotation ), ( nSwapChain, pMode, pRotation ) )
#endif
