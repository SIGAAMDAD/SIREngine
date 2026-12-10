// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_VECTORAPPENDWRITER_H__
#define __SIR_VECTORAPPENDWRITER_H__

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Containers/Sequences/SIRVector.h>
#include <utility>

// Exclusive structural borrow: owner must outlive the writer. Checked owner
// mutations return BUSY until commit or rollback; clear/move/swap fail fast.
template <typename T, SIRContainerGrowthPolicy GrowthPolicy>
class SIRVectorAppendWriter
{
public:
	explicit SIRVectorAppendWriter( SIRVector<T, GrowthPolicy>& rVector ) noexcept
		: m_pVector( &rVector )
	{
	}

	~SIRVectorAppendWriter() noexcept
	{
		rollback();
	}

	SIRVectorAppendWriter( const SIRVectorAppendWriter& ) = delete;
	SIRVectorAppendWriter& operator=( const SIRVectorAppendWriter& ) = delete;

	bool try_begin_append( uint32_t nCount )
	{
		if ( m_pVector->is_append_borrowed() || m_State.bActive ) {
			return false;
		}
		if ( nCount == 0 || ( m_pVector->m_pEnd != nullptr && nCount <= static_cast<uint32_t>( m_pVector->m_pLimit - m_pVector->m_pEnd ) ) ) {
			SIRAppendOps::begin( m_State, m_pVector->m_pEnd, nCount );
			m_pVector->set_append_borrowed( true );
			return true;
		}
		const bool eResult = SIRAppendOps::try_begin_borrow<true, GrowthPolicy>( m_State, *m_pVector, m_pVector->m_pEnd, nCount );
		if ( eResult ) {
			m_pVector->set_append_borrowed( true );
		}
		return eResult;
	}

	template <typename... Args>
	bool try_emplace_next( Args&&...args )
	{
		return SIRAppendOps::emplace( m_State, std::forward<Args>( args )... );
	}

	// Fast construction within an already validated tryBeginAppend reservation.
	// The caller must construct exactly the reserved count before commit; a
	// throwing constructor leaves the count unchanged for automatic rollback.
	template <typename... Args>
	T& emplace_next_reserved( Args&&...args )
	{
		SIR_ASSERT( m_State.bActive && m_State.pEnd != m_State.pLimit );
		return SIRAppendOps::emplace_reserved( m_State, std::forward<Args>( args )... );
	}

	// Append a contiguous, nonaliasing range inside a validated reservation.
	void append_range_reserved( const T *pSource, uint32_t nCount )
	{
		SIR_ASSERT(
			m_State.bActive && ( nCount == 0 || ( m_State.pEnd != m_State.pLimit && nCount <= static_cast<uint32_t>( m_State.pLimit - m_State.pEnd ) ) )
		);
		SIRAppendOps::append_range_reserved( m_State, pSource, nCount );
	}

	bool commit( void ) noexcept
	{
		const bool eResult = SIRAppendOps::commit( m_State, m_pVector->m_pEnd );
		if ( eResult ) {
			m_pVector->set_append_borrowed( false );
		}
		return eResult;
	}

	void rollback( void ) noexcept
	{
		if ( m_State.bActive ) {
			SIRAppendOps::rollback( m_State );
			m_pVector->set_append_borrowed( false );
		}
	}

private:
	SIRVector<T, GrowthPolicy> *m_pVector = nullptr;
	SIRAppendState<T> m_State;
};

#endif // __SIR_VECTORAPPENDWRITER_H__
