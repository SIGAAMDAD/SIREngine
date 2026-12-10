#include <Editor/Scene/SIREditorTextScene.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static SIREditorTextSceneIndex sirTestSceneIndex( SIREditorTextSceneNode *pNodes, uint32_t nNodes, char *pszPaths,
                                                    uint32_t nPaths ) noexcept
{
	SIREditorTextSceneIndex index = {};
	index.storage = { pNodes, pszPaths, nNodes, nPaths };
	return index;
}

static SIREditorDocumentStorage sirTestSceneStorage( SIREditorNode *pNodes, SIREditorNode *pStaging, SIREditorMutation *pPending,
                                                       SIREditorDelta *pPendingDeltas, SIREditorDelta *pHistoryDeltas,
                                                       SIREditorHistoryFrame *pHistoryFrames, SIREditorIndexEntry *pIndex ) noexcept
{
	return { pNodes, pStaging, pPending, pPendingDeltas, pHistoryDeltas, pHistoryFrames, pIndex, 16, 16, 64, 16, 32 };
}

static void sirTestRealForkScene( void )
{
	FILE *pFile = fopen( SIR_EDITOR_TEST_SCENE, "rb" );
	assert( pFile != nullptr );
	char szSource[8192] = {};
	size_t nSize = fread( szSource, 1, sizeof( szSource ), pFile );
	assert( ferror( pFile ) == 0 );
	assert( feof( pFile ) != 0 );
	fclose( pFile );

	SIREditorTextSceneNode szNodes[16] = {};
	char szPaths[2048] = {};
	SIREditorTextSceneIndex index = sirTestSceneIndex( szNodes, 16, szPaths, 2048 );
	assert( sirEditorScanTextScene( szSource, nSize, &index ) == EditorTextOk );
	assert( index.nNodeCount == 6 );
	assert( index.nErrorLine == 0 );
	assert( index.storage.pNodes[0].node.nParentId == 0 );
	assert( index.storage.pNodes[1].node.nParentId == index.storage.pNodes[0].node.nId );
	assert( index.storage.pNodes[0].nPathLength == 0 );
	assert( index.storage.pNodes[3].node.nParentId == index.storage.pNodes[2].node.nId );
	assert( strcmp( szPaths + szNodes[3].nPathOffset, "UniqueNames/UniqueAnimationPlayer" ) == 0 );
	assert( strncmp( szSource + szNodes[3].nNameOffset, "UniqueAnimationPlayer", szNodes[3].nNameLength ) == 0 );

	SIREditorNode szLive[16] = {};
	SIREditorNode szStaging[16] = {};
	SIREditorMutation szPending[16] = {};
	SIREditorDelta szPendingDeltas[16] = {};
	SIREditorDelta szHistoryDeltas[64] = {};
	SIREditorHistoryFrame szFrames[16] = {};
	SIREditorIndexEntry szLookup[32] = {};
	SIREditorNode szSnapshot[16] = {};
	SIREditorSceneDocument document;
	const SIREditorDocumentStorage storage =
	    sirTestSceneStorage( szLive, szStaging, szPending, szPendingDeltas, szHistoryDeltas, szFrames, szLookup );
	assert( document.initialize( storage ) == EditorOk );
	assert( sirEditorReconcileTextScene( document, index, szSnapshot, 16 ) == EditorOk );
	assert( document.getRevision() == 2 );
	assert( sirEditorReconcileTextScene( document, index, szSnapshot, 16 ) == EditorOk );
	assert( document.getRevision() == 2 );
	uint32_t nCount = 0;
	uint64_t nRevision = 0;
	assert( document.copySnapshot( szSnapshot, 16, &nCount, &nRevision ) == EditorOk );
	assert( nCount == 6 && nRevision == 2 );
	assert( document.undo() == EditorOk );
	assert( document.copySnapshot( szSnapshot, 16, &nCount, &nRevision ) == EditorOk );
	assert( nCount == 0 );
	assert( document.redo() == EditorOk );
	assert( document.copySnapshot( szSnapshot, 16, &nCount, &nRevision ) == EditorOk );
	assert( nCount == 6 );

	const char szChange[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                        "[node name=\"Camera\" type=\"Camera3D\" parent=\".\" unique_id=765]\n";
	assert( sirEditorScanTextScene( szChange, sizeof( szChange ) - 1, &index ) == EditorTextOk );
	assert( sirEditorReconcileTextScene( document, index, szSnapshot, 16 ) == EditorOk );
	assert( document.copySnapshot( szSnapshot, 16, &nCount, &nRevision ) == EditorOk );
	assert( nCount == 2 );
	assert( document.findNode( UINT64_C( 0x80000000000002fd ), szSnapshot ) == EditorOk );
	assert( document.undo() == EditorOk );
	assert( document.copySnapshot( szSnapshot, 16, &nCount, &nRevision ) == EditorOk && nCount == 6 );
}

static void sirTestRejectMalformedScenes( void )
{
	SIREditorTextSceneNode szNodes[16] = {};
	char szPaths[512] = {};
	SIREditorTextSceneIndex index = sirTestSceneIndex( szNodes, 16, szPaths, 512 );
	const char *szReject[] = { "[gd_resource format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n",
	                           "[gd_scene format=3]\n[node name=\"Root\"]\n",
	                           "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\" parent=\".\"]\n",
	                           "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\"]\n[node name=\"Missing\" type=\"SIRNode\" parent=\"Later\"]\n",
	                           "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\"]\n[node name=\"A\" type=\"SIRNode\" parent=\".\"]\n[node "
	                           "name=\"A\" type=\"SIRNode\" parent=\".\"]\n",
	                           "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\"]\n[node name=\"A\" type=\"SIRNode\" parent=\".\" "
	                           "unique_id=8]\n[node name=\"B\" type=\"SIRNode\" parent=\".\" unique_id=8]\n",
	                           "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\" instance=ExtResource(\"1_a\")]\n",
	                           "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\"\n",
	                           "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\" name=\"Duplicate\"]\n" };
	const sirEditorTextSceneResult_t szExpected[] = {
	    EditorTextInvalidHeader,       EditorTextUnsupportedInstance, EditorTextInvalidNode,
	    EditorTextMissingParent,       EditorTextDuplicateNode,       EditorTextDuplicateNode,
	    EditorTextUnsupportedInstance, EditorTextInvalidTag,          EditorTextInvalidTag };
	for ( uint32_t iCase = 0; iCase < sizeof( szReject ) / sizeof( szReject[0] ); ++iCase ) {
		sirEditorTextSceneResult_t eResult = sirEditorScanTextScene( szReject[iCase], strlen( szReject[iCase] ), &index );
		if ( eResult != szExpected[iCase] ) {
			fprintf( stderr, "Scene case %u returned %u; expected %u\n", iCase, eResult, szExpected[iCase] );
		}
		assert( eResult == szExpected[iCase] );
		assert( index.nNodeCount == 0 && index.nPathBytes == 0 && index.nErrorLine != 0 );
	}
	const char szQuote[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                       "text = \"some content\n[node name=\\\"Fake\\\" type=\\\"SIRNode\\\"]\nend\"\n"
	                       "[node name=\"Real\" type=\"SIRNode\" parent=\".\"]\n";
	assert( sirEditorScanTextScene( szQuote, sizeof( szQuote ) - 1, &index ) == EditorTextOk );
	assert( index.nNodeCount == 2 );

	// An unfinished multiline property must not publish a partial scene index.
	const char szUnclosed[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                          "text = \"never closed\n[node name=\\\"Fake\\\" type=\\\"SIRNode\\\"]\n";
	assert( sirEditorScanTextScene( szUnclosed, sizeof( szUnclosed ) - 1, &index ) == EditorTextInvalidTag );
	assert( index.nNodeCount == 0 && index.nPathBytes == 0 && index.nErrorLine != 0 );
	// The same index remains reusable after a malformed import.
	assert( sirEditorScanTextScene( szQuote, sizeof( szQuote ) - 1, &index ) == EditorTextOk );
	assert( index.nNodeCount == 2 );

	// Comment text may contain unmatched quote characters without starting
	// a multiline property or hiding the next source section.
	const char szComments[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                          "number = 42 # unpaired \" comment\n"
	                          "another = 1 ; unmatched \" comment\n"
	                          "[node name=\"Child\" type=\"SIRNode\" parent=\".\"]\n";
	assert( sirEditorScanTextScene( szComments, sizeof( szComments ) - 1, &index ) == EditorTextOk );
	assert( index.nNodeCount == 2 );
}

static void sirTestCapacityAtomicity( void )
{
	SIREditorTextSceneNode szNodes[2] = {};
	char szPaths[4] = {};
	SIREditorTextSceneIndex index = sirTestSceneIndex( szNodes, 2, szPaths, 4 );
	const char szSource[] = "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                        "[node name=\"Child\" type=\"SIRNode\" parent=\".\"]\n";
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &index ) == EditorTextOutOfCapacity );
	assert( index.nNodeCount == 0 && index.nPathBytes == 0 );
	// A parent path can fit exactly while leaving zero bytes for the child's name.
	const char szNested[] = "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                        "[node name=\"A\" type=\"SIRNode\" parent=\".\"]\n"
	                        "[node name=\"B\" type=\"SIRNode\" parent=\"A\"]\n";
	char szExactParent[5] = {};
	index.storage.pszPaths = szExactParent;
	index.storage.nPathCapacity = 5;
	assert( sirEditorScanTextScene( szNested, sizeof( szNested ) - 1, &index ) == EditorTextOutOfCapacity );
	assert( index.nNodeCount == 0 && index.nPathBytes == 0 );
	index.storage.pszPaths = szPaths;
	index.storage.nPathCapacity = 64;
	char szLargerPaths[64] = {};
	index.storage.pszPaths = szLargerPaths;
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &index ) == EditorTextOk );
}

static void sirTestGodotUIFixture( void )
{
	FILE *pFile = fopen( SIR_EDITOR_TEST_UI_SCENE, "rb" );
	assert( pFile != nullptr );
	char szSource[8192] = {};
	size_t nSize = fread( szSource, 1, sizeof( szSource ), pFile );
	assert( ferror( pFile ) == 0 && feof( pFile ) != 0 );
	fclose( pFile );
	SIREditorTextSceneNode szNodes[16] = {};
	char szPaths[1024] = {};
	SIREditorTextSceneIndex index = sirTestSceneIndex( szNodes, 16, szPaths, 1024 );
	assert( sirEditorScanTextScene( szSource, nSize, &index ) == EditorTextOk );
	assert( index.nNodeCount == 5 );
	assert( index.storage.pNodes[0].nGodotUniqueId == 852911723 );
	assert( index.storage.pNodes[2].nGodotUniqueId == 1670434164 );
	assert( index.storage.pNodes[2].node.nParentId == index.storage.pNodes[1].node.nId );
	assert( strcmp( szPaths + szNodes[2].nPathOffset, "VBoxContainer/PluginToastButton" ) == 0 );
	assert( szNodes[3].nSourceLine > szNodes[2].nSourceLine );
}

static void sirTestTextSceneAllocationAndAliasFailures( void )
{
	const char szSource[] = "[gd_scene]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                        "[node name=\"Child\" type=\"SIRNode\" parent=\".\"]\n";
	SIREditorTextSceneNode szNodes[4] = {};
	char szPaths[128] = {};
	SIREditorTextSceneIndex index = sirTestSceneIndex( szNodes, 4, szPaths, 128 );
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &index ) == EditorTextOk );
	index.storage.pszPaths = ( char * )szNodes;
	index.storage.nPathCapacity = sizeof( szNodes );
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &index ) == EditorTextInvalidArgument );
	index.storage.pszPaths = ( char * )szSource;
	index.storage.nPathCapacity = sizeof( szSource );
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &index ) == EditorTextInvalidArgument );
	index.storage.pszPaths = szPaths;
	index.storage.nPathCapacity = 128;
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &index ) == EditorTextOk );

	SIREditorNode szLive[16] = {};
	SIREditorNode szStaging[16] = {};
	SIREditorMutation szPending[1] = {};
	SIREditorDelta szPendingDeltas[1] = {};
	SIREditorDelta szHistoryDeltas[1] = {};
	SIREditorHistoryFrame szFrames[1] = {};
	SIREditorIndexEntry szLookup[32] = {};
	SIREditorNode szSnapshot[16] = {};
	SIREditorDocumentStorage storage = { szLive, szStaging, szPending, szPendingDeltas, szHistoryDeltas, szFrames, szLookup, 16, 1,
	                                       1,      1,         32 };
	SIREditorSceneDocument document;
	assert( document.initialize( storage ) == EditorOk );
	assert( sirEditorReconcileTextScene( document, index, szSnapshot, 16 ) == EditorOutOfCapacity );
	assert( document.getRevision() == 1 && !document.canUndo() );
	uint64_t nRevision = 0;
	uint32_t nCount = 99;
	assert( document.copySnapshot( szSnapshot, 16, &nCount, &nRevision ) == EditorOk );
	assert( nCount == 0 );
	assert( sirEditorReconcileTextScene( document, index, ( SIREditorNode * )szNodes, 4 ) == EditorInvalidArgument );
}

