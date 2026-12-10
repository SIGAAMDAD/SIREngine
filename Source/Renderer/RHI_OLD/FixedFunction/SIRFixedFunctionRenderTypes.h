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

#ifndef __SIR_FIXED_FUNCTION_RENDER_TYPES_H__
#define __SIR_FIXED_FUNCTION_RENDER_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Common/SIRRenderCommonTypes.h"
#include <stdint.h>
#include <Core/Containers/Views/SIRSpan.h>

enum class SIRRenderFixedFeature : uint8_t
{
	VertexBuffer,
	IndexBuffer,
	BufferWithClientIndices,
	Index32,
	TextureCube,
	TextureRenderTarget,
	Stencil,
	SecondaryVertexColor,
	TextureTransform,
	TextureCoordinateGeneration,
	Scissor,
	SeparateAlphaBlend,
	ColorWriteMask,
	BlendEquation,
	OcclusionQuery,
	AnisotropicFilter,
	TextureCompressionBC,
	NormalNormalization,
	ClipPlane,
	MultisampledDrawable,
	DepthBias,
	SlopeScaledDepthBias
};

// Limits refer to the selected native fixed-function device, not API-wide maxima.
struct SIRRenderFixedLimits
{
	uint32_t nMaxTextureWidth;
	uint32_t nMaxTextureHeight;
	uint32_t nMaxTextureStages;
	uint32_t nMaxSimultaneousTextures;
	uint32_t nMaxTextureCoordSets;
	uint32_t nMaxActiveLights;
	uint32_t nMaxClipPlanes;
	uint32_t nMaxVerticesPerDraw;
	uint32_t nMaxIndicesPerDraw;
	uint32_t nMaxVertexIndex;
	uint32_t nMaxPrimitivesPerDraw;
	uint32_t nMaxVertexStride;
	uint32_t nMaxAnisotropy;
};

enum class SIRRenderFixedBufferKind : uint8_t
{
	Vertex,
	Index
};
enum class SIRRenderFixedBufferUsage : uint8_t
{
	Static,
	Dynamic
};
enum class SIRRenderFixedVertexColorFormat : uint8_t
{
	Absent,
	RGBA8,
	BGRA8
};

// Native interleaved XYZ/FVF-compatible layout. No implicit padding or repacking.
// Order: float3 position, optional float3 normal, diffuse, specular, then UV sets.
// Each present color is four bytes; each UV set contains 1..4 float32 values.
struct SIRRenderFixedVertexLayout
{
	bool bNormal;
	SIRRenderFixedVertexColorFormat eDiffuse;
	SIRRenderFixedVertexColorFormat eSpecular;
	uint8_t nTexCoordSets;
	uint8_t szTexCoordComponents[8];
};

struct SIRRenderFixedBufferDesc
{
	SIRRenderFixedBufferKind eKind;
	SIRRenderFixedBufferUsage eUsage;
	SIRRenderFixedVertexLayout vertexLayout; // Vertex only.
	SIRRenderIndexType eIndexType; // Index only.
	uint32_t nElementCount;
};

struct SIRRenderFixedClientVertices
{
	SIRRenderFixedVertexLayout layout;
	SIRSpan<const uint8_t> bytes;
};

struct SIRRenderFixedClientIndices
{
	SIRRenderIndexType eType;
	SIRSpan<const uint8_t> bytes;
};

// Indexed draws use indices relative to the selected vertex window.
struct SIRRenderFixedDraw
{
	SIRRenderPrimitiveTopology eTopology;
	uint32_t nFirstVertex;
	uint32_t nVertexCount;
};

struct SIRRenderFixedIndexedDraw
{
	SIRRenderFixedDraw vertices;
	uint32_t nFirstIndex;
	uint32_t nIndexCount;
};

struct SIRRenderFixedBufferUpdate
{
	uint32_t nFirstElement;
	SIRSpan<const uint8_t> bytes;
};

enum class SIRRenderFixedFormat : uint8_t
{
	Unknown,
	RGBA8,
	BGRA8,
	BGRX8,
	RGB565,
	ARGB1555,
	ARGB4444,
	DXT1,
	DXT3,
	DXT5,
	Depth16,
	Depth24Stencil8
};
enum class SIRRenderFixedTextureDimension : uint8_t
{
	Texture2D,
	Cube
};

