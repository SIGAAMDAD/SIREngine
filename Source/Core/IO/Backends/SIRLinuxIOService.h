/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_LINUX_IO_SERVICE_H__
#define __SIR_LINUX_IO_SERVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/IO/SIRAsyncIOService.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

struct SIRLinuxIOConfig
{
	void *pRecordStorage;
	uint32_t nRecordCapacity;
	void *pIOUringStorage;
	size_t nIOUringStorageBytes;
	// Optional: pre-created io_uring instance (if nullptr, create internally)
	int nExistingRingFd;
};

class SIRLinuxIOService final : public SIRAsyncIOService
{
public:
	SIRLinuxIOService( void ) noexcept;
	SIRIOResult initialize( const SIRLinuxIOConfig& ) noexcept;
	SIRIOResult submit( const SIRIORequest&, SIRIOHandle * ) noexcept override;
	SIRIOResult submitBatch( const SIRIOBatch&, SIRIOHandle * ) noexcept override;
	SIRIOResult cancel( SIRIOHandle ) noexcept override;
	uint32_t collect( SIRIOCompletion *, uint32_t ) noexcept override;
	SIRIOResult shutdown( void ) noexcept override;

private:
	struct SIRRecord;
	// io_uring structures (opaque to avoid liburing dependency in header)
	struct io_uring;
	struct io_uring_sqe;
	struct io_uring_cqe;

	// io_uring function pointers (resolved dynamically)
	typedef int ( *io_uring_queue_init_t )( unsigned, struct io_uring *, unsigned );
	typedef void ( *io_uring_queue_exit_t )( struct io_uring * );
	typedef struct io_uring_sqe* ( *io_uring_get_sqe_t )( struct io_uring * );
	typedef int ( *io_uring_submit_t )( struct io_uring * );
	typedef int ( *io_uring_submit_and_wait_t )( struct io_uring *, unsigned );
	typedef int ( *io_uring_wait_cqe_t )( struct io_uring *, struct io_uring_cqe ** );
	typedef int ( *io_uring_peek_cqe_t )( struct io_uring *, struct io_uring_cqe ** );
	typedef void ( *io_uring_cqe_seen_t )( struct io_uring *, struct io_uring_cqe * );
	typedef void ( *io_uring_prep_read_t )( struct io_uring_sqe *, int, void *, unsigned, off_t );
	typedef void ( *io_uring_prep_readv_t )( struct io_uring_sqe *, int, const struct iovec *, unsigned, off_t );

	void *m_pLibUringHandle;
	io_uring_queue_init_t m_fnQueueInit;
	io_uring_queue_exit_t m_fnQueueExit;
	io_uring_get_sqe_t m_fnGetSQE;
	io_uring_submit_t m_fnSubmit;
	io_uring_submit_and_wait_t m_fnSubmitAndWait;
	io_uring_wait_cqe_t m_fnWaitCQE;
	io_uring_peek_cqe_t m_fnPeekCQE;
	io_uring_cqe_seen_t m_fnCQESeen;
	io_uring_prep_read_t m_fnPrepRead;
	io_uring_prep_readv_t m_fnPrepReadv;

	struct io_uring *m_pRing;
	SIRRecord *m_pRecords;
	uint32_t m_nCapacity;
	bool m_bOwnsRing;
	bool m_bInitialized;
	SIRMutex m_Mutex;
};

#endif // __SIR_LINUX_IO_SERVICE_H__