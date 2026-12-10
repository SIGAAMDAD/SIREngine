// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_SEQUENCE_ACCESS_H__
#define __SIR_SEQUENCE_ACCESS_H__

#include <Core/SIRPCH.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Containers/Views/SIRReadOnlyVectorView.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <assert.h>
#include <iterator>

// Stateless access policy; concrete sequences retain their original cursor and storage.
template <typename Owner, typename T>
class SIRSequenceAccess
{
public:
	using reverse_iterator = std::reverse_iterator<T *>;
	using const_reverse_iterator = std::reverse_iterator<const T *>;

	reverse_iterator rbegin( void ) noexcept
	{
		return reverse_iterator( static_cast<Owner&>( *this ).end() );
	}

	reverse_iterator rend( void ) noexcept
	{
		return reverse_iterator( static_cast<Owner&>( *this ).begin() );
	}

	const_reverse_iterator rbegin( void ) const noexcept
	{
		return const_reverse_iterator( static_cast<const Owner&>( *this ).end() );
	}

	const_reverse_iterator rend( void ) const noexcept
	{
		return const_reverse_iterator( static_cast<const Owner&>( *this ).begin() );
	}

	const_reverse_iterator crbegin( void ) const noexcept
	{
		return rbegin();
	}

	const_reverse_iterator crend( void ) const noexcept
	{
		return rend();
	}

	const T *cbegin( void ) const noexcept
	{
		return static_cast<const Owner&>( *this ).begin();
	}

	const T *cend( void ) const noexcept
	{
		return static_cast<const Owner&>( *this ).end();
	}
};

template <typename Owner, typename T>
class SIRSequenceEnds : public SIRSequenceAccess<Owner, T>
{
public:
	T& front( void ) noexcept
	{
		Owner& rOwner = static_cast<Owner&>( *this );
		SIR_ASSERT( !rOwner.empty() );
		return *rOwner.try_front();
	}

	T& back( void ) noexcept
	{
		Owner& rOwner = static_cast<Owner&>( *this );
		SIR_ASSERT( !rOwner.empty() );
		return *rOwner.try_back();
	}

	const T& front( void ) const noexcept
	{
		const Owner& rOwner = static_cast<const Owner&>( *this );
		SIR_ASSERT( !rOwner.empty() );
		return *rOwner.try_front();
	}

	const T& back( void ) const noexcept
	{
		const Owner& rOwner = static_cast<const Owner&>( *this );
		SIR_ASSERT( !rOwner.empty() );
		return *rOwner.try_back();
	}
};

// Shared public contiguous-vector API. Storage, size cursors and capacity policy
// stay in the concrete owner; the access policy has no data members.
template <typename Owner, typename T>
class SIRVectorAccess : public SIRSequenceEnds<Owner, T>
{
	constexpr Owner& owner() noexcept
	{
		return static_cast<Owner&>( *this );
	}

	constexpr const Owner& owner() const noexcept
	{
		return static_cast<const Owner&>( *this );
	}

public:
	using size_type = uint32_t;
	using value_type = T;
	using difference_type = ptrdiff_t;
	using const_reference = const T&;
	using const_pointer = const T *;
	using const_iterator = const T *;
	using reference = T&;
	using pointer = T *;
	using iterator = pointer;

	bool empty() const noexcept
	{
		return owner().begin() == owner().end();
	}

	T *begin() noexcept
	{
		return owner().data();
	}

	const T *begin() const noexcept
	{
		return owner().data();
	}

	T *try_at( uint32_t iIndex ) noexcept
	{
		return iIndex < owner().size() ? owner().data() + iIndex : nullptr;
	}

	const T *try_at( uint32_t iIndex ) const noexcept
	{
		return iIndex < owner().size() ? owner().data() + iIndex : nullptr;
	}

	T& operator[]( uint32_t iIndex ) noexcept
	{
		SIR_ASSERT( iIndex < owner().size() );
		return owner().data()[iIndex];
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex < owner().size() );
		return owner().data()[iIndex];
	}

	T *try_front() noexcept
	{
		return empty() ? nullptr : owner().begin();
	}

	const T *try_front() const noexcept
	{
		return empty() ? nullptr : owner().begin();
	}

	T *try_back() noexcept
	{
		return empty() ? nullptr : owner().end() - 1;
	}

	const T *try_back() const noexcept
	{
		return empty() ? nullptr : owner().end() - 1;
	}

	SIRReadOnlyVectorView<T> read_only_view() const noexcept
	{
		return { owner().data(), owner().size() };
	}
};

#endif // __SIR_SEQUENCE_ACCESS_H__
