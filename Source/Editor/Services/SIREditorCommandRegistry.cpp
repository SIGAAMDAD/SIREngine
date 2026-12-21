/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
===========================================================================
*/

#include "SIREditorCommandRegistry.h"

#include <string.h>

static bool sirEditorCopyText( char *pszDestination, size_t nCapacity, const char *pszSource ) noexcept
{
	if ( pszDestination == nullptr || pszSource == nullptr || nCapacity == 0 ) {
		return false;
	}
	const size_t nLength = strlen( pszSource );
	if ( nLength >= nCapacity ) {
		return false;
	}
	memcpy( pszDestination, pszSource, nLength + 1 );
	return true;
}

SIREditorCommandRegistry::SIREditorCommandRegistry( void ) noexcept
	: m_pRecords( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_nProjectEpoch( 0 ),
	  m_nLastSequence( 0 ),
	  m_bInitialized( false ),
	  m_OwnerThread()
{
}

SIREditorCommandRegistry::~SIREditorCommandRegistry() noexcept
{
	shutdown();
}

SIREditorServiceResult SIREditorCommandRegistry::initialize( uint64_t nProjectEpoch, SIREditorCommandRecord *pRecords, uint32_t nCapacity ) noexcept
{
	if ( m_bInitialized || pRecords == nullptr || nCapacity == 0 || nProjectEpoch == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_pRecords = pRecords;
	m_nCapacity = nCapacity;
	m_nCount = 0;
	m_nProjectEpoch = nProjectEpoch;
	m_nLastSequence = 0;
	m_OwnerThread = std::this_thread::get_id();
	memset( pRecords, 0, sizeof( *pRecords ) * nCapacity );
	m_bInitialized = true;
	return SIREditorServiceResult::Ok;
}

void SIREditorCommandRegistry::shutdown( void ) noexcept
{
	if ( m_pRecords != nullptr && m_nCapacity != 0 ) {
		memset( m_pRecords, 0, sizeof( *m_pRecords ) * m_nCapacity );
	}
	m_pRecords = nullptr;
	m_nCapacity = 0;
	m_nCount = 0;
	m_nProjectEpoch = 0;
	m_nLastSequence = 0;
	m_bInitialized = false;
	m_OwnerThread = std::thread::id();
}

SIREditorServiceResult SIREditorCommandRegistry::registerCommand( const SIREditorCommandDesc& desc ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	if ( desc.pszStableKey == nullptr || desc.pszLabel == nullptr || desc.pszCategory == nullptr || desc.pfnHandler == nullptr || desc.nOwnerId == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( find( desc.pszStableKey ) != nullptr ) {
		return SIREditorServiceResult::Duplicate;
	}
	const uint32_t nIndex = findFree();
	if ( nIndex == UINT32_MAX ) {
		return SIREditorServiceResult::CapacityExceeded;
	}
	SIREditorCommandRecord record = {};
	if ( !sirEditorCopyText( record.szStableKey, sizeof( record.szStableKey ), desc.pszStableKey ) ||
		 !sirEditorCopyText( record.szLabel, sizeof( record.szLabel ), desc.pszLabel ) ||
		 !sirEditorCopyText( record.szCategory, sizeof( record.szCategory ), desc.pszCategory ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	record.eScope = desc.eScope;
	record.eRoute = desc.eRoute;
	record.nRequiredCapabilities = desc.nRequiredCapabilities;
	record.nFlags = desc.nFlags;
	record.pfnHandler = desc.pfnHandler;
	record.nOwnerId = desc.nOwnerId;
	record.pUser = desc.pUser;
	record.bEnabled = true;
	record.bOccupied = true;
	m_pRecords[nIndex] = record;
	++m_nCount;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorCommandRegistry::unregisterOwner( uint64_t nOwnerId ) noexcept
{
	if ( !m_bInitialized || nOwnerId == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	uint32_t nRemoved = 0;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pRecords[i].bOccupied && m_pRecords[i].nOwnerId == nOwnerId ) {
			memset( m_pRecords + i, 0, sizeof( *m_pRecords ) );
			--m_nCount;
			++nRemoved;
		}
	}
	return nRemoved == 0 ? SIREditorServiceResult::NotFound : SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorCommandRegistry::setAvailability( const char *pszCommandKey, bool bEnabled, const char *pszReason, bool bChecked ) noexcept
{
	if ( !m_bInitialized || pszCommandKey == nullptr || pszReason == nullptr ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	SIREditorCommandRecord *pRecord = findMutable( pszCommandKey );
	if ( pRecord == nullptr ) {
		return SIREditorServiceResult::NotFound;
	}
	if ( !sirEditorCopyText( pRecord->szDisabledReason, sizeof( pRecord->szDisabledReason ), pszReason ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	pRecord->bEnabled = bEnabled;
	pRecord->bChecked = bChecked;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorCommandRegistry::dispatch(
	const SIREditorActionRequest& request,
	const SIREditorActionContext& context,
	SIREditorActionReceipt& receipt
) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( std::this_thread::get_id() != m_OwnerThread ) {
		return SIREditorServiceResult::Forbidden;
	}
	if ( request.nPayloadBytes > sizeof( request.payload ) || request.nSequence == 0 || request.szCommandKey[0] == '\0' ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( request.nProjectEpoch != m_nProjectEpoch || context.nProjectEpoch != m_nProjectEpoch ) {
		return SIREditorServiceResult::Stale;
	}
	if ( request.nSequence <= m_nLastSequence ) {
		return SIREditorServiceResult::Conflict;
	}
	if ( request.nExpectedRevision != 0 && request.nExpectedRevision != context.nViewRevision ) {
		return SIREditorServiceResult::Stale;
	}
	SIREditorCommandRecord *pRecord = findMutable( request.szCommandKey );
	if ( pRecord == nullptr ) {
		return SIREditorServiceResult::NotFound;
	}
	if ( !pRecord->bEnabled ) {
		return SIREditorServiceResult::Forbidden;
	}
	if ( ( pRecord->nRequiredCapabilities & context.nCapabilities ) != pRecord->nRequiredCapabilities ) {
		return SIREditorServiceResult::Unsupported;
	}
	if ( static_cast<uint32_t>( pRecord->eScope ) > context.nFocusedScope ) {
		return SIREditorServiceResult::Forbidden;
	}
	SIREditorActionReceipt staged = {};
	staged.nSequence = request.nSequence;
	staged.nObservedRevision = context.nViewRevision;
	staged.eResult = SIREditorServiceResult::Ok;
	if ( !pRecord->pfnHandler( pRecord->pUser, request, staged ) ) {
		staged.eResult = SIREditorServiceResult::InvalidState;
	}
	if ( staged.nSequence != request.nSequence ) {
		return SIREditorServiceResult::Conflict;
	}
	m_nLastSequence = request.nSequence;
	receipt = staged;
	return staged.eResult;
}

const SIREditorCommandRecord *SIREditorCommandRegistry::find( const char *pszCommandKey ) const noexcept
{
	if ( !m_bInitialized || std::this_thread::get_id() != m_OwnerThread || pszCommandKey == nullptr ) {
		return nullptr;
	}
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pRecords[i].bOccupied && strcmp( m_pRecords[i].szStableKey, pszCommandKey ) == 0 ) {
			return m_pRecords + i;
		}
	}
	return nullptr;
}

SIREditorCommandRecord *SIREditorCommandRegistry::findMutable( const char *pszCommandKey ) noexcept
{
	return const_cast<SIREditorCommandRecord *>( static_cast<const SIREditorCommandRegistry *>( this )->find( pszCommandKey ) );
}

const SIREditorCommandRecord *SIREditorCommandRegistry::getRecords( void ) const noexcept
{
	return m_bInitialized && std::this_thread::get_id() == m_OwnerThread ? m_pRecords : nullptr;
}

uint32_t SIREditorCommandRegistry::getCount( void ) const noexcept
{
	return m_bInitialized && std::this_thread::get_id() == m_OwnerThread ? m_nCount : 0;
}

uint32_t SIREditorCommandRegistry::getCapacity( void ) const noexcept
{
	return m_bInitialized && std::this_thread::get_id() == m_OwnerThread ? m_nCapacity : 0;
}

uint64_t SIREditorCommandRegistry::getProjectEpoch( void ) const noexcept
{
	return m_bInitialized && std::this_thread::get_id() == m_OwnerThread ? m_nProjectEpoch : 0;
}

uint32_t SIREditorCommandRegistry::findFree( void ) const noexcept
{
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( !m_pRecords[i].bOccupied ) {
			return i;
		}
	}
	return UINT32_MAX;
}
