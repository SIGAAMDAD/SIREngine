/* MPL-2.0; see repository LICENSE. */
#ifndef SIR_EDITOR_PROPERTY_EDITOR_FIXTURE_H
#define SIR_EDITOR_PROPERTY_EDITOR_FIXTURE_H
#include "SIREditorPropertyEditorModel.h"

struct SIREditorFixturePropertyObject
{
	uint64_t nStableId{};
	SIREditorPropertyField *pFields{};
	uint32_t nCount{};
};

// Caller owns the fields for the fixture lifetime. Object identities, field locations,
// schema and counts stay fixed. Changes to field values go through the history callback.
class SIREditorPropertyEditorFixture final
{
public:
	static constexpr uint32_t MaxObjects = 64;
	SIREditorPersistenceResult initialize(
		SIREditorDocumentKey document,
		uint64_t revision,
		const SIREditorFixturePropertyObject *objects,
		uint32_t count
	) noexcept;
	SIREditorPropertyView view() const noexcept;
	static SIREditorPersistenceResult applyHistory(
		void *context,
		SIREditorDocumentKey document,
		SIREditorHistoryOperation operation,
		uint64_t expectedRevision,
		const uint8_t *bytes,
		uint32_t length,
		uint64_t *pNewRevision
	) noexcept;

private:
	SIREditorPropertyObject m_Objects[MaxObjects]{};
	SIREditorPropertyField *m_pFields[MaxObjects]{};
	uint32_t m_nCount{};
	SIREditorDocumentKey m_Document{};
	uint64_t m_nRevision{};
};
#endif
