/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Editor/Host/SIREditorSceneWorkspace.h>
#include <Editor/Scene/SIREditorScalarBinding.h>
#include <Editor/Scene/SIREditorFileSave.h>

#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

#if defined( _WIN32 )
#include <process.h>
#else
#include <unistd.h>
#endif

static bool sirTestRoundtripAtomName( uint64_t nAtom, const char *pszText, uint32_t nBytes, void *pContext ) noexcept
{
	( void )pContext;
	const char *pszName = nullptr;
	switch ( nAtom ) {
	case 101:
		pszName = "offset_left";
		break;
	case 102:
		pszName = "offset_top";
		break;
	case 103:
		pszName = "offset_right";
		break;
	case 104:
		pszName = "offset_bottom";
		break;
	case 105:
		pszName = "layout_mode";
		break;
	case 106:
		pszName = "theme_override_constants/separation";
		break;
	default:
		return false;
	}
	return strlen( pszName ) == nBytes && memcmp( pszText, pszName, nBytes ) == 0;
}

static void sirTestRoundtripImport( SIREditorSceneWorkspace& workspace, const SIRObjectRegistry& registry,
                                    SIREditorScalarBinding *pBindings, uint32_t *pOutCount ) noexcept
{
	SIREditorScalarDiscovery discovery = {};
	discovery.pDocument = &workspace.getDocument();
	discovery.pRegistry = &registry;
	discovery.pIndex = &workspace.getPropertyIndex();
	discovery.pszSource = workspace.getSource();
	discovery.nSourceBytes = workspace.getSourceBytes();
	discovery.pMatchesAtom = sirTestRoundtripAtomName;
	assert( sirEditorDiscoverScalarBindings( discovery, pOutCount ) == EditorScalarBridgeOk );
	assert( *pOutCount == 8 );
	discovery.pOutput = pBindings;
	discovery.nOutputCapacity = 16;
	assert( sirEditorDiscoverScalarBindings( discovery, pOutCount ) == EditorScalarBridgeOk );

	SIREditorProperty szScratch[16] = {};
	SIREditorScalarBridge bridge = {};
	bridge.pDocument = &workspace.getDocument();
	bridge.pRegistry = &registry;
	bridge.pIndex = &workspace.getPropertyIndex();
	bridge.pszSource = workspace.getSource();
	bridge.nSourceBytes = workspace.getSourceBytes();
	bridge.pBindings = pBindings;
	bridge.nBindingCount = *pOutCount;
	bridge.pScratch = szScratch;
	assert( sirEditorImportBoundScalars( bridge ) == EditorScalarBridgeOk );
}

