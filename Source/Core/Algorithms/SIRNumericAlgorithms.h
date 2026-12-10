// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_NUMERIC_ALGORITHMS_H__
#define __SIR_NUMERIC_ALGORITHMS_H__

#include <Core/SIRPCH.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Iterators/SIRIterators.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

class SIRNumericAlgorithms final
{
public:
	template <typename I, typename T>
	static constexpr void iota( I first, I last, T value )
	{
		for ( ; first != last; ++first, ++value ) {
			*first = value;
		}
	}

	template <typename I, typename T, typename F = std::plus<>>
	static constexpr T accumulate( I first, I last, T value, F function = F{} )
	{
		for ( ; first != last; ++first ) {
			value = function( value, *first );
		}
		return value;
	}

	template <typename I, typename T, typename F = std::plus<>>
	static constexpr T reduce( I first, I last, T value, F function = F{} )
	{
		return accumulate( first, last, value, function );
	}

	template <typename I>
	static constexpr typename std::iterator_traits<I>::value_type reduce( I first, I last )
	{
		return reduce( first, last, typename std::iterator_traits<I>::value_type{} );
	}

	// reduce may regroup addition. accumulate retains its strict left fold.
	// Explicit pointer overloads avoid changing generic iterator semantics.

	static uint32_t reduce( const uint32_t *pFirst, const uint32_t *pLast, uint32_t nInitial = 0 ) noexcept
	{
		if ( pFirst == pLast ) {
			return nInitial;
		}
		while ( pLast - pFirst >= 32 ) {
			const size_t nRemaining = static_cast<size_t>( pLast - pFirst );
			const uint32_t nCount = nRemaining > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( nRemaining );
			nInitial += SIRSIMD::getKernels().sumU32( pFirst, nCount );
			pFirst += nCount;
		}
		return accumulate( pFirst, pLast, nInitial );
	}
	static uint32_t reduce( uint32_t *pFirst, uint32_t *pLast, uint32_t nInitial = 0 ) noexcept
	{
		return reduce( static_cast<const uint32_t*>( pFirst ), static_cast<const uint32_t*>( pLast ), nInitial );
	}

	static uint64_t reduce( const uint64_t *pFirst, const uint64_t *pLast, uint64_t nInitial = 0 ) noexcept
	{
		if ( pFirst == pLast ) {
			return nInitial;
		}
		while ( pLast - pFirst >= 32 ) {
			const size_t nRemaining = static_cast<size_t>( pLast - pFirst );
			const uint32_t nCount = nRemaining > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( nRemaining );
			nInitial += SIRSIMD::getKernels().sumU64( pFirst, nCount );
			pFirst += nCount;
		}
		return accumulate( pFirst, pLast, nInitial );
	}
	static uint64_t reduce( uint64_t *pFirst, uint64_t *pLast, uint64_t nInitial = 0 ) noexcept
	{
		return reduce( static_cast<const uint64_t*>( pFirst ), static_cast<const uint64_t*>( pLast ), nInitial );
	}

	static float reduce( const float *pFirst, const float *pLast, float nInitial = 0 ) noexcept
	{
		if ( pFirst == pLast ) {
			return nInitial;
		}
		while ( pLast - pFirst >= 32 ) {
			const size_t nRemaining = static_cast<size_t>( pLast - pFirst );
			const uint32_t nCount = nRemaining > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( nRemaining );
			nInitial += SIRSIMD::getSumKernels().sumFloat( pFirst, nCount );
			pFirst += nCount;
		}
		return accumulate( pFirst, pLast, nInitial );
	}
	static float reduce( float *pFirst, float *pLast, float nInitial = 0 ) noexcept
	{
		return reduce( static_cast<const float*>( pFirst ), static_cast<const float*>( pLast ), nInitial );
	}

