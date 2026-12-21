#include "SIRD3D11Device.h"

SIRD3D11Device::SIRD3D11Device( const SIRSharedPtr<SIRResourceGraph>& pGraph, HWND hWindow ) noexcept
	: SIRRenderDevice( pGraph ),
	  m_hWindow( hWindow ),
	  m_Capabilities(),
	  m_pSwapChain( nullptr ),
	  m_pRenderTarget( nullptr )
{
	initializeSwapChain();
}

SIRD3D11Device::~SIRD3D11Device( void ) noexcept
{
	if ( m_pSwapChain != nullptr ) {
		m_pSwapChain->SetFullscreenState( FALSE, nullptr );
	}

	if ( m_pImmediateContext ) {
		m_pImmediateContext->ClearState();
		m_pImmediateContext->Flush();
	}

	// 1. Release all child resources (RTVs, DSVs, SRVs, buffers, shaders, states)
	// Calling .Reset() explicitly ensures they drop before the device does
	m_pRenderTarget.Reset();
	m_pDepthStencilView.Reset();
	// ... reset remaining resources ...

	// 2. Release core interfaces in reverse order of creation
	m_pSwapChain.Reset();
	m_pImmediateContext.Reset();

#if defined( _DEBUG )
	// Check for leaks right before releasing the final device reference
	Microsoft::WRL::ComPtr<ID3D11Debug> d3dDebug;
	if ( SUCCEEDED( m_pDevice.As( &d3dDebug ) ) ) {
		d3dDebug->ReportLiveDeviceObjects( D3D11_RLDO_DETAIL | D3D11_RLDO_IGNORE_INTERNAL );
	}
#endif

	// 3. Release the device last
	m_pDevice.Reset();
}

void SIRD3D11Device::detectDevice( void ) noexcept
{
}

void SIRD3D11Device::queryDeviceFeatures( void ) noexcept
{
	D3D11_FEATURE_DATA_D3D11_OPTIONS optionsBase{};
	checkFeatureSupport( D3D11_FEATURE_D3D11_OPTIONS, &optionsBase, sizeof( optionsBase ) );

	D3D11_FEATURE_DATA_D3D11_OPTIONS1 options1{};
	checkFeatureSupport( D3D11_FEATURE_D3D11_OPTIONS1, &options1, sizeof( options1 ) );
	m_Capabilities.bMapOnDefaultBuffers = options1.MapOnDefaultBuffers;

	D3D11_FEATURE_DATA_D3D11_OPTIONS2 options2{};
	checkFeatureSupport( D3D11_FEATURE_D3D11_OPTIONS2, &options2, sizeof( options2 ) );

	D3D11_FEATURE_DATA_D3D11_OPTIONS3 options3{};
	checkFeatureSupport( D3D11_FEATURE_D3D11_OPTIONS3, &options3, sizeof( options3 ) );

	D3D11_FEATURE_DATA_D3D11_OPTIONS4 options4{};
	checkFeatureSupport( D3D11_FEATURE_D3D11_OPTIONS4, &options4, sizeof( options4 ) );
}

void SIRD3D11Device::initializeSwapChain( void ) noexcept
{
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferDesc.Width = 0;
	swapChainDesc.BufferDesc.Height = 0;
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 0;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 0;
	swapChainDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
	swapChainDesc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.BufferCount = 1;
	swapChainDesc.OutputWindow = m_hWindow;
	swapChainDesc.Windowed = TRUE;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	swapChainDesc.Flags = 0;

	D3D_FEATURE_LEVEL featureLevel{};

	D3D11CreateDeviceAndSwapChain(
		nullptr,
		D3D_DRIVER_TYPE_SOFTWARE,
		nullptr,
		0,
		nullptr,
		0,
		D3D11_SDK_VERSION,
		&swapChainDesc,
		m_pSwapChain.GetAddressOf(),
		m_pDevice.GetAddressOf(),
		&featureLevel,
		m_pImmediateContext.GetAddressOf()
	);

	initializeBackBuffer( swapChainDesc );
	createDefaultTargets( swapChainDesc );
}

void SIRD3D11Device::createDefaultTargets( const DXGI_SWAP_CHAIN_DESC& rSwapChainDesc ) noexcept
{
	D3D11_TEXTURE2D_DESC depthStencilDesc{};
	depthStencilDesc.Width = rSwapChainDesc.BufferDesc.Width;
	depthStencilDesc.Height = rSwapChainDesc.BufferDesc.Height;
	depthStencilDesc.MipLevels = 1;
	depthStencilDesc.ArraySize = 1;
	depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilDesc.SampleDesc.Count = rSwapChainDesc.SampleDesc.Count;
	depthStencilDesc.SampleDesc.Quality = rSwapChainDesc.SampleDesc.Quality;
	depthStencilDesc.Usage = D3D11_USAGE_DEFAULT;
	depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	depthStencilDesc.CPUAccessFlags = 0;
	depthStencilDesc.MiscFlags = 0;

	ID3D11Texture2D *pDepthStencilTexture = nullptr;
	m_pDevice->CreateTexture2D( &depthStencilDesc, nullptr, &pDepthStencilTexture );

	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
	dsvDesc.Format = depthStencilDesc.Format;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	dsvDesc.Texture2D.MipSlice = 0;
	dsvDesc.Flags = 0;

	m_pDevice->CreateDepthStencilView( pDepthStencilTexture, &dsvDesc, m_pDepthStencilView.GetAddressOf() );
	pDepthStencilTexture->Release();

	D3D11_DEPTH_STENCIL_DESC dsStateDesc{};
	dsStateDesc.DepthEnable = TRUE;
	dsStateDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	dsStateDesc.DepthFunc = D3D11_COMPARISON_GREATER;
	dsStateDesc.StencilEnable = FALSE;

	ID3D11DepthStencilState *pDepthStencilState = nullptr;
	m_pDevice->CreateDepthStencilState( &dsStateDesc, &pDepthStencilState );

	D3D11_VIEWPORT viewport{};
	viewport.TopLeftX = 0;
	viewport.TopLeftY = 0;
	viewport.Width = static_cast<float>( rSwapChainDesc.BufferDesc.Width );
	viewport.Height = static_cast<float>( rSwapChainDesc.BufferDesc.Height );
	viewport.MinDepth = 1.0f;
	viewport.MaxDepth = 0.0f;
	m_pImmediateContext->RSSetViewports( 1, &viewport );

	// bind the RTV to the output merger stage
	m_pImmediateContext->OMSetRenderTargets( 1, m_pRenderTarget.GetAddressOf(), m_pDepthStencilView.Get() );
	m_pImmediateContext->OMSetDepthStencilState( pDepthStencilState, 0 );

	const float szClearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	m_pImmediateContext->ClearRenderTargetView( m_pRenderTarget.Get(), szClearColor );
	m_pImmediateContext->ClearDepthStencilView( m_pDepthStencilView.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 0.0f, 0 );
}

void SIRD3D11Device::initializeBackBuffer( const DXGI_SWAP_CHAIN_DESC& rSwapChainDesc ) noexcept
{
	ID3D11Resource *pBackBuffer = nullptr;

	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};
	rtvDesc.Format = rSwapChainDesc.BufferDesc.Format;
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	rtvDesc.Texture2D.MipSlice = 0;

	m_pSwapChain->GetBuffer( 0, __uuidof( ID3D11Resource ), reinterpret_cast<void **>( &pBackBuffer ) );
	m_pDevice->CreateRenderTargetView( pBackBuffer, &rtvDesc, m_pRenderTarget.GetAddressOf() );
	pBackBuffer->Release();
}
