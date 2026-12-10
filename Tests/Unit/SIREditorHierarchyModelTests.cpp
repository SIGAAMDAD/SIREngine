#include <Editor/Widgets/SIREditorHierarchyModel.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SIREditorNode sirHierarchyTestNode( uint64_t nId, uint64_t nParentId ) noexcept
{
	SIREditorNode node = {};
	node.nId = nId;
	node.nParentId = nParentId;
	node.nTypeId = 1;
	return node;
}

static void sirHierarchyTestSmallTree( void )
{
	constexpr uint32_t N_CAPACITY = 16;
	SIREditorNode szNodes[N_CAPACITY] = {};
	SIREditorNode szStaging[N_CAPACITY] = {};
	SIREditorMutation szPending[N_CAPACITY] = {};
	SIREditorDelta szPendingDeltas[N_CAPACITY] = {};
	SIREditorDelta szHistoryDeltas[N_CAPACITY * 4] = {};
	SIREditorHistoryFrame szHistoryFrames[8] = {};
	SIREditorIndexEntry szIndex[N_CAPACITY * 2] = {};
	SIREditorDocumentStorage documentStorage = { szNodes,         szStaging,       szPending, szPendingDeltas,
	                                               szHistoryDeltas, szHistoryFrames, szIndex,   N_CAPACITY,
	                                               N_CAPACITY,      N_CAPACITY * 4,  8,         N_CAPACITY * 2 };
	SIREditorSceneDocument document;
	assert( document.initialize( documentStorage ) == EditorOk );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	const SIREditorNode szInitial[] = { sirHierarchyTestNode( 10, 0 ),  sirHierarchyTestNode( 20, 10 ), sirHierarchyTestNode( 21, 20 ),
	                                      sirHierarchyTestNode( 22, 20 ), sirHierarchyTestNode( 30, 10 ), sirHierarchyTestNode( 31, 30 ),
	                                      sirHierarchyTestNode( 211, 21 ) };
	for ( const SIREditorNode& node : szInitial ) {
		assert( document.queueUpsert( node ) == EditorOk );
	}
	assert( document.commitEdit() == EditorOk );

	SIREditorNode szSnapshot[N_CAPACITY] = {};
	SIREditorHierarchyLink szLinks[N_CAPACITY] = {};
	SIREditorHierarchyState szStates[N_CAPACITY] = {};
	SIREditorHierarchyState szNextStates[N_CAPACITY] = {};
	SIREditorHierarchyCursor szStack[N_CAPACITY] = {};
	SIREditorHierarchyRow szVisible[N_CAPACITY] = {};
	SIREditorVirtualRow szListRows[N_CAPACITY] = {};
	uint64_t szFenwick[N_CAPACITY + 1] = {};
	SIREditorHierarchyStorage storage = { szSnapshot, szLinks,    szStates,  szNextStates, szStack,
	                                        szVisible,  szListRows, szFenwick, N_CAPACITY };
	SIREditorHierarchyModel hierarchy;
	assert( hierarchy.getVisibleRange( 0, 100, 0, nullptr ) == EditorHierarchyNotInitialized );
	assert( hierarchy.initialize( storage, 20 ) == EditorHierarchyOk );
	assert( hierarchy.initialize( storage, 20 ) == EditorHierarchyInvalidArgument );
	assert( hierarchy.rebuild( document ) == EditorHierarchyOk );
	assert( hierarchy.isCurrent( document ) );
	assert( hierarchy.getVisibleCount() == 3 ); // Root defaults expanded; children default collapsed.
	assert( hierarchy.getTotalHeight() == 60 );
	SIREditorHierarchyRow row = {};
	assert( hierarchy.getVisibleRow( 0, &row ) == EditorHierarchyOk );
	assert( row.nId == 10 && row.nDepth == 0 && row.bExpanded && row.bHasChildren );
	assert( hierarchy.getVisibleRow( 1, &row ) == EditorHierarchyOk && row.nId == 20 && row.nDepth == 1 );
	assert( hierarchy.getVisibleRow( 2, &row ) == EditorHierarchyOk && row.nId == 30 );
	assert( hierarchy.getVisibleRow( 3, &row ) == EditorHierarchyInvalidArgument );

	uint64_t nLayout = hierarchy.getLayoutEpoch();
	uint64_t nPaint = hierarchy.getPaintEpoch();
	assert( hierarchy.setSelected( document, 21 ) == EditorHierarchyOk ); // Hidden selection remains stable.
	assert( hierarchy.getLayoutEpoch() == nLayout && hierarchy.getPaintEpoch() == nPaint + 1 );
	assert( hierarchy.setSelected( document, 21 ) == EditorHierarchyOk );
	assert( hierarchy.getPaintEpoch() == nPaint + 1 );
	assert( hierarchy.setExpanded( document, 20, true ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 5 );
	assert( hierarchy.getVisibleRow( 2, &row ) == EditorHierarchyOk );
	assert( row.nId == 21 && row.nDepth == 2 && row.bSelected );
	assert( hierarchy.setExpanded( document, 21, true ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 6 );
	assert( hierarchy.getVisibleRow( 3, &row ) == EditorHierarchyOk );
	assert( row.nId == 211 && row.nDepth == 3 );
	assert( hierarchy.setRowHeight( document, 21, 45 ) == EditorHierarchyOk );
	assert( hierarchy.getTotalHeight() == 145 );
	SIREditorVirtualRange range = {};
	assert( hierarchy.getVisibleRange( 30, 21, 0, &range ) == EditorHierarchyOk );
	assert( range.iBegin == 1 && range.iEnd == 3 );
	assert( hierarchy.setRowHeight( document, 31, 33 ) == EditorHierarchyOk ); // Hidden height stored.
	assert( hierarchy.getTotalHeight() == 145 );
	assert( hierarchy.setExpanded( document, 30, true ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 7 && hierarchy.getTotalHeight() == 178 );

	// Rebuild with explicit source order (siblings 30 then 20; children 22 then 21).
	const SIREditorHierarchyOrder szOrder[] = { { 10, 0, 0 },   { 20, 200, 0 }, { 21, 250, 0 }, { 22, 100, 0 },
	                                              { 30, 100, 0 }, { 31, 0, 0 },   { 211, 0, 0 } };
	assert( hierarchy.rebuild( document, szOrder, 7 ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 7 );
	assert( hierarchy.getVisibleRow( 1, &row ) == EditorHierarchyOk && row.nId == 30 );
	assert( hierarchy.getVisibleRow( 2, &row ) == EditorHierarchyOk && row.nId == 31 );
	assert( hierarchy.getVisibleRow( 3, &row ) == EditorHierarchyOk && row.nId == 20 );
	assert( hierarchy.getVisibleRow( 4, &row ) == EditorHierarchyOk && row.nId == 22 );
	assert( hierarchy.getVisibleRow( 5, &row ) == EditorHierarchyOk && row.nId == 21 && row.bSelected );
	assert( hierarchy.getTotalHeight() == 178 );
	assert( hierarchy.rebuild( document, szOrder, 6 ) == EditorHierarchyInvalidArgument );
	assert( hierarchy.getVisibleCount() == 7 );
	const SIREditorHierarchyOrder szWrongOrder[] = { { 10, 0, 0 }, { 20, 0, 0 }, { 21, 0, 0 }, { 22, 0, 0 },
	                                                   { 31, 0, 0 }, { 31, 0, 0 }, { 211, 0, 0 } };
	assert( hierarchy.rebuild( document, szWrongOrder, 7 ) == EditorHierarchyInvalidArgument );
	assert( hierarchy.getVisibleCount() == 7 );

	// Stale reads cannot mutate selection/expansion; rebuild preserves state and discards removed selection.
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueRemove( 211 ) == EditorOk );
	assert( document.queueRemove( 21 ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( !hierarchy.isCurrent( document ) );
	const uint64_t nBefore = hierarchy.getLayoutEpoch();
	assert( hierarchy.setExpanded( document, 30, false ) == EditorHierarchyStaleSource );
	assert( hierarchy.setSelected( document, 10 ) == EditorHierarchyStaleSource );
	assert( hierarchy.getLayoutEpoch() == nBefore );
	assert( hierarchy.rebuild( document ) == EditorHierarchyOk );
	assert( hierarchy.getSelectedId() == 0 );
	assert( hierarchy.getVisibleCount() == 5 );  // Expansion of 20/30 persisted.
	assert( hierarchy.getTotalHeight() == 113 ); // 4 rows of 20 plus 33 for 31.
	assert( hierarchy.setRowHeight( document, 999, 30 ) == EditorHierarchyNotFound );
	assert( hierarchy.setRowHeight( document, 20, 0 ) == EditorHierarchyInvalidArgument );
	assert( hierarchy.setSelected( document, 999 ) == EditorHierarchyNotFound );
	assert( hierarchy.setExpanded( document, 30, false ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 4 );
	assert( hierarchy.setExpanded( document, 30, false ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 4 );
	assert( hierarchy.setExpanded( document, 30, true ) == EditorHierarchyOk );

	// Alias arguments to initialize are rejected before the virtual list takes ownership.
	SIREditorHierarchyStorage badStorage = storage;
	badStorage.pNextState = storage.pState;
	SIREditorHierarchyModel badHierarchy;
	assert( badHierarchy.initialize( badStorage, 20 ) == EditorHierarchyInvalidArgument );
	assert( badHierarchy.initialize( storage, 0 ) == EditorHierarchyInvalidArgument );
	// Small storage must reject before changing its visible list.
	SIREditorNode szSmallSnapshot[2] = {};
	SIREditorHierarchyLink szSmallLinks[2] = {};
	SIREditorHierarchyState szSmallStates[2] = {};
	SIREditorHierarchyState szSmallNext[2] = {};
	SIREditorHierarchyCursor szSmallStack[2] = {};
	SIREditorHierarchyRow szSmallVisible[2] = {};
	SIREditorVirtualRow szSmallRows[2] = {};
	uint64_t szSmallFenwick[3] = {};
	SIREditorHierarchyStorage smallStorage = {
	    szSmallSnapshot, szSmallLinks, szSmallStates, szSmallNext, szSmallStack, szSmallVisible, szSmallRows, szSmallFenwick, 2 };
	assert( badHierarchy.initialize( smallStorage, 20 ) == EditorHierarchyOk );
	assert( badHierarchy.rebuild( document ) == EditorHierarchyOutOfCapacity );
	assert( badHierarchy.getVisibleCount() == 0 );
	badHierarchy.shutdown();
	hierarchy.shutdown();
	assert( hierarchy.getVisibleRow( 0, &row ) == EditorHierarchyNotInitialized );
	document.shutdown();
}

static void sirHierarchyTestLargeFlatTree( void )
{
	constexpr uint32_t N_CAPACITY = 8192;
	// Fixture-only storage; production backing comes from the editor allocator domain.
	SIREditorNode *pNodes = ( SIREditorNode * )calloc( N_CAPACITY, sizeof( SIREditorNode ) );
	SIREditorNode *pStaging = ( SIREditorNode * )calloc( N_CAPACITY, sizeof( SIREditorNode ) );
	SIREditorMutation *pPending = ( SIREditorMutation * )calloc( N_CAPACITY, sizeof( SIREditorMutation ) );
	SIREditorDelta *pPendingDeltas = ( SIREditorDelta * )calloc( N_CAPACITY, sizeof( SIREditorDelta ) );
	SIREditorDelta *pHistory = ( SIREditorDelta * )calloc( N_CAPACITY, sizeof( SIREditorDelta ) );
	SIREditorHistoryFrame *pFrames = ( SIREditorHistoryFrame * )calloc( 2, sizeof( SIREditorHistoryFrame ) );
	SIREditorIndexEntry *pIndex = ( SIREditorIndexEntry * )calloc( N_CAPACITY * 2, sizeof( SIREditorIndexEntry ) );
	SIREditorNode *pSnapshot = ( SIREditorNode * )calloc( N_CAPACITY, sizeof( SIREditorNode ) );
	SIREditorHierarchyLink *pLinks = ( SIREditorHierarchyLink * )calloc( N_CAPACITY, sizeof( SIREditorHierarchyLink ) );
	SIREditorHierarchyState *pState = ( SIREditorHierarchyState * )calloc( N_CAPACITY, sizeof( SIREditorHierarchyState ) );
	SIREditorHierarchyState *pNext = ( SIREditorHierarchyState * )calloc( N_CAPACITY, sizeof( SIREditorHierarchyState ) );
	SIREditorHierarchyCursor *pStack = ( SIREditorHierarchyCursor * )calloc( N_CAPACITY, sizeof( SIREditorHierarchyCursor ) );
	SIREditorHierarchyRow *pVisible = ( SIREditorHierarchyRow * )calloc( N_CAPACITY, sizeof( SIREditorHierarchyRow ) );
	SIREditorVirtualRow *pRows = ( SIREditorVirtualRow * )calloc( N_CAPACITY, sizeof( SIREditorVirtualRow ) );
	uint64_t *pFenwick = ( uint64_t * )calloc( N_CAPACITY + 1, sizeof( uint64_t ) );
	assert( pNodes && pStaging && pPending && pPendingDeltas && pHistory && pFrames && pIndex );
	assert( pSnapshot && pLinks && pState && pNext && pStack && pVisible && pRows && pFenwick );

	SIREditorDocumentStorage documentStorage = { pNodes, pStaging,   pPending,   pPendingDeltas, pHistory, pFrames,
	                                               pIndex, N_CAPACITY, N_CAPACITY, N_CAPACITY,     2,        N_CAPACITY * 2 };
	SIREditorSceneDocument document;
	assert( document.initialize( documentStorage ) == EditorOk );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	for ( uint32_t iNode = 1; iNode <= N_CAPACITY; ++iNode ) {
		assert( document.queueUpsert( sirHierarchyTestNode( iNode, iNode == 1 ? 0 : 1 ) ) == EditorOk );
	}
	assert( document.commitEdit() == EditorOk );
	SIREditorHierarchyStorage storage = { pSnapshot, pLinks, pState, pNext, pStack, pVisible, pRows, pFenwick, N_CAPACITY };
	SIREditorHierarchyModel hierarchy;
	assert( hierarchy.initialize( storage, 19 ) == EditorHierarchyOk );
	assert( hierarchy.rebuild( document ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == N_CAPACITY );
	assert( hierarchy.getTotalHeight() == ( uint64_t )N_CAPACITY * 19 );
	SIREditorVirtualRange range = {};
	assert( hierarchy.getVisibleRange( 90000, 500, 57, &range ) == EditorHierarchyOk );
	assert( range.iBegin < range.iEnd && range.iEnd - range.iBegin < 40 );
	SIREditorHierarchyRow row = {};
	assert( hierarchy.getVisibleRow( range.iBegin, &row ) == EditorHierarchyOk );
	assert( row.nDepth == 1 && row.nId != 0 );
	assert( hierarchy.setExpanded( document, 1, false ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 1 );
	assert( hierarchy.setExpanded( document, 1, true ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == N_CAPACITY );
	hierarchy.shutdown();
	document.shutdown();
	free( pNodes );
	free( pStaging );
	free( pPending );
	free( pPendingDeltas );
	free( pHistory );
	free( pFrames );
	free( pIndex );
	free( pSnapshot );
	free( pLinks );
	free( pState );
	free( pNext );
	free( pStack );
	free( pVisible );
	free( pRows );
	free( pFenwick );
}

static void sirHierarchyTestGodotSceneOrder( void )
{
	FILE *pFile = fopen( SIR_EDITOR_TEST_UI_SCENE, "rb" );
	assert( pFile != nullptr );
	char szSource[4096] = {};
	const size_t nBytes = fread( szSource, 1, sizeof( szSource ), pFile );
	assert( ferror( pFile ) == 0 && feof( pFile ) != 0 );
	fclose( pFile );

	SIREditorTextSceneNode szScanned[16] = {};
	char szPaths[2048] = {};
	SIREditorTextSceneIndex index = { { szScanned, szPaths, 16, 2048 }, 0, 0, 0 };
	assert( sirEditorScanTextScene( szSource, nBytes, &index ) == EditorTextOk );
	assert( index.nNodeCount == 5 );
	SIREditorHierarchyOrder szOrders[16] = {};
	uint32_t nOrders = 0;
	assert( sirEditorHierarchyOrderFromTextScene( index, szOrders, 3, &nOrders ) == EditorHierarchyOutOfCapacity );
	assert( nOrders == 0 );
	SIREditorTextSceneIndex invalidIndex = index;
	invalidIndex.nNodeCount = 17;
	assert( sirEditorHierarchyOrderFromTextScene( invalidIndex, szOrders, 16, &nOrders ) == EditorHierarchyInvalidSource );
	assert( sirEditorHierarchyOrderFromTextScene( index, ( SIREditorHierarchyOrder * )szScanned, 16, &nOrders ) ==
	        EditorHierarchyInvalidArgument );
	assert( sirEditorHierarchyOrderFromTextScene( index, szOrders, 16, &nOrders ) == EditorHierarchyOk );
	assert( nOrders == 5 );
	for ( uint32_t iNode = 1; iNode < nOrders; ++iNode ) {
		assert( szOrders[iNode - 1].nId < szOrders[iNode].nId );
	}

	SIREditorNode szNodes[16] = {};
	SIREditorNode szStaging[16] = {};
	SIREditorMutation szPending[16] = {};
	SIREditorDelta szPendingDeltas[16] = {};
	SIREditorDelta szHistory[32] = {};
	SIREditorHistoryFrame szFrames[4] = {};
	SIREditorIndexEntry szIndex[32] = {};
	SIREditorDocumentStorage documentStorage = { szNodes, szStaging, szPending, szPendingDeltas, szHistory, szFrames, szIndex, 16, 16,
	                                               32,      4,         32 };
	SIREditorSceneDocument document;
	assert( document.initialize( documentStorage ) == EditorOk );
	SIREditorNode szReconcileScratch[16] = {};
	assert( sirEditorReconcileTextScene( document, index, szReconcileScratch, 16 ) == EditorOk );

	SIREditorNode szSnapshot[16] = {};
	SIREditorHierarchyLink szLinks[16] = {};
	SIREditorHierarchyState szState[16] = {};
	SIREditorHierarchyState szNext[16] = {};
	SIREditorHierarchyCursor szStack[16] = {};
	SIREditorHierarchyRow szVisible[16] = {};
	SIREditorVirtualRow szRows[16] = {};
	uint64_t szFenwick[17] = {};
	SIREditorHierarchyStorage hierarchyStorage = { szSnapshot, szLinks, szState, szNext, szStack, szVisible, szRows, szFenwick, 16 };
	SIREditorHierarchyModel hierarchy;
	assert( hierarchy.initialize( hierarchyStorage, 23 ) == EditorHierarchyOk );
	assert( hierarchy.rebuild( document, szOrders, nOrders ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 2 );
	assert( hierarchy.setExpanded( document, szScanned[1].node.nId, true ) == EditorHierarchyOk );
	assert( hierarchy.getVisibleCount() == 5 );
	for ( uint32_t iNode = 0; iNode < index.nNodeCount; ++iNode ) {
		SIREditorHierarchyRow row = {};
		assert( hierarchy.getVisibleRow( iNode, &row ) == EditorHierarchyOk );
		assert( row.nId == szScanned[iNode].node.nId );
		assert( row.nDepth == ( iNode == 0 ? 0u : ( iNode == 1 ? 1u : 2u ) ) );
	}
	assert( hierarchy.getSourceRevision() == document.getRevision() );
	hierarchy.shutdown();
	document.shutdown();
}

int main( void )
{
	sirHierarchyTestSmallTree();
	sirHierarchyTestLargeFlatTree();
	sirHierarchyTestGodotSceneOrder();
	puts( "SIREditor hierarchy view model tests passed" );
	return 0;
}
