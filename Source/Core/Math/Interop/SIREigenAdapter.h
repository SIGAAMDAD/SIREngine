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

#ifndef __SIR_EIGENADAPTER_H__
#define __SIR_EIGENADAPTER_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/SIRMathConversions.h>
#include <Eigen/Core>

template<typename T,int R,int C,int O,int MR,int MC> struct SIRMatrixTraits<Eigen::Matrix<T,R,C,O,MR,MC>,std::enable_if_t<(R>0 && C>0)>>
{
	using ComponentType=T;
	using Matrix=Eigen::Matrix<T,R,C,O,MR,MC>;
	static constexpr uint32_t Rows=R,Columns=C;
	static constexpr SIRVectorSide VectorSide=SIRVectorSide::Column;
	static constexpr SIRMatrixLayout Layout=(O & Eigen::RowMajor) ? SIRMatrixLayout::RowMajor : SIRMatrixLayout::ColumnMajor;
	static T get(const Matrix& rM,uint32_t i,uint32_t j) noexcept { return rM(i,j); }
	static void set(Matrix& rM,uint32_t i,uint32_t j,T value) noexcept { rM(i,j)=value; }
};
template<typename T,int R,int C,int O,int MR,int MC> struct SIRVectorTraits<Eigen::Matrix<T,R,C,O,MR,MC>,std::enable_if_t<(R>0 && C>0 && (R==1 || C==1))>>
{
	using ComponentType=T;
	using Vector=Eigen::Matrix<T,R,C,O,MR,MC>;
	static constexpr size_t Dimensions=R*C;
	static T get(const Vector& rV,size_t i) noexcept { return rV(Eigen::Index(i)); }
	static void set(Vector& rV,size_t i,T value) noexcept { rV(Eigen::Index(i))=value; }
};
#endif
