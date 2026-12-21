/* MPL-2.0; see repository LICENSE. */
#ifndef __SIR_EDITOR_DOCUMENTMANAGER_H__
#define __SIR_EDITOR_DOCUMENTMANAGER_H__
#include <Core/SIRPCH.h>
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/VFS/SIRVFSPath.h>
#include "SIREditorPersistenceTypes.h"

struct SIREditorDocumentKey
{
	uint64_t nProjectEpoch;
	uint64_t nDocumentId;
};

struct SIREditorDocumentRecord
{
	SIREditorDocumentKey Key{};
	SIRVFSPath Path{};
	uint64_t nRevision{};
	uint64_t nSavedRevision{};
	bool bOpen{};
};

typedef SIREditorPersistenceResult ( *SIREditorDocumentOpenFn )( void *, const SIRVFSPath&, uint64_t, uint64_t *, uint64_t * ) noexcept;
// The provider owns real scene loading/serialization and reports the exact
// revision it opened or saved. A missing callback remains Unsupported.
typedef SIREditorPersistenceResult ( *SIREditorDocumentSaveFn )( void *, SIREditorDocumentKey, uint64_t, uint64_t * ) noexcept;
typedef SIREditorPersistenceResult ( *SIREditorDocumentCloseFn )( void *, SIREditorDocumentKey, bool ) noexcept;

struct SIREditorDocumentManagerDesc
{
	SIREditorDocumentRecord *pRecords{};
	uint32_t nCapacity{};
	uint64_t nProjectEpoch{};
	void *pProvider{};
	SIREditorDocumentOpenFn pfnOpen{};
	SIREditorDocumentSaveFn pfnSave{};
	SIREditorDocumentCloseFn pfnClose{};
};

class SIREditorDocumentManager final
{
public:
	SIREditorDocumentManager( void ) noexcept;
	SIREditorDocumentManager( const SIREditorDocumentManager& ) = delete;
	SIREditorDocumentManager& operator=( const SIREditorDocumentManager& ) = delete;
	SIREditorPersistenceResult initialize( const SIREditorDocumentManagerDesc& ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorPersistenceResult open( const SIRVFSPath&, SIREditorDocumentKey * ) noexcept;
	SIREditorPersistenceResult updateRevision( SIREditorDocumentKey, uint64_t ) noexcept;
	SIREditorPersistenceResult save( SIREditorDocumentKey, uint64_t ) noexcept;
	SIREditorPersistenceResult close( SIREditorDocumentKey, bool bDiscardDirty ) noexcept;
	const SIREditorDocumentRecord *find( SIREditorDocumentKey ) const noexcept;
	SIREditorPersistenceResult getOpenAt( uint32_t nIndex, SIREditorDocumentRecord *pOutRecord ) const noexcept;

	uint32_t getOpenCount( void ) const noexcept
	{
		return m_nCount;
	}

	bool hasOpenProvider( void ) const noexcept
	{
		return m_bInitialized && m_pfnOpen != nullptr;
	}

	bool hasSaveProvider( void ) const noexcept
	{
		return m_bInitialized && m_pfnSave != nullptr;
	}

	bool hasCloseProvider( void ) const noexcept
	{
		return m_bInitialized && m_pfnClose != nullptr;
	}

private:
	SIREditorDocumentRecord *m_pRecords;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	uint64_t m_nProjectEpoch;
	void *m_pProvider;
	SIREditorDocumentOpenFn m_pfnOpen;
	SIREditorDocumentSaveFn m_pfnSave;
	SIREditorDocumentCloseFn m_pfnClose;
	bool m_bInitialized;
};
#endif
