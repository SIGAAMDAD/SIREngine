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

#include <Editor/Scene/SIREditorSceneDocument.h>

#include <assert.h>
#include <string.h>

static SIREditorNode sirTypedTestNode( uint64_t nId, uint32_t nTypeId ) noexcept
{
	SIREditorNode node = {};
	node.nId = nId;
	node.nTypeId = nTypeId;
	return node;
}

static SIREditorProperty sirTypedTestProperty( uint64_t nNodeId, uint32_t nPropertyId, uint64_t nValue ) noexcept
{
	SIREditorProperty property = {};
	property.nNodeId = nNodeId;
	property.nPropertyId = nPropertyId;
	property.value.eKind = PropertyUint64;
	property.value.nPayload = nValue;
	return property;
}

int main( void )
{
	SIRObjectTypeDescriptor szTypes[2] = {};
	SIRObjectPropertyDescriptor szDescriptors[2] = {};
	SIRObjectRegistry registry;
	assert( registry.initialize( szTypes, 2, szDescriptors, 2 ) == ObjectOk );
	assert( registry.registerType( { 1, 0, 11 } ) == ObjectOk );
	assert( registry.registerType( { 2, 0, 22 } ) == ObjectOk );
	assert( registry.registerProperty( { 7, 1, 77, PropertyUint64, {} } ) == ObjectOk );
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
	assert( document.setPropertyRegistry( nullptr ) == EditorInvalidArgument );
	assert( document.queueSetProperty( sirTypedTestProperty( 1, 7, 1 ) ) == EditorNoTransaction );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueUpsert( sirTypedTestNode( 1, 1 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.setPropertyRegistry( &registry ) == EditorOk );

	SIRPropertyValue found = {};
	assert( document.findProperty( 1, 7, &found ) == EditorNotFound );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueSetProperty( sirTypedTestProperty( 1, 7, 10 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 10 );
	assert( document.undo() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorNotFound );
	assert( document.redo() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 10 );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueSetProperty( sirTypedTestProperty( 1, 7, 20 ) ) == EditorOk );
	assert( document.queueSetProperty( sirTypedTestProperty( 1, 7, 30 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 30 );
	assert( document.undo() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 10 );
	assert( document.redo() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 30 );

	const uint64_t nBefore = document.getRevision();
	assert( document.beginEdit( nBefore ) == EditorOk );
	assert( document.queueSetProperty( sirTypedTestProperty( 9, 7, 1 ) ) == EditorOk );
	assert( document.commitEdit() == EditorNotFound );
	assert( document.getRevision() == nBefore );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 30 );
	assert( document.cancelEdit() == EditorOk );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	SIREditorProperty invalid = sirTypedTestProperty( 1, 7, 44 );
	invalid.value.eKind = PropertyBool;
	assert( document.queueSetProperty( invalid ) == EditorOk );
	assert( document.commitEdit() == EditorInvalidProperty );
	assert( document.cancelEdit() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 30 );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueUpsert( sirTypedTestNode( 1, 2 ) ) == EditorOk );
	assert( document.commitEdit() == EditorInvalidProperty );
	assert( document.cancelEdit() == EditorOk );
	SIREditorNode foundNode = {};
	assert( document.findNode( 1, &foundNode ) == EditorOk && foundNode.nTypeId == 1 );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueRemove( 1 ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findNode( 1, &foundNode ) == EditorNotFound );
	assert( document.findProperty( 1, 7, &found ) == EditorNotFound );
	assert( document.undo() == EditorOk );
	assert( document.findNode( 1, &foundNode ) == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorOk && found.nPayload == 30 );
	assert( document.redo() == EditorOk );
	assert( document.findProperty( 1, 7, &found ) == EditorNotFound );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueUpsert( sirTypedTestNode( 2, 1 ) ) == EditorOk );
	assert( document.queueSetProperty( sirTypedTestProperty( 2, 7, 99 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorOk && found.nPayload == 99 );
	assert( document.undo() == EditorOk );
	assert( document.findNode( 2, &foundNode ) == EditorNotFound );
	assert( document.findProperty( 2, 7, &found ) == EditorNotFound );
	assert( document.redo() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorOk && found.nPayload == 99 );

	uint32_t nProperties = 0;
	SIREditorProperty szSnapshot[4] = {};
	assert( document.copyPropertySnapshot( nullptr, 0, &nProperties ) == EditorOutOfCapacity );
	assert( nProperties == 1 );
	assert( document.copyPropertySnapshot( szSnapshot, 4, &nProperties ) == EditorOk );
	assert( nProperties == 1 && szSnapshot[0].value.nPayload == 99 );

	// Reusing an authored ID with a new generation must not retain old
	// properties unless the new incarnation explicitly assigns them.
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueRemove( 2 ) == EditorOk );
	assert( document.queueUpsert( sirTypedTestNode( 2, 1 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findNode( 2, &foundNode ) == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorNotFound );
	assert( document.undo() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorOk && found.nPayload == 99 );
	assert( document.redo() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorNotFound );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueRemove( 2 ) == EditorOk );
	assert( document.queueUpsert( sirTypedTestNode( 2, 1 ) ) == EditorOk );
	assert( document.queueSetProperty( sirTypedTestProperty( 2, 7, 456 ) ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorOk && found.nPayload == 456 );
	assert( document.undo() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorNotFound );
	assert( document.redo() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorOk && found.nPayload == 456 );

	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	assert( document.queueRemoveProperty( 2, 7 ) == EditorOk );
	assert( document.commitEdit() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorNotFound );
	assert( document.undo() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorOk && found.nPayload == 456 );
	assert( document.redo() == EditorOk );
	assert( document.findProperty( 2, 7, &found ) == EditorNotFound );

	const uint64_t nRevisionAfterRemove = document.getRevision();
	assert( document.beginEdit( nRevisionAfterRemove - 1 ) == EditorStaleRevision );
	assert( document.beginEdit( nRevisionAfterRemove ) == EditorOk );
	assert( document.queueRemoveProperty( 2, 7 ) == EditorOk );
	assert( document.commitEdit() == EditorNotFound );
	assert( document.getRevision() == nRevisionAfterRemove );
	assert( document.cancelEdit() == EditorOk );

	document.shutdown();
	registry.shutdown();
	return 0;
}
