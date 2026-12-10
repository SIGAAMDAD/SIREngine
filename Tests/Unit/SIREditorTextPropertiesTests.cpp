#include <Editor/Scene/SIREditorTextProperties.h>
#include <Editor/Scene/SIREditorTextWriter.h>
#include <Editor/Host/SIREditorSceneWorkspace.h>

#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void sirEditorTestPropertiesFixture( void )
{
	constexpr uint64_t N_MIB = 1024 * 1024;
	SIRMemoryManager memory;
	const SIRMemoryConfig config = { 128 * N_MIB, 64 * N_MIB, 2 * N_MIB, 2 };
	assert( memory.init( config ) );
	SIRMemorySegment *pSegment = memory.createSegment( "EditorProperties", 96 * N_MIB, 56 * N_MIB, MemoryDomainEditor );
	assert( pSegment != nullptr );
	SIREditorSceneWorkspace workspace;
	assert( workspace.initialize( pSegment ) );
	assert( workspace.openTextFile( SIR_EDITOR_TEST_UI_SCENE ) == EditorWorkspaceOk );
	const SIREditorTextPropertyIndex& props = workspace.getPropertyIndex();
	assert( props.nCount == 15 );
	assert( props.pProperties != nullptr );
	assert( props.pProperties[0].nNodeId == workspace.getSceneIndex().storage.pNodes[0].node.nId );
	assert( props.pProperties[0].nNameLength == 6 );
	assert( memcmp( workspace.getSource() + props.pProperties[0].nNameOffset, "script", 6 ) == 0 );
	assert( props.pProperties[0].nValueLength == strlen( "ExtResource(\"1_j0gfq\")" ) );
	assert( memcmp( workspace.getSource() + props.pProperties[0].nValueOffset, "ExtResource(\"1_j0gfq\")",
	                props.pProperties[0].nValueLength ) == 0 );
	bool bMultiline = false;
	for ( uint32_t i = 0; i < props.nCount; ++i ) {
		if ( props.pProperties[i].nValueLength == strlen( "\"Plugin Toast\n\"" ) &&
		     memcmp( workspace.getSource() + props.pProperties[i].nValueOffset, "\"Plugin Toast\n\"", props.pProperties[i].nValueLength ) ==
		         0 ) {
			bMultiline = true;
		}
	}
	assert( bMultiline );
	workspace.close();

	// Large UTF-8 serialized values must keep their exact native source span.
	char szLongScene[2048] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\ntext = \"";
	size_t nUsed = strlen( szLongScene );
	memset( szLongScene + nUsed, 'x', 511 );
	nUsed += 511;
	szLongScene[nUsed++] = ( char )0xc3;
	szLongScene[nUsed++] = ( char )0xa9;
	szLongScene[nUsed++] = '"';
	szLongScene[nUsed++] = '\n';
	szLongScene[nUsed] = '\0';
	assert( workspace.openTextSource( szLongScene, nUsed ) == EditorWorkspaceOk );
	assert( workspace.getPropertyIndex().nCount == 1 );
	assert( workspace.getPropertyIndex().pProperties[0].nValueLength == 515 );
	const SIREditorTextProperty& longValue = workspace.getPropertyIndex().pProperties[0];
	assert( memcmp( workspace.getSource() + longValue.nValueOffset + 512, "\xc3\xa9", 2 ) == 0 );
	workspace.close();
	assert( workspace.getPropertyIndex().nCount == 0 );
	assert( workspace.shutdown() );
	memory.shutdown();
}

