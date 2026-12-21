#include "SIREditorDocumentManager.h"
#include <string.h>

SIREditorDocumentManager::SIREditorDocumentManager( void ) noexcept
	: m_pRecords( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_nProjectEpoch( 0 ),
	  m_pProvider( nullptr ),
	  m_pfnOpen( nullptr ),
	  m_pfnSave( nullptr ),
	  m_pfnClose( nullptr ),
	  m_bInitialized( false )
{
}

SIREditorPersistenceResult SIREditorDocumentManager::initialize( const SIREditorDocumentManagerDesc& d ) noexcept
{
	if ( m_bInitialized || d.pRecords == nullptr || d.nCapacity == 0 || d.nProjectEpoch == 0 )
		return SIREditorPersistenceResult::InvalidArgument;
	m_pRecords = d.pRecords;
	m_nCapacity = d.nCapacity;
	m_nCount = 0;
	m_nProjectEpoch = d.nProjectEpoch;
	m_pProvider = d.pProvider;
	m_pfnOpen = d.pfnOpen;
	m_pfnSave = d.pfnSave;
	m_pfnClose = d.pfnClose;
	memset( m_pRecords, 0, sizeof( *m_pRecords ) * m_nCapacity );
	m_bInitialized = true;
	return SIREditorPersistenceResult::Ok;
}

void SIREditorDocumentManager::shutdown( void ) noexcept
{
	m_pRecords = nullptr;
	m_nCapacity = m_nCount = 0;
	m_nProjectEpoch = 0;
	m_pProvider = nullptr;
	m_pfnOpen = nullptr;
	m_pfnSave = nullptr;
	m_pfnClose = nullptr;
	m_bInitialized = false;
}

SIREditorPersistenceResult SIREditorDocumentManager::open( const SIRVFSPath& path, SIREditorDocumentKey *pKey ) noexcept
{
	if ( !m_bInitialized || pKey == nullptr || !path.isValid() )
		return SIREditorPersistenceResult::InvalidArgument;
	if ( m_pfnOpen == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	if ( m_nCount == m_nCapacity )
		return SIREditorPersistenceResult::CapacityExceeded;
	uint64_t id = 0, revision = 0;
	const SIREditorPersistenceResult result = m_pfnOpen( m_pProvider, path, m_nProjectEpoch, &id, &revision );
	if ( result != SIREditorPersistenceResult::Ok )
		return result;
	if ( id == 0 )
		return SIREditorPersistenceResult::InvalidState;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pRecords[i].bOpen && m_pRecords[i].Key.nDocumentId == id )
			return SIREditorPersistenceResult::Duplicate;
	uint32_t slot = 0;
	while ( slot < m_nCapacity && m_pRecords[slot].bOpen )
		++slot;
	m_pRecords[slot] = { { m_nProjectEpoch, id }, path, revision, revision, true };
	++m_nCount;
	*pKey = m_pRecords[slot].Key;
	return SIREditorPersistenceResult::Ok;
}

const SIREditorDocumentRecord *SIREditorDocumentManager::find( SIREditorDocumentKey key ) const noexcept
{
	if ( !m_bInitialized || key.nProjectEpoch != m_nProjectEpoch || key.nDocumentId == 0 )
		return nullptr;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pRecords[i].bOpen && m_pRecords[i].Key.nDocumentId == key.nDocumentId )
			return &m_pRecords[i];
	return nullptr;
}

SIREditorPersistenceResult SIREditorDocumentManager::getOpenAt( uint32_t index, SIREditorDocumentRecord *pOutRecord ) const noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	if ( pOutRecord == nullptr )
		return SIREditorPersistenceResult::InvalidArgument;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( !m_pRecords[i].bOpen )
			continue;
		if ( index != 0 ) {
			--index;
			continue;
		}
		*pOutRecord = m_pRecords[i];
		return SIREditorPersistenceResult::Ok;
	}
	return SIREditorPersistenceResult::NotFound;
}

SIREditorPersistenceResult SIREditorDocumentManager::updateRevision( SIREditorDocumentKey key, uint64_t revision ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pRecords[i].bOpen && m_pRecords[i].Key.nProjectEpoch == key.nProjectEpoch && m_pRecords[i].Key.nDocumentId == key.nDocumentId ) {
			if ( revision < m_pRecords[i].nRevision )
				return SIREditorPersistenceResult::Conflict;
			m_pRecords[i].nRevision = revision;
			return SIREditorPersistenceResult::Ok;
		}
	return SIREditorPersistenceResult::NotFound;
}

SIREditorPersistenceResult SIREditorDocumentManager::save( SIREditorDocumentKey key, uint64_t expected ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	if ( m_pfnSave == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIREditorDocumentRecord& r = m_pRecords[i];
		if ( r.bOpen && r.Key.nProjectEpoch == key.nProjectEpoch && r.Key.nDocumentId == key.nDocumentId ) {
			if ( expected != r.nRevision )
				return SIREditorPersistenceResult::Conflict;
			uint64_t saved = 0;
			const SIREditorPersistenceResult e = m_pfnSave( m_pProvider, key, expected, &saved );
			if ( e != SIREditorPersistenceResult::Ok )
				return e;
			if ( saved != expected )
				return SIREditorPersistenceResult::Conflict;
			r.nSavedRevision = saved;
			return SIREditorPersistenceResult::Ok;
		}
	}
	return SIREditorPersistenceResult::NotFound;
}

SIREditorPersistenceResult SIREditorDocumentManager::close( SIREditorDocumentKey key, bool discard ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIREditorDocumentRecord& r = m_pRecords[i];
		if ( r.bOpen && r.Key.nProjectEpoch == key.nProjectEpoch && r.Key.nDocumentId == key.nDocumentId ) {
			if ( r.nRevision != r.nSavedRevision && !discard )
				return SIREditorPersistenceResult::Conflict;
			if ( m_pfnClose == nullptr )
				return SIREditorPersistenceResult::Unsupported;
			const SIREditorPersistenceResult e = m_pfnClose( m_pProvider, key, discard );
			if ( e != SIREditorPersistenceResult::Ok )
				return e;
			r = {};
			--m_nCount;
			return SIREditorPersistenceResult::Ok;
		}
	}
	return SIREditorPersistenceResult::NotFound;
}
