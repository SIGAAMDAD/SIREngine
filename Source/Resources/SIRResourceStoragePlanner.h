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

#ifndef __SIR_RESOURCE_STORAGE_PLANNER_H__
#define __SIR_RESOURCE_STORAGE_PLANNER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>

enum class SIRResourceStoragePolicy : uint8_t
{
	FixedRing,
	PageCopyOnWrite,
	DeltaRecords
};

// Initialization-time sizing, not a runtime conversion between typed views.
// The dirty-page budget is the maximum number of ADDITIONAL physical pages
// across ALL simultaneously live snapshots, including an in-flight writer.
// UINT32_MAX means no sparsity guarantee; reserve the full worst case.
struct SIRResourceStorageProfile
{
	uint64_t m_payloadBytes = 0;
	uint32_t m_versions = 0;
	uint32_t m_pageBytes = 4096;
	uint32_t m_additionalLivePages = UINT32_MAX;
	uint32_t m_recordBytes = 0;
	uint32_t m_recordCount = 0;
	uint32_t m_maxChanges = 0;
	bool m_wholeOverwrite = false;
};

struct SIRResourceStoragePlan
{
	SIRResourceStoragePolicy m_policy = SIRResourceStoragePolicy::FixedRing;
	uint32_t m_virtualPages = 0;
	uint32_t m_physicalPages = 0;
	uint64_t m_reservedPayloadBytes = 0;
	uint64_t m_copyBytesPerPage = 0;
};

// Selects a bounded backing policy from a resource storage profile.
// Computes capacity requirements without allocating backing memory.
class SIRResourceStoragePlanner
{
public:
	// Payload reservations only: caller also budgets the selected pool's
	// metadata, alignment and typed view objects during initialization.
	static bool select( const SIRResourceStorageProfile& rProfile, SIRResourceStoragePlan& rPlan ) noexcept
	{
		if ( !rProfile.m_payloadBytes || !rProfile.m_versions || rProfile.m_versions == UINT32_MAX ) {
			return false;
		}
		if ( rProfile.m_payloadBytes > UINT64_MAX / rProfile.m_versions ) {
			return false;
		}
		const uint64_t nFixedBytes = rProfile.m_payloadBytes * rProfile.m_versions;
		SIRResourceStoragePlan plan{};
		plan.m_reservedPayloadBytes = nFixedBytes;
		if ( rProfile.m_wholeOverwrite && !rProfile.m_maxChanges ) {
			rPlan = plan;
			return true;
		}
		const uint32_t nPageBytes = rProfile.m_pageBytes;
		if ( nPageBytes < 64 || ( nPageBytes & ( nPageBytes - 1 ) ) ) {
			return false;
		}
		uint64_t nPages = 1 + ( rProfile.m_payloadBytes - 1 ) / nPageBytes;
		if ( rProfile.m_maxChanges ) {
			if ( !rProfile.m_recordBytes || !rProfile.m_recordCount || rProfile.m_maxChanges > rProfile.m_recordCount ) {
				return false;
			}
			if ( rProfile.m_recordBytes >= nPageBytes ) {
				return false;
			}
			// Delta pages also need a presence byte per record. Round by records per page,
			// not raw payload bytes, to match the layout used by SIRResourceDeltaPool.
			const uint32_t nRecordsPerPage = nPageBytes / ( rProfile.m_recordBytes + 1 );
			nPages = 1 + ( rProfile.m_recordCount - 1 ) / nRecordsPerPage;
		}
		if ( nPages >= UINT32_MAX ) {
			if ( rProfile.m_maxChanges ) {
				return false;
			}
			rPlan = plan;
			return true;
		}
		// The bound covers additional physical pages across every retained version, not
		// just the number of pages dirtied by one update. Without that guarantee reserve
		// a full page-rounded ring. The fixed policy remains preferable when page rounding
		// would consume more payload storage and no explicit delta tracking is required.
		const uint64_t nFullPages = nPages * rProfile.m_versions;
		uint64_t nPhysicalPages = nFullPages;
		if ( rProfile.m_additionalLivePages != UINT32_MAX ) {
			const uint64_t nBound = nPages + rProfile.m_additionalLivePages;
			nPhysicalPages = nBound < nFullPages ? nBound : nFullPages;
		}
		if ( nPhysicalPages >= UINT32_MAX ) {
			if ( rProfile.m_maxChanges ) {
				return false;
			}
			rPlan = plan;
			return true;
		}
		const uint64_t nPageReservation = nPhysicalPages * nPageBytes;
		if ( rProfile.m_maxChanges || nPageReservation < nFixedBytes ) {
			plan.m_policy = rProfile.m_maxChanges ? SIRResourceStoragePolicy::DeltaRecords : SIRResourceStoragePolicy::PageCopyOnWrite;
			plan.m_virtualPages = static_cast<uint32_t>( nPages );
			plan.m_physicalPages = static_cast<uint32_t>( nPhysicalPages );
			plan.m_reservedPayloadBytes = nPageReservation;
			plan.m_copyBytesPerPage = nPageBytes;
		}
		rPlan = plan;
		return true;
	}
};

#endif // __SIR_RESOURCE_STORAGE_PLANNER_H__
