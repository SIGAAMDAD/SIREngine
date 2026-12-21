#include "SIRDXGIFactory.h"
#include "SIRDXGIDevice.h"
#include <dxgi.h>
#include <winnt.h>

template<typename TDescriptor>
static void copyAdapterDescription( const TDescriptor& rDesc, SIRDXGIAdapterInfo& rInfo ) noexcept
{
	memcpy( rInfo.szDescription, rDesc.Description, sizeof( rInfo.szDescription ) );

	rInfo.luid = rDesc.AdapterLuid;

	rInfo.nVendorID = rDesc.VendorId;
	rInfo.nDeviceID = rDesc.DeviceId;
	rInfo.nSubSystemID = rDesc.SubSysId;
	rInfo.nRevision = rDesc.Revision;

	rInfo.nDedicatedVideoMemory = rDesc.DedicatedVideoMemory;
	rInfo.nDedicatedSystemMemory = rDesc.DedicatedSystemMemory;
	rInfo.nSharedSystemMemory = rDesc.SharedSystemMemory;
}

SIRDXGIFactory::SIRDXGIFactory( const SIRSharedPtr<SIRResourceGraph>& pGraph ) noexcept
	: m_pFactory( nullptr ),
	  m_Adapters(),
	  m_Capabilities{}
{
	m_Capabilities.eVersion = SIRDXGIFactoryVersion::Invalid;
}

SIRRenderResult SIRDXGIFactory::initialize( void ) noexcept
{
	if ( m_pFactory != nullptr ) {
		return SIRRenderResult::InvalidState;
	}

	const HRESULT hResult = CreateDXGIFactory( IID_PPV_ARGS( m_pFactory.GetAddressOf() ) );
	if ( FAILED( hResult ) ) {
		SIR_LOG_ERROR( LogDXGIDriver, "Failed to create DXGI factory: {:#x}", hResult );
		return SIRRenderResult::DriverError;
	}

	SIRRenderResult eResult = queryFactoryVersion();
	if ( eResult == SIRRenderResult::Success ) {
		eResult = queryFactoryCapabilities();
	}
	if ( eResult == SIRRenderResult::Success ) {
		eResult = enumerateAdapters();
	}
	if ( eResult == SIRRenderResult::Success ) {
		eResult = enumerateWarpAdapter();
	}
	if ( eResult != SIRRenderResult::Success ) {
		shutdown();
		return eResult;
	}

	SIR_LOG_INFO( LogDXGIDriver, "Initialized DXGI factory {} with {} adapters", static_cast<uint32_t>( m_Capabilities.eVersion ), m_Adapters.size() );

	return SIRRenderResult::Success;
}

void SIRDXGIFactory::shutdown( void ) noexcept
{
	m_Adapters.clear();
	m_pFactory.Reset();

	m_Capabilities = {};
	m_Capabilities.eVersion = SIRDXGIFactoryVersion::Invalid;
}

SIRSpan<const SIRDXGIAdapterInfo> SIRDXGIFactory::getAdapters( void ) const noexcept
{
	return SIRSpan<const SIRDXGIAdapterInfo>( m_Adapters.data(), m_Adapters.size() );
}

const SIRDXGIAdapterInfo *SIRDXGIFactory::findAdapterByLUID( const LUID& rLUID ) const noexcept
{
	for ( const SIRDXGIAdapterInfo& rInfo : m_Adapters ) {
		if ( rInfo.luid.HighPart == rLUID.HighPart && rInfo.luid.LowPart == rLUID.LowPart ) {
			return &rInfo;
		}
	}

	return nullptr;
}

const SIRDXGIAdapterInfo *SIRDXGIFactory::pickBestHardwareAdapter( void ) const noexcept
{
	const SIRDXGIAdapterInfo *pBestAdapter = nullptr;

	for ( const SIRDXGIAdapterInfo& rInfo : m_Adapters ) {
		if ( rInfo.eType != SIRDXGIAdapterType::Hardware ) {
			continue;
		}
		if ( pBestAdapter == nullptr || rInfo.nDedicatedVideoMemory > pBestAdapter->nDedicatedVideoMemory ) {
			pBestAdapter = &rInfo;
		}
	}

	return pBestAdapter;
}

const SIRDXGIAdapterInfo *SIRDXGIFactory::getWarpAdapter( void ) const noexcept
{
	for ( const SIRDXGIAdapterInfo& rInfo : m_Adapters ) {
		if ( rInfo.eType == SIRDXGIAdapterType::WARP ) {
			return &rInfo;
		}
	}

	return nullptr;
}

bool SIRDXGIFactory::hasWarpAdapter( void ) const noexcept
{
	return getWarpAdapter() != nullptr;
}

