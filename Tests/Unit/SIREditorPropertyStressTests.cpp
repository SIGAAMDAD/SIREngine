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
#include <stdint.h>

struct SIREditorStressModel
{
	uint64_t nValue[4][3];
	bool bPresent[4][3];
};
static uint32_t sirEditorStressNext( uint32_t *pSeed ) noexcept
{
	uint32_t nValue = *pSeed;
	nValue ^= nValue << 13;
	nValue ^= nValue >> 17;
	nValue ^= nValue << 5;
	*pSeed = nValue;
	return nValue;
}

static SIREditorProperty sirEditorStressProperty( uint32_t iNode, uint32_t iProperty, uint64_t nValue ) noexcept
{
	SIREditorProperty property = {};
	property.nNodeId = iNode + 1;
	property.nPropertyId = iProperty + 1;
	property.value.eKind = PropertyUint64;
	property.value.nPayload = nValue;
	return property;
}

static void sirEditorStressCheck( const SIREditorSceneDocument& document, const SIREditorStressModel& model ) noexcept
{
	SIREditorProperty szSnapshot[16] = {};
	uint32_t nActual = 0;
	uint32_t nExpected = 0;
	assert( document.copyPropertySnapshot( szSnapshot, 16, &nActual ) == EditorOk );
	for ( uint32_t iNode = 0; iNode < 4; ++iNode ) {
		for ( uint32_t iProperty = 0; iProperty < 3; ++iProperty ) {
			SIRPropertyValue value = {};
			const sirEditorResult_t eFind = document.findProperty( iNode + 1, iProperty + 1, &value );
			if ( model.bPresent[iNode][iProperty] ) {
				++nExpected;
				assert( eFind == EditorOk );
				assert( value.eKind == PropertyUint64 );
				assert( value.nPayload == model.nValue[iNode][iProperty] );
			} else {
				assert( eFind == EditorNotFound );
			}
		}
	}
	assert( nActual == nExpected );
	for ( uint32_t iSlot = 0; iSlot < nActual; ++iSlot ) {
		const SIREditorProperty& item = szSnapshot[iSlot];
		assert( item.nNodeId >= 1 && item.nNodeId <= 4 );
		assert( item.nPropertyId >= 1 && item.nPropertyId <= 3 );
		assert( model.bPresent[item.nNodeId - 1][item.nPropertyId - 1] );
		assert( item.value.nPayload == model.nValue[item.nNodeId - 1][item.nPropertyId - 1] );
	}
}

