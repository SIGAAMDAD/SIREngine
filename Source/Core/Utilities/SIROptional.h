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

#ifndef __SIR_OPTIONAL_H__
#define __SIR_OPTIONAL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <Core/Utilities/SIRSpecialMembers.h>

// Nonthrowing storage contract. An absent value is queried through get_if();
// value() has the same precondition as dereferencing an empty container.
template <typename T>
class SIROptionalStorage
{
	static_assert( std::is_object<T>::value && !std::is_array<T>::value, "Optional requires an object type" );
	static_assert( std::is_nothrow_destructible<T>::value, "Optional destruction must not throw" );

	union Storage
	{
		unsigned char empty;
		T value;

		constexpr Storage( void ) noexcept
			: empty( 0 )
		{
		}

		~Storage( void ) noexcept
		{
		}
	};

public:
	using value_type = T;
	constexpr SIROptionalStorage( void ) noexcept = default;

	constexpr SIROptionalStorage( std::nullopt_t ) noexcept
	{
	}

	SIROptionalStorage( const T& rValue ) noexcept
	{
		emplace( rValue );
	}

	SIROptionalStorage( T&& rValue ) noexcept
	{
		emplace( std::move( rValue ) );
	}

	template <typename... Args>
	explicit SIROptionalStorage( std::in_place_t, Args&&...args ) noexcept
	{
		emplace( std::forward<Args>( args )... );
	}

	SIROptionalStorage( const SIROptionalStorage& rOther ) noexcept
	{
		if ( rOther ) {
			emplace( *rOther );
		}
	}

	SIROptionalStorage( SIROptionalStorage&& rOther ) noexcept
	{
		if ( rOther ) {
			emplace( std::move( *rOther ) );
		}
	}

	~SIROptionalStorage( void ) noexcept
	{
		reset();
	}

	SIROptionalStorage& operator=( std::nullopt_t ) noexcept
	{
		reset();
		return *this;
	}

	SIROptionalStorage& operator=( const SIROptionalStorage& rOther ) noexcept
	{
		if ( this != &rOther ) {
			if ( rOther ) {
				assign( *rOther );
			} else {
				reset();
			}
		}
		return *this;
	}

	SIROptionalStorage& operator=( SIROptionalStorage&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			if ( rOther ) {
				assign( std::move( *rOther ) );
			} else {
				reset();
			}
		}
		return *this;
	}

	template <typename U, typename std::enable_if<std::is_constructible<T, U&&>::value && std::is_assignable<T&, U&&>::value, int>::type = 0>
	SIROptionalStorage& operator=( U&& rValue ) noexcept
	{
		assign( std::forward<U>( rValue ) );
		return *this;
	}

	constexpr bool has_value( void ) const noexcept
	{
		return m_bEngaged;
	}

	constexpr explicit operator bool( void ) const noexcept
	{
		return m_bEngaged;
	}

	T *get_if( void ) noexcept
	{
		return m_bEngaged ? std::addressof( m_storage.value ) : nullptr;
	}

	const T *get_if( void ) const noexcept
	{
		return m_bEngaged ? std::addressof( m_storage.value ) : nullptr;
	}

	T& operator*( void ) & noexcept
	{
		return value();
	}

	const T& operator*( void ) const& noexcept
	{
		return value();
	}

	T&& operator*( void ) && noexcept
	{
		return std::move( value() );
	}

	const T&& operator*( void ) const&& noexcept
	{
		return std::move( value() );
	}

	T *operator->( void ) noexcept
	{
		return std::addressof( value() );
	}

	const T *operator->( void ) const noexcept
	{
		return std::addressof( value() );
	}

	T& value( void ) & noexcept
	{
		SIR_CHECK( m_bEngaged );
		return m_storage.value;
	}

	const T& value( void ) const& noexcept
	{
		SIR_CHECK( m_bEngaged );
		return m_storage.value;
	}

	T&& value( void ) && noexcept
	{
		return std::move( value() );
	}

	const T&& value( void ) const&& noexcept
	{
		return std::move( value() );
	}

	template <typename U>
	T value_or( U&& rDefault ) const&
	{
		return m_bEngaged ? m_storage.value : T( std::forward<U>( rDefault ) );
	}

	template <typename U>
	T value_or( U&& rDefault ) &&
	{
		return m_bEngaged ? std::move( m_storage.value ) : T( std::forward<U>( rDefault ) );
	}

	template <typename... Args>
	T& emplace( Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args&&...>::value, "Optional construction must not throw" );
		reset();
		new ( static_cast<void *>( std::addressof( m_storage ) ) ) T( std::forward<Args>( args )... );
		m_bEngaged = true;
		return m_storage.value;
	}

	template <typename U, typename... Args>
	T& emplace( std::initializer_list<U> values, Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, std::initializer_list<U>&, Args&&...>::value, "Optional construction must not throw" );
		reset();
		new ( static_cast<void *>( std::addressof( m_storage ) ) ) T( values, std::forward<Args>( args )... );
		m_bEngaged = true;
		return m_storage.value;
	}

	void reset( void ) noexcept
	{
		if ( m_bEngaged ) {
			m_storage.value.~T();
			m_bEngaged = false;
		}
	}

	void swap( SIROptionalStorage& rOther ) noexcept
	{
		static_assert( std::is_nothrow_swappable<T>::value, "Optional swap must not throw" );
		if ( m_bEngaged && rOther.m_bEngaged ) {
			using std::swap;
			swap( m_storage.value, rOther.m_storage.value );
		} else if ( m_bEngaged ) {
			rOther.emplace( std::move( m_storage.value ) );
			reset();
		} else if ( rOther.m_bEngaged ) {
			emplace( std::move( rOther.m_storage.value ) );
			rOther.reset();
		}
	}

