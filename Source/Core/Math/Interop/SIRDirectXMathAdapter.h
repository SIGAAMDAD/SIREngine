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

#ifndef __SIR_DIRECTXMATHADAPTER_H__
#define __SIR_DIRECTXMATHADAPTER_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/SIRMathConversions.h>
#include <DirectXMath.h>

template<> struct SIRVectorTraits<DirectX::XMFLOAT2>
{
	using ComponentType=float;
	static constexpr size_t Dimensions=2;
	static float get(const DirectX::XMFLOAT2& rV,size_t i) noexcept { return i==0?rV.x:rV.y; }
	static void set(DirectX::XMFLOAT2& rV,size_t i,float value) noexcept
	{
		switch (i) { case 0:rV.x=value;break;default:rV.y=value;break; }
	}
};
template<> struct SIRVectorTraits<DirectX::XMFLOAT3>
{
	using ComponentType=float;
	static constexpr size_t Dimensions=3;
	static float get(const DirectX::XMFLOAT3& rV,size_t i) noexcept { return i==0?rV.x:i==1?rV.y:rV.z; }
	static void set(DirectX::XMFLOAT3& rV,size_t i,float value) noexcept
	{
		switch (i) { case 0:rV.x=value;break;case 1:rV.y=value;break;default:rV.z=value;break; }
	}
};
template<> struct SIRVectorTraits<DirectX::XMFLOAT4>
{
	using ComponentType=float;
	static constexpr size_t Dimensions=4;
	static float get(const DirectX::XMFLOAT4& rV,size_t i) noexcept { return i==0?rV.x:i==1?rV.y:i==2?rV.z:rV.w; }
	static void set(DirectX::XMFLOAT4& rV,size_t i,float value) noexcept
	{
		switch (i) { case 0:rV.x=value;break;case 1:rV.y=value;break;case 2:rV.z=value;break;default:rV.w=value;break; }
	}
};
template<> struct SIRMatrixTraits<DirectX::XMFLOAT3X3>
{
	using ComponentType=float;
	static constexpr uint32_t Rows=3,Columns=3;
	static constexpr SIRVectorSide VectorSide=SIRVectorSide::Row;
	static constexpr SIRMatrixLayout Layout=SIRMatrixLayout::RowMajor;
	static float get(const DirectX::XMFLOAT3X3& rM,uint32_t i,uint32_t j) noexcept { return rM(i,j); }
	static void set(DirectX::XMFLOAT3X3& rM,uint32_t i,uint32_t j,float value) noexcept { rM(i,j)=value; }
};
template<> struct SIRMatrixTraits<DirectX::XMFLOAT3X4>
{
	using ComponentType=float;
	static constexpr uint32_t Rows=3,Columns=4;
	static constexpr SIRVectorSide VectorSide=SIRVectorSide::Row;
	static constexpr SIRMatrixLayout Layout=SIRMatrixLayout::RowMajor;
	static float get(const DirectX::XMFLOAT3X4& rM,uint32_t i,uint32_t j) noexcept { return rM(i,j); }
	static void set(DirectX::XMFLOAT3X4& rM,uint32_t i,uint32_t j,float value) noexcept { rM(i,j)=value; }
};
template<> struct SIRMatrixTraits<DirectX::XMFLOAT4X3>
{
	using ComponentType=float;
	static constexpr uint32_t Rows=4,Columns=3;
	static constexpr SIRVectorSide VectorSide=SIRVectorSide::Row;
	static constexpr SIRMatrixLayout Layout=SIRMatrixLayout::RowMajor;
	static float get(const DirectX::XMFLOAT4X3& rM,uint32_t i,uint32_t j) noexcept { return rM(i,j); }
	static void set(DirectX::XMFLOAT4X3& rM,uint32_t i,uint32_t j,float value) noexcept { rM(i,j)=value; }
};
template<> struct SIRMatrixTraits<DirectX::XMFLOAT4X4>
{
	using ComponentType=float;
	static constexpr uint32_t Rows=4,Columns=4;
	static constexpr SIRVectorSide VectorSide=SIRVectorSide::Row;
	static constexpr SIRMatrixLayout Layout=SIRMatrixLayout::RowMajor;
	static float get(const DirectX::XMFLOAT4X4& rM,uint32_t i,uint32_t j) noexcept { return rM(i,j); }
	static void set(DirectX::XMFLOAT4X4& rM,uint32_t i,uint32_t j,float value) noexcept { rM(i,j)=value; }
};
template<uint32_t N> struct SIRDirectXVector
{
	static_assert(N>=1 && N<=4,"DirectX vector dimension");
	DirectX::XMVECTOR value=DirectX::XMVectorZero();
};
template<uint32_t N> struct SIRVectorTraits<SIRDirectXVector<N>>
{
	using ComponentType=float;
	static constexpr size_t Dimensions=N;
	static float get(const SIRDirectXVector<N>& rV,size_t i) noexcept { return DirectX::XMVectorGetByIndex(rV.value,i); }
	static void set(SIRDirectXVector<N>& rV,size_t i,float value) noexcept { rV.value=DirectX::XMVectorSetByIndex(rV.value,value,i); }
};
SIR_FORCEINLINE SIRMatrix4x4 fromDirectXMatrix(const DirectX::XMMATRIX& rM) noexcept
{
	DirectX::XMFLOAT4X4 stored;
	DirectX::XMStoreFloat4x4(&stored,rM);
	return transformCast<SIRMatrix4x4>(stored);
}
SIR_FORCEINLINE DirectX::XMMATRIX toDirectXMatrix(const SIRMatrix4x4& rM) noexcept
{
	const DirectX::XMFLOAT4X4 stored=transformCast<DirectX::XMFLOAT4X4>(rM);
	return DirectX::XMLoadFloat4x4(&stored);
}

#endif
