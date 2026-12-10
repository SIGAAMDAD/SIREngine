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

#ifndef __SIR_VEC_BASE_H__
#define __SIR_VEC_BASE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/SIRIntegerMath.h>

template <typename TVector, typename = void>
struct SIRIsVectorLike : std::false_type
{
};

template <typename TVector>
struct SIRIsVectorLike<
	TVector,
	std::void_t<
		typename std::decay<TVector>::type::component_type,
		decltype( std::declval<const TVector&>().size() ),
		decltype( std::declval<const TVector&>()[uint32_t{}] )>> : std::true_type
{
};

template <typename TComponent, typename TVector>
SIR_FORCEINLINE constexpr TComponent sirGetVectorComponent( const TVector& vector, uint32_t nIndex ) noexcept
{
	// Cross-type conversion follows static_cast; dimension expansion zero-fills while contraction drops extra lanes.
	return nIndex < vector.size() ? static_cast<TComponent>( vector[nIndex] ) : TComponent{};
}

template <typename TComponent, size_t N>
struct SIRVecStorage
{
	static_assert(N > 0 && N <= UINT32_MAX, "invalid vector dimension");
	TComponent szComponents[N]{};

	constexpr SIRVecStorage() noexcept = default;

	template<typename... TValues, typename std::enable_if<(sizeof...(TValues) == N && N > 1) && (std::is_convertible<TValues,TComponent>::value && ...), int>::type = 0>
	constexpr SIRVecStorage(TValues... values) noexcept : szComponents{static_cast<TComponent>(values)...}
	{
	}

	template<typename TVector, typename std::enable_if<SIRIsVectorLike<TVector>::value, int>::type = 0>
	constexpr SIRVecStorage(const TVector& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) {
			szComponents[i] = sirGetVectorComponent<TComponent>(other, i);
		}
	}

	constexpr TComponent* data() noexcept { return szComponents; }
	constexpr const TComponent* data() const noexcept { return szComponents; }
	constexpr TComponent& operator[](uint32_t i) noexcept { return szComponents[i]; }
	constexpr const TComponent& operator[](uint32_t i) const noexcept { return szComponents[i]; }
};

template <typename TComponent>
struct SIRVecStorage<TComponent, 2>
{
	TComponent x;
	TComponent y;

	constexpr SIRVecStorage() noexcept
		: x{},
		  y{}
	{
	}

	constexpr SIRVecStorage( TComponent nX, TComponent nY ) noexcept
		: x( nX ),
		  y( nY )
	{
	}

	template <typename TVector, typename std::enable_if<SIRIsVectorLike<TVector>::value, int>::type = 0>
	constexpr SIRVecStorage( const TVector& other ) noexcept
		: x( sirGetVectorComponent<TComponent>( other, 0 ) ),
		  y( sirGetVectorComponent<TComponent>( other, 1 ) )
	{
	}

	SIR_FORCEINLINE constexpr TComponent *data() noexcept
	{
		return &x;
	}

	SIR_FORCEINLINE constexpr const TComponent *data() const noexcept
	{
		return &x;
	}

	SIR_FORCEINLINE constexpr TComponent& operator[]( uint32_t nIndex ) noexcept
	{
		return nIndex == 0 ? x : y;
	}

	SIR_FORCEINLINE constexpr const TComponent& operator[]( uint32_t nIndex ) const noexcept
	{
		return nIndex == 0 ? x : y;
	}
};

template <typename TComponent>
struct SIRVecStorage<TComponent, 3>
{
	TComponent x;
	TComponent y;
	TComponent z;

	constexpr SIRVecStorage() noexcept
		: x{},
		  y{},
		  z{}
	{
	}

	constexpr SIRVecStorage( TComponent nX, TComponent nY, TComponent nZ ) noexcept
		: x( nX ),
		  y( nY ),
		  z( nZ )
	{
	}

	template <typename TVector, typename std::enable_if<SIRIsVectorLike<TVector>::value, int>::type = 0>
	constexpr SIRVecStorage( const TVector& other ) noexcept
		: x( sirGetVectorComponent<TComponent>( other, 0 ) ),
		  y( sirGetVectorComponent<TComponent>( other, 1 ) ),
		  z( sirGetVectorComponent<TComponent>( other, 2 ) )
	{
	}