private:
	template <typename U>
	void assign( U&& rValue ) noexcept
	{
		static_assert( std::is_nothrow_assignable<T&, U&&>::value, "Optional assignment must not throw" );
		if ( m_bEngaged ) {
			m_storage.value = std::forward<U>( rValue );
		} else {
			emplace( std::forward<U>( rValue ) );
		}
	}

	Storage m_storage;
	bool m_bEngaged = false;
};

template <typename T>
class SIROptional : public SIROptionalStorage<T>,
					private SIRCopyConstructControl<std::is_nothrow_copy_constructible<T>::value>,
					private SIRCopyAssignControl<std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value>,
					private SIRMoveConstructControl<std::is_nothrow_move_constructible<T>::value>,
					private SIRMoveAssignControl<std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<T>::value>
{
	using Storage = SIROptionalStorage<T>;

public:
	using Storage::Storage;
	SIROptional( void ) noexcept = default;
	SIROptional( const SIROptional& ) noexcept = default;
	SIROptional( SIROptional&& ) noexcept = default;
	SIROptional& operator=( const SIROptional& ) noexcept = default;
	SIROptional& operator=( SIROptional&& ) noexcept = default;

	SIROptional& operator=( std::nullopt_t ) noexcept
	{
		this->reset();
		return *this;
	}

	template <typename U, typename std::enable_if<std::is_nothrow_constructible<T, U&&>::value && std::is_nothrow_assignable<T&, U&&>::value, int>::type = 0>
	SIROptional& operator=( U&& rValue ) noexcept
	{
		Storage::operator=( std::forward<U>( rValue ) );
		return *this;
	}

	template <typename U, typename std::enable_if<std::is_nothrow_constructible<T, const U&>::value && !std::is_same<T, U>::value, int>::type = 0>
	explicit SIROptional( const SIROptional<U>& rOther ) noexcept
	{
		if ( rOther ) {
			this->emplace( *rOther );
		}
	}

	template <typename U, typename std::enable_if<std::is_nothrow_constructible<T, U&&>::value && !std::is_same<T, U>::value, int>::type = 0>
	explicit SIROptional( SIROptional<U>&& rOther ) noexcept
	{
		if ( rOther ) {
			this->emplace( *std::move( rOther ) );
		}
	}

	template <typename U,
		typename std::enable_if<std::is_nothrow_constructible<T, const U&>::value && std::is_nothrow_assignable<T&, const U&>::value &&
									!std::is_same<T, U>::value,
			int>::type = 0>
	SIROptional& operator=( const SIROptional<U>& rOther ) noexcept
	{
		if ( rOther ) {
			Storage::operator=( *rOther );
		} else {
			this->reset();
		}
		return *this;
	}

	template <typename U,
		typename std::enable_if<std::is_nothrow_constructible<T, U&&>::value && std::is_nothrow_assignable<T&, U&&>::value && !std::is_same<T, U>::value,
			int>::type = 0>
	SIROptional& operator=( SIROptional<U>&& rOther ) noexcept
	{
		if ( rOther ) {
			Storage::operator=( *std::move( rOther ) );
		} else {
			this->reset();
		}
		return *this;
	}
};

template <typename T>
SIROptional( T ) -> SIROptional<T>;

template <typename T>
SIROptional<typename std::decay<T>::type> SIRMakeOptional( T&& rValue ) noexcept
{
	return SIROptional<typename std::decay<T>::type>( std::forward<T>( rValue ) );
}

