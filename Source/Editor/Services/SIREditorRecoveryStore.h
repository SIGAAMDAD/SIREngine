/* MPL-2.0; see repository LICENSE. */
#ifndef __SIR_EDITOR_RECOVERYSTORE_H__
#define __SIR_EDITOR_RECOVERYSTORE_H__
#include <Core/SIRPCH.h>
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/VFS/SIRVirtualFileSystem.h>
#include "SIREditorDocumentManager.h"

struct SIREditorRecoveryPath
{
	SIRVFSPath Path{};
	uint64_t nSizeBytes{};
	uint64_t nModifiedNanoseconds{};
};

// The caller supplies serialized document bytes; this store only envelopes
// and persists them through VFS and never replaces the source document.
struct SIREditorRecoveryStoreDesc
{
	SIRVirtualFileSystem *pVFS{};
	uint8_t *pIoBuffer{};
	uint32_t nIoCapacity{};
};

class SIREditorRecoveryStore final
{
public:
	SIREditorRecoveryStore( void ) noexcept;
	SIREditorRecoveryStore( const SIREditorRecoveryStore& ) = delete;
	SIREditorRecoveryStore& operator=( const SIREditorRecoveryStore& ) = delete;
	SIREditorPersistenceResult initialize( const SIREditorRecoveryStoreDesc& ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorPersistenceResult write( const SIRVFSPath&, const SIRVFSPath&, SIREditorDocumentKey, uint64_t, const uint8_t *, uint32_t ) noexcept;
	SIREditorPersistenceResult read( const SIRVFSPath&, SIREditorDocumentKey, uint64_t *, uint8_t *, uint32_t, uint32_t * ) noexcept;
	SIREditorPersistenceResult enumerate( const SIRVFSPath&, SIREditorRecoveryPath *, uint32_t, uint32_t * ) noexcept;
	SIREditorPersistenceResult discard( const SIRVFSPath& ) noexcept;

private:
	static bool visit( SIRStringView, const SIRVFSFileInfo *, void * ) noexcept;
	SIRVirtualFileSystem *m_pVFS;
	uint8_t *m_pIoBuffer;
	uint32_t m_nIoCapacity;
	bool m_bInitialized;
};
#endif