	SIR_FORCEINLINE constexpr TComponent *data() noexcept
	{
		return &x;
	}

	SIR_FORCEINLINE constexpr const TComponent *data() const noexcept
	{
		return &x;
	}

	SIR_FORCEINLINE constexpr TComponent& operator[]( uint32_t nIndex ) noexcept
	{
		return nIndex == 0 ? x : nIndex == 1 ? y : z;
	}

	SIR_FORCEINLINE constexpr const TComponent& operator[]( uint32_t nIndex ) const noexcept
	{
		return nIndex == 0 ? x : nIndex == 1 ? y : z;
	}
};

template <typename TComponent>
struct SIRVecStorage<TComponent, 4>
{
	TComponent x;
	TComponent y;
	TComponent z;
	TComponent w;

	constexpr SIRVecStorage() noexcept
		: x{},
		  y{},
		  z{},
		  w{}
	{
	}

	constexpr SIRVecStorage( TComponent nX, TComponent nY, TComponent nZ, TComponent nW ) noexcept
		: x( nX ),
		  y( nY ),
		  z( nZ ),
		  w( nW )
	{
	}

	template <typename TVector, typename std::enable_if<SIRIsVectorLike<TVector>::value, int>::type = 0>
	constexpr SIRVecStorage( const TVector& other ) noexcept
		: x( sirGetVectorComponent<TComponent>( other, 0 ) ),
		  y( sirGetVectorComponent<TComponent>( other, 1 ) ),
		  z( sirGetVectorComponent<TComponent>( other, 2 ) ),
		  w( sirGetVectorComponent<TComponent>( other, 3 ) )
	{
	}

	SIR_FORCEINLINE constexpr TComponent *data() noexcept
	{
		return &x;
	}

	SIR_FORCEINLINE constexpr const TComponent *data() const noexcept
	{
		return &x;
	}

	SIR_FORCEINLINE constexpr TComponent& operator[]( uint32_t nIndex ) noexcept
	{
		return nIndex == 0 ? x : nIndex == 1 ? y : nIndex == 2 ? z : w;
	}

	SIR_FORCEINLINE constexpr const TComponent& operator[]( uint32_t nIndex ) const noexcept
	{
		return nIndex == 0 ? x : nIndex == 1 ? y : nIndex == 2 ? z : w;
	}
};

template <typename TComponent, size_t N, typename TDerived = void>
class SIRVecBase : public SIRVecStorage<TComponent, N>
{
	using Storage = SIRVecStorage<TComponent, N>;
	using ResultType = typename std::conditional<std::is_void<TDerived>::value, SIRVecBase, TDerived>::type;
	static_assert( sizeof( Storage ) == sizeof( TComponent ) * N, "SIR vector storage must not contain padding." );

public:
	using component_type = TComponent;
	static constexpr size_t Dimensions = N;
	using Storage::Storage;

	constexpr SIRVecBase() noexcept = default;
	SIRVecBase( const SIRVecBase& ) noexcept = default;
	SIRVecBase& operator=( const SIRVecBase& ) noexcept = default;
	~SIRVecBase() noexcept = default;

	SIR_FORCEINLINE constexpr TComponent *operator*( void ) noexcept
	{
		return Storage::data();
	}

	SIR_FORCEINLINE constexpr const TComponent *operator*( void ) const noexcept
	{
		return Storage::data();
	}

	SIR_FORCEINLINE constexpr TComponent& operator[]( uint32_t nIndex ) noexcept
	{
		return Storage::operator[]( nIndex );
	}

	SIR_FORCEINLINE constexpr const TComponent& operator[]( uint32_t nIndex ) const noexcept
	{
		return Storage::operator[]( nIndex );
	}

	SIR_FORCEINLINE constexpr uint32_t size( void ) const noexcept
	{
		return static_cast<uint32_t>( N );
	}