template <typename T, typename... Args>
SIROptional<T> SIRMakeOptional( Args&&...args ) noexcept
{
	return SIROptional<T>( std::in_place, std::forward<Args>( args )... );
}

template <typename T, typename U>
bool operator==( const SIROptional<T>& rLeft, const SIROptional<U>& rRight )
{
	return rLeft.has_value() == rRight.has_value() && ( !rLeft || *rLeft == *rRight );
}

template <typename T, typename U>
bool operator!=( const SIROptional<T>& rLeft, const SIROptional<U>& rRight )
{
	return !( rLeft == rRight );
}

template <typename T, typename U>
bool operator<( const SIROptional<T>& rLeft, const SIROptional<U>& rRight )
{
	return rRight && ( !rLeft || *rLeft < *rRight );
}

template <typename T, typename U>
bool operator>( const SIROptional<T>& rLeft, const SIROptional<U>& rRight )
{
	return rRight < rLeft;
}

template <typename T, typename U>
bool operator<=( const SIROptional<T>& rLeft, const SIROptional<U>& rRight )
{
	return !( rRight < rLeft );
}

template <typename T, typename U>
bool operator>=( const SIROptional<T>& rLeft, const SIROptional<U>& rRight )
{
	return !( rLeft < rRight );
}

template <typename T>
bool operator==( const SIROptional<T>& rValue, std::nullopt_t ) noexcept
{
	return !rValue;
}

template <typename T>
bool operator==( std::nullopt_t, const SIROptional<T>& rValue ) noexcept
{
	return !rValue;
}

template <typename T>
bool operator!=( const SIROptional<T>& rValue, std::nullopt_t ) noexcept
{
	return bool( rValue );
}

template <typename T>
bool operator!=( std::nullopt_t, const SIROptional<T>& rValue ) noexcept
{
	return bool( rValue );
}

template <typename T>
bool operator<( const SIROptional<T>&, std::nullopt_t ) noexcept
{
	return false;
}

template <typename T>
bool operator<( std::nullopt_t, const SIROptional<T>& rValue ) noexcept
{
	return bool( rValue );
}

template <typename T>
bool operator>( const SIROptional<T>& rValue, std::nullopt_t ) noexcept
{
	return bool( rValue );
}

template <typename T>
bool operator>( std::nullopt_t, const SIROptional<T>& ) noexcept
{
	return false;
}

template <typename T>
bool operator<=( const SIROptional<T>& rValue, std::nullopt_t ) noexcept
{
	return !rValue;
}

template <typename T>
bool operator<=( std::nullopt_t, const SIROptional<T>& ) noexcept
{
	return true;
}

template <typename T>
bool operator>=( const SIROptional<T>&, std::nullopt_t ) noexcept
{
	return true;
}

template <typename T>
bool operator>=( std::nullopt_t, const SIROptional<T>& rValue ) noexcept
{
	return !rValue;
}

template <typename T>
struct SIRIsOptional : std::false_type
{
};

template <typename T>
struct SIRIsOptional<SIROptional<T>> : std::true_type
{
};

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator==( const SIROptional<T>& rLeft, const U& rRight )
{
	return rLeft && *rLeft == rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator==( const U& rLeft, const SIROptional<T>& rRight )
{
	return rRight && rLeft == *rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator!=( const SIROptional<T>& rLeft, const U& rRight )
{
	return !rLeft || *rLeft != rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator!=( const U& rLeft, const SIROptional<T>& rRight )
{
	return !rRight || rLeft != *rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator<( const SIROptional<T>& rLeft, const U& rRight )
{
	return !rLeft || *rLeft < rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator<( const U& rLeft, const SIROptional<T>& rRight )
{
	return rRight && rLeft < *rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator>( const SIROptional<T>& rLeft, const U& rRight )
{
	return rLeft && *rLeft > rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator>( const U& rLeft, const SIROptional<T>& rRight )
{
	return !rRight || rLeft > *rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator<=( const SIROptional<T>& rLeft, const U& rRight )
{
	return !rLeft || *rLeft <= rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator<=( const U& rLeft, const SIROptional<T>& rRight )
{
	return rRight && rLeft <= *rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator>=( const SIROptional<T>& rLeft, const U& rRight )
{
	return rLeft && *rLeft >= rRight;
}

template <typename T,
	typename U,
	typename std::enable_if<!SIRIsOptional<typename std::decay<U>::type>::value && !std::is_same<typename std::decay<U>::type, std::nullopt_t>::value,
		int>::type = 0>
bool operator>=( const U& rLeft, const SIROptional<T>& rRight )
{
	return !rRight || rLeft >= *rRight;
}
#endif // __SIR_OPTIONAL_H__
