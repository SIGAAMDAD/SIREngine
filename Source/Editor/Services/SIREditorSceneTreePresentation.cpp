#include <Editor/Services/SIREditorSceneTreePresentation.h>

#include <string.h>

static char sirSceneTreeFold( char ch ) noexcept
{
	return ch >= 'A' && ch <= 'Z' ? static_cast<char>( ch + ( 'a' - 'A' ) ) : ch;
}

static bool sirSceneTreeContains( SIRStringView text, const char *pszFilter, uint32_t nFilterLength ) noexcept
{
	if ( nFilterLength == 0 )
		return true;
	if ( text.size() < nFilterLength )
		return false;
	for ( uint32_t i = 0; i + nFilterLength <= text.size(); ++i ) {
		uint32_t j = 0;
		while ( j < nFilterLength && sirSceneTreeFold( text[i + j] ) == sirSceneTreeFold( pszFilter[j] ) )
			++j;
		if ( j == nFilterLength )
			return true;
	}
	return false;
}

static uint64_t sirSceneTreeMix( uint64_t value ) noexcept
{
	value ^= value >> 30;
	value *= UINT64_C( 0xbf58476d1ce4e5b9 );
	value ^= value >> 27;
	value *= UINT64_C( 0x94d049bb133111eb );
	return value ^ ( value >> 31 );
}

static uint32_t sirSceneTreeHashKey( const SIREditorObjectKey& key ) noexcept
{
	uint64_t value = sirSceneTreeMix( key.nProjectEpoch ) ^ sirSceneTreeMix( key.nDocumentId );
	value ^= sirSceneTreeMix( key.nObjectId );
	value ^= sirSceneTreeMix( ( static_cast<uint64_t>( key.nGeneration ) << 32 ) | key.nKind );
	return static_cast<uint32_t>( sirSceneTreeMix( value ) );
}

static void sirSceneTreeCopyText( char *pDestination, uint32_t nCapacity, SIRStringView text ) noexcept
{
	if ( pDestination == nullptr || nCapacity == 0 )
		return;
	if ( text.size() < nCapacity ) {
		if ( text.size() != 0 )
			memcpy( pDestination, text.data(), text.size() );
		pDestination[text.size()] = '\0';
		return;
	}
	uint32_t nCopy = nCapacity > 4 ? nCapacity - 4 : 0;
	while ( nCopy != 0 && ( static_cast<uint8_t>( text[nCopy] ) & 0xC0u ) == 0x80u )
		--nCopy;
	if ( nCopy != 0 )
		memcpy( pDestination, text.data(), nCopy );
	pDestination[nCopy++] = '.';
	pDestination[nCopy++] = '.';
	pDestination[nCopy++] = '.';
	pDestination[nCopy] = '\0';
}

bool SIREditorSceneTreePresentation::sameKey( const SIREditorObjectKey& lhs, const SIREditorObjectKey& rhs ) noexcept
{
	return lhs.nProjectEpoch == rhs.nProjectEpoch && lhs.nDocumentId == rhs.nDocumentId && lhs.nObjectId == rhs.nObjectId &&
		   lhs.nGeneration == rhs.nGeneration && lhs.nKind == rhs.nKind;
}