struct SIRRenderFixedTextureDesc
{
	SIRRenderFixedTextureDimension eDimension;
	SIRRenderFixedFormat eFormat;
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nMipCount;
	bool bRenderTarget; // Additional native color-renderable usage; always sampleable.
};

struct SIRRenderFixedTextureSubresource
{
	uint32_t nMip;
	uint32_t nFace; // 0 for 2D; +X,-X,+Y,-Y,+Z,-Z for cube.
};

struct SIRRenderFixedTextureUpload
{
	SIRRenderFixedTextureSubresource subresource;
	uint32_t nRowPitch;
	SIRSpan<const uint8_t> bytes;
};

struct SIRRenderFixedTargetDesc
{
	SIRRenderFixedFormat eDepthStencilFormat; // Unknown means no depth/stencil.
};

struct SIRRenderFixedDrawableInfo
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nSamples;
	SIRRenderFixedFormat eColorFormat;
	SIRRenderFixedFormat eDepthStencilFormat;
};

struct SIRRenderFixedColor
{
	float szRGBA[4];
};

struct SIRRenderFixedSampler
{
	SIRRenderAddressMode eU;
	SIRRenderAddressMode eV;
	SIRRenderAddressMode eW;
	SIRRenderFilter eMin;
	SIRRenderFilter eMag;
	SIRRenderMipFilter eMip;
	uint32_t nAnisotropy; // 1 disables anisotropy.
	uint32_t nBorderRGBA; // Logical 0xRRGGBBAA.
};
// Source operands are the current texture sample, previous stage result,
// primary interpolated color, or a single global texture factor.
enum class SIRRenderFixedTextureArg : uint8_t
{
	Texture,
	Current,
	Diffuse,
	Factor
};
enum class SIRRenderFixedOperandMode : uint8_t
{
	Color,
	OneMinusColor,
	Alpha,
	OneMinusAlpha
};
enum class SIRRenderFixedTextureOp : uint8_t
{
	Select,
	Modulate,
	Add,
	AddSigned,
	Subtract,
	Interpolate,
	Dot3RGB,
	Dot3RGBA
};

struct SIRRenderFixedTextureOperand
{
	SIRRenderFixedTextureArg eSource;
	SIRRenderFixedOperandMode eMode;
};

struct SIRRenderFixedCombine
{
	SIRRenderFixedTextureOp eOperation;
	SIRRenderFixedTextureOperand szArgs[3];
	uint8_t nScale; // 1, 2 or 4; exact native combinations only.
};
enum class SIRRenderFixedTexCoordSource : uint8_t
{
	VertexSet,
	SphereMap,
	CameraNormal,
	CameraPosition,
	ReflectionVector
};

struct SIRRenderFixedTextureStage
{
	SIRRenderFixedCombine color;
	SIRRenderFixedCombine alpha;
	SIRRenderFixedTexCoordSource eTexCoords;
	uint8_t nTexCoordSet;
};

struct SIRRenderMatrix4
{
	float szValues[16]; // Column-major, column-vector convention.
};

struct SIRRenderFixedTransforms
{
	SIRRenderMatrix4 world;
	SIRRenderMatrix4 view;
	SIRRenderMatrix4 projection;
};

struct SIRRenderFixedTextureTransform
{
	SIRRenderMatrix4 matrix;
	uint8_t nOutputComponents; // 1..4, validated with the input format.
	bool bProjected;
	bool bEnabled;
};

enum class SIRRenderFixedLightType : uint8_t
{
	Directional,
	Point,
	Spot
};
enum class SIRRenderFixedSpotModel : uint8_t
{
	CosinePower,
	ConeFalloff
};

