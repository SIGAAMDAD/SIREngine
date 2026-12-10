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

#ifndef __SIR_MATHCONVERSIONS_H__
#define __SIR_MATHCONVERSIONS_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/SIRMathTraits.h>
#include <Core/Math/Matrices/SIRMatrixMath.h>

enum class SIRMatrixLayout : uint8_t { RowMajor,ColumnMajor,Strided,Opaque };
template<typename M> struct SIRMatrixTraits<M,std::void_t<typename M::component_type,std::integral_constant<uint32_t,M::Rows>,std::integral_constant<uint32_t,M::Columns>>>
{
	using ComponentType=typename M::component_type;
	static constexpr uint32_t Rows=M::Rows,Columns=M::Columns;
	static constexpr SIRVectorSide VectorSide=SIRVectorSide::Row;
	static constexpr SIRMatrixLayout Layout=SIRMatrixLayout::RowMajor;
	static constexpr ComponentType get(const M& rM,uint32_t i,uint32_t j) noexcept { return rM[i][j]; }
	static constexpr void set(M& rM,uint32_t i,uint32_t j,ComponentType value) noexcept { rM[i][j]=value; }
};
template<typename T> struct SIRQuaternionTraits<SIRQuatBase<T>>
{
	using ComponentType=T;
	static constexpr T get(const SIRQuatBase<T>& rQ,uint32_t i) noexcept { return rQ[i]; }
	static constexpr void set(SIRQuatBase<T>& rQ,uint32_t i,T value) noexcept { rQ[i]=value; }
};
template<typename Out,typename In> constexpr void copyMatrix(Out& rOut,const In& rInput) noexcept
{
	using Src=SIRMatrixTraits<In>;
	using Dst=SIRMatrixTraits<Out>;
	static_assert(Src::Rows==Dst::Rows && Src::Columns==Dst::Columns,"matrix dimension mismatch");
	for (uint32_t i=0;i<Dst::Rows;++i) {
		for (uint32_t j=0;j<Dst::Columns;++j) { Dst::set(rOut,i,j,scalarCast<typename Dst::ComponentType>(Src::get(rInput,i,j))); }
	}
}
template<typename Out,typename In> constexpr Out matrixCast(const In& rInput) noexcept
{
	static_assert(!SIRMathIsView<Out>::value,"use copyMatrix with an initialized output view");
	Out out{};
	copyMatrix(out,rInput);
	return out;
}
template<typename Out,typename In> constexpr Out transformCast(const In& rInput) noexcept
{
	static_assert(!SIRMathIsView<Out>::value,"owning matrix destination required");
	using Src=SIRMatrixTraits<In>;
	using Dst=SIRMatrixTraits<Out>;
	if constexpr (Src::VectorSide==Dst::VectorSide) { return matrixCast<Out>(rInput); }
	else {
		static_assert(Src::Rows==Dst::Columns && Src::Columns==Dst::Rows,"transposed matrix dimensions required");
		Out out{};
		for (uint32_t i=0;i<Dst::Rows;++i) {
			for (uint32_t j=0;j<Dst::Columns;++j) { Dst::set(out,i,j,scalarCast<typename Dst::ComponentType>(Src::get(rInput,j,i))); }
		}
		return out;
	}
}
template<typename Out,typename In> constexpr Out quaternionCast(const In& rInput) noexcept
{
	using Src=SIRQuaternionTraits<In>;
	using Dst=SIRQuaternionTraits<Out>;
	Out out{};
	for (uint32_t i=0;i<4;++i) { Dst::set(out,i,scalarCast<typename Dst::ComponentType>(Src::get(rInput,i))); }
	return out;
}
template<typename A,typename B,typename T=std::common_type_t<typename SIRMatrixTraits<A>::ComponentType,typename SIRMatrixTraits<B>::ComponentType>>
constexpr SIRMatrixBase<void,SIRMatrixTraits<A>::Rows,SIRMatrixTraits<B>::Columns,T> multiply(const A& rA,const B& rB) noexcept
{
	using TA=SIRMatrixTraits<A>;
	using TB=SIRMatrixTraits<B>;
	static_assert(TA::Columns==TB::Rows,"matrix multiplication dimensions");
	static_assert(std::is_floating_point<T>::value,"generic matrix product currently supports floating scalars");
	SIRMatrixBase<void,TA::Rows,TB::Columns,T> out;
	for (uint32_t i=0;i<TA::Rows;++i) {
		for (uint32_t j=0;j<TB::Columns;++j) {
			for (uint32_t k=0;k<TA::Columns;++k) { out[i][j]+=T(TA::get(rA,i,k))*T(TB::get(rB,k,j)); }
		}
	}
	return out;
}
template<typename V,typename M,typename T=std::common_type_t<SIRVectorComponent<V>,typename SIRMatrixTraits<M>::ComponentType>>
constexpr SIRVecBase<T,SIRMatrixTraits<M>::Columns> multiplyRow(const V& rV,const M& rM) noexcept
{
	using VT=SIRVectorTraits<V>;
	using MT=SIRMatrixTraits<M>;
	static_assert(VT::Dimensions==MT::Rows,"row vector dimension mismatch");
	static_assert(std::is_floating_point<T>::value,"generic row product currently supports floating scalars");
	SIRVecBase<T,MT::Columns> out;
	for (uint32_t j=0;j<MT::Columns;++j) {
		for (uint32_t i=0;i<MT::Rows;++i) { out[j]+=T(VT::get(rV,i))*T(MT::get(rM,i,j)); }
	}
	return out;
}
template<typename T,size_t N,typename D,uint32_t C> constexpr SIRVecBase<T,C> operator*(const SIRVecBase<T,N,D>& rV,const SIRMatrixBase<void,uint32_t(N),C,T>& rM) noexcept
{
	return multiplyRow(rV,rM);
}
constexpr SIRVec3 operator*(const SIRVec4& rV,const SIRMatrix4x3& rM) noexcept { return vectorCast<SIRVec3>(multiplyRow(rV,rM)); }
constexpr SIRVec4 operator*(const SIRVec3& rV,const SIRMatrix3x4& rM) noexcept { return vectorCast<SIRVec4>(multiplyRow(rV,rM)); }
struct alignas(16) SIRPackedAffine3x4
{
	float szCoefficients[3][4];
};
static_assert(sizeof(SIRPackedAffine3x4)==48,"packed affine layout");
SIR_FORCEINLINE SIRPackedAffine3x4 packAffine(const SIRMatrix4x3& rM) noexcept
{
	SIRPackedAffine3x4 out{};
	for (uint32_t i=0;i<3;++i) { for (uint32_t j=0;j<4;++j) { out.szCoefficients[i][j]=rM[j][i]; } }
	return out;
}
SIR_FORCEINLINE SIRVec3 transformPoint(const SIRPackedAffine3x4& rM,const SIRVec3& rV) noexcept
{
	SIRVec3 out;
	for (uint32_t i=0;i<3;++i) {
		out[i]=rV.x*rM.szCoefficients[i][0]+rV.y*rM.szCoefficients[i][1]+rV.z*rM.szCoefficients[i][2]+rM.szCoefficients[i][3];
	}
	return out;
}
#endif
