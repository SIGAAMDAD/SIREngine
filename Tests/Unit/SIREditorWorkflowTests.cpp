#include <Editor/Host/SIREditorWorkflow.h>
#include <assert.h>
#include <stdio.h>

int main( void )
{
	SIREditorNode nodes[8] = {}, staging[8] = {};
	SIREditorMutation pending[8] = {};
	SIREditorDelta pendingDeltas[8] = {}, historyDeltas[64] = {};
	SIREditorHistoryFrame frames[16] = {};
	SIREditorIndexEntry index[16] = {};
	SIREditorProperty properties[8] = {}, propertyStaging[8] = {};
	SIREditorPropertyMutation pendingProperties[8] = {};
	SIREditorPropertyDelta pendingPropertyDeltas[16] = {}, historyPropertyDeltas[64] = {};
	SIREditorDocumentStorage storage = {};
	storage.pNodes = nodes;
	storage.pStaging = staging;
	storage.pPending = pending;
	storage.pPendingDeltas = pendingDeltas;
	storage.pHistoryDeltas = historyDeltas;
	storage.pHistoryFrames = frames;
	storage.pIndex = index;
	storage.nNodeCapacity = 8;
	storage.nPendingCapacity = 8;
	storage.nDeltaCapacity = 64;
	storage.nFrameCapacity = 16;
	storage.nIndexCapacity = 16;
	storage.pProperties = properties;
	storage.pPropertyStaging = propertyStaging;
	storage.pPendingProperties = pendingProperties;
	storage.pPendingPropertyDeltas = pendingPropertyDeltas;
	storage.pHistoryPropertyDeltas = historyPropertyDeltas;
	storage.nPropertyCapacity = 8;
	storage.nPendingPropertyCapacity = 8;
	storage.nPropertyDeltaCapacity = 64;
	SIREditorSceneDocument document;
	assert( document.initialize( storage ) == EditorOk );
	SIRObjectTypeDescriptor types[2] = {};
	SIRObjectPropertyDescriptor descriptors[2] = {};
	SIRObjectRegistry registry;
	assert( registry.initialize( types, 2, descriptors, 2 ) == ObjectOk );
	assert( registry.registerType( { 1, 0, 11 } ) == ObjectOk );
	assert( registry.registerProperty( { 5, 1, 55, PropertyUint64, {} } ) == ObjectOk );
	assert( registry.seal() == ObjectOk );
	assert( document.setPropertyRegistry( &registry ) == EditorOk );
	SIREditorWorkflow workflow;
	assert( workflow.initialize( &document, nullptr ) == EditorOk );
	assert( workflow.removeSelected() == EditorNotFound );
	assert( workflow.createNode( { 1, 0, 1, 0, 0, 0 } ) == EditorOk );
	assert( workflow.getSelectedId() == 1 );
	assert( workflow.createNode( { 2, 1, 1, 0, 0, 0 } ) == EditorOk );
	assert( workflow.removeSelected() == EditorOk );
	assert( workflow.getSelectedId() == 0 );
	SIREditorNode found = {};
	assert( document.findNode( 2, &found ) == EditorNotFound );
	assert( workflow.undo() == EditorOk );
	assert( document.findNode( 2, &found ) == EditorOk );
	assert( workflow.redo() == EditorOk );
	assert( document.findNode( 2, &found ) == EditorNotFound );
	assert( workflow.select( 7 ) == EditorNotFound );
	assert( workflow.select( 1 ) == EditorOk );
	SIRPropertyValue value = {};
	value.eKind = PropertyUint64;
	value.nPayload = 123;
	assert( workflow.setSelectedProperty( 5, value ) == EditorOk );
	SIRPropertyValue actual = {};
	assert( document.findProperty( 1, 5, &actual ) == EditorOk && actual.nPayload == 123 );
	assert( workflow.undo() == EditorOk );
	assert( document.findProperty( 1, 5, &actual ) == EditorNotFound );
	assert( workflow.redo() == EditorOk );
	assert( document.findProperty( 1, 5, &actual ) == EditorOk );
	assert( workflow.removeSelectedProperty( 5 ) == EditorOk );
	assert( document.findProperty( 1, 5, &actual ) == EditorNotFound );
	workflow.shutdown();
	document.shutdown();
	puts( "PASS: native standard editor workflow" );
	return 0;
}
