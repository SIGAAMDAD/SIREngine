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

#ifndef __SIR_GLMADAPTER_H__
#define __SIR_GLMADAPTER_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/SIRMathConversions.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

template<glm::length_t N,typename T,glm::qualifier Q> struct SIRVectorTraits<glm::vec<N,T,Q>>
{
	using ComponentType=T;
	static constexpr size_t Dimensions=N;
	static constexpr T get(const glm::vec<N,T,Q>& rV,size_t i) noexcept { return rV[glm::length_t(i)]; }
	static constexpr void set(glm::vec<N,T,Q>& rV,size_t i,T value) noexcept { rV[glm::length_t(i)]=value; }
};
template<glm::length_t C,glm::length_t R,typename T,glm::qualifier Q> struct SIRMatrixTraits<glm::mat<C,R,T,Q>>
{
	using ComponentType=T;
	static constexpr uint32_t Rows=R,Columns=C;
	static constexpr SIRVectorSide VectorSide=SIRVectorSide::Column;
	static constexpr SIRMatrixLayout Layout=SIRMatrixLayout::ColumnMajor;
	static constexpr T get(const glm::mat<C,R,T,Q>& rM,uint32_t i,uint32_t j) noexcept { return rM[glm::length_t(j)][glm::length_t(i)]; }
	static constexpr void set(glm::mat<C,R,T,Q>& rM,uint32_t i,uint32_t j,T value) noexcept { rM[glm::length_t(j)][glm::length_t(i)]=value; }
};
template<typename T,glm::qualifier Q> struct SIRQuaternionTraits<glm::qua<T,Q>>
{
	using ComponentType=T;
	static constexpr T get(const glm::qua<T,Q>& rQ,uint32_t i) noexcept { return i==0?rQ.x:i==1?rQ.y:i==2?rQ.z:rQ.w; }
	static constexpr void set(glm::qua<T,Q>& rQ,uint32_t i,T value) noexcept
	{
		switch (i) { case 0:rQ.x=value;break;case 1:rQ.y=value;break;case 2:rQ.z=value;break;default:rQ.w=value;break; }
	}
};
#endif
