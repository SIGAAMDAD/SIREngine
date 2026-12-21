#include "SIREditorHistory.h"
#include <string.h>

SIREditorHistory::SIREditorHistory( void ) noexcept
	: m_pEntries( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCount( 0 ),
	  m_nProjectEpoch( 0 ),
	  m_nNextSequence( 1 ),
	  m_pProvider( nullptr ),
	  m_pfnApply( nullptr ),
	  m_bInitialized( false )
{
}

SIREditorPersistenceResult SIREditorHistory::initialize( const SIREditorHistoryDesc& d ) noexcept
{
	if ( m_bInitialized || d.pEntries == nullptr || d.nCapacity == 0 || d.nProjectEpoch == 0 )
		return SIREditorPersistenceResult::InvalidArgument;
	for ( uint32_t i = 0; i < d.nCapacity; ++i ) {
		if ( d.pEntries[i].pForward == nullptr || d.pEntries[i].pInverse == nullptr || d.pEntries[i].pForward == d.pEntries[i].pInverse ||
			 d.pEntries[i].nPayloadCapacity == 0 )
			return SIREditorPersistenceResult::InvalidArgument;
		for ( uint32_t j = 0; j < i; ++j )
			if ( d.pEntries[i].pForward == d.pEntries[j].pForward || d.pEntries[i].pForward == d.pEntries[j].pInverse ||
				 d.pEntries[i].pInverse == d.pEntries[j].pForward || d.pEntries[i].pInverse == d.pEntries[j].pInverse )
				return SIREditorPersistenceResult::InvalidArgument;
	}
	m_pEntries = d.pEntries;
	m_nCapacity = d.nCapacity;
	m_nCount = 0;
	m_nProjectEpoch = d.nProjectEpoch;
	m_nNextSequence = 1;
	m_pProvider = d.pProvider;
	m_pfnApply = d.pfnApply;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		uint8_t *f = m_pEntries[i].pForward, *r = m_pEntries[i].pInverse;
		const uint32_t cap = m_pEntries[i].nPayloadCapacity;
		m_pEntries[i] = {};
		m_pEntries[i].pForward = f;
		m_pEntries[i].pInverse = r;
		m_pEntries[i].nPayloadCapacity = cap;
	}
	m_bInitialized = true;
	return SIREditorPersistenceResult::Ok;
}

void SIREditorHistory::shutdown( void ) noexcept
{
	m_pEntries = nullptr;
	m_nCapacity = m_nCount = 0;
	m_nProjectEpoch = 0;
	m_nNextSequence = 1;
	m_pProvider = nullptr;
	m_pfnApply = nullptr;
	m_bInitialized = false;
}

SIREditorPersistenceResult SIREditorHistory::commit(
	SIREditorDocumentKey key,
	uint64_t before,
	uint64_t after,
	const uint8_t *forward,
	uint32_t nForward,
	const uint8_t *inverse,
	uint32_t nInverse
) noexcept
{
	if ( !m_bInitialized || key.nProjectEpoch != m_nProjectEpoch || key.nDocumentId == 0 || after <= before || forward == nullptr || inverse == nullptr ||
		 nForward == 0 || nInverse == 0 )
		return SIREditorPersistenceResult::InvalidArgument;
	if ( m_pfnApply == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	if ( m_nNextSequence == UINT64_MAX )
		return SIREditorPersistenceResult::CapacityExceeded;
	int32_t slot = -1;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( !m_pEntries[i].bOccupied ) {
			slot = static_cast<int32_t>( i );
			break;
		}
	if ( slot < 0 )
		for ( uint32_t i = 0; i < m_nCapacity; ++i )
			if ( m_pEntries[i].bOccupied && !m_pEntries[i].bApplied && m_pEntries[i].Document.nProjectEpoch == key.nProjectEpoch &&
				 m_pEntries[i].Document.nDocumentId == key.nDocumentId ) {
				slot = static_cast<int32_t>( i );
				break;
			}
	if ( slot < 0 )
		return SIREditorPersistenceResult::CapacityExceeded;
	if ( nForward > m_pEntries[slot].nPayloadCapacity || nInverse > m_pEntries[slot].nPayloadCapacity )
		return SIREditorPersistenceResult::CapacityExceeded;
	uint64_t actual = 0;
	const SIREditorPersistenceResult applied = m_pfnApply( m_pProvider, key, SIREditorHistoryOperation::Apply, before, forward, nForward, &actual );
	if ( applied != SIREditorPersistenceResult::Ok )
		return applied;
	if ( actual != after )
		return SIREditorPersistenceResult::Conflict;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( static_cast<int32_t>( i ) != slot && m_pEntries[i].bOccupied && m_pEntries[i].Document.nProjectEpoch == key.nProjectEpoch &&
			 m_pEntries[i].Document.nDocumentId == key.nDocumentId && !m_pEntries[i].bApplied ) {
			m_pEntries[i].bOccupied = false;
			m_pEntries[i].nForwardBytes = m_pEntries[i].nInverseBytes = 0;
			--m_nCount;
		}
	SIREditorHistoryEntry& e = m_pEntries[slot];
	if ( e.bOccupied ) {
		e.bOccupied = false;
		--m_nCount;
	}
	e.Document = key;
	e.nSequence = m_nNextSequence++;
	e.nRevisionBefore = before;
	e.nRevisionAfter = after;
	e.nForwardBytes = nForward;
	e.nInverseBytes = nInverse;
	memmove( e.pForward, forward, nForward );
	memmove( e.pInverse, inverse, nInverse );
	e.bOccupied = e.bApplied = true;
	++m_nCount;
	return SIREditorPersistenceResult::Ok;
}

int32_t SIREditorHistory::findUndo( SIREditorDocumentKey key ) const noexcept
{
	int32_t found = -1;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pEntries[i].bOccupied && m_pEntries[i].bApplied && m_pEntries[i].Document.nProjectEpoch == key.nProjectEpoch &&
			 m_pEntries[i].Document.nDocumentId == key.nDocumentId && ( found < 0 || m_pEntries[i].nSequence > m_pEntries[found].nSequence ) )
			found = static_cast<int32_t>( i );
	return found;
}

