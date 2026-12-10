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

#ifndef __SIR_JOB_IO_SERVICE_H__
#define __SIR_JOB_IO_SERVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/IO/SIRAsyncIOService.h>
#include <Core/Jobs/SIRTaskScheduler.h>

struct SIRJobIOConfig
{
	SIRTaskScheduler *pScheduler;
	void *pRecordStorage;
	uint32_t nRecordCapacity;
};

class SIRJobIOService final : public SIRAsyncIOService
{
public:
	SIRJobIOService( void ) noexcept;
	SIRIOResult initialize( const SIRJobIOConfig& ) noexcept;
	SIRIOResult submit( const SIRIORequest&, SIRIOHandle * ) noexcept override;
	SIRIOResult submitBatch( const SIRIOBatch&, SIRIOHandle * ) noexcept override;
	SIRIOResult cancel( SIRIOHandle ) noexcept override;
	uint32_t collect( SIRIOCompletion *, uint32_t ) noexcept override;
	SIRIOResult shutdown( void ) noexcept override;

private:
	struct SIRRecord;
	static SIRTaskResult run( void *, SIRTaskHandle ) noexcept;
	SIRTaskScheduler *m_pScheduler;
	SIRRecord *m_pRecords;
	uint32_t m_nCapacity;
	bool m_bInitialized;
	SIRMutex m_Mutex;
};

#endif // __SIR_JOB_IO_SERVICE_H__
