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

#ifndef __SIR_MATRIXVIEW_H__
#define __SIR_MATRIXVIEW_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/SIRMathConversions.h>
// Borrowed view over a real scalar array; strides in scalar elements.
// Both strides and the entire addressed range must be valid for that array.
template<typename T,uint32_t R,uint32_t C,SIRVectorSide Side=SIRVectorSide::Row> struct SIRMatrixView
{
	T* pData;
	ptrdiff_t nRowStride=C;
	ptrdiff_t nColumnStride=1;
};
template<typename T,uint32_t R,uint32_t C,SIRVectorSide Side> struct SIRMathIsView<SIRMatrixView<T,R,C,Side>> : std::true_type {};
template<typename T,uint32_t R,uint32_t C,SIRVectorSide Side> struct SIRMatrixTraits<SIRMatrixView<T,R,C,Side>>
{
	using ComponentType=std::remove_const_t<T>;
	static constexpr uint32_t Rows=R,Columns=C;
	static constexpr SIRVectorSide VectorSide=Side;
	static constexpr SIRMatrixLayout Layout=SIRMatrixLayout::Strided;
	static constexpr ComponentType get(const SIRMatrixView<T,R,C,Side>& rM,uint32_t i,uint32_t j) noexcept { return rM.pData[ptrdiff_t(i)*rM.nRowStride+ptrdiff_t(j)*rM.nColumnStride]; }
	template<typename U=T,std::enable_if_t<!std::is_const<U>::value,int> = 0>
	static constexpr void set(SIRMatrixView<T,R,C,Side>& rM,uint32_t i,uint32_t j,ComponentType value) noexcept { rM.pData[ptrdiff_t(i)*rM.nRowStride+ptrdiff_t(j)*rM.nColumnStride]=value; }
};
template<typename T,uint32_t R,uint32_t C,SIRVectorSide Side> constexpr SIRMatrixView<T,C,R,Side> transposeView(const SIRMatrixView<T,R,C,Side>& rM) noexcept
{
	return {rM.pData,rM.nColumnStride,rM.nRowStride};
}
#endif