bool SIRDXGIFactory::isCurrent( void ) const noexcept
{
	if ( m_pFactory == nullptr ) {
		return false;
	}
	if ( !supportsVersion( SIRDXGIFactoryVersion::Factory1 ) ) {
		return true;
	}

	const Microsoft::WRL::ComPtr<IDXGIFactory1> pFactory = As<IDXGIFactory1>();

	if ( pFactory == nullptr ) {
		return false;
	}

	return pFactory->IsCurrent() != FALSE;
}

SIRRenderResult SIRDXGIFactory::queryFactoryVersion( void ) noexcept
{
	static const IID FactoryInterfaces[] = {
		__uuidof( IDXGIFactory1 ),
		__uuidof( IDXGIFactory2 ),
		__uuidof( IDXGIFactory3 ),
		__uuidof( IDXGIFactory4 ),
		__uuidof( IDXGIFactory5 ),
		__uuidof( IDXGIFactory6 ),
		__uuidof( IDXGIFactory7 )
	};

	m_Capabilities.eVersion = SIRDXGIFactoryVersion::Factory0;

	for ( uint32_t nIndex = 0U; nIndex < 7U; nIndex++ ) {
		Microsoft::WRL::ComPtr<IUnknown> pInterface;

		const HRESULT hResult = m_pFactory->QueryInterface( FactoryInterfaces[nIndex], reinterpret_cast<void **>( pInterface.GetAddressOf() ) );
		if ( hResult == E_NOINTERFACE ) {
			break;
		}

		if ( FAILED( hResult ) ) {
			SIR_LOG_ERROR( LogDXGIDriver, "DXGI factory interface {} query failed: {:#x}", nIndex + 1U, hResult );
			return SIRRenderResult::DriverError;
		}

		m_Capabilities.eVersion = static_cast<SIRDXGIFactoryVersion>( nIndex + 1U );
		SIR_LOG_DEBUG( LogDXGIDriver, "Discovered DXGI factory interface {}", nIndex + 1U );
	}

	return SIRRenderResult::Success;
}

SIRRenderResult SIRDXGIFactory::queryFactoryCapabilities( void ) noexcept
{
	m_Capabilities.bSupportsStereo = supportsVersion( SIRDXGIFactoryVersion::Factory2 );
	m_Capabilities.bSupportsModernSwapChains = supportsVersion( SIRDXGIFactoryVersion::Factory2 );
	m_Capabilities.bSupportsWarpEnumeration = supportsVersion( SIRDXGIFactoryVersion::Factory4 );
	m_Capabilities.bSupportsGPUPreference = supportsVersion( SIRDXGIFactoryVersion::Factory6 );
	m_Capabilities.bSupportsAdapterNotifications = supportsVersion( SIRDXGIFactoryVersion::Factory7 );
	m_Capabilities.bSupportsTearing = false;

	if ( supportsVersion( SIRDXGIFactoryVersion::Factory5 ) ) {
		const Microsoft::WRL::ComPtr<IDXGIFactory5> pFactory = As<IDXGIFactory5>();

		if ( pFactory == nullptr ) {
			return SIRRenderResult::DriverError;
		}

		BOOL bSupportsTearing = FALSE;

		const HRESULT hResult = pFactory->CheckFeatureSupport( DXGI_FEATURE_PRESENT_ALLOW_TEARING, &bSupportsTearing, sizeof( bSupportsTearing ) );

		if ( FAILED( hResult ) ) {
			SIR_LOG_WARNING( LogDXGIDriver, "Failed to query tearing support: {:#x}", hResult );
		} else {
			m_Capabilities.bSupportsTearing = bSupportsTearing != FALSE;
		}
	}

	return SIRRenderResult::Success;
}

SIRRenderResult SIRDXGIFactory::enumerateAdapters( void ) noexcept
{
	Microsoft::WRL::ComPtr<IDXGIFactory1> pFactory1 = nullptr;

	if ( supportsVersion( SIRDXGIFactoryVersion::Factory1 ) ) {
		pFactory1 = As<IDXGIFactory1>();

		if ( pFactory1 == nullptr ) {
			return SIRRenderResult::DriverError;
		}
	}

	for ( UINT nIndex = 0U;; nIndex++ ) {
		Microsoft::WRL::ComPtr<IDXGIAdapter> pAdapter = nullptr;

		HRESULT hResult{};

		if ( pFactory1 != nullptr ) {
			Microsoft::WRL::ComPtr<IDXGIAdapter1> pAdapter1;

			hResult = pFactory1->EnumAdapters1( nIndex, pAdapter1.GetAddressOf() );

			if ( SUCCEEDED( hResult ) ) {
				pAdapter = pAdapter1;
			}
		} else {
			hResult = m_pFactory->EnumAdapters( nIndex, pAdapter.GetAddressOf() );
		}

		if ( hResult == DXGI_ERROR_NOT_FOUND ) {
			break;
		}

		if ( FAILED( hResult ) ) {
			SIR_LOG_ERROR( LogDXGIDriver, "Failed to enumerate adapter {}: {:#x}", nIndex, hResult );
			return SIRRenderResult::DriverError;
		}

		const SIRRenderResult eResult = registerAdapter( pAdapter );

		if ( eResult != SIRRenderResult::Success ) {
			return eResult;
		}
	}

	return SIRRenderResult::Success;
}