	constexpr explicit SIRVecBase(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = scalar; }
	}

	constexpr ResultType operator+(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingAdd((*this)[i], other[i]); }
		return result;
	}

	constexpr ResultType& operator+=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingAdd((*this)[i], other[i]); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator+(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingAdd((*this)[i], scalar); }
		return result;
	}

	constexpr ResultType& operator+=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingAdd((*this)[i], scalar); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator-(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingSubtract((*this)[i], other[i]); }
		return result;
	}

	constexpr ResultType& operator-=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingSubtract((*this)[i], other[i]); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator-(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingSubtract((*this)[i], scalar); }
		return result;
	}

	constexpr ResultType& operator-=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingSubtract((*this)[i], scalar); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator*(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingMultiply((*this)[i], other[i]); }
		return result;
	}

	constexpr ResultType& operator*=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingMultiply((*this)[i], other[i]); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator*(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingMultiply((*this)[i], scalar); }
		return result;
	}

	constexpr ResultType& operator*=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingMultiply((*this)[i], scalar); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator/(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingDivide((*this)[i], other[i]); }
		return result;
	}

	constexpr ResultType& operator/=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingDivide((*this)[i], other[i]); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator/(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingDivide((*this)[i], scalar); }
		return result;
	}

	constexpr ResultType& operator/=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingDivide((*this)[i], scalar); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator%(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>(modulo((*this)[i], other[i])); }
		return result;
	}

	constexpr ResultType& operator%=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>(modulo((*this)[i], other[i])); }
		return static_cast<ResultType&>(*this);
	}

	constexpr ResultType operator%(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>(modulo((*this)[i], scalar)); }
		return result;
	}

	constexpr ResultType& operator%=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>(modulo((*this)[i], scalar)); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator&(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>((*this)[i] & other[i]); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator&=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>((*this)[i] & other[i]); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator&(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>((*this)[i] & scalar); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator&=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>((*this)[i] & scalar); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator|(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>((*this)[i] | other[i]); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator|=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>((*this)[i] | other[i]); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator|(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>((*this)[i] | scalar); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator|=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>((*this)[i] | scalar); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator^(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>((*this)[i] ^ other[i]); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator^=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>((*this)[i] ^ other[i]); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator^(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>((*this)[i] ^ scalar); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator^=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = static_cast<TComponent>((*this)[i] ^ scalar); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator<<(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingShiftLeft((*this)[i], other[i]); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator<<=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingShiftLeft((*this)[i], other[i]); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator<<(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingShiftLeft((*this)[i], scalar); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator<<=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingShiftLeft((*this)[i], scalar); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator>>(const ResultType& other) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingShiftRight((*this)[i], other[i]); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator>>=(const ResultType& other) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingShiftRight((*this)[i], other[i]); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator>>(TComponent scalar) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingShiftRight((*this)[i], scalar); }
		return result;
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType& operator>>=(TComponent scalar) noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { (*this)[i] = wrappingShiftRight((*this)[i], scalar); }
		return static_cast<ResultType&>(*this);
	}

	template<typename U = TComponent, typename std::enable_if<std::is_integral<U>::value, int>::type = 0>
	constexpr ResultType operator~(void) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = static_cast<TComponent>(~(*this)[i]); }
		return result;
	}
	constexpr ResultType operator-(void) const noexcept
	{
		ResultType result;
		for (uint32_t i = 0; i < N; ++i) { result[i] = wrappingSubtract(TComponent(0), (*this)[i]); }
		return result;
	}
	constexpr bool operator==(const ResultType& other) const noexcept
	{
		for (uint32_t i = 0; i < N; ++i) { if ((*this)[i] != other[i]) { return false; } }
		return true;
	}
	constexpr bool operator!=(const ResultType& other) const noexcept { return !(*this == other); }
private:
	static constexpr TComponent modulo(TComponent a,TComponent b) noexcept
	{
		if constexpr (std::is_floating_point<TComponent>::value) { return static_cast<TComponent>(std::fmod(a,b)); }
		else { return wrappingRemainder(a,b); }
	}
};
#endif
