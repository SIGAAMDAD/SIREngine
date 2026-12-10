#include <Editor/Scene/SIREditorSceneDocument.h>
#include <Editor/Widgets/SIREditorVirtualList.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static SIREditorNode sirTestNode( uint64_t nId, uint64_t nParentId, uint32_t nTypeId ) noexcept
{
	SIREditorNode node = {};
	node.nId = nId;
	node.nParentId = nParentId;
	node.nTypeId = nTypeId;
	return node;
}

static void sirTestEditorSceneTransactions( void )
{
	SIREditorNode szNodes[16] = {};
	SIREditorNode szStaging[16] = {};
	SIREditorMutation szPending[8] = {};
	SIREditorDelta szPendingDeltas[8] = {};
	SIREditorDelta szHistoryDeltas[32] = {};
	SIREditorHistoryFrame szHistoryFrames[8] = {};
	SIREditorIndexEntry szIndex[32] = {};
	SIREditorDocumentStorage storage = { szNodes, szStaging, szPending, szPendingDeltas, szHistoryDeltas, szHistoryFrames, szIndex, 16, 8,
	                                       32,      8,         32 };
	SIREditorSceneDocument document;
	SIREditorNode node = {};
	assert( document.initialize( storage ) == EditorOk );
	assert( document.getRevision() == 1 );
	assert( document.queueUpsert( sirTestNode( 1, 0, 1 ) ) == EditorNoTransaction );
	assert( document.beginEdit( 0 ) == EditorStaleRevision );
	assert( document.beginEdit( 1 ) == EditorOk );
	assert( document.beginEdit( 1 ) == EditorTransactionActive );
	assert( document.queueUpsert( sirTestNode( 2, 1, 2 ) ) == EditorOk );
	assert( document.queueUpsert( sirTestNode( 1, 0, 1 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.getRevision() == 2 );
	assert( document.findNode( 2, &node ) == EditorOk && node.nParentId == 1 );
	assert( node.nGeneration == 1 );
	assert( document.canUndo() );

	uint32_t nCount = 0;
	uint64_t nRevision = 0;
	SIREditorNode szSnapshot[16] = {};
	assert( document.copySnapshot( szSnapshot, 1, &nCount, &nRevision ) == EditorOutOfCapacity );
	assert( nCount == 2 && nRevision == 2 );
	assert( document.copySnapshot( szSnapshot, 16, &nCount, &nRevision ) == EditorOk );
	assert( szSnapshot[0].nId == 1 && szSnapshot[1].nId == 2 );

	assert( document.beginEdit( 2 ) == EditorOk );
	assert( document.queueUpsert( sirTestNode( 1, 2, 1 ) ) == EditorOk );
	assert( document.commitEdit() == EditorInvalidHierarchy );
	assert( document.getRevision() == 2 );
	assert( document.findNode( 1, &node ) == EditorOk && node.nParentId == 0 );
	assert( document.cancelEdit() == EditorOk );
	assert( document.beginEdit( 2 ) == EditorOk );
	assert( document.queueRemove( 1 ) == EditorOk );
	assert( document.commitEdit() == EditorInvalidHierarchy );
	assert( document.cancelEdit() == EditorOk );

	assert( document.undo() == EditorOk );
	assert( document.findNode( 1, &node ) == EditorNotFound );
	assert( document.canRedo() );
	assert( document.redo() == EditorOk );
	assert( document.findNode( 1, &node ) == EditorOk );
	assert( document.getRevision() == 4 );

	assert( document.beginEdit( 4 ) == EditorOk );
	assert( document.queueRemove( 2 ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.beginEdit( 5 ) == EditorOk );
	assert( document.queueRemove( 1 ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findNode( 1, &node ) == EditorNotFound );
	assert( document.undo() == EditorOk );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueUpsert( sirTestNode( 3, 0, 3 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( !document.canRedo() );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueUpsert( sirTestNode( 4, 999, 1 ) ) == EditorOk );
	assert( document.commitEdit() == EditorInvalidHierarchy );
	assert( document.cancelEdit() == EditorOk );
	assert( document.findNode( 4, &node ) == EditorNotFound );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueUpsert( sirTestNode( 0, 0, 1 ) ) == EditorInvalidId );
	assert( document.cancelEdit() == EditorOk );
	document.shutdown();
	assert( document.findNode( 1, &node ) == EditorNotInitialized );
}

static void sirTestEditorVirtualList( void )
{
	SIREditorVirtualRow szRows[16] = {};
	uint64_t szTree[17] = {};
	SIREditorVirtualList list;
	assert( list.initialize( szRows, szTree, 16 ) == EditorListOk );
	const SIREditorVirtualRow szInput[] = { { 1, 10, 0 }, { 2, 20, 0 }, { 3, 30, 0 }, { 4, 40, 0 } };
	assert( list.setRows( szInput, 4 ) == EditorListOk );
	assert( list.getTotalHeight() == 100 );
	uint64_t nOffset = 0;
	assert( list.getRowOffset( 2, &nOffset ) == EditorListOk && nOffset == 30 );
	SIREditorVirtualRange range = {};
	assert( list.getVisibleRange( 10, 20, 0, &range ) == EditorListOk );
	assert( range.iBegin == 1 && range.iEnd == 2 );
	assert( list.getVisibleRange( 10, 21, 0, &range ) == EditorListOk );
	assert( range.iBegin == 1 && range.iEnd == 3 );
	assert( list.setHeight( 1, 50 ) == EditorListOk );
	assert( list.getTotalHeight() == 130 );
	assert( list.getRowOffset( 2, &nOffset ) == EditorListOk && nOffset == 60 );
	assert( list.getVisibleRange( 11, 40, 0, &range ) == EditorListOk );
	assert( range.iBegin == 1 && range.iEnd == 2 );
	assert( list.setHeight( 0, 0 ) == EditorListInvalidArgument );
	assert( list.getTotalHeight() == 130 );
	assert( list.getVisibleRange( UINT64_MAX, UINT64_MAX, UINT64_MAX, &range ) == EditorListOk );
	assert( range.iBegin <= range.iEnd && range.iEnd <= 4 );
	assert( list.setRows( nullptr, 0 ) == EditorListOk );
	assert( list.getTotalHeight() == 0 && list.getSize() == 0 );
	list.shutdown();
	assert( list.getRowOffset( 0, &nOffset ) == EditorListNotInitialized );
}

static void sirTestVirtualListDifferential( void )
{
	constexpr uint32_t N_ROWS = 101;
	SIREditorVirtualRow szRows[N_ROWS] = {};
	SIREditorVirtualRow szStorage[N_ROWS] = {};
	uint64_t szTree[N_ROWS + 1] = {};
	SIREditorVirtualList list;
	assert( list.initialize( szStorage, szTree, N_ROWS ) == EditorListOk );
	uint32_t nSeed = 0x539123u;
	for ( uint32_t iRow = 0; iRow < N_ROWS; ++iRow ) {
		nSeed = nSeed * 1664525u + 1013904223u;
		szRows[iRow].nId = iRow + 1;
		szRows[iRow].nHeight = nSeed % 37u + 1u;
	}
	assert( list.setRows( szRows, N_ROWS ) == EditorListOk );
	for ( uint32_t iTrial = 0; iTrial < 400; ++iTrial ) {
		nSeed = nSeed * 1664525u + 1013904223u;
		uint32_t iRow = nSeed % N_ROWS;
		uint32_t nHeight = ( nSeed >> 16 ) % 49u + 1u;
		assert( list.setHeight( iRow, nHeight ) == EditorListOk );
		szRows[iRow].nHeight = nHeight;
		uint64_t nExpectedTotal = 0;
		for ( uint32_t iNode = 0; iNode < N_ROWS; ++iNode ) {
			uint64_t nOffset = 0;
			assert( list.getRowOffset( iNode, &nOffset ) == EditorListOk );
			assert( nOffset == nExpectedTotal );
			nExpectedTotal += szRows[iNode].nHeight;
		}
		assert( nExpectedTotal == list.getTotalHeight() );
		nSeed = nSeed * 1664525u + 1013904223u;
		uint64_t nScroll = nSeed % ( nExpectedTotal + 80 );
		uint64_t nViewport = 5 + ( nSeed >> 14 ) % 200;
		uint64_t nEnd = nScroll + nViewport;
		uint64_t nPrefix = 0;
		uint32_t iExpectedBegin = N_ROWS;
		uint32_t iExpectedEnd = N_ROWS;
		for ( uint32_t iNode = 0; iNode < N_ROWS; ++iNode ) {
			uint64_t nNext = nPrefix + szRows[iNode].nHeight;
			if ( iExpectedBegin == N_ROWS && nNext > nScroll ) {
				iExpectedBegin = iNode;
			}
			if ( iExpectedEnd == N_ROWS && nPrefix >= nEnd ) {
				iExpectedEnd = iNode;
			}
			nPrefix = nNext;
		}
		SIREditorVirtualRange range = {};
		assert( list.getVisibleRange( nScroll, nViewport, 0, &range ) == EditorListOk );
		assert( range.iBegin == iExpectedBegin && range.iEnd == iExpectedEnd );
	}
}

int main( void )
{
	sirTestEditorSceneTransactions();
	sirTestEditorVirtualList();
	sirTestVirtualListDifferential();
	puts( "SIREditor authoring tests passed" );
	return 0;
}