int main( void )
{
	SIRObjectTypeDescriptor szTypes[1] = {};
	SIRObjectPropertyDescriptor szDescriptors[3] = {};
	SIRObjectRegistry registry;
	assert( registry.initialize( szTypes, 1, szDescriptors, 3 ) == ObjectOk );
	assert( registry.registerType( { 1, 0, 100 } ) == ObjectOk );
	for ( uint32_t iProperty = 1; iProperty <= 3; ++iProperty ) {
		assert( registry.registerProperty( { iProperty, 1, iProperty + 100, PropertyUint64, {} } ) == ObjectOk );
	}
	assert( registry.seal() == ObjectOk );

	SIREditorNode szNodes[8] = {};
	SIREditorNode szStaging[8] = {};
	SIREditorMutation szPending[8] = {};
	SIREditorDelta szPendingDeltas[8] = {};
	SIREditorDelta szHistoryDeltas[64] = {};
	SIREditorHistoryFrame szFrames[8] = {};
	SIREditorIndexEntry szIndex[16] = {};
	SIREditorProperty szProperties[16] = {};
	SIREditorProperty szPropertyStaging[16] = {};
	SIREditorPropertyMutation szPendingProperties[16] = {};
	SIREditorPropertyDelta szPendingPropertyDeltas[32] = {};
	SIREditorPropertyDelta szHistoryPropertyDeltas[128] = {};
	SIREditorDocumentStorage storage = {};
	storage.pNodes = szNodes;
	storage.pStaging = szStaging;
	storage.pPending = szPending;
	storage.pPendingDeltas = szPendingDeltas;
	storage.pHistoryDeltas = szHistoryDeltas;
	storage.pHistoryFrames = szFrames;
	storage.pIndex = szIndex;
	storage.nNodeCapacity = 8;
	storage.nPendingCapacity = 8;
	storage.nDeltaCapacity = 64;
	storage.nFrameCapacity = 8;
	storage.nIndexCapacity = 16;
	storage.pProperties = szProperties;
	storage.pPropertyStaging = szPropertyStaging;
	storage.pPendingProperties = szPendingProperties;
	storage.pPendingPropertyDeltas = szPendingPropertyDeltas;
	storage.pHistoryPropertyDeltas = szHistoryPropertyDeltas;
	storage.nPropertyCapacity = 16;
	storage.nPendingPropertyCapacity = 16;
	storage.nPropertyDeltaCapacity = 128;

	SIREditorSceneDocument document;
	assert( document.initialize( storage ) == EditorOk );
	assert( document.setPropertyRegistry( &registry ) == EditorOk );
	assert( document.beginEdit( document.getRevision() ) == EditorOk );
	for ( uint64_t nId = 1; nId <= 4; ++nId ) {
		SIREditorNode node = {};
		node.nId = nId;
		node.nTypeId = 1;
		assert( document.queueUpsert( node ) == EditorOk );
	}
	assert( document.commitEdit() == EditorOk );

	SIREditorStressModel model = {};
	uint32_t nSeed = 0x91352fcd;
	for ( uint32_t iTrial = 0; iTrial < 2500; ++iTrial ) {
		const uint32_t iNode = sirEditorStressNext( &nSeed ) % 4;
		const uint32_t iProperty = sirEditorStressNext( &nSeed ) % 3;
		const uint64_t nValue = ( ( uint64_t )sirEditorStressNext( &nSeed ) << 32 ) | sirEditorStressNext( &nSeed );
		const bool bFailure = iTrial % 11 == 0 || iTrial % 13 == 0;
		const bool bRemove = iTrial % 7 == 0 && model.bPresent[iNode][iProperty];
		const SIREditorStressModel previous = model;
		const uint64_t nPreviousRevision = document.getRevision();

		assert( document.beginEdit( nPreviousRevision ) == EditorOk );
		if ( iTrial % 11 == 0 ) {
			SIREditorProperty invalid = sirEditorStressProperty( iNode, iProperty, nValue );
			invalid.value.eKind = PropertyBool;
			assert( document.queueSetProperty( invalid ) == EditorOk );
			assert( document.commitEdit() == EditorInvalidProperty );
		} else if ( iTrial % 13 == 0 ) {
			SIREditorProperty invalid = sirEditorStressProperty( iNode, iProperty, nValue );
			invalid.nNodeId = 999;
			assert( document.queueSetProperty( invalid ) == EditorOk );
			assert( document.commitEdit() == EditorNotFound );
		} else {
			if ( bRemove ) {
				assert( document.queueRemoveProperty( iNode + 1, iProperty + 1 ) == EditorOk );
				model.bPresent[iNode][iProperty] = false;
			} else {
				assert( document.queueSetProperty( sirEditorStressProperty( iNode, iProperty, nValue ) ) == EditorOk );
				model.bPresent[iNode][iProperty] = true;
				model.nValue[iNode][iProperty] = nValue;
			}
			if ( iTrial % 5 == 0 && !bRemove ) {
				const uint64_t nSecondValue = nValue ^ UINT64_C( 0xfedcba9876543210 );
				assert( document.queueSetProperty( sirEditorStressProperty( iNode, iProperty, nSecondValue ) ) == EditorOk );
				model.nValue[iNode][iProperty] = nSecondValue;
			}
			assert( document.commitEdit() == EditorOk );
		}

		if ( bFailure ) {
			assert( document.getRevision() == nPreviousRevision );
			assert( document.cancelEdit() == EditorOk );
			sirEditorStressCheck( document, previous );
		} else {
			sirEditorStressCheck( document, model );
			assert( document.undo() == EditorOk );
			sirEditorStressCheck( document, previous );
			assert( document.redo() == EditorOk );
			sirEditorStressCheck( document, model );
		}
		if ( iTrial % 17 == 0 ) {
			assert( document.beginEdit( document.getRevision() - 1 ) == EditorStaleRevision );
		}
	}
	document.shutdown();
	registry.shutdown();
	return 0;
}