	static double reduce( const double *pFirst, const double *pLast, double nInitial = 0 ) noexcept
	{
		if ( pFirst == pLast ) {
			return nInitial;
		}
		while ( pLast - pFirst >= 32 ) {
			const size_t nRemaining = static_cast<size_t>( pLast - pFirst );
			const uint32_t nCount = nRemaining > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( nRemaining );
			nInitial += SIRSIMD::getKernels().sumDouble( pFirst, nCount );
			pFirst += nCount;
		}
		return accumulate( pFirst, pLast, nInitial );
	}
	static double reduce( double *pFirst, double *pLast, double nInitial = 0 ) noexcept
	{
		return reduce( static_cast<const double*>( pFirst ), static_cast<const double*>( pLast ), nInitial );
	}

	template <typename I, typename J, typename T, typename A = std::plus<>, typename B = std::multiplies<>>
	static constexpr T inner_product( I first, I last, J second, T value, A add = A{}, B multiply = B{} )
	{
		for ( ; first != last; ++first, ++second ) {
			value = add( value, multiply( *first, *second ) );
		}
		return value;
	}

	template <typename I, typename J, typename T, typename A = std::plus<>, typename B = std::multiplies<>>
	static constexpr T transform_reduce( I first, I last, J second, T value, A add = A{}, B multiply = B{} )
	{
		return inner_product( first, last, second, value, add, multiply );
	}

	template <typename I, typename T, typename A, typename U>
	static constexpr T transform_reduce( I first, I last, T value, A add, U transform )
	{
		for ( ; first != last; ++first ) {
			value = add( value, transform( *first ) );
		}
		return value;
	}

