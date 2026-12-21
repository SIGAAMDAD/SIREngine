#include "SIREditorDockLayout.h"
#include <string.h>

SIREditorDockLayout::SIREditorDockLayout( void ) noexcept
	: m_pNodes( nullptr ),
	  m_pStack( nullptr ),
	  m_nCapacity( 0 ),
	  m_nNodeCount( 0 ),
	  m_nRoot( UINT32_MAX ),
	  m_bInitialized( false )
{
}

SIREditorDockResult SIREditorDockLayout::initialize( SIREditorDockNode *pNodes, uint32_t *pStack, uint32_t nCapacity ) noexcept
{
	if ( m_bInitialized || pNodes == nullptr || pStack == nullptr || nCapacity == 0 ) {
		return EditorDockInvalidArgument;
	}
	m_pNodes = pNodes;
	m_pStack = pStack;
	m_nCapacity = nCapacity;
	m_nNodeCount = 0;
	m_nRoot = UINT32_MAX;
	m_bInitialized = true;
	memset( pNodes, 0, sizeof( *pNodes ) * nCapacity );
	memset( pStack, 0, sizeof( *pStack ) * nCapacity );
	return EditorDockOk;
}

void SIREditorDockLayout::shutdown( void ) noexcept
{
	m_pNodes = nullptr;
	m_pStack = nullptr;
	m_nCapacity = 0;
	m_nNodeCount = 0;
	m_nRoot = UINT32_MAX;
	m_bInitialized = false;
}

SIREditorDockResult SIREditorDockLayout::createPanel( uint32_t nPanelId, uint32_t *pOutNode ) noexcept
{
	if ( !m_bInitialized ) {
		return EditorDockNotInitialized;
	}
	if ( nPanelId == 0 || pOutNode == nullptr || m_nRoot != UINT32_MAX || hasPanel( nPanelId ) ) {
		return EditorDockInvalidArgument;
	}
	const uint32_t nIndex = findFreeNode();
	if ( nIndex == UINT32_MAX ) {
		return EditorDockCapacityExceeded;
	}
	m_pNodes[nIndex] = {};
	m_pNodes[nIndex].nPanelId = nPanelId;
	m_pNodes[nIndex].eKind = EditorDockNodePanel;
	m_nRoot = nIndex;
	++m_nNodeCount;
	*pOutNode = nIndex;
	return EditorDockOk;
}

SIREditorDockResult SIREditorDockLayout::split( uint32_t nNode, SIREditorDockSplitKind eSplit, uint16_t nRatioPermille, uint32_t nNewPanelId ) noexcept
{
	if ( !m_bInitialized ) {
		return EditorDockNotInitialized;
	}
	if ( nNode >= m_nCapacity || m_pNodes[nNode].eKind != EditorDockNodePanel || eSplit > EditorDockSplitVertical || nRatioPermille == 0 ||
		 nRatioPermille >= 1000 || nNewPanelId == 0 || hasPanel( nNewPanelId ) ) {
		return EditorDockInvalidArgument;
	}
	const uint32_t nFirst = findFreeNode();
	if ( nFirst == UINT32_MAX ) {
		return EditorDockCapacityExceeded;
	}
	uint32_t nSecond = UINT32_MAX;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( i != nFirst && m_pNodes[i].eKind == EditorDockNodeUnused ) {
			nSecond = i;
			break;
		}
	}
	if ( nSecond == UINT32_MAX ) {
		return EditorDockCapacityExceeded;
	}
	const SIREditorDockNode existing = m_pNodes[nNode];
	m_pNodes[nFirst] = existing;
	++m_nNodeCount;
	m_pNodes[nSecond] = {};
	m_pNodes[nSecond].nPanelId = nNewPanelId;
	m_pNodes[nSecond].eKind = EditorDockNodePanel;
	++m_nNodeCount;
	m_pNodes[nNode] = {};
	m_pNodes[nNode].eKind = EditorDockNodeSplit;
	m_pNodes[nNode].eSplit = static_cast<uint8_t>( eSplit );
	m_pNodes[nNode].nRatioPermille = nRatioPermille;
	m_pNodes[nNode].nFirstChild = nFirst;
	m_pNodes[nNode].nSecondChild = nSecond;
	return EditorDockOk;
}

