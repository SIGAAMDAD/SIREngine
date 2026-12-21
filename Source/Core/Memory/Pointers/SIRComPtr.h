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

#ifndef __SIR_COMPTR_H__
#define __SIR_COMPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <utility>
#include <Core/Memory/Pointers/SIRPointerAccess.h>
#include <Core/Memory/Pointers/SIRObserverPtr.h>
#if defined( _WIN32 )
#include <unknwn.h>
#endif

// Owns one COM interface reference. COM producers return an already retained
// interface; use attach() to adopt it and copyFrom() to acquire another claim.
// On Windows this requires IUnknown-compatible AddRef/Release methods.
template <typename T>
class SIRComPtr : public SIRPointerAccess<SIRComPtr<T>, T>
{
public:
	constexpr SIRComPtr( void ) noexcept
		: m_pInterface( nullptr )
	{
	}

	SIRComPtr( const SIRComPtr& rOther ) noexcept
		: m_pInterface( rOther.m_pInterface )
	{
		addRef();
	}

	constexpr SIRComPtr( SIRComPtr&& rOther ) noexcept
		: m_pInterface( rOther.detach() )
	{
	}

	~SIRComPtr( void ) noexcept
	{
		reset();
	}

	SIRComPtr& operator=( const SIRComPtr& rOther ) noexcept;

	SIRComPtr& operator=( SIRComPtr&& rOther ) noexcept;

	constexpr T *get( void ) const noexcept
	{
		return m_pInterface;
	}

	constexpr T *operator->( void ) const noexcept
	{
		return m_pInterface;
	}

	constexpr explicit operator bool( void ) const noexcept
	{
		return m_pInterface != nullptr;
	}

	constexpr bool isValid( void ) const noexcept
	{
		return m_pInterface != nullptr;
	}

	void attach( T *pInterface ) noexcept;

	void copyFrom( T *pInterface ) noexcept;

	constexpr T *detach( void ) noexcept;

	// Use only for an out-parameter that returns an owned COM reference.
	T **put( void ) noexcept
	{
		reset();
		return &m_pInterface;
	}

	void reset( void ) noexcept;

	constexpr void swap( SIRComPtr& rOther ) noexcept;

	void copy_from( T *pInterface ) noexcept
	{
		copyFrom( pInterface );
	}

	constexpr bool try_put( T **& rppInterface ) noexcept
	{
		rppInterface = m_pInterface == nullptr ? &m_pInterface : nullptr;
		return rppInterface != nullptr;
	}

	bool try_copy_to( T **ppInterface ) const noexcept;

	void copy_to( T **ppInterface ) const
	{
		SIR_CHECK( try_copy_to( ppInterface ) && "SIRComPtr::copy_to: output must be empty" );
	}

#if defined( _WIN32 )
	template <typename U>
	bool try_as( REFIID rIID, SIRComPtr<U>& rOutput ) const noexcept;

	template <typename U>
	SIRComPtr<U> as_checked( REFIID rIID ) const;
#endif

	constexpr SIRObserverPtr<T> as_observer( void ) const & noexcept
	{
		return SIRObserverPtr<T>( m_pInterface );
	}

	SIRObserverPtr<T> as_observer( void ) const && = delete;

private:
	void addRef( void ) noexcept
	{
		if ( m_pInterface != nullptr ) {
			m_pInterface->AddRef();
		}
	}

	T *m_pInterface;
};

template <typename T>
inline SIRComPtr<T>& SIRComPtr<T>::operator=( const SIRComPtr& rOther ) noexcept
{
	SIRComPtr copy( rOther );
	swap( copy );
	return *this;
}

template <typename T>
inline SIRComPtr<T>& SIRComPtr<T>::operator=( SIRComPtr&& rOther ) noexcept
{
	if ( this != &rOther ) {
		reset();
		m_pInterface = rOther.detach();
	}
	return *this;
}

template <typename T>
inline void SIRComPtr<T>::attach( T *pInterface ) noexcept
{
	if ( m_pInterface == pInterface ) {
		// Adopt the new claim, releasing our existing one.
		if ( pInterface != nullptr ) {
			pInterface->Release();
		}
		return;
	}
	reset();
	m_pInterface = pInterface;
}

template <typename T>
inline void SIRComPtr<T>::copyFrom( T *pInterface ) noexcept
{
	if ( pInterface != nullptr ) {
		pInterface->AddRef();
	}
	reset();
	m_pInterface = pInterface;
}

template <typename T>
constexpr T *SIRComPtr<T>::detach( void ) noexcept
{
	T *pInterface = m_pInterface;
	m_pInterface = nullptr;
	return pInterface;
}

template <typename T>
inline void SIRComPtr<T>::reset( void ) noexcept
{
	T *pInterface = m_pInterface;
	m_pInterface = nullptr;
	if ( pInterface != nullptr ) {
		pInterface->Release();
	}
}

template <typename T>
constexpr void SIRComPtr<T>::swap( SIRComPtr& rOther ) noexcept
{
	T *pInterface = m_pInterface;
	m_pInterface = rOther.m_pInterface;
	rOther.m_pInterface = pInterface;
}

template <typename T>
inline bool SIRComPtr<T>::try_copy_to( T **ppInterface ) const noexcept
{
	if ( ppInterface == nullptr || ppInterface == &m_pInterface || *ppInterface != nullptr ) {
		return false;
	}
	if ( m_pInterface != nullptr ) {
		m_pInterface->AddRef();
	}
	*ppInterface = m_pInterface;
	return true;
}

#if defined( _WIN32 )
template <typename T>
template <typename U>
inline bool SIRComPtr<T>::try_as( REFIID rIID, SIRComPtr<U>& rOutput ) const noexcept
{
	if ( m_pInterface == nullptr ) {
		return false;
	}
	void *pInterface = nullptr;
	if ( FAILED( m_pInterface->QueryInterface( rIID, &pInterface ) ) || pInterface == nullptr ) {
		return false;
	}
	rOutput.attach( static_cast<U *>( pInterface ) );
	return true;
}

template <typename T>
template <typename U>
inline SIRComPtr<U> SIRComPtr<T>::as_checked( REFIID rIID ) const
{
	SIRComPtr<U> result;
	SIR_CHECK( try_as( rIID, result ) && "SIRComPtr::as_checked: QueryInterface failed" );
	return result;
}
#endif

#endif // __SIR_COMPTR_H__