SIRRenderResult SIRDXGIFactory::enumerateWarpAdapter( void ) noexcept
{
	if ( !m_Capabilities.bSupportsWarpEnumeration ) {
		return SIRRenderResult::Success;
	}

	const Microsoft::WRL::ComPtr<IDXGIFactory4> pFactory = As<IDXGIFactory4>();

	if ( pFactory == nullptr ) {
		return SIRRenderResult::DriverError;
	}

	Microsoft::WRL::ComPtr<IDXGIAdapter> pAdapter;

	const HRESULT hResult = pFactory->EnumWarpAdapter( IID_PPV_ARGS( pAdapter.GetAddressOf() ) );

	if ( FAILED( hResult ) ) {
		SIR_LOG_WARNING( LogDXGIDriver, "Failed to enumerate WARP adapter: {:#x}", hResult );

		return SIRRenderResult::Success;
	}

	DXGI_ADAPTER_DESC adapterDesc{};

	const HRESULT hDescResult = pAdapter->GetDesc( &adapterDesc );

	if ( FAILED( hDescResult ) ) {
		SIR_LOG_ERROR( LogDXGIDriver, "Failed to retrieve WARP adapter description: {:#x}", hDescResult );

		return SIRRenderResult::DriverError;
	}

	const SIRRenderResult eResult = registerAdapter( pAdapter );

	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}

	for ( SIRDXGIAdapterInfo& rInfo : m_Adapters ) {
		if ( rInfo.luid.HighPart == adapterDesc.AdapterLuid.HighPart && rInfo.luid.LowPart == adapterDesc.AdapterLuid.LowPart ) {
			rInfo.eType = SIRDXGIAdapterType::WARP;

			SIR_LOG_INFO( LogDXGIDriver, "Registered Microsoft WARP adapter" );

			return SIRRenderResult::Success;
		}
	}

	SIR_LOG_ERROR( LogDXGIDriver, "Registered WARP adapter could not be located" );

	return SIRRenderResult::InvalidState;
}

SIRRenderResult SIRDXGIFactory::registerAdapter( const Microsoft::WRL::ComPtr<IDXGIAdapter>& pAdapter ) noexcept
{
	if ( pAdapter == nullptr ) {
		return SIRRenderResult::InvalidArgument;
	}

	SIRDXGIAdapterInfo adapterInfo{};

	adapterInfo.pAdapter = pAdapter;
	adapterInfo.eVersion = SIRDXGIAdapterVersion::Invalid;
	adapterInfo.eType = SIRDXGIAdapterType::Unknown;

	SIRRenderResult eResult = queryAdapterVersion( adapterInfo );

	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}

	eResult = queryAdapterDescription( adapterInfo );

	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}

	if ( findAdapterByLUID( adapterInfo.luid ) != nullptr ) {
		return SIRRenderResult::Success;
	}

	classifyAdapter( adapterInfo );

	m_Adapters.push_back( adapterInfo );

	SIR_LOG_DEBUG(
		LogDXGIDriver,
		"Registered DXGI adapter vendor {:#x}, device {:#x}, type {}",
		adapterInfo.nVendorID,
		adapterInfo.nDeviceID,
		static_cast<uint32_t>( adapterInfo.eType )
	);

	return SIRRenderResult::Success;
}

SIRRenderResult SIRDXGIFactory::queryAdapterVersion( SIRDXGIAdapterInfo& rInfo ) const noexcept
{
	static const IID AdapterInterfaces[] = { __uuidof( IDXGIAdapter1 ), __uuidof( IDXGIAdapter2 ), __uuidof( IDXGIAdapter3 ), __uuidof( IDXGIAdapter4 ) };

	rInfo.eVersion = SIRDXGIAdapterVersion::Adapter0;

	for ( uint32_t nIndex = 0U; nIndex < 4U; nIndex++ ) {
		Microsoft::WRL::ComPtr<IUnknown> pInterface;

		const HRESULT hResult = rInfo.pAdapter->QueryInterface( AdapterInterfaces[nIndex], reinterpret_cast<void **>( pInterface.GetAddressOf() ) );

		if ( hResult == E_NOINTERFACE ) {
			break;
		}

		if ( FAILED( hResult ) ) {
			SIR_LOG_ERROR( LogDXGIDriver, "DXGI adapter interface {} query failed: {:#x}", nIndex + 1U, hResult );

			return SIRRenderResult::DriverError;
		}

		rInfo.eVersion = static_cast<SIRDXGIAdapterVersion>( nIndex + 1U );
	}

	return SIRRenderResult::Success;
}

