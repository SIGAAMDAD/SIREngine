/* MPL-2.0; see repository LICENSE. */
#ifndef __SIR_EDITOR_HISTORY_SERVICE_H__
#define __SIR_EDITOR_HISTORY_SERVICE_H__
#include <Core/SIRPCH.h>
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include "SIREditorDocumentManager.h"

enum class SIREditorHistoryOperation : uint32_t
{
	Apply = 0,
	Undo,
	Redo
};
// Provider applies an operation atomically against the expected revision and
// returns the revision produced by that operation. It owns scene semantics.
typedef SIREditorPersistenceResult ( *SIREditorHistoryApplyFn )(
	void *,
	SIREditorDocumentKey,
	SIREditorHistoryOperation,
	uint64_t,
	const uint8_t *,
	uint32_t,
	uint64_t *
) noexcept;

struct SIREditorHistoryEntry
{
	SIREditorDocumentKey Document{};
	uint64_t nSequence{};
	uint64_t nRevisionBefore{};
	uint64_t nRevisionAfter{};
	uint8_t *pForward{};
	uint8_t *pInverse{};
	uint32_t nPayloadCapacity{};
	uint32_t nForwardBytes{};
	uint32_t nInverseBytes{};
	bool bOccupied{};
	bool bApplied{};
};

struct SIREditorHistoryDesc
{
	SIREditorHistoryEntry *pEntries{};
	uint32_t nCapacity{};
	uint64_t nProjectEpoch{};
	void *pProvider{};
	SIREditorHistoryApplyFn pfnApply{};
};

class SIREditorHistory final
{
public:
	SIREditorHistory( void ) noexcept;
	SIREditorHistory( const SIREditorHistory& ) = delete;
	SIREditorHistory& operator=( const SIREditorHistory& ) = delete;
	SIREditorPersistenceResult initialize( const SIREditorHistoryDesc& ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorPersistenceResult commit( SIREditorDocumentKey, uint64_t, uint64_t, const uint8_t *, uint32_t, const uint8_t *, uint32_t ) noexcept;
	SIREditorPersistenceResult undo( SIREditorDocumentKey, uint64_t, uint64_t * ) noexcept;
	SIREditorPersistenceResult redo( SIREditorDocumentKey, uint64_t, uint64_t * ) noexcept;
	uint32_t getEntryCount( SIREditorDocumentKey ) const noexcept;

private:
	int32_t findUndo( SIREditorDocumentKey ) const noexcept;
	int32_t findRedo( SIREditorDocumentKey ) const noexcept;
	SIREditorHistoryEntry *m_pEntries;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	uint64_t m_nProjectEpoch;
	uint64_t m_nNextSequence;
	void *m_pProvider;
	SIREditorHistoryApplyFn m_pfnApply;
	bool m_bInitialized;
};
#endif