static void sirTestMutationFuzz( void )
{
	const char szTemplate[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                          "[node name=\"Child\" type=\"SIRNode\" parent=\".\" unique_id=1234567]\n";
	const uint32_t nLength = sizeof( szTemplate ) - 1;
	SIREditorTextSceneNode szNodes[8] = {};
	char szPaths[256] = {};
	char szMutable[sizeof( szTemplate )] = {};
	SIREditorTextSceneIndex index = sirTestSceneIndex( szNodes, 8, szPaths, 256 );
	uint32_t nSeed = 771237u;
	for ( uint32_t iTrial = 0; iTrial < 1200; ++iTrial ) {
		memcpy( szMutable, szTemplate, nLength + 1 );
		for ( uint32_t iEdit = 0; iEdit < 4; ++iEdit ) {
			nSeed = nSeed * 1664525u + 1013904223u;
			uint32_t iOffset = nSeed % nLength;
			nSeed = nSeed * 1664525u + 1013904223u;
			szMutable[iOffset] = ( char )( 32u + ( nSeed >> 18 ) % 94u );
		}
		sirEditorTextSceneResult_t eResult = sirEditorScanTextScene( szMutable, nLength, &index );
		if ( eResult != EditorTextOk ) {
			assert( index.nNodeCount == 0 && index.nPathBytes == 0 );
			continue;
		}
		assert( index.nNodeCount <= 8 && index.nPathBytes <= 256 );
		for ( uint32_t iNode = 0; iNode < index.nNodeCount; ++iNode ) {
			assert( index.storage.pNodes[iNode].node.nId != 0 );
			assert( index.storage.pNodes[iNode].nPathOffset + index.storage.pNodes[iNode].nPathLength < index.nPathBytes );
		}
	}
}

int main( void )
{
	sirTestRealForkScene();
	sirTestRejectMalformedScenes();
	sirTestCapacityAtomicity();
	sirTestGodotUIFixture();
	sirTestTextSceneAllocationAndAliasFailures();
	sirTestMutationFuzz();
	puts( "SIREditor Godot text scene bridge tests passed" );
	return 0;
}
