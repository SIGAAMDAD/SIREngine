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

#ifndef __SIR_GPU_UPLOAD_SCHEDULER_H__
#define __SIR_GPU_UPLOAD_SCHEDULER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGPUMemoryManager.h"
#include <cstdint>
#include <vector>

// Creates a common transaction ticket even for APIs whose upload command has
// no native staging ticket (GL SubData, D3d10/11 UpdateSubresource, D3d8/9
// Lock/Unlock). This is a recording/retirement layer, NOT a command queue.
// One scheduler owns one native arena and is called from its command owner.
class SIRGPUUploadScheduler
{
public:
	explicit SIRGPUUploadScheduler( SIRGPUMemoryManager& backend )
		: m_backend( backend )
	{
	}

	SIRGPUMemoryResult SIRRecord( SIRMemoryRange destination, const void *data, SIRGPUTransferTicket& transaction )
	{
		transaction = {};
		SIRGPUTransferTicket native{};
		const SIRGPUMemoryResult result = m_backend.UploadRange( destination, data, &native );
		if ( result != SIRGPUMemoryResult::Ok && result != SIRGPUMemoryResult::Queued ) {
			return result;
		}
		if ( result == SIRGPUMemoryResult::Queued && native.value == 0 ) {
			return SIRGPUMemoryResult::InvalidState;
		}

		// Native staging tickets and logical upload tickets have different
		// namespaces. The latter exist regardless of API implementation.
		++m_nextTransaction;
		if ( m_nextTransaction == 0 ) {
			++m_nextTransaction;
		}

		m_records.push_back( { m_nextTransaction, native, {}, false } );
		transaction.value = m_nextTransaction;

		return SIRGPUMemoryResult::Queued;
	}

	SIRGPUMemoryResult MarkSubmitted( SIRGPUTransferTicket transaction, SIRGPUFencePoint completion )
	{
		if ( completion.value == 0 || static_cast<uint32_t>( completion.queue ) >= 3 ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		for ( SIRSubmissionRecord& record : m_records ) {
			if ( record.id != transaction.value || record.submitted ) {
				continue;
			}
			if ( record.nativeTicket.value != 0 ) {
				const SIRGPUMemoryResult result = m_backend.MarkUploadSubmitted( record.nativeTicket, completion );
				if ( result != SIRGPUMemoryResult::Ok ) {
					return result;
				}
			}
			record.completion = completion;
			record.submitted = true;
			return SIRGPUMemoryResult::Ok;
		}
		return SIRGPUMemoryResult::InvalidState;
	}

	bool IsComplete( SIRGPUTransferTicket transaction, const SIRGPUQueueProgress& completed ) const
	{
		for ( const SIRSubmissionRecord& record : m_records ) {
			if ( record.id == transaction.value ) {
				return record.submitted && completed.Reached( record.completion );
			}
		}
		return false;
	}

	uint32_t Collect( const SIRGPUQueueProgress& completed )
	{
		m_backend.CollectUploads( completed );
		uint32_t count = 0;
		for ( size_t i = 0; i < m_records.size(); ) {
			if ( !m_records[i].submitted || !completed.Reached( m_records[i].completion ) ) {
				++i;
				continue;
			}
			m_records.erase( m_records.begin() + static_cast<std::ptrdiff_t>( i ) );
			++count;
		}
		return count;
	}

	size_t PendingCount() const
	{
		return m_records.size();
	}

private:
	struct SIRSubmissionRecord
	{
		uint64_t id;
		SIRGPUTransferTicket nativeTicket;
		SIRGPUFencePoint completion;
		bool submitted;
	};

	SIRGPUMemoryManager& m_backend;
	uint64_t m_nextTransaction = 0;
	std::vector<SIRSubmissionRecord> m_records;
};

#endif // __SIR_GPU_UPLOAD_SCHEDULER_H__
