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

#ifndef __SIR_VECTORAPPENDWRITER_H__
#define __SIR_VECTORAPPENDWRITER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on



#include <Core/Base/SIRAssertCore.h>

#include <Core/Containers/Sequences/SIRVector.h>
#include <utility>
#include <Core/Containers/Detail/SIRAppendOps.h>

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
	SIRVectorAppendWriter( SIRVectorAppendWriter&& ) = delete;
	SIRVectorAppendWriter& operator=( SIRVectorAppendWriter&& ) = delete;

	bool try_begin_append( uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value,
			"Append borrowing requires nonthrowing destruction" );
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
	bool try_emplace_next( Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args&&...>::value,
			"try_emplace_next: requires nonthrowing element operations" );
		return SIRAppendOps::emplace( m_State, std::forward<Args>( args )... );
	}

	// Fast construction within an already validated tryBeginAppend reservation.
	// The caller must construct exactly the reserved count before commit; a
	// throwing constructor leaves the count unchanged for automatic rollback.
	template <typename... Args>
	T& emplace_next_reserved( Args&&...args )
	{
		SIR_ASSERT( ( m_State.bActive && m_State.pEnd != m_State.pLimit ) && "SIRVectorAppendWriter::emplace_next_reserved: m_State.bActive && m_State.pEnd != m_State.pLimit" );
		return SIRAppendOps::emplace_reserved( m_State, std::forward<Args>( args )... );
	}

	// Append a contiguous, nonaliasing range inside a validated reservation.
	void append_range_reserved( const T *pSource, uint32_t nCount )
	{
		SIR_ASSERT(
			( m_State.bActive && ( nCount == 0 || ( m_State.pEnd != m_State.pLimit && nCount <= static_cast<uint32_t>( m_State.pLimit - m_State.pEnd ) ) ) ) &&
			"SIRVectorAppendWriter::append_range_reserved: contract precondition failed" );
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