int main( void )
{
	constexpr uint64_t N_MIB = UINT64_C( 1024 ) * 1024;
	SIRMemoryManager memory;
	const SIRMemoryConfig config = { 128 * N_MIB, 64 * N_MIB, 2 * N_MIB, 2 };
	assert( memory.init( config ) );
	SIRMemorySegment *pSegment = memory.createSegment( "EditorRealRoundtrip", 96 * N_MIB, 56 * N_MIB, MemoryDomainEditor );
	assert( pSegment != nullptr );
	SIREditorSceneWorkspace workspace;
	assert( workspace.initialize( pSegment ) );
	assert( workspace.openTextFile( SIR_EDITOR_TEST_UI_SCENE ) == EditorWorkspaceOk );
	assert( workspace.getSceneIndex().nNodeCount == 5 );
	assert( workspace.getPropertyIndex().nCount == 15 );

	const uint64_t nVBox = workspace.getSceneIndex().storage.pNodes[1].node.nId;
	const uint64_t nPluginButton = workspace.getSceneIndex().storage.pNodes[2].node.nId;
	const uint32_t nVBoxType = workspace.getSceneIndex().storage.pNodes[1].node.nTypeId;
	const uint32_t nButtonType = workspace.getSceneIndex().storage.pNodes[2].node.nTypeId;
	assert( nVBoxType != nButtonType && nVBox != nPluginButton );

	SIRObjectTypeDescriptor szTypes[2] = {};
	SIRObjectPropertyDescriptor szDescriptors[7] = {};
	SIRObjectRegistry registry;
	assert( registry.initialize( szTypes, 2, szDescriptors, 7 ) == ObjectOk );
	assert( registry.registerType( { nVBoxType, 0, 201 } ) == ObjectOk );
	assert( registry.registerType( { nButtonType, 0, 202 } ) == ObjectOk );
	assert( registry.registerProperty( { 1, nVBoxType, 101, PropertyReal64, {} } ) == ObjectOk );
	assert( registry.registerProperty( { 2, nVBoxType, 102, PropertyReal64, {} } ) == ObjectOk );
	assert( registry.registerProperty( { 3, nVBoxType, 103, PropertyReal64, {} } ) == ObjectOk );
	assert( registry.registerProperty( { 4, nVBoxType, 104, PropertyReal64, {} } ) == ObjectOk );
	assert( registry.registerProperty( { 5, nButtonType, 105, PropertyInt64, {} } ) == ObjectOk );
	assert( registry.registerProperty( { 6, nVBoxType, 106, PropertyInt64, {} } ) == ObjectOk );
	assert( registry.registerProperty( { 7, nVBoxType, 107, PropertyUint64, {} } ) == ObjectOk );
	assert( registry.seal() == ObjectOk );

	SIREditorScalarBinding szBindings[16] = {};
	uint32_t nBindings = 0;
	sirTestRoundtripImport( workspace, registry, szBindings, &nBindings );

	SIRPropertyValue value = {};
	assert( workspace.getDocument().findProperty( nVBox, 1, &value ) == EditorOk );
	double fOffset = 0;
	memcpy( &fOffset, &value.nPayload, sizeof( fOffset ) );
	assert( fOffset == 68.0 );
	assert( workspace.getDocument().findProperty( nPluginButton, 5, &value ) == EditorOk && value.nPayload == 2 );

	assert( workspace.getDocument().beginEdit( workspace.getDocument().getRevision() ) == EditorOk );
	SIREditorProperty offset = {};
	offset.nNodeId = nVBox;
	offset.nPropertyId = 1;
	offset.value.eKind = PropertyReal64;
	const double fUpdated = 77.5;
	memcpy( &offset.value.nPayload, &fUpdated, sizeof( fUpdated ) );
	assert( workspace.getDocument().queueSetProperty( offset ) == EditorOk );

	SIREditorProperty layout = {};
	layout.nNodeId = nPluginButton;
	layout.nPropertyId = 5;
	layout.value.eKind = PropertyInt64;
	layout.value.nPayload = 3;
	assert( workspace.getDocument().queueSetProperty( layout ) == EditorOk );
	assert( workspace.getDocument().commitEdit() == EditorOk );

	SIREditorTextEdit szEdits[16] = {};
	char szEncoded[16 * 128] = {};
	SIREditorScalarBridge bridge = {};
	bridge.pDocument = &workspace.getDocument();
	bridge.pRegistry = &registry;
	bridge.pIndex = &workspace.getPropertyIndex();
	bridge.pszSource = workspace.getSource();
	bridge.nSourceBytes = workspace.getSourceBytes();
	bridge.pBindings = szBindings;
	bridge.nBindingCount = nBindings;
	bridge.pEdits = szEdits;
	bridge.pszEncodedScalars = szEncoded;
	bridge.nEncodedScalarBytes = sizeof( szEncoded );
	size_t nOutputBytes = 0;
	assert( sirEditorExportBoundScalars( bridge, nullptr, 0, &nOutputBytes ) == EditorScalarBridgeOk );
	char szOutput[8192] = {};
	assert( nOutputBytes < sizeof( szOutput ) );
	assert( sirEditorExportBoundScalars( bridge, szOutput, sizeof( szOutput ), &nOutputBytes ) == EditorScalarBridgeOk );
	assert( strstr( szOutput, "offset_left = 77.5" ) != nullptr );
	assert( strstr( szOutput, "text = \"Plugin Toast\n\"" ) != nullptr );
	assert( strstr( szOutput, "custom_minimum_size = Vector2(0, 50)" ) != nullptr );
	assert( strstr( szOutput, "[connection signal=\"pressed\"" ) != nullptr );
	assert( strstr( szOutput, "ExtResource(\"1_j0gfq\")" ) != nullptr );

	// Persist the edited native document to an actual sibling-staged file,
	// validate the exact bytes, then reopen from disk instead of a memory span.
	char szSavedPath[128] = {};
	char szTemporaryPath[128] = {};
#if defined( _WIN32 )
	const unsigned long nProcessId = ( unsigned long )_getpid();
#else
	const unsigned long nProcessId = ( unsigned long )getpid();
#endif
	assert( snprintf( szSavedPath, sizeof( szSavedPath ), "sir-editor-roundtrip-%lu.tscn", nProcessId ) > 0 );
	assert( snprintf( szTemporaryPath, sizeof( szTemporaryPath ), "sir-editor-roundtrip-%lu.tscn.stage", nProcessId ) > 0 );
	SIREditorSceneSaveRequest save = {};
	save.pBridge = &bridge;
	save.pSourceScene = &workspace.getSceneIndex();
	save.pszDestination = szSavedPath;
	save.pszTemporary = szTemporaryPath;
	save.pszScratch = szOutput;
	save.nScratchCapacity = sizeof( szOutput );
	assert( sirEditorSaveBoundScene( save ) == EditorFileSaveOk );
	FILE *pSaved = fopen( szSavedPath, "rb" );
	assert( pSaved != nullptr );
	char szReadBack[8192] = {};
	assert( fread( szReadBack, 1, nOutputBytes, pSaved ) == nOutputBytes );
	assert( fgetc( pSaved ) == EOF );
	assert( fclose( pSaved ) == 0 );
	assert( memcmp( szReadBack, szOutput, nOutputBytes ) == 0 );

	// A failed export cannot replace the committed scene file.
	char szTooSmall[2] = {};
	save.pszScratch = szTooSmall;
	save.nScratchCapacity = sizeof( szTooSmall );
	assert( sirEditorSaveBoundScene( save ) == EditorFileSaveOutOfCapacity );
	save.pszScratch = szOutput;
	save.nScratchCapacity = sizeof( szOutput );
	assert( szReadBack[0] != '\0' );
	pSaved = fopen( szSavedPath, "rb" );
	assert( pSaved != nullptr );
	char szPreserved[8192] = {};
	assert( fread( szPreserved, 1, nOutputBytes, pSaved ) == nOutputBytes );
	assert( fclose( pSaved ) == 0 );
	assert( memcmp( szPreserved, szReadBack, nOutputBytes ) == 0 );

	const uint32_t iOriginalProperty = szBindings[0].iSourceProperty;
	szBindings[0].iSourceProperty = UINT32_MAX;
	assert( sirEditorSaveBoundScene( save ) == EditorFileSaveSerializationFailed );
	szBindings[0].iSourceProperty = iOriginalProperty;
	pSaved = fopen( szSavedPath, "rb" );
	assert( pSaved != nullptr );
	assert( fread( szPreserved, 1, nOutputBytes, pSaved ) == nOutputBytes );
	assert( fclose( pSaved ) == 0 );
	assert( memcmp( szPreserved, szReadBack, nOutputBytes ) == 0 );

	// Structural edits must fail closed until the native node writer is ported.
	assert( workspace.getDocument().beginEdit( workspace.getDocument().getRevision() ) == EditorOk );
	SIREditorNode shifted = {};
	assert( workspace.getDocument().findNode( nPluginButton, &shifted ) == EditorOk );
	shifted.nFlags ^= 1;
	assert( workspace.getDocument().queueUpsert( shifted ) == EditorOk );
	assert( workspace.getDocument().commitEdit() == EditorOk );
	assert( sirEditorSaveBoundScene( save ) == EditorFileSaveUnsupportedEdit );
	assert( workspace.getDocument().undo() == EditorOk );

	// Reusing the same ID after removal increments its generation, even
	// when its authored type, parent and flags are otherwise unchanged.
	assert( workspace.getDocument().beginEdit( workspace.getDocument().getRevision() ) == EditorOk );
	assert( workspace.getDocument().queueRemove( nPluginButton ) == EditorOk );
	shifted.nFlags ^= 1;
	assert( workspace.getDocument().queueUpsert( shifted ) == EditorOk );
	assert( workspace.getDocument().commitEdit() == EditorOk );
	assert( sirEditorSaveBoundScene( save ) == EditorFileSaveUnsupportedEdit );
	assert( workspace.getDocument().undo() == EditorOk );

	// Typed values without a serialized scalar source binding are not lost.
	assert( workspace.getDocument().beginEdit( workspace.getDocument().getRevision() ) == EditorOk );
	SIREditorProperty unbound = {};
	unbound.nNodeId = nVBox;
	unbound.nPropertyId = 7;
	unbound.value.eKind = PropertyUint64;
	unbound.value.nPayload = 1234;
	assert( workspace.getDocument().queueSetProperty( unbound ) == EditorOk );
	assert( workspace.getDocument().commitEdit() == EditorOk );
	assert( sirEditorSaveBoundScene( save ) == EditorFileSaveUnsupportedEdit );
	assert( workspace.getDocument().undo() == EditorOk );

	assert( workspace.getDocument().undo() == EditorOk );
	assert( workspace.getDocument().findProperty( nVBox, 1, &value ) == EditorOk );
	memcpy( &fOffset, &value.nPayload, sizeof( fOffset ) );
	assert( fOffset == 68.0 );
	assert( workspace.getDocument().redo() == EditorOk );

	workspace.close();
	assert( workspace.openTextFile( szSavedPath ) == EditorWorkspaceOk );
	assert( workspace.getSceneIndex().nNodeCount == 5 );
	assert( workspace.getResourceIndex().nCount == 1 );
	assert( workspace.getPropertyIndex().nCount == 15 );
	SIREditorScalarBinding szReopenedBindings[16] = {};
	sirTestRoundtripImport( workspace, registry, szReopenedBindings, &nBindings );
	assert( workspace.getDocument().findProperty( nVBox, 1, &value ) == EditorOk );
	memcpy( &fOffset, &value.nPayload, sizeof( fOffset ) );
	assert( fOffset == 77.5 );
	assert( workspace.getDocument().findProperty( nPluginButton, 5, &value ) == EditorOk && value.nPayload == 3 );

	workspace.close();
	assert( remove( szSavedPath ) == 0 );
	assert( fopen( szTemporaryPath, "rb" ) == nullptr );
	assert( workspace.shutdown() );
	registry.shutdown();
	memory.shutdown();
	return 0;
}