SIREditorDockResult SIREditorDockLayout::layout( SIRUIRect bounds, uint32_t nMinimumPanelSize ) noexcept
{
	if ( !m_bInitialized ) {
		return EditorDockNotInitialized;
	}
	if ( m_nRoot == UINT32_MAX || bounds.nWidth == 0 || bounds.nHeight == 0 ) {
		return EditorDockInvalidArgument;
	}
	if ( nMinimumPanelSize == 0 ) {
		nMinimumPanelSize = 1;
	}
	uint32_t nStackCount = 1;
	m_pStack[0] = m_nRoot;
	m_pNodes[m_nRoot].bounds = bounds;
	while ( nStackCount != 0 ) {
		const uint32_t nIndex = m_pStack[--nStackCount];
		SIREditorDockNode& node = m_pNodes[nIndex];
		if ( node.eKind != EditorDockNodeSplit ) {
			continue;
		}
		if ( node.nFirstChild >= m_nCapacity || node.nSecondChild >= m_nCapacity ) {
			return EditorDockInvalidArgument;
		}
		SIREditorDockNode& first = m_pNodes[node.nFirstChild];
		SIREditorDockNode& second = m_pNodes[node.nSecondChild];
		if ( node.eSplit == EditorDockSplitHorizontal ) {
			const uint32_t nFirstWidth = static_cast<uint32_t>( static_cast<uint64_t>( node.bounds.nWidth ) * node.nRatioPermille / 1000 );
			if ( nFirstWidth < nMinimumPanelSize || node.bounds.nWidth - nFirstWidth < nMinimumPanelSize ) {
				return EditorDockTooSmall;
			}
			first.bounds = { node.bounds.iX, node.bounds.iY, nFirstWidth, node.bounds.nHeight };
			second.bounds = { node.bounds.iX + static_cast<int32_t>( nFirstWidth ), node.bounds.iY, node.bounds.nWidth - nFirstWidth, node.bounds.nHeight };
		} else {
			const uint32_t nFirstHeight = static_cast<uint32_t>( static_cast<uint64_t>( node.bounds.nHeight ) * node.nRatioPermille / 1000 );
			if ( nFirstHeight < nMinimumPanelSize || node.bounds.nHeight - nFirstHeight < nMinimumPanelSize ) {
				return EditorDockTooSmall;
			}
			first.bounds = { node.bounds.iX, node.bounds.iY, node.bounds.nWidth, nFirstHeight };
			second.bounds = { node.bounds.iX, node.bounds.iY + static_cast<int32_t>( nFirstHeight ), node.bounds.nWidth, node.bounds.nHeight - nFirstHeight };
		}
		if ( nStackCount + 2 > m_nCapacity ) {
			return EditorDockCapacityExceeded;
		}
		m_pStack[nStackCount++] = node.nSecondChild;
		m_pStack[nStackCount++] = node.nFirstChild;
	}
	return EditorDockOk;
}

SIREditorDockResult SIREditorDockLayout::getPanelBounds( uint32_t nPanelId, SIRUIRect *pOutBounds ) const noexcept
{
	if ( !m_bInitialized ) {
		return EditorDockNotInitialized;
	}
	if ( pOutBounds == nullptr || nPanelId == 0 ) {
		return EditorDockInvalidArgument;
	}
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pNodes[i].eKind == EditorDockNodePanel && m_pNodes[i].nPanelId == nPanelId ) {
			*pOutBounds = m_pNodes[i].bounds;
			return EditorDockOk;
		}
	}
	return EditorDockNotFound;
}

uint32_t SIREditorDockLayout::getNodeCount( void ) const noexcept
{
	return m_nNodeCount;
}

uint32_t SIREditorDockLayout::getRoot( void ) const noexcept
{
	return m_nRoot;
}

bool SIREditorDockLayout::hasPanel( uint32_t nPanelId ) const noexcept
{
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pNodes[i].eKind == EditorDockNodePanel && m_pNodes[i].nPanelId == nPanelId ) {
			return true;
		}
	}
	return false;
}

uint32_t SIREditorDockLayout::findFreeNode( void ) const noexcept
{
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		if ( m_pNodes[i].eKind == EditorDockNodeUnused ) {
			return i;
		}
	}
	return UINT32_MAX;
}