int32_t SIREditorHistory::findRedo( SIREditorDocumentKey key ) const noexcept
{
	int32_t found = -1;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pEntries[i].bOccupied && !m_pEntries[i].bApplied && m_pEntries[i].Document.nProjectEpoch == key.nProjectEpoch &&
			 m_pEntries[i].Document.nDocumentId == key.nDocumentId && ( found < 0 || m_pEntries[i].nSequence < m_pEntries[found].nSequence ) )
			found = static_cast<int32_t>( i );
	return found;
}

SIREditorPersistenceResult SIREditorHistory::undo( SIREditorDocumentKey key, uint64_t current, uint64_t *out ) noexcept
{
	if ( !m_bInitialized || out == nullptr || key.nProjectEpoch != m_nProjectEpoch )
		return SIREditorPersistenceResult::InvalidArgument;
	if ( m_pfnApply == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	const int32_t i = findUndo( key );
	if ( i < 0 )
		return SIREditorPersistenceResult::NotFound;
	SIREditorHistoryEntry& e = m_pEntries[i];
	if ( e.nRevisionAfter != current )
		return SIREditorPersistenceResult::Conflict;
	uint64_t next = 0;
	const SIREditorPersistenceResult r = m_pfnApply( m_pProvider, key, SIREditorHistoryOperation::Undo, current, e.pInverse, e.nInverseBytes, &next );
	if ( r != SIREditorPersistenceResult::Ok )
		return r;
	if ( next >= current )
		return SIREditorPersistenceResult::Conflict;
	e.bApplied = false;
	*out = next;
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorHistory::redo( SIREditorDocumentKey key, uint64_t current, uint64_t *out ) noexcept
{
	if ( !m_bInitialized || out == nullptr || key.nProjectEpoch != m_nProjectEpoch )
		return SIREditorPersistenceResult::InvalidArgument;
	if ( m_pfnApply == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	const int32_t i = findRedo( key );
	if ( i < 0 )
		return SIREditorPersistenceResult::NotFound;
	SIREditorHistoryEntry& e = m_pEntries[i];
	if ( e.nRevisionBefore != current )
		return SIREditorPersistenceResult::Conflict;
	uint64_t next = 0;
	const SIREditorPersistenceResult r = m_pfnApply( m_pProvider, key, SIREditorHistoryOperation::Redo, current, e.pForward, e.nForwardBytes, &next );
	if ( r != SIREditorPersistenceResult::Ok )
		return r;
	if ( next <= current )
		return SIREditorPersistenceResult::Conflict;
	e.bApplied = true;
	*out = next;
	return SIREditorPersistenceResult::Ok;
}

uint32_t SIREditorHistory::getEntryCount( SIREditorDocumentKey key ) const noexcept
{
	uint32_t n = 0;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pEntries[i].bOccupied && m_pEntries[i].Document.nProjectEpoch == key.nProjectEpoch && m_pEntries[i].Document.nDocumentId == key.nDocumentId )
			++n;
	return n;
}
