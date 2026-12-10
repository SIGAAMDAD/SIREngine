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

#ifndef __SIRRENDER_GLOBAL_BUFFER_H__
#define __SIRRENDER_GLOBAL_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include <Core/Containers/Sequences/SIRVector.h>

class SIRRenderGlobalBuffer : public SIRRenderResource
{
public:
	uint64_t getMinimumAlignment( void ) const noexcept
	{
		return m_nMinimumAlignment;
	}

	uint64_t getSize( void ) const noexcept
	{
		return m_nSize;
	}

	// Reports currently reusable bytes, excluding all ranges still in flight.
	uint64_t getFreeSize( void ) const noexcept
	{
		return m_nSize - m_nUsed;
	}

	SIRRenderBufferMemoryInfo getMemoryInfo( void ) const noexcept
	{
		return m_MemoryInfo;
	}

	virtual SIRRenderResult createBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderStorageBuffer>& pOut ) noexcept = 0;
	virtual SIRRenderResult collectCompleted( void ) noexcept = 0;

protected:
	// Private allocator receipt, not a graph resource handle. Rejects stale range retirement after reuse.
	struct RangeReservation
	{
		SIRRenderBufferRange range;
		uint64_t nSerial;
		const SIRRenderGlobalBuffer *pOwner;
	};

	SIRRenderGlobalBuffer(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderGlobalBufferDesc& rDesc,
		const SIRRenderBufferMemoryInfo& rMemoryInfo
	) noexcept;
	// Reservations remain occupied until the backend proves GPU retirement. No CPU timestamp is accepted as completion.
	SIRRenderResult reserveRange( uint64_t nSize, uint64_t nAlignment, RangeReservation& rReservation ) noexcept;
	SIRRenderResult retireRange( const RangeReservation& rReservation ) noexcept;
	SIRRenderResult releaseRetiredRange( const RangeReservation& rReservation ) noexcept;
	SIRRenderResult cancelReservation( const RangeReservation& rReservation ) noexcept;

private:
	struct RangeRecord
	{
		SIRRenderBufferRange range;
		uint64_t nSerial;
		bool bRetired;
	};

	uint32_t lowerBoundRange( uint64_t nOffset ) const noexcept;
	uint32_t lowerBoundFreeRange( uint64_t nOffset ) const noexcept;
	uint32_t findRange( const RangeReservation& rReservation ) const noexcept;
	SIRRenderResult insertFreeRange( const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult removeRange( const RangeReservation& rReservation, bool bRetired ) noexcept;
	const uint64_t m_nSize;
	const uint64_t m_nMinimumAlignment;
	const SIRRenderBufferMemoryInfo m_MemoryInfo;
	SIRVector<RangeRecord> m_Ranges;
	SIRVector<SIRRenderBufferRange> m_FreeRanges;
	uint64_t m_nUsed{};
	uint64_t m_nNextSerial{ 1 };
};

#endif // __SIRRENDER_GLOBAL_BUFFER_H__
