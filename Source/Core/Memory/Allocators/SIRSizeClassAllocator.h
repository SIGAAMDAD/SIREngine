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

#ifndef __SIR_SIZECLASSALLOCATOR_H__
#define __SIR_SIZECLASSALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Allocators/SIRFixedSlotStorage.h>
#include <Core/Memory/Allocators/SIRPoolAllocator.h>
#include <cstdint>
#if defined( _MSC_VER ) && defined( _M_X64 )
#include <intrin.h>
#endif

class SIRMemorySegment;

// Concrete pool composite. The legacy eight power-of-two classes remain the
// default. initFine enables 32 denser classes using 32 exclusive segments.
// SIRPool controllers use recyclable manager metadata.
// The caller supplies the requested byte size on free; no object headers.
class SIRSizeClassAllocator
{
public:
	static constexpr uint32_t SIR_SIZE_CLASS_COUNT = SIRFixedSlotStorage::COARSE_CLASS_COUNT;
	static constexpr uint32_t SIR_FINE_SIZE_CLASS_COUNT = SIRFixedSlotStorage::FINE_CLASS_COUNT;

	SIRSizeClassAllocator( void );
	SIRSizeClassAllocator( const SIRSizeClassAllocator& ) = delete;
	SIRSizeClassAllocator& operator=( const SIRSizeClassAllocator& ) = delete;

	bool init( SIRMemorySegment *const *ppSegments );
	bool initFine( SIRMemorySegment *const *ppSegments );

	void *alloc( uint32_t nBytes )
	{
		const uint32_t nClass = m_bFineGrained ? getFineClassIndex( nBytes ) : getClassIndex( nBytes );
		return nClass < m_nInitialized ? m_pPools[nClass].alloc() : nullptr;
	}

	bool free( void *pMemory, uint32_t nBytes )
	{
		const uint32_t nClass = m_bFineGrained ? getFineClassIndex( nBytes ) : getClassIndex( nBytes );
		return nClass < m_nInitialized && m_pPools[nClass].free( pMemory );
	}

	uint32_t allocMany( uint32_t nBytes, void **ppOutput, uint32_t nCount )
	{
		const uint32_t nClass = m_bFineGrained ? getFineClassIndex( nBytes ) : getClassIndex( nBytes );
		return nClass < m_nInitialized ? m_pPools[nClass].allocMany( ppOutput, nCount ) : 0;
	}

	uint32_t freeMany( uint32_t nBytes, void *const *ppMemory, uint32_t nCount )
	{
		const uint32_t nClass = m_bFineGrained ? getFineClassIndex( nBytes ) : getClassIndex( nBytes );
		return nClass < m_nInitialized ? m_pPools[nClass].freeMany( ppMemory, nCount ) : 0;
	}

	template <uint32_t nBytes>
	SIRBoundSizeClass<SIRPoolAllocator, nBytes, false> bindClass( void ) noexcept
	{
		const uint32_t nClass = m_bFineGrained ? getFineClassIndex( nBytes ) : getClassIndex( nBytes );
		return { nClass < m_nInitialized ? m_pPools + nClass : nullptr, nullptr };
	}

	bool precommitClass( uint32_t nClass, uint32_t nSlots );
	bool shutdown( void );

	static uint32_t getClassIndex( uint32_t nBytes )
	{
		return SIRFixedSlotStorage::coarseClass( nBytes );
	}

	static uint32_t getClassBytes( uint32_t nClass )
	{
		return SIRFixedSlotStorage::coarseBytes( nClass );
	}

	static uint32_t getFineClassIndex( uint32_t nBytes )
	{
		return SIRFixedSlotStorage::fineClass( nBytes );
	}

	static uint32_t getFineClassBytes( uint32_t nClass )
	{
		return SIRFixedSlotStorage::fineBytes( nClass );
	}

	uint32_t getActiveClassCount( void ) const;

private:
	friend class SIRAllocationRouter;
	bool initInternal( SIRMemorySegment *const *ppSegments, uint32_t nClassCount, bool bFineGrained );

	SIRPoolAllocator *m_pPools;
	SIRMemorySegment *m_pControllerSegment;
	uint32_t m_nInitialized;
	uint32_t m_nClassCount;
	bool m_bFineGrained;
};

#endif // __SIR_SIZECLASSALLOCATOR_H__
