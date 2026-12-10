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

#include <Editor/Scene/SIREditorScalarBinding.h>

#include <assert.h>
#include <string.h>

static bool sirEditorTestAtomMatches( uint64_t nAtom, const char *pszSource, uint32_t nBytes, void *pContext ) noexcept
{
	( void )pContext;
	if ( nAtom == 107 ) {
		return nBytes == 3 && memcmp( pszSource, "foo", 3 ) == 0;
	}
	if ( nAtom == 108 ) {
		return nBytes == 3 && memcmp( pszSource, "bar", 3 ) == 0;
	}
	return false;
}

int main( void )
{
	SIRObjectTypeDescriptor szTypes[1] = {};
	SIRObjectPropertyDescriptor szDescriptors[2] = {};
	SIRObjectRegistry registry;
	assert( registry.initialize( szTypes, 1, szDescriptors, 2 ) == ObjectOk );
	assert( registry.registerType( { 1, 0, 101 } ) == ObjectOk );
	assert( registry.registerProperty( { 7, 1, 107, PropertyUint64, {} } ) == ObjectOk );
	assert( registry.registerProperty( { 8, 1, 108, PropertyBool, {} } ) == ObjectOk );
	assert( registry.seal() == ObjectOk );

	SIREditorNode szNodes[4] = {};
	SIREditorNode szStaging[4] = {};
	SIREditorMutation szPending[4] = {};
	SIREditorDelta szPendingDeltas[4] = {};
	SIREditorDelta szHistoryDeltas[16] = {};
	SIREditorHistoryFrame szFrames[8] = {};
	SIREditorIndexEntry szIndex[8] = {};
	SIREditorProperty szProperties[4] = {};
	SIREditorProperty szPropertyStaging[4] = {};
	SIREditorPropertyMutation szPendingProperties[4] = {};
	SIREditorPropertyDelta szPendingPropertyDeltas[8] = {};
	SIREditorPropertyDelta szHistoryPropertyDeltas[32] = {};
	SIREditorDocumentStorage storage = {};
	storage.pNodes = szNodes;
	storage.pStaging = szStaging;
	storage.pPending = szPending;
	storage.pPendingDeltas = szPendingDeltas;
	storage.pHistoryDeltas = szHistoryDeltas;
	storage.pHistoryFrames = szFrames;
	storage.pIndex = szIndex;
	storage.nNodeCapacity = 4;
	storage.nPendingCapacity = 4;
	storage.nDeltaCapacity = 16;
	storage.nFrameCapacity = 8;
	storage.nIndexCapacity = 8;
	storage.pProperties = szProperties;
	storage.pPropertyStaging = szPropertyStaging;
	storage.pPendingProperties = szPendingProperties;
	storage.pPendingPropertyDeltas = szPendingPropertyDeltas;
	storage.pHistoryPropertyDeltas = szHistoryPropertyDeltas;
	storage.nPropertyCapacity = 4;
	storage.nPendingPropertyCapacity = 4;
	storage.nPropertyDeltaCapacity = 32;

	SIREditorSceneDocument document;
	assert( document.initialize( storage ) == EditorOk );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	SIREditorNode node = {};
	node.nId = 1;
	node.nTypeId = 1;
	assert( document.queueUpsert( node ) == EditorOk );
	assert( document.commitEdit() == EditorOk );

	const char *pszSource = "# scene header\n[node name=\"Root\" type=\"SIRNode\"]\nfoo = 12\nbar = false\n";
	const char *pszFoo = strstr( pszSource, "12" );
	const char *pszBar = strstr( pszSource, "false" );
	assert( pszFoo != nullptr && pszBar != nullptr );
	SIREditorTextProperty szText[2] = {};
	szText[0].nNodeId = 1;
	szText[0].nNameOffset = ( uint32_t )( strstr( pszSource, "foo =" ) - pszSource );
	szText[0].nNameLength = 3;
	szText[0].nValueOffset = ( uint32_t )( pszFoo - pszSource );
	szText[0].nValueLength = 2;
	szText[1].nNodeId = 1;
	szText[1].nNameOffset = ( uint32_t )( strstr( pszSource, "bar =" ) - pszSource );
	szText[1].nNameLength = 3;
	szText[1].nValueOffset = ( uint32_t )( pszBar - pszSource );
	szText[1].nValueLength = 5;
	SIREditorTextPropertyIndex index = { szText, 2, 2, 0 };
	SIREditorScalarBinding szBindings[2] = {};
	SIREditorScalarDiscovery discovery = {};
	discovery.pDocument = &document;
	discovery.pRegistry = &registry;
	discovery.pIndex = &index;
	discovery.pszSource = pszSource;
	discovery.nSourceBytes = strlen( pszSource );
	discovery.pMatchesAtom = sirEditorTestAtomMatches;
	uint32_t nDiscovered = 0;
	assert( sirEditorDiscoverScalarBindings( discovery, &nDiscovered ) == EditorScalarBridgeOk );
	assert( nDiscovered == 2 );
	discovery.pOutput = szBindings;
	discovery.nOutputCapacity = 1;
	szBindings[0] = { 999, 999, 999 };
	assert( sirEditorDiscoverScalarBindings( discovery, &nDiscovered ) == EditorScalarBridgeOutOfCapacity );
	assert( nDiscovered == 2 && szBindings[0].nNodeId == 999 );
	discovery.nOutputCapacity = 2;
	assert( sirEditorDiscoverScalarBindings( discovery, &nDiscovered ) == EditorScalarBridgeOk );
	assert( nDiscovered == 2 );
	assert( szBindings[0].nNodeId == 1 && szBindings[0].nPropertyId == 7 && szBindings[0].iSourceProperty == 0 );
	assert( szBindings[1].nNodeId == 1 && szBindings[1].nPropertyId == 8 && szBindings[1].iSourceProperty == 1 );

	// Duplicate name on the same authored node is invalid and publishes no
	// partial output. Restoring the source span permits discovery again.
	const uint32_t nBarName = szText[1].nNameOffset;
	szText[1].nNameOffset = szText[0].nNameOffset;
	assert( sirEditorDiscoverScalarBindings( discovery, &nDiscovered ) == EditorScalarBridgeInvalidBinding );
	assert( nDiscovered == 0 );
	szText[1].nNameOffset = nBarName;
	SIREditorProperty szStaged[2] = {};
	SIREditorTextEdit szEdits[2] = {};
	char szValues[256] = {};
	SIREditorScalarBridge context = {};
	context.pDocument = &document;
	context.pRegistry = &registry;
	context.pIndex = &index;
	context.pszSource = pszSource;
	context.nSourceBytes = strlen( pszSource );
	context.pBindings = szBindings;
	context.nBindingCount = 2;
	context.pScratch = szStaged;
	context.pEdits = szEdits;
	context.pszEncodedScalars = szValues;
	context.nEncodedScalarBytes = sizeof( szValues );

	assert( sirEditorImportBoundScalars( context ) == EditorScalarBridgeOk );
	SIRPropertyValue found = {};
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 12 );
	assert( document.findProperty( 1, 8, &found ) == EditorOk && found.nPayload == 0 );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	SIREditorProperty edit = {};
	edit.nNodeId = 1;
	edit.nPropertyId = 7;
	edit.value.eKind = PropertyUint64;
	edit.value.nPayload = 85;
	assert( document.queueSetProperty( edit ) == EditorOk );
	edit.nPropertyId = 8;
	edit.value.eKind = PropertyBool;
	edit.value.nPayload = 1;
	assert( document.queueSetProperty( edit ) == EditorOk );
	assert( document.commitEdit() == EditorOk );

	size_t nWritten = 0;
	assert( sirEditorExportBoundScalars( context, nullptr, 0, &nWritten ) == EditorScalarBridgeOk );
	char szOutput[512] = {};
	assert( nWritten < sizeof( szOutput ) );
	assert( sirEditorExportBoundScalars( context, szOutput, sizeof( szOutput ), &nWritten ) == EditorScalarBridgeOk );
	assert( strstr( szOutput, "foo = 85\n" ) != nullptr );
	assert( strstr( szOutput, "bar = true\n" ) != nullptr );
	assert( strstr( szOutput, "# scene header\n" ) == szOutput );
	assert( strstr( szOutput, "[node name=\"Root\" type=\"SIRNode\"]\n" ) != nullptr );

	char szGuard[16] = {};
	memset( szGuard, 0x66, sizeof( szGuard ) );
	assert( sirEditorExportBoundScalars( context, szGuard, sizeof( szGuard ), &nWritten ) == EditorScalarBridgeWriteError );
	assert( szGuard[0] == 0x66 );
	assert( document.undo() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 12 );
	assert( document.findProperty( 1, 8, &found ) == EditorOk && found.nPayload == 0 );
	assert( sirEditorExportBoundScalars( context, szOutput, sizeof( szOutput ), &nWritten ) == EditorScalarBridgeOk );
	assert( strcmp( pszSource, szOutput ) == 0 );
	assert( document.redo() == EditorOk );

	const uint64_t nRevision = document.getRevision();
	szBindings[0].iSourceProperty = 99;
	assert( sirEditorImportBoundScalars( context ) == EditorScalarBridgeInvalidBinding );
	assert( document.getRevision() == nRevision );
	szBindings[0].iSourceProperty = 0;
	assert( sirEditorExportBoundScalars( context, szValues, sizeof( szValues ), &nWritten ) == EditorScalarBridgeInvalidArgument );
	document.shutdown();
	registry.shutdown();
	return 0;
}