bool SIREditorSceneTreePresentation::validKey( const SIREditorObjectKey& key, const SIREditorSceneTreeView& view ) noexcept
{
	return key.nProjectEpoch == view.nProjectEpoch && key.nDocumentId == view.nDocumentId && key.nObjectId != 0 && key.nGeneration != 0;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::initialize( const SIREditorSceneTreePresentationStorage& storage ) noexcept
{
	if ( m_bInitialized )
		return SIREditorSceneTreePresentationResult::InvalidArgument;
	if ( storage.pRows == nullptr || storage.nRowCapacity == 0 || storage.nRowCapacity > SIR_EDITOR_SCENE_TREE_MAX_NODES || storage.pStagingRows == nullptr ||
		 storage.nStagingRowCapacity != storage.nRowCapacity || storage.pParentIndices == nullptr || storage.pFirstChild == nullptr ||
		 storage.pNextSibling == nullptr || storage.pTraversalStack == nullptr || storage.pKeyHashSlots == nullptr || storage.nKeyHashCapacity == 0 ||
		 storage.pStagingParentIndices == nullptr || storage.pStagingFirstChild == nullptr || storage.pStagingNextSibling == nullptr ||
		 storage.pStagingTraversalStack == nullptr || storage.pStagingKeyHashSlots == nullptr || storage.nStagingKeyHashCapacity != storage.nKeyHashCapacity ||
		 storage.pStagingVisitState == nullptr || storage.pStagingVisible == nullptr || storage.pStagingMatches == nullptr || storage.pVisitState == nullptr ||
		 storage.pVisible == nullptr || storage.pMatches == nullptr || storage.nNodeCapacity == 0 || storage.nNodeCapacity > SIR_EDITOR_SCENE_TREE_MAX_NODES ||
		 storage.nExpandedCapacity > SIR_EDITOR_SCENE_TREE_MAX_NODES || storage.nPinnedCapacity > SIR_EDITOR_SCENE_TREE_MAX_NODES ||
		 storage.nKeyHashCapacity < storage.nNodeCapacity * 2 || storage.nKeyHashCapacity > storage.nNodeCapacity * 4 || storage.pszFilter == nullptr ||
		 storage.nFilterCapacity == 0 || storage.nFilterCapacity > SIR_EDITOR_SCENE_TREE_MAX_FILTER_BYTES || storage.pRows == storage.pStagingRows ||
		 storage.pParentIndices == storage.pStagingParentIndices || storage.pFirstChild == storage.pStagingFirstChild ||
		 storage.pNextSibling == storage.pStagingNextSibling || storage.pTraversalStack == storage.pStagingTraversalStack ||
		 storage.pKeyHashSlots == storage.pStagingKeyHashSlots || storage.pVisitState == storage.pStagingVisitState ||
		 storage.pVisible == storage.pStagingVisible || storage.pMatches == storage.pStagingMatches ||
		 ( storage.nExpandedCapacity != 0 && storage.pExpanded == nullptr ) || ( storage.nPinnedCapacity != 0 && storage.pPinned == nullptr ) ) {
		return SIREditorSceneTreePresentationResult::InvalidArgument;
	}
	m_Storage = storage;
	m_Storage.pszFilter[0] = '\0';
	m_nProjectEpoch = 0;
	m_nDocumentId = 0;
	m_nRevision = 0;
	m_nNodeCount = m_nRowCount = m_nExpandedCount = m_nPinCount = m_nFilterLength = 0;
	m_bInitialized = true;
	return SIREditorSceneTreePresentationResult::Ok;
}

void SIREditorSceneTreePresentation::shutdown( void ) noexcept
{
	m_Storage = {};
	m_nProjectEpoch = m_nDocumentId = m_nRevision = 0;
	m_nNodeCount = m_nRowCount = m_nExpandedCount = m_nPinCount = m_nFilterLength = 0;
	m_nColumnMask = SIREditorSceneTreeColumnVisibility | SIREditorSceneTreeColumnLock | SIREditorSceneTreeColumnType;
	m_bInitialized = false;
}

uint32_t SIREditorSceneTreePresentation::findNode( const SIREditorSceneTreeView& view, const SIREditorObjectKey& key ) const noexcept
{
	if ( m_Storage.nKeyHashCapacity == 0 )
		return UINT32_MAX;
	uint32_t slot = sirSceneTreeHashKey( key ) % m_Storage.nKeyHashCapacity;
	for ( uint32_t i = 0; i < m_Storage.nKeyHashCapacity; ++i ) {
		const uint32_t entry = m_Storage.pKeyHashSlots[slot];
		if ( entry == 0 )
			return UINT32_MAX;
		const uint32_t index = entry - 1;
		if ( index < view.nNodeCount && sameKey( view.pNodes[index].Key, key ) )
			return index;
		slot = slot + 1 == m_Storage.nKeyHashCapacity ? 0 : slot + 1;
	}
	return UINT32_MAX;
}

int32_t SIREditorSceneTreePresentation::findExpanded( const SIREditorObjectKey& key ) const noexcept
{
	for ( uint32_t i = 0; i < m_nExpandedCount; ++i )
		if ( sameKey( m_Storage.pExpanded[i], key ) )
			return static_cast<int32_t>( i );
	return -1;
}

int32_t SIREditorSceneTreePresentation::findPinned( const SIREditorObjectKey& key ) const noexcept
{
	for ( uint32_t i = 0; i < m_nPinCount; ++i )
		if ( sameKey( m_Storage.pPinned[i], key ) )
			return static_cast<int32_t>( i );
	return -1;
}

bool SIREditorSceneTreePresentation::isExpanded( const SIREditorObjectKey& key ) const noexcept
{
	return findExpanded( key ) >= 0;
}

bool SIREditorSceneTreePresentation::isPinned( const SIREditorObjectKey& key ) const noexcept
{
	return findPinned( key ) >= 0;
}

bool SIREditorSceneTreePresentation::viewMatches( const SIREditorSceneTreeView& view ) const noexcept
{
	return m_bInitialized && m_nRevision != 0 && view.nProjectEpoch == m_nProjectEpoch && view.nDocumentId == m_nDocumentId && view.nRevision == m_nRevision &&
		   view.nNodeCount == m_nNodeCount && ( view.nNodeCount == 0 || view.pNodes != nullptr );
}

bool SIREditorSceneTreePresentation::isDescendant( const SIREditorSceneTreeView& view, uint32_t node, uint32_t ancestor ) const noexcept
{
	uint32_t nSteps = 0;
	while ( node < view.nNodeCount && m_Storage.pParentIndices[node] != SIR_EDITOR_SCENE_TREE_NO_PARENT && nSteps++ < m_nNodeCount ) {
		node = m_Storage.pParentIndices[node];
		if ( node == ancestor )
			return true;
	}
	return false;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::build( const SIREditorSceneTreeView& view ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	const SIREditorSceneTreePresentationStorage committed = m_Storage;
	const uint64_t nCommittedProjectEpoch = m_nProjectEpoch;
	const uint64_t nCommittedDocumentId = m_nDocumentId;
	const uint64_t nCommittedRevision = m_nRevision;
	const uint32_t nCommittedNodeCount = m_nNodeCount;
	const uint32_t nCommittedRowCount = m_nRowCount;
	const uint32_t nCommittedExpandedCount = m_nExpandedCount;
	const uint32_t nCommittedPinCount = m_nPinCount;

	m_Storage.pRows = committed.pStagingRows;
	m_Storage.nRowCapacity = committed.nStagingRowCapacity;
	m_Storage.pStagingRows = committed.pRows;
	m_Storage.nStagingRowCapacity = committed.nRowCapacity;
#define SIR_SCENE_TREE_SWAP_STORAGE( active, staging ) \
	do { \
		m_Storage.active = committed.staging; \
		m_Storage.staging = committed.active; \
	} while ( 0 )
	SIR_SCENE_TREE_SWAP_STORAGE( pParentIndices, pStagingParentIndices );
	SIR_SCENE_TREE_SWAP_STORAGE( pFirstChild, pStagingFirstChild );
	SIR_SCENE_TREE_SWAP_STORAGE( pNextSibling, pStagingNextSibling );
	SIR_SCENE_TREE_SWAP_STORAGE( pTraversalStack, pStagingTraversalStack );
	SIR_SCENE_TREE_SWAP_STORAGE( pKeyHashSlots, pStagingKeyHashSlots );
	SIR_SCENE_TREE_SWAP_STORAGE( pVisitState, pStagingVisitState );
	SIR_SCENE_TREE_SWAP_STORAGE( pVisible, pStagingVisible );
	SIR_SCENE_TREE_SWAP_STORAGE( pMatches, pStagingMatches );
#undef SIR_SCENE_TREE_SWAP_STORAGE

	const SIREditorSceneTreePresentationResult result = buildCandidate( view );
	if ( result != SIREditorSceneTreePresentationResult::Ok ) {
		m_Storage = committed;
		m_nProjectEpoch = nCommittedProjectEpoch;
		m_nDocumentId = nCommittedDocumentId;
		m_nRevision = nCommittedRevision;
		m_nNodeCount = nCommittedNodeCount;
		m_nRowCount = nCommittedRowCount;
		m_nExpandedCount = nCommittedExpandedCount;
		m_nPinCount = nCommittedPinCount;
		return result;
	}
	if ( m_nRowCount != 0 )
		memcpy( m_Storage.pStagingRows, m_Storage.pRows, size_t( m_nRowCount ) * sizeof( SIREditorSceneTreeRow ) );
	SIREditorSceneTreeRow *pRows = m_Storage.pRows;
	const uint32_t nRowCapacity = m_Storage.nRowCapacity;
	m_Storage.pRows = m_Storage.pStagingRows;
	m_Storage.nRowCapacity = m_Storage.nStagingRowCapacity;
	m_Storage.pStagingRows = pRows;
	m_Storage.nStagingRowCapacity = nRowCapacity;
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::buildCandidate( const SIREditorSceneTreeView& view ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( view.nProjectEpoch == 0 || view.nDocumentId == 0 || view.nRevision == 0 || view.nNodeCount > m_Storage.nNodeCapacity ||
		 ( view.nNodeCount != 0 && view.pNodes == nullptr ) )
		return SIREditorSceneTreePresentationResult::InvalidArgument;
	if ( m_nProjectEpoch == view.nProjectEpoch && m_nDocumentId == view.nDocumentId && m_nRevision != 0 && view.nRevision < m_nRevision )
		return SIREditorSceneTreePresentationResult::StaleView;
	m_nRowCount = 0;
	m_nRevision = 0;

	memset( m_Storage.pKeyHashSlots, 0, size_t( m_Storage.nKeyHashCapacity ) * sizeof( uint32_t ) );
	for ( uint32_t i = 0; i < view.nNodeCount; ++i ) {
		const SIREditorSceneTreeNode& node = view.pNodes[i];
		if ( !validKey( node.Key, view ) || ( node.Name.size() != 0 && node.Name.data() == nullptr ) ||
			 ( node.TypeName.size() != 0 && node.TypeName.data() == nullptr ) )
			return SIREditorSceneTreePresentationResult::InvalidArgument;
		uint32_t slot = sirSceneTreeHashKey( node.Key ) % m_Storage.nKeyHashCapacity;
		uint32_t nProbes = 0;
		while ( m_Storage.pKeyHashSlots[slot] != 0 && nProbes++ < m_Storage.nKeyHashCapacity ) {
			const uint32_t existing = m_Storage.pKeyHashSlots[slot] - 1;
			if ( sameKey( node.Key, view.pNodes[existing].Key ) )
				return SIREditorSceneTreePresentationResult::InvalidArgument;
			slot = slot + 1 == m_Storage.nKeyHashCapacity ? 0 : slot + 1;
		}
		if ( nProbes >= m_Storage.nKeyHashCapacity )
			return SIREditorSceneTreePresentationResult::CapacityExceeded;
		m_Storage.pKeyHashSlots[slot] = i + 1;
	}

	for ( uint32_t i = 0; i < view.nNodeCount; ++i ) {
		const SIREditorSceneTreeNode& node = view.pNodes[i];
		if ( node.bHasParent ) {
			if ( !validKey( node.ParentKey, view ) )
				return SIREditorSceneTreePresentationResult::InvalidArgument;
			const uint32_t parent = findNode( view, node.ParentKey );
			if ( parent == UINT32_MAX )
				return SIREditorSceneTreePresentationResult::StaleKey;
			if ( parent == i )
				return SIREditorSceneTreePresentationResult::CycleDetected;
			m_Storage.pParentIndices[i] = parent;
		} else {
			m_Storage.pParentIndices[i] = SIR_EDITOR_SCENE_TREE_NO_PARENT;
		}
		m_Storage.pVisitState[i] = 0;
		m_Storage.pVisible[i] = 0;
		m_Storage.pMatches[i] = 0;
		m_Storage.pFirstChild[i] = SIR_EDITOR_SCENE_TREE_NO_PARENT;
		m_Storage.pNextSibling[i] = SIR_EDITOR_SCENE_TREE_NO_PARENT;
	}
	for ( uint32_t i = 0; i < view.nNodeCount; ++i ) {
		const uint32_t parent = m_Storage.pParentIndices[i];
		if ( parent != SIR_EDITOR_SCENE_TREE_NO_PARENT ) {
			m_Storage.pNextSibling[i] = m_Storage.pFirstChild[parent];
			m_Storage.pFirstChild[parent] = i;
		}
	}

	for ( uint32_t i = 0; i < view.nNodeCount; ++i ) {
		if ( m_Storage.pVisitState[i] == 2 )
			continue;
		uint32_t cursor = i;
		while ( cursor != SIR_EDITOR_SCENE_TREE_NO_PARENT && m_Storage.pVisitState[cursor] == 0 ) {
			m_Storage.pVisitState[cursor] = 1;
			cursor = m_Storage.pParentIndices[cursor];
		}
		if ( cursor != SIR_EDITOR_SCENE_TREE_NO_PARENT && m_Storage.pVisitState[cursor] == 1 )
			return SIREditorSceneTreePresentationResult::CycleDetected;
		cursor = i;
		while ( cursor != SIR_EDITOR_SCENE_TREE_NO_PARENT && m_Storage.pVisitState[cursor] == 1 ) {
			m_Storage.pVisitState[cursor] = 2;
			cursor = m_Storage.pParentIndices[cursor];
		}
	}

	const bool bNewProject = m_nProjectEpoch != 0 && m_nProjectEpoch != view.nProjectEpoch;
	const bool bNewDocument = m_nProjectEpoch != 0 && ( bNewProject || m_nDocumentId != view.nDocumentId );
	for ( uint32_t i = 0; i < view.nNodeCount; ++i )
		m_Storage.pVisitState[i] = 0;
	for ( uint32_t i = 0; !bNewDocument && i < m_nExpandedCount; ++i ) {
		const uint32_t index = findNode( view, m_Storage.pExpanded[i] );
		if ( index != UINT32_MAX )
			m_Storage.pVisitState[index] |= 1u;
	}
	for ( uint32_t i = 0; !bNewProject && i < m_nPinCount; ++i ) {
		const uint32_t index = findNode( view, m_Storage.pPinned[i] );
		if ( index != UINT32_MAX )
			m_Storage.pVisitState[index] |= 2u;
	}

	const bool bFilterActive = m_nFilterLength != 0;
	for ( uint32_t i = 0; i < view.nNodeCount; ++i ) {
		const SIREditorSceneTreeNode& node = view.pNodes[i];
		const bool bMatch = !bFilterActive || sirSceneTreeContains( node.Name, m_Storage.pszFilter, m_nFilterLength ) ||
							sirSceneTreeContains( node.TypeName, m_Storage.pszFilter, m_nFilterLength );
		m_Storage.pMatches[i] = bMatch ? 1 : 0;
		if ( bMatch ) {
			uint32_t cursor = i;
			uint32_t nSteps = 0;
			while ( cursor != SIR_EDITOR_SCENE_TREE_NO_PARENT && !m_Storage.pVisible[cursor] && nSteps++ < view.nNodeCount ) {
				m_Storage.pVisible[cursor] = 1;
				cursor = m_Storage.pParentIndices[cursor];
			}
		}
	}

	uint32_t nStack = 0;
	for ( uint32_t i = view.nNodeCount; i > 0; --i ) {
		const uint32_t index = i - 1;
		if ( m_Storage.pParentIndices[index] == SIR_EDITOR_SCENE_TREE_NO_PARENT && m_Storage.pVisible[index] )
			m_Storage.pTraversalStack[nStack++] = index;
	}
	while ( nStack != 0 ) {
		const uint32_t index = m_Storage.pTraversalStack[--nStack];
		if ( m_nRowCount >= m_Storage.nRowCapacity ) {
			m_nRowCount = 0;
			return SIREditorSceneTreePresentationResult::CapacityExceeded;
		}
		uint32_t nDepth = 0;
		uint32_t ancestor = m_Storage.pParentIndices[index];
		while ( ancestor != SIR_EDITOR_SCENE_TREE_NO_PARENT && nDepth < view.nNodeCount ) {
			++nDepth;
			ancestor = m_Storage.pParentIndices[ancestor];
		}
		SIREditorSceneTreeRow& row = m_Storage.pRows[m_nRowCount++];
		row.Key = view.pNodes[index].Key;
		sirSceneTreeCopyText( row.szLabel, static_cast<uint32_t>( sizeof( row.szLabel ) ), view.pNodes[index].Name );
		sirSceneTreeCopyText( row.szType, static_cast<uint32_t>( sizeof( row.szType ) ), view.pNodes[index].TypeName );
		row.nDepth = nDepth;
		row.bExpanded = ( m_Storage.pVisitState[index] & 1u ) != 0;
		row.bPinned = ( m_Storage.pVisitState[index] & 2u ) != 0;
		row.bMatched = m_Storage.pMatches[index] != 0;
		row.bForcedByFilter = bFilterActive && !row.bMatched;
		if ( row.bExpanded || ( bFilterActive && m_Storage.pVisible[index] ) ) {
			uint32_t child = m_Storage.pFirstChild[index];
			while ( child != SIR_EDITOR_SCENE_TREE_NO_PARENT ) {
				if ( m_Storage.pVisible[child] )
					m_Storage.pTraversalStack[nStack++] = child;
				child = m_Storage.pNextSibling[child];
			}
		}
	}
	if ( bNewDocument )
		m_nExpandedCount = 0;
	if ( bNewProject )
		m_nPinCount = 0;
	uint32_t iExpanded = 0;
	while ( iExpanded < m_nExpandedCount ) {
		if ( findNode( view, m_Storage.pExpanded[iExpanded] ) == UINT32_MAX ) {
			for ( uint32_t j = iExpanded + 1; j < m_nExpandedCount; ++j )
				m_Storage.pExpanded[j - 1] = m_Storage.pExpanded[j];
			--m_nExpandedCount;
		} else {
			++iExpanded;
		}
	}
	m_nProjectEpoch = view.nProjectEpoch;
	m_nDocumentId = view.nDocumentId;
	m_nRevision = view.nRevision;
	m_nNodeCount = view.nNodeCount;
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::setFilter( const SIREditorSceneTreeView& view, SIRStringView filter ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( !viewMatches( view ) )
		return SIREditorSceneTreePresentationResult::StaleView;
	if ( filter.size() >= m_Storage.nFilterCapacity )
		return SIREditorSceneTreePresentationResult::CapacityExceeded;
	if ( filter.size() != 0 && filter.data() == nullptr )
		return SIREditorSceneTreePresentationResult::InvalidArgument;
	if ( filter.size() != 0 )
		memcpy( m_Storage.pszFilter, filter.data(), filter.size() );
	m_Storage.pszFilter[filter.size()] = '\0';
	m_nFilterLength = filter.size();
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::setColumns( uint32_t columnMask ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( ( columnMask & ~static_cast<uint32_t>( SIREditorSceneTreeColumnAll ) ) != 0 )
		return SIREditorSceneTreePresentationResult::InvalidArgument;
	m_nColumnMask = columnMask;
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::setExpanded(
	const SIREditorSceneTreeView& view,
	const SIREditorObjectKey& key,
	bool expanded,
	bool recursive
) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( !viewMatches( view ) )
		return SIREditorSceneTreePresentationResult::StaleView;
	const uint32_t target = findNode( view, key );
	if ( target == UINT32_MAX )
		return SIREditorSceneTreePresentationResult::StaleKey;
	uint32_t nChanges = 0;
	for ( uint32_t i = 0; i < view.nNodeCount; ++i ) {
		if ( i != target && ( !recursive || !isDescendant( view, i, target ) ) )
			continue;
		const bool bPresent = isExpanded( view.pNodes[i].Key );
		if ( expanded && !bPresent )
			++nChanges;
	}
	if ( expanded && nChanges > m_Storage.nExpandedCapacity - m_nExpandedCount )
		return SIREditorSceneTreePresentationResult::CapacityExceeded;
	if ( expanded ) {
		for ( uint32_t i = 0; i < view.nNodeCount; ++i ) {
			if ( i != target && ( !recursive || !isDescendant( view, i, target ) ) )
				continue;
			if ( !isExpanded( view.pNodes[i].Key ) )
				m_Storage.pExpanded[m_nExpandedCount++] = view.pNodes[i].Key;
		}
	} else {
		uint32_t i = 0;
		while ( i < m_nExpandedCount ) {
			const uint32_t node = findNode( view, m_Storage.pExpanded[i] );
			if ( node == target || ( recursive && node != UINT32_MAX && isDescendant( view, node, target ) ) ) {
				for ( uint32_t j = i + 1; j < m_nExpandedCount; ++j )
					m_Storage.pExpanded[j - 1] = m_Storage.pExpanded[j];
				--m_nExpandedCount;
			} else {
				++i;
			}
		}
	}
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::expandAll( const SIREditorSceneTreeView& view ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( !viewMatches( view ) )
		return SIREditorSceneTreePresentationResult::StaleView;
	uint32_t nChanges = 0;
	for ( uint32_t i = 0; i < view.nNodeCount; ++i )
		if ( !isExpanded( view.pNodes[i].Key ) )
			++nChanges;
	if ( nChanges > m_Storage.nExpandedCapacity - m_nExpandedCount )
		return SIREditorSceneTreePresentationResult::CapacityExceeded;
	for ( uint32_t i = 0; i < view.nNodeCount; ++i )
		if ( !isExpanded( view.pNodes[i].Key ) )
			m_Storage.pExpanded[m_nExpandedCount++] = view.pNodes[i].Key;
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::collapseAll( const SIREditorSceneTreeView& view ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( !viewMatches( view ) )
		return SIREditorSceneTreePresentationResult::StaleView;
	m_nExpandedCount = 0;
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::reveal( const SIREditorSceneTreeView& view, const SIREditorObjectKey& key ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( !viewMatches( view ) )
		return SIREditorSceneTreePresentationResult::StaleView;
	const uint32_t target = findNode( view, key );
	if ( target == UINT32_MAX )
		return SIREditorSceneTreePresentationResult::StaleKey;
	uint32_t nChanges = 0;
	uint32_t cursor = m_Storage.pParentIndices[target];
	uint32_t nSteps = 0;
	while ( cursor != SIR_EDITOR_SCENE_TREE_NO_PARENT && nSteps++ < view.nNodeCount ) {
		if ( !isExpanded( view.pNodes[cursor].Key ) )
			++nChanges;
		cursor = m_Storage.pParentIndices[cursor];
	}
	if ( nChanges > m_Storage.nExpandedCapacity - m_nExpandedCount )
		return SIREditorSceneTreePresentationResult::CapacityExceeded;
	cursor = m_Storage.pParentIndices[target];
	nSteps = 0;
	while ( cursor != SIR_EDITOR_SCENE_TREE_NO_PARENT && nSteps++ < view.nNodeCount ) {
		if ( !isExpanded( view.pNodes[cursor].Key ) )
			m_Storage.pExpanded[m_nExpandedCount++] = view.pNodes[cursor].Key;
		cursor = m_Storage.pParentIndices[cursor];
	}
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::pin( const SIREditorSceneTreeView& view, const SIREditorObjectKey& key ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( !viewMatches( view ) )
		return SIREditorSceneTreePresentationResult::StaleView;
	if ( findNode( view, key ) == UINT32_MAX )
		return SIREditorSceneTreePresentationResult::StaleKey;
	if ( isPinned( key ) )
		return SIREditorSceneTreePresentationResult::Ok;
	if ( m_nPinCount == m_Storage.nPinnedCapacity )
		return SIREditorSceneTreePresentationResult::CapacityExceeded;
	m_Storage.pPinned[m_nPinCount++] = key;
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::unpin( uint32_t index ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( index >= m_nPinCount )
		return SIREditorSceneTreePresentationResult::NotFound;
	for ( uint32_t i = index + 1; i < m_nPinCount; ++i )
		m_Storage.pPinned[i - 1] = m_Storage.pPinned[i];
	--m_nPinCount;
	return SIREditorSceneTreePresentationResult::Ok;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::getPin(
	const SIREditorSceneTreeView& view,
	uint32_t index,
	SIREditorObjectKey *pKey,
	bool *pMissing
) const noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( !viewMatches( view ) )
		return SIREditorSceneTreePresentationResult::StaleView;
	if ( index >= m_nPinCount )
		return SIREditorSceneTreePresentationResult::NotFound;
	if ( pKey == nullptr || pMissing == nullptr )
		return SIREditorSceneTreePresentationResult::InvalidArgument;
	*pKey = m_Storage.pPinned[index];
	*pMissing = findNode( view, m_Storage.pPinned[index] ) == UINT32_MAX;
	return SIREditorSceneTreePresentationResult::Ok;
}

const SIREditorSceneTreeRow *SIREditorSceneTreePresentation::getRow( uint32_t index ) const noexcept
{
	return m_bInitialized && index < m_nRowCount ? m_Storage.pRows + index : nullptr;
}

SIREditorSceneTreePresentationResult SIREditorSceneTreePresentation::getRow( uint32_t index, SIREditorSceneTreeRow *pOutRow ) const noexcept
{
	if ( !m_bInitialized )
		return SIREditorSceneTreePresentationResult::NotInitialized;
	if ( pOutRow == nullptr )
		return SIREditorSceneTreePresentationResult::InvalidArgument;
	if ( index >= m_nRowCount )
		return SIREditorSceneTreePresentationResult::NotFound;
	*pOutRow = m_Storage.pRows[index];
	return SIREditorSceneTreePresentationResult::Ok;
}