struct SIRRenderFixedLight
{
	SIRRenderFixedLightType eType;
	SIRRenderFixedSpotModel eSpotModel;
	SIRRenderFixedColor ambient;
	SIRRenderFixedColor diffuse;
	SIRRenderFixedColor specular;
	float szPosition[3]; // World-space.
	float szDirection[3]; // Normalized direction of emitted light.
	float fConstantAttenuation;
	float fLinearAttenuation;
	float fQuadraticAttenuation;
	float fRange; // D3D finite cutoff; 0 requests native unbounded GL behavior.
	float fInnerHalfAngle; // Radians; ConeFalloff only.
	float fOuterHalfAngle; // Radians.
	float fExponent; // GL exponent or D3D falloff, selected by spot model.
};

struct SIRRenderFixedMaterial
{
	SIRRenderFixedColor ambient;
	SIRRenderFixedColor diffuse;
	SIRRenderFixedColor specular;
	SIRRenderFixedColor emissive;
	float fShininess;
};
enum class SIRRenderFixedMaterialSource : uint8_t
{
	Material,
	VertexAmbientAndDiffuse
};

struct SIRRenderFixedLightingState
{
	SIRRenderFixedColor globalAmbient;
	SIRRenderFixedMaterialSource eMaterialSource;
	bool bEnabled;
	bool bLocalViewer;
	bool bSpecular;
	bool bNormalizeNormals;
};
enum class SIRRenderFixedFogMode : uint8_t
{
	None,
	Linear,
	Exponential,
	ExponentialSquared
};
enum class SIRRenderFixedFogSource : uint8_t
{
	NativeDepth,
	VertexDepth,
	VertexRange,
	TableDepth
};

struct SIRRenderFixedFog
{
	SIRRenderFixedFogMode eMode;
	SIRRenderFixedFogSource eSource;
	SIRRenderFixedColor color;
	float fStart;
	float fEnd;
	float fDensity;
};

struct SIRRenderFixedClipPlane
{
	float szEquation[4]; // World-space Ax+By+Cz+D >= 0 is retained.
};

enum class SIRRenderFixedFillMode : uint8_t
{
	Solid,
	Wireframe,
	Point
};
enum class SIRRenderFixedShadeMode : uint8_t
{
	Flat,
	Gouraud
};

struct SIRRenderFixedRasterState
{
	SIRRenderCullMode eCull;
	SIRRenderFrontFace eFrontFace;
	SIRRenderFixedFillMode eFill;
	SIRRenderFixedShadeMode eShade;
	bool bDither;
	float fDepthBias{}; // Native constant-bias units; zero disables.
	float fSlopeScaledDepthBias{}; // Native slope convention; capability-gated.
};

struct SIRRenderFixedDepthStencilState
{
	bool bDepthTest;
	bool bDepthWrite;
	bool bStencilTest;
	SIRRenderCompareOp eDepthCompare;
	SIRRenderCompareOp eStencilCompare;
	SIRRenderStencilOp eStencilFail;
	SIRRenderStencilOp eDepthFail;
	SIRRenderStencilOp eStencilPass;
	uint32_t nStencilReference;
	uint32_t nStencilReadMask;
	uint32_t nStencilWriteMask;
};

struct SIRRenderFixedAlphaTest
{
	bool bEnabled;
	SIRRenderCompareOp eCompare;
	uint8_t nReference; // Native D3D precision; GL receives reference / 255.
};

struct SIRRenderFixedBlendState
{
	bool bEnabled;
	bool bSeparateAlpha;
	SIRRenderBlendFactor eSrcColor;
	SIRRenderBlendFactor eDstColor;
	SIRRenderBlendOp eColorOp;
	SIRRenderBlendFactor eSrcAlpha;
	SIRRenderBlendFactor eDstAlpha;
	SIRRenderBlendOp eAlphaOp;
	uint8_t nColorWriteMask; // RGBA bits 0..3; 0xF writes all.
};

struct SIRRenderFixedRect
{
	uint32_t nX;
	uint32_t nY;
	uint32_t nWidth;
	uint32_t nHeight;
};

struct SIRRenderFixedViewport
{
	SIRRenderFixedRect rect;
	float fMinDepth;
	float fMaxDepth;
};

struct SIRRenderFixedClear
{
	bool bColor;
	bool bDepth;
	bool bStencil;
	SIRRenderFixedColor color;
	float fDepth;
	uint32_t nStencil;
};

#endif // __SIR_FIXED_FUNCTION_RENDER_TYPES_H__
