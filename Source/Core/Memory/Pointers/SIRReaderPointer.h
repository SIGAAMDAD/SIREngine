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

#ifndef __SIR_READERPOINTER_H__
#define __SIR_READERPOINTER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <utility>

// Shared move-only ownership of an acquired reader record. Release remains
// specific to the publication protocol (hazard address or reader epoch).
template <typename T, typename Record, typename Policy>
class SIRReaderPointer
{
public:
	using element_type = T;
	using pointer = T *;
	SIRReaderPointer( const SIRReaderPointer& ) = delete;
	SIRReaderPointer& operator=( const SIRReaderPointer& ) = delete;

	constexpr T *get() const noexcept
	{
		return m_pObject;
	}

	constexpr T *operator->() const
	{
		SIR_CHECK( m_pObject != nullptr && "SIRReaderPointer: null protected object" );
		return m_pObject;
	}

	void reset() noexcept;

	constexpr explicit operator bool( void ) const noexcept
	{
		return m_pObject != nullptr;
	}

	constexpr bool is_valid( void ) const noexcept
	{
		return m_pObject != nullptr;
	}

	constexpr bool operator==( std::nullptr_t ) const noexcept
	{
		return !is_valid();
	}

	constexpr bool operator!=( std::nullptr_t ) const noexcept
	{
		return is_valid();
	}

	constexpr bool owns_guard( void ) const noexcept
	{
		return m_pRecord != nullptr;
	}

	constexpr bool try_get( T *& rpObject ) const noexcept
	{
		rpObject = m_pObject;
		return rpObject != nullptr;
	}

	constexpr T& value( void ) const
	{
		SIR_CHECK( m_pObject != nullptr && "SIRReaderPointer: null protected object" );
		return *m_pObject;
	}

	constexpr T& operator*( void ) const
	{
		return value();
	}

	constexpr void swap( SIRReaderPointer& rOther ) noexcept;

protected:
	Record *m_pRecord = nullptr;
	T *m_pObject = nullptr;

private:
	friend Policy;
	constexpr SIRReaderPointer() noexcept = default;

	~SIRReaderPointer() noexcept
	{
		reset();
	}

	constexpr SIRReaderPointer( SIRReaderPointer&& rOther ) noexcept
		: m_pRecord( rOther.m_pRecord ),
		  m_pObject( rOther.m_pObject )
	{
		rOther.m_pRecord = nullptr;
		rOther.m_pObject = nullptr;
	}

	SIRReaderPointer& operator=( SIRReaderPointer&& rOther ) noexcept;
};

template <typename T, typename Record, typename Policy>
inline void SIRReaderPointer<T, Record, Policy>::reset() noexcept
{
	if ( m_pRecord != nullptr ) {
		Policy::releaseRecord( m_pRecord );
	}
	m_pRecord = nullptr;
	m_pObject = nullptr;
}

template <typename T, typename Record, typename Policy>
constexpr void SIRReaderPointer<T, Record, Policy>::swap( SIRReaderPointer& rOther ) noexcept
{
	Record *pRecord = m_pRecord;
	T *pObject = m_pObject;
	m_pRecord = rOther.m_pRecord;
	m_pObject = rOther.m_pObject;
	rOther.m_pRecord = pRecord;
	rOther.m_pObject = pObject;
}

template <typename T, typename Record, typename Policy>
inline SIRReaderPointer<T, Record, Policy>& SIRReaderPointer<T, Record, Policy>::operator=( SIRReaderPointer&& rOther ) noexcept
{
	if ( this != &rOther ) {
		reset();
		m_pRecord = rOther.m_pRecord;
		m_pObject = rOther.m_pObject;
		rOther.m_pRecord = nullptr;
		rOther.m_pObject = nullptr;
	}
	return *this;
}

#endif // __SIR_READERPOINTER_H__