template<typename TAdapter, typename TDescriptor, auto pfnGetDesc>
static HRESULT queryAdapterDescriptor( SIRDXGIAdapterInfo& rInfo ) noexcept
{
	Microsoft::WRL::ComPtr<TAdapter> pAdapter = nullptr;

	HRESULT hResult = rInfo.pAdapter.As( &pAdapter );

	if ( FAILED( hResult ) ) {
		return hResult;
	}

	TDescriptor desc{};
	hResult = ( pAdapter.Get()->*pfnGetDesc )( &desc );
	if ( FAILED( hResult ) ) {
		return hResult;
	}

	copyAdapterDescription( desc, rInfo );

	if constexpr ( std::is_same_v<TDescriptor, DXGI_ADAPTER_DESC> ) {
		rInfo.eFlags = 0U;
	} else {
		rInfo.eFlags = static_cast<uint32_t>( desc.Flags );
	}

	return S_OK;
}

SIRRenderResult SIRDXGIFactory::queryAdapterDescription( SIRDXGIAdapterInfo& rInfo ) const noexcept
{
	using QueryDescriptor = HRESULT ( * )( SIRDXGIAdapterInfo& );

	static constexpr QueryDescriptor Queries[] = {
		&queryAdapterDescriptor<IDXGIAdapter4, DXGI_ADAPTER_DESC3, &IDXGIAdapter4::GetDesc3>,
		&queryAdapterDescriptor<IDXGIAdapter2, DXGI_ADAPTER_DESC2, &IDXGIAdapter2::GetDesc2>,
		&queryAdapterDescriptor<IDXGIAdapter1, DXGI_ADAPTER_DESC1, &IDXGIAdapter1::GetDesc1>,
		&queryAdapterDescriptor<IDXGIAdapter, DXGI_ADAPTER_DESC, &IDXGIAdapter::GetDesc>
	};

	for ( const QueryDescriptor pfnQuery : Queries ) {
		const HRESULT hResult = pfnQuery( rInfo );

		if ( SUCCEEDED( hResult ) ) {
			return SIRRenderResult::Success;
		}

		if ( hResult != E_NOINTERFACE ) {
			SIR_LOG_ERROR( LogDXGIDriver, "Adapter descriptor query failed: {:#x}", hResult );
			return SIRRenderResult::DriverError;
		}
	}

	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRDXGIFactory::queryDriverVersion( SIRDXGIAdapterInfo& rInfo ) const noexcept
{
	LARGE_INTEGER nDriverVersion{};

	const HRESULT hResult = rInfo.pAdapter->CheckInterfaceSupport( __uuidof( IDXGIDevice ), &nDriverVersion );
	if ( FAILED( hResult ) ) {
		SIR_LOG_WARNING( LogDXGIDriver, "Failed to query driver version: {:#x}", hResult );
		return SIRRenderResult::DriverError;
	}

	const uint64_t nVersion = static_cast<uint64_t>( nDriverVersion.QuadPart );

	rInfo.DriverVersion.nMajor = static_cast<uint16_t>( nVersion >> 48U );
	rInfo.DriverVersion.nMinor = static_cast<uint16_t>( nVersion >> 32U );
	rInfo.DriverVersion.nBuild = static_cast<uint16_t>( nVersion >> 16U );
	rInfo.DriverVersion.nRevision = static_cast<uint16_t>( nVersion );

	return SIRRenderResult::Success;
}

void SIRDXGIFactory::classifyAdapter( SIRDXGIAdapterInfo& rInfo ) const noexcept
{
	constexpr uint32_t MICROSOFT_VENDOR_ID = 0x1414U;
	constexpr uint32_t BASIC_RENDER_DEVICE_ID = 0x008CU;

	if ( rInfo.eVersion == SIRDXGIAdapterVersion::Adapter0 ) {
		rInfo.eType = SIRDXGIAdapterType::Unknown;
		return;
	}

	if ( ( rInfo.eFlags & static_cast<UINT>( DXGI_ADAPTER_FLAG_SOFTWARE ) ) == 0U ) {
		rInfo.eType = SIRDXGIAdapterType::Hardware;
		return;
	}

	if ( rInfo.nVendorID == MICROSOFT_VENDOR_ID && rInfo.nDeviceID == BASIC_RENDER_DEVICE_ID ) {
		rInfo.eType = SIRDXGIAdapterType::WARP;
		return;
	}

	rInfo.eType = SIRDXGIAdapterType::Software;
}
