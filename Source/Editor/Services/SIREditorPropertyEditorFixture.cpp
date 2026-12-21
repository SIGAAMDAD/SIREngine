/* MPL-2.0; see repository LICENSE. */
#include "SIREditorPropertyEditorFixture.h"
#include "SIREditorPropertyEditorDetail.h"
#include <functional>

using namespace SIREditorPropertyDetail;

Result SIREditorPropertyEditorFixture::initialize(
	SIREditorDocumentKey document,
	uint64_t revision,
	const SIREditorFixturePropertyObject *objects,
	uint32_t count
) noexcept
{
	if ( m_Document.nDocumentId != 0 ) {
		return Result::InvalidState;
	}
	if ( document.nProjectEpoch == 0 || document.nDocumentId == 0 || ( count && objects == nullptr ) ) {
		return Result::InvalidArgument;
	}
	if ( count > MaxObjects ) {
		return Result::CapacityExceeded;
	}
	for ( uint32_t i = 0; i < count; ++i ) {
		const SIREditorFixturePropertyObject& obj = objects[i];
		if ( obj.nStableId == 0 ) {
			return Result::InvalidArgument;
		}
		const Result valid = validateObject( { obj.nStableId, obj.pFields, obj.nCount } );
		if ( valid != Result::Ok ) {
			return valid;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( objects[j].nStableId == obj.nStableId ) {
				return Result::Duplicate;
			}
			// Compare half-open ranges with a total pointer order, including unrelated arrays.
			const std::less<const SIREditorPropertyField *> precedes{};
			if ( obj.nCount && objects[j].nCount && precedes( obj.pFields, objects[j].pFields + objects[j].nCount ) &&
				 precedes( objects[j].pFields, obj.pFields + obj.nCount ) ) {
				return Result::Duplicate;
			}
		}
	}
	for ( uint32_t i = 0; i < count; ++i ) {
		m_Objects[i] = { objects[i].nStableId, objects[i].pFields, objects[i].nCount };
		m_pFields[i] = objects[i].pFields;
	}
	m_nCount = count;
	m_nRevision = revision;
	m_Document = document;
	return Result::Ok;
}

SIREditorPropertyView SIREditorPropertyEditorFixture::view() const noexcept
{
	if ( m_Document.nDocumentId == 0 ) {
		return {};
	}
	return { m_Document, m_nRevision, SIREditorPropertyProvider::Fixture, m_Objects, m_nCount };
}

Result SIREditorPropertyEditorFixture::applyHistory(
	void *context,
	SIREditorDocumentKey document,
	SIREditorHistoryOperation op,
	uint64_t revision,
	const uint8_t *bytes,
	uint32_t length,
	uint64_t *outRevision
) noexcept
{
	if ( context == nullptr || outRevision == nullptr || bytes == nullptr || !length || length % sizeof( SIREditorPropertyChange ) ||
		 op > SIREditorHistoryOperation::Redo ) {
		return Result::InvalidArgument;
	}
	SIREditorPropertyEditorFixture& fixture = *static_cast<SIREditorPropertyEditorFixture *>( context );
	if ( !fixture.m_Document.nDocumentId ) {
		return Result::InvalidState;
	}
	if ( document.nProjectEpoch != fixture.m_Document.nProjectEpoch ) {
		return Result::ForeignProject;
	}
	if ( document.nDocumentId != fixture.m_Document.nDocumentId ) {
		return Result::NotFound;
	}
	if ( revision != fixture.m_nRevision || ( op == SIREditorHistoryOperation::Undo && revision == 0 ) ) {
		return Result::Conflict;
	}
	if ( op != SIREditorHistoryOperation::Undo && revision == UINT64_MAX ) {
		return Result::CapacityExceeded;
	}
	const uint32_t count = length / sizeof( SIREditorPropertyChange );
	if ( count > SIREditorPropertyEditorModel::MaxCells ) {
		return Result::CapacityExceeded;
	}
	SIREditorPropertyField *targets[SIREditorPropertyEditorModel::MaxCells]{};
	SIREditorPropertyData values[SIREditorPropertyEditorModel::MaxCells]{};
	for ( uint32_t i = 0; i < count; ++i ) {
		SIREditorPropertyChange change{};
		std::memcpy( &change, bytes + i * sizeof( change ), sizeof( change ) );
		if ( !validData( change.Before, change.Key ) || !validData( change.After, change.Key ) ) {
			return Result::InvalidArgument;
		}
		for ( uint32_t o = 0; o < fixture.m_nCount; ++o ) {
			const SIREditorPropertyObject& obj = fixture.m_Objects[o];
			if ( obj.nStableId != change.nObject ) {
				continue;
			}
			const SIREditorPropertyField *field = findField( obj, change.Key );
			if ( field ) {
				targets[i] = &fixture.m_pFields[o][field - obj.pFields];
			}
			break;
		}
		if ( targets[i] == nullptr ) {
			return Result::NotFound;
		}
		if ( !targets[i]->bWritable ) {
			return Result::Forbidden;
		}
		if ( !sameData( targets[i]->Value, change.Before, change.Key ) ) {
			return Result::Conflict;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( targets[j] == targets[i] ) {
				return Result::Duplicate;
			}
		}
		values[i] = change.After;
	}
	for ( uint32_t i = 0; i < count; ++i ) {
		targets[i]->Value = values[i];
	}
	fixture.m_nRevision = op == SIREditorHistoryOperation::Undo ? revision - 1 : revision + 1;
	*outRevision = fixture.m_nRevision;
	return Result::Ok;
}