	template <typename I, typename O, typename F = std::plus<>>
	static constexpr O partial_sum( I first, I last, O output, F function = F{} )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		if ( first == last ) {
			return output;
		}
		typename std::iterator_traits<I>::value_type value( *first );
		*output = value;
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		++output;
		while ( ++first != last ) {
			value = function( value, *first );
			*output = value;
			if ( !SIROutputStatus<O>::succeeded( output ) ) {
				return output;
			}
			++output;
		}
		return output;
	}

	template <typename I, typename O, typename F = std::minus<>>
	static constexpr O adjacent_difference( I first, I last, O output, F function = F{} )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		if ( first == last ) {
			return output;
		}
		using T = typename std::iterator_traits<I>::value_type;
		T previous( *first );
		*output = previous;
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		++output;
		while ( ++first != last ) {
			T value( *first );
			*output = function( value, previous );
			if ( !SIROutputStatus<O>::succeeded( output ) ) {
				return output;
			}
			previous = std::move( value );
			++output;
		}
		return output;
	}

	template <typename I, typename O, typename T, typename F = std::plus<>>
	static constexpr O exclusive_scan( I first, I last, O output, T value, F function = F{} )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		for ( ; first != last; ++first, ++output ) {
			T next = function( value, *first );
			*output = value;
			if ( !SIROutputStatus<O>::succeeded( output ) ) {
				return output;
			}
			value = std::move( next );
		}
		return output;
	}

	template <typename I, typename O, typename F = std::plus<>>
	static constexpr O inclusive_scan( I first, I last, O output, F function = F{} )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		return partial_sum( first, last, output, function );
	}

	template <typename I, typename O, typename F, typename T>
	static constexpr O inclusive_scan( I first, I last, O output, F function, T value )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		for ( ; first != last; ++first, ++output ) {
			value = function( value, *first );
			*output = value;
			if ( !SIROutputStatus<O>::succeeded( output ) ) {
				return output;
			}
		}
		return output;
	}

	template <typename I, typename O, typename T, typename F, typename U>
	static constexpr O transform_exclusive_scan( I first, I last, O output, T value, F function, U transform )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		for ( ; first != last; ++first, ++output ) {
			T next = function( value, transform( *first ) );
			*output = value;
			if ( !SIROutputStatus<O>::succeeded( output ) ) {
				return output;
			}
			value = std::move( next );
		}
		return output;
	}

	template <typename I, typename O, typename F, typename U, typename T>
	static constexpr O transform_inclusive_scan( I first, I last, O output, F function, U transform, T value )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		for ( ; first != last; ++first, ++output ) {
			value = function( value, transform( *first ) );
			*output = value;
			if ( !SIROutputStatus<O>::succeeded( output ) ) {
				return output;
			}
		}
		return output;
	}

	template <typename I, typename O, typename F, typename U>
	static constexpr O transform_inclusive_scan( I first, I last, O output, F function, U transform )
	{
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		if ( first == last ) {
			return output;
		}
		using T = typename std::decay<typename std::invoke_result<U&, typename std::iterator_traits<I>::reference>::type>::type;
		T value = transform( *first );
		*output = value;
		if ( !SIROutputStatus<O>::succeeded( output ) ) {
			return output;
		}
		return transform_inclusive_scan( ++first, last, ++output, function, transform, value );
	}

	static uint32_t *scan_add( const uint32_t *pFirst, const uint32_t *pLast, uint32_t *pOutput, uint32_t nInitial, bool bExclusive ) noexcept
	{
		if ( pFirst == pLast ) {
			return pOutput;
		}
		while ( pLast - pFirst >= 32 ) {
			const size_t nRemaining = static_cast<size_t>( pLast - pFirst );
			const uint32_t nCount = nRemaining > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( nRemaining );
			nInitial = SIRSIMD::getKernels().scanU32( pFirst, pOutput, nCount, nInitial, bExclusive );
			pFirst += nCount;
			pOutput += nCount;
		}
		for ( ; pFirst != pLast; ++pFirst, ++pOutput ) {
			const uint32_t nNext = nInitial + *pFirst;
			*pOutput = bExclusive ? nInitial : nNext;
			nInitial = nNext;
		}
		return pOutput;
	}
	static uint32_t *inclusive_scan( const uint32_t *pFirst, const uint32_t *pLast, uint32_t *pOutput ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, 0, false );
	}
	static uint32_t *inclusive_scan( uint32_t *pFirst, uint32_t *pLast, uint32_t *pOutput ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, 0, false );
	}
	static uint32_t *exclusive_scan( const uint32_t *pFirst, const uint32_t *pLast, uint32_t *pOutput, uint32_t nInitial ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, nInitial, true );
	}
	static uint32_t *exclusive_scan( uint32_t *pFirst, uint32_t *pLast, uint32_t *pOutput, uint32_t nInitial ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, nInitial, true );
	}

	static uint64_t *scan_add( const uint64_t *pFirst, const uint64_t *pLast, uint64_t *pOutput, uint64_t nInitial, bool bExclusive ) noexcept
	{
		if ( pFirst == pLast ) {
			return pOutput;
		}
		while ( pLast - pFirst >= 32 ) {
			const size_t nRemaining = static_cast<size_t>( pLast - pFirst );
			const uint32_t nCount = nRemaining > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( nRemaining );
			nInitial = SIRSIMD::getKernels().scanU64( pFirst, pOutput, nCount, nInitial, bExclusive );
			pFirst += nCount;
			pOutput += nCount;
		}
		for ( ; pFirst != pLast; ++pFirst, ++pOutput ) {
			const uint64_t nNext = nInitial + *pFirst;
			*pOutput = bExclusive ? nInitial : nNext;
			nInitial = nNext;
		}
		return pOutput;
	}
	static uint64_t *inclusive_scan( const uint64_t *pFirst, const uint64_t *pLast, uint64_t *pOutput ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, 0, false );
	}
	static uint64_t *inclusive_scan( uint64_t *pFirst, uint64_t *pLast, uint64_t *pOutput ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, 0, false );
	}
	static uint64_t *exclusive_scan( const uint64_t *pFirst, const uint64_t *pLast, uint64_t *pOutput, uint64_t nInitial ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, nInitial, true );
	}
	static uint64_t *exclusive_scan( uint64_t *pFirst, uint64_t *pLast, uint64_t *pOutput, uint64_t nInitial ) noexcept
	{
		return scan_add( pFirst, pLast, pOutput, nInitial, true );
	}

	template <typename M, typename N>
	static constexpr typename std::common_type<M, N>::type gcd( M left, N right ) noexcept
	{
		return std::gcd( left, right );
	}

	template <typename M, typename N>
	static constexpr typename std::common_type<M, N>::type lcm( M left, N right ) noexcept
	{
		return std::lcm( left, right );
	}
};

#endif // __SIR_NUMERIC_ALGORITHMS_H__
