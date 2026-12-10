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

#ifndef __SIR_VECTORVIEW_H__
#define __SIR_VECTORVIEW_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/SIRMathTraits.h>
// Borrowed typed storage; stride is in scalar elements, not bytes.
template<typename T,size_t N> struct SIRVectorView
{
	T* pData;
	ptrdiff_t nStride = 1;
};
template<typename T,size_t N> struct SIRMathIsView<SIRVectorView<T,N>> : std::true_type {};
template<typename T,size_t N> struct SIRVectorTraits<SIRVectorView<T,N>>
{
	using ComponentType = std::remove_const_t<T>;
	static constexpr size_t Dimensions = N;
	static constexpr ComponentType get(const SIRVectorView<T,N>& rV,size_t i) noexcept { return rV.pData[ptrdiff_t(i)*rV.nStride]; }
	template<typename U=T,std::enable_if_t<!std::is_const<U>::value,int> = 0>
	static constexpr void set(SIRVectorView<T,N>& rV,size_t i,ComponentType value) noexcept { rV.pData[ptrdiff_t(i)*rV.nStride]=value; }
};
#endif