static void sirEditorTestPropertiesSynthetic( void )
{
	const char szScene[] = "[gd_scene format=3]\n"
	                       "[node name=\"Root\" type=\"SIRNode\"]\n"
	                       "items = [1,\n"
	                       "  { \"nested\": [2, 3]}]\n"
	                       "text = \"hello\\\"world\"\n"
	                       "[node name=\"Child\" type=\"SIRNode\" parent=\".\"]\n"
	                       "metadata/serialized = { \"arr\": [1, 2], \"obj\": (1, 2) }\n";
	SIREditorTextSceneNode nodes[4] = {};
	char szPaths[4096] = {};
	SIREditorTextSceneIndex scene = {};
	scene.storage.pNodes = nodes;
	scene.storage.pszPaths = szPaths;
	scene.storage.nNodeCapacity = 4;
	scene.storage.nPathCapacity = 4096;
	assert( sirEditorScanTextScene( szScene, strlen( szScene ), &scene ) == EditorTextOk );
	assert( scene.nNodeCount == 2 );
	SIREditorTextPropertyIndex measure = {};
	assert( sirEditorScanNodeTextProperties( szScene, strlen( szScene ), scene, &measure ) == EditorPropertyOk );
	assert( measure.nCount == 3 );
	SIREditorTextProperty props[4] = {};
	SIREditorTextPropertyIndex index = { props, 4, 0, 0 };
	assert( sirEditorScanNodeTextProperties( szScene, strlen( szScene ), scene, &index ) == EditorPropertyOk );
	assert( index.nCount == 3 );
	assert( props[0].nNodeId == nodes[0].node.nId );
	assert( props[1].nSourceLine == 5 );
	assert( props[2].nNodeId == nodes[1].node.nId );
	assert( memcmp( szScene + props[2].nNameOffset, "metadata/serialized", props[2].nNameLength ) == 0 );
	assert( memchr( szScene + props[0].nValueOffset, '\n', props[0].nValueLength ) != nullptr );
	index.nCapacity = 2;
	assert( sirEditorScanNodeTextProperties( szScene, strlen( szScene ), scene, &index ) == EditorPropertyOutOfCapacity );
	assert( index.nCount == 0 );
	index.nCapacity = 4;
	index.pProperties = ( SIREditorTextProperty * )szScene;
	assert( sirEditorScanNodeTextProperties( szScene, strlen( szScene ), scene, &index ) == EditorPropertyInvalidArgument );
	index.pProperties = props;
	const char szBad[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                     "items = [1, 2)\n";
	assert( sirEditorScanNodeTextProperties( szBad, strlen( szBad ), scene, &index ) == EditorPropertyMalformedValue );
	const char szBadQuote[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                          "name = \"unclosed\n";
	assert( sirEditorScanNodeTextProperties( szBadQuote, strlen( szBadQuote ), scene, &index ) == EditorPropertyMalformedValue );
	const char szMissingEquals[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                               "this_is_invalid\n";
	assert( sirEditorScanNodeTextProperties( szMissingEquals, strlen( szMissingEquals ), scene, &index ) ==
	        EditorPropertyInvalidSource );
}

static void sirEditorTestPropertiesCRLF( void )
{
	const char szSource[] = "[gd_scene format=3]\r\n"
	                        "[node name=\"Root\" type=\"SIRNode\"]\r\n"
	                        "value = 1\r\n"
	                        "[node name=\"Child\" type=\"SIRNode\" parent=\".\"]\r\n"
	                        "value = 2\r\n";
	SIREditorTextSceneNode szNodes[2] = {};
	char szPaths[256] = {};
	SIREditorTextSceneIndex scene = {};
	scene.storage.pNodes = szNodes;
	scene.storage.pszPaths = szPaths;
	scene.storage.nNodeCapacity = 2;
	scene.storage.nPathCapacity = sizeof( szPaths );
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &scene ) == EditorTextOk );
	assert( scene.nNodeCount == 2 );
	SIREditorTextProperty szProperties[2] = {};
	SIREditorTextPropertyIndex index = { szProperties, 2, 0, 0 };
	assert( sirEditorScanNodeTextProperties( szSource, sizeof( szSource ) - 1, scene, &index ) == EditorPropertyOk );
	assert( index.nCount == 2 );
	assert( szProperties[0].nSourceLine == 3 );
	assert( szProperties[1].nSourceLine == 5 );
	assert( szProperties[0].nValueLength == 1 && szProperties[1].nValueLength == 1 );
}

static void sirEditorTestCommentPreservingValues( void )
{
	const char szSource[] = "[gd_scene format=3]\n"
	                        "[node name=\"Root\" type=\"SIRNode\"]\n"
	                        "health = 12 # retain original comment\n"
	                        "SIREnabled = true ; retain second comment\n"
	                        "label = \"#literal; not a comment\" # retain text comment\n"
	                        "items = [1, # ] } unmatched delimiters in a comment\n"
	                        "  2] # preserve array suffix\n";
	SIREditorTextSceneNode nodes[1] = {};
	char szPaths[256] = {};
	SIREditorTextSceneIndex scene = {};
	scene.storage.pNodes = nodes;
	scene.storage.pszPaths = szPaths;
	scene.storage.nNodeCapacity = 1;
	scene.storage.nPathCapacity = sizeof( szPaths );
	assert( sirEditorScanTextScene( szSource, sizeof( szSource ) - 1, &scene ) == EditorTextOk );
	SIREditorTextProperty properties[4] = {};
	SIREditorTextPropertyIndex index = { properties, 4, 0, 0 };
	assert( sirEditorScanNodeTextProperties( szSource, sizeof( szSource ) - 1, scene, &index ) == EditorPropertyOk );
	assert( index.nCount == 4 );
	assert( properties[0].nValueLength == 2 );
	assert( memcmp( szSource + properties[0].nValueOffset, "12", 2 ) == 0 );
	assert( properties[1].nValueLength == 4 );
	assert( memcmp( szSource + properties[1].nValueOffset, "true", 4 ) == 0 );
	assert( properties[2].nValueLength == strlen( "\"#literal; not a comment\"" ) );
	assert( memcmp( szSource + properties[3].nValueOffset, "[1, #", 5 ) == 0 );
	const SIREditorTextEdit edits[] = { { 0, "55", 2 }, { 1, "false", 5 } };
	size_t nBytes = 0;
	assert( sirEditorWriteScalarPatches( szSource, sizeof( szSource ) - 1, index, edits, 2, nullptr, 0, &nBytes ) == EditorWriteOk );
	char szOutput[512] = {};
	assert( sirEditorWriteScalarPatches( szSource, sizeof( szSource ) - 1, index, edits, 2, szOutput, sizeof( szOutput ), &nBytes ) ==
	        EditorWriteOk );
	assert( strstr( szOutput, "health = 55 # retain original comment\n" ) != nullptr );
	assert( strstr( szOutput, "SIREnabled = false ; retain second comment\n" ) != nullptr );
	assert( strstr( szOutput, "label = \"#literal; not a comment\" # retain text comment\n" ) != nullptr );
	assert( strstr( szOutput, "  2] # preserve array suffix\n" ) != nullptr );
	assert( sirEditorScanNodeTextProperties( szOutput, nBytes, scene, &index ) == EditorPropertyOk );
	assert( index.nCount == 4 );
	const char szOnlyComment[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                             "value = # missing value\n";
	assert( sirEditorScanNodeTextProperties( szOnlyComment, sizeof( szOnlyComment ) - 1, scene, &index ) ==
	        EditorPropertyMalformedValue );
	assert( index.nCount == 0 && index.nErrorLine != 0 );
}

int main( void )
{
	sirEditorTestPropertiesFixture();
	sirEditorTestPropertiesSynthetic();
	sirEditorTestPropertiesCRLF();
	sirEditorTestCommentPreservingValues();
	puts( "PASS: native editor source-backed property inspector index" );
	return 0;
}
