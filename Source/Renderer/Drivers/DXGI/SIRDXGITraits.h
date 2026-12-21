/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_DXGI_TRAITS_H__
#define __SIR_DXGI_TRAITS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/SIRRenderTypes.h>

template<typename TObjects, typename TEnumerations>
class SIRDXGITraits
{
public:
	using BaseTraits = SIRDXGITraits<TObjects, TEnumerations>;

	using Device = typename TObjects::Device;
	using Context = typename TObjects::Context;
	using Resource = typename TObjects::Resource;

	using Buffer = typename TObjects::Buffer;
	using Texture1D = typename TObjects::Texture1D;
	using Texture2D = typename TObjects::Texture2D;
	using Texture3D = typename TObjects::Texture3D;

	using VertexShader = typename TObjects::VertexShader;
	using PixelShader = typename TObjects::PixelShader;
	using GeometryShader = typename TObjects::GeometryShader;
	using HullShader = typename TObjects::HullShader;
	using DomainShader = typename TObjects::DomainShader;
	using ComputeShader = typename TObjects::ComputeShader;

	using ShaderResourceView = typename TObjects::ShaderResourceView;
	using UnorderedAccessView = typename TObjects::UnorderedAccessView;
	using RenderTargetView = typename TObjects::RenderTargetView;
	using DepthStencilView = typename TObjects::DepthStencilView;

	using SamplerState = typename TObjects::SamplerState;
	using RasterizerState = typename TObjects::RasterizerState;
	using DepthStencilState = typename TObjects::DepthStencilState;
	using BlendState = typename TObjects::BlendState;

	using InputLayout = typename TObjects::InputLayout;
	using Query = typename TObjects::Query;
	using Predicate = typename TObjects::Predicate;

	using Usage = typename TEnumerations::Usage;
	using MapType = typename TEnumerations::MapType;
	using Comparison = typename TEnumerations::Comparison;
	using Filter = typename TEnumerations::Filter;
	using AddressMode = typename TEnumerations::AddressMode;
	using BlendFactor = typename TEnumerations::BlendFactor;
	using BlendOperation = typename TEnumerations::BlendOperation;
	using StencilOperation = typename TEnumerations::StencilOperation;
	using CullMode = typename TEnumerations::CullMode;
	using FillMode = typename TEnumerations::FillMode;
	using PrimitiveTopology = typename TEnumerations::PrimitiveTopology;
};

template<typename TTraits>
class SIRIsDXGITraits
{
private:
	template<typename TObjects, typename TEnumerations>
	static std::true_type test( const SIRDXGITraits<TObjects, TEnumerations> * );

	static std::false_type test( ... );

public:
	static constexpr bool value = sizeof( test( static_cast<TTraits *>( nullptr ) ) ) == sizeof( std::true_type );
};

template<typename TTraits>
constexpr bool SIRIsDXGITraits_v = SIRIsDXGITraits<TTraits>::value;

#endif // __SIR_DXGI_TRAITS_H__
