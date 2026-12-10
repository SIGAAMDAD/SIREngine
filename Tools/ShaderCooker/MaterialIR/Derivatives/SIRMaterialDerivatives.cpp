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

#include <Tools/ShaderCooker/MaterialIR/Derivatives/SIRMaterialDerivatives.h>

#include <cmath>
#include <stdio.h>
#include <string.h>

static bool sirDerivativeFinite( const SIRMaterialGradient& gradient ) noexcept
{
	if ( gradient.nComponents == 0 || gradient.nComponents > 4 ) {
		return false;
	}
	for ( uint32_t i = 0; i < gradient.nComponents; ++i ) {
		if ( !std::isfinite( gradient.szValue[i] ) || !std::isfinite( gradient.szDdx[i] ) || !std::isfinite( gradient.szDdy[i] ) ) {
			return false;
		}
	}

	return true;
}

static bool sirDerivativeVertexFinite( const SIRMaterialScreenVertex& vertex ) noexcept
{
	return std::isfinite( vertex.fScreenX ) && std::isfinite( vertex.fScreenY ) && std::isfinite( vertex.fU ) &&
	       std::isfinite( vertex.fV ) && std::isfinite( vertex.fReciprocalW ) && vertex.fReciprocalW > 0.0;
}

SIRShaderCookResult sirMaterialTriangleUVGradients( const SIRMaterialTriangleSample& input, SIRMaterialGradient *pOutput ) noexcept
{
	if ( pOutput == nullptr || !std::isfinite( input.fScreenX ) || !std::isfinite( input.fScreenY ) ) {
		return SIRShaderCookResult::InvalidArgument;
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( !sirDerivativeVertexFinite( input.vertices[i] ) ) {
			return SIRShaderCookResult::InvalidArgument;
		}
	}
	const SIRMaterialScreenVertex& a = input.vertices[0];
	const SIRMaterialScreenVertex& b = input.vertices[1];
	const SIRMaterialScreenVertex& c = input.vertices[2];
	const double fABX = b.fScreenX - a.fScreenX;
	const double fABY = b.fScreenY - a.fScreenY;
	const double fACX = c.fScreenX - a.fScreenX;
	const double fACY = c.fScreenY - a.fScreenY;
	const double fArea = fABX * fACY - fACX * fABY;
	const double fExtent =
	    std::fmax( 1.0, std::fmax( std::fmax( std::fabs( fABX ), std::fabs( fABY ) ), std::fmax( std::fabs( fACX ), std::fabs( fACY ) ) ) );
	if ( !std::isfinite( fArea ) || std::fabs( fArea ) <= 1e-12 * fExtent * fExtent ) {
		*pOutput = {};
		return SIRShaderCookResult::Unsupported;
	}
	const double fL1 = ( ( input.fScreenX - a.fScreenX ) * fACY - ( input.fScreenY - a.fScreenY ) * fACX ) / fArea;
	const double fL2 = ( fABX * ( input.fScreenY - a.fScreenY ) - fABY * ( input.fScreenX - a.fScreenX ) ) / fArea;
	const double fL0 = 1.0 - fL1 - fL2;
	const double szL[3] = { fL0, fL1, fL2 };
	const double szDx[3] = { ( b.fScreenY - c.fScreenY ) / fArea, fACY / fArea, -fABY / fArea };
	const double szDy[3] = { ( c.fScreenX - b.fScreenX ) / fArea, -fACX / fArea, fABX / fArea };
	// Perspective division is homogeneous in reciprocal-W. Normalizing
	// before accumulation avoids rejecting the same triangle at large W.
	const double fMaxReciprocalW = std::fmax( a.fReciprocalW, std::fmax( b.fReciprocalW, c.fReciprocalW ) );
	double fQ = 0.0;
	double fQx = 0.0;
	double fQy = 0.0;
	double szN[2] = {};
	double szNx[2] = {};
	double szNy[2] = {};
	for ( uint32_t i = 0; i < 3; ++i ) {
		const double fW = input.vertices[i].fReciprocalW / fMaxReciprocalW;
		const double szUV[2] = { input.vertices[i].fU, input.vertices[i].fV };
		fQ += szL[i] * fW;
		fQx += szDx[i] * fW;
		fQy += szDy[i] * fW;
		for ( uint32_t j = 0; j < 2; ++j ) {
			szN[j] += szL[i] * fW * szUV[j];
			szNx[j] += szDx[i] * fW * szUV[j];
			szNy[j] += szDy[i] * fW * szUV[j];
		}
	}
	if ( !std::isfinite( fQ ) || fQ <= 1e-15 ) {
		*pOutput = {};
		return SIRShaderCookResult::Unsupported;
	}
	SIRMaterialGradient result = {};
	result.nComponents = 2;
	result.bValid = true;
	for ( uint32_t j = 0; j < 2; ++j ) {
		result.szValue[j] = szN[j] / fQ;
		result.szDdx[j] = ( szNx[j] - result.szValue[j] * fQx ) / fQ;
		result.szDdy[j] = ( szNy[j] - result.szValue[j] * fQy ) / fQ;
	}
	if ( !sirDerivativeFinite( result ) ) {
		*pOutput = {};
		return SIRShaderCookResult::Unsupported;
	}
	*pOutput = result;
	return SIRShaderCookResult::Ok;
}

static uint32_t sirDerivativeNodeWidth( SIRMaterialIRType eType ) noexcept
{
	if ( eType >= SIRMaterialIRType::Float && eType <= SIRMaterialIRType::Float4 ) {
		return ( uint32_t )eType;
	}
	return eType == SIRMaterialIRType::Bool ? 1U : 0U;
}

static bool sirDerivativeValidInput( const SIRMaterialGradientEval& input, uint16_t iIndex, uint32_t nComponents ) noexcept
{
	return iIndex < input.nPriorCount && input.pPrior[iIndex].nComponents == nComponents && sirDerivativeFinite( input.pPrior[iIndex] );
}

SIRShaderCookResult sirMaterialPropagateGradients( const SIRMaterialGradientEval& input, SIRMaterialGradient *pOutput ) noexcept
{
	if ( pOutput == nullptr || input.pNode == nullptr || ( input.nPriorCount != 0 && input.pPrior == nullptr ) ) {
		return SIRShaderCookResult::InvalidArgument;
	}
	const SIRMaterialIRNode& node = *input.pNode;
	const uint32_t nWidth = sirDerivativeNodeWidth( node.eType );
	if ( nWidth == 0 ) {
		return SIRShaderCookResult::Unsupported;
	}
	if ( node.eOp == SIRMaterialIROp::Constant || node.eOp == SIRMaterialIROp::Parameter ) {
		// The caller seeds authored constants or dynamic parameters, along
		// with their known gradients, before requesting propagation.
		return pOutput->nComponents == nWidth && sirDerivativeFinite( *pOutput ) ? SIRShaderCookResult::Ok : SIRShaderCookResult::InvalidArgument;
	}
	const uint32_t nA = node.iA;
	const uint32_t nB = node.iB;
	const uint32_t nC = node.iC;
	SIRMaterialGradient result = {};
	result.nComponents = nWidth;
	switch ( node.eOp ) {
	case SIRMaterialIROp::Add:
	case SIRMaterialIROp::Multiply:
		if ( !sirDerivativeValidInput( input, node.iA, nWidth ) || !sirDerivativeValidInput( input, node.iB, nWidth ) ) {
			return SIRShaderCookResult::InvalidArgument;
		}
		result.bValid = input.pPrior[nA].bValid && input.pPrior[nB].bValid;
		result.bDiscontinuous = input.pPrior[nA].bDiscontinuous || input.pPrior[nB].bDiscontinuous;
		for ( uint32_t i = 0; i < nWidth; ++i ) {
			const double fA = input.pPrior[nA].szValue[i];
			const double fB = input.pPrior[nB].szValue[i];
			if ( node.eOp == SIRMaterialIROp::Add ) {
				result.szValue[i] = fA + fB;
				result.szDdx[i] = input.pPrior[nA].szDdx[i] + input.pPrior[nB].szDdx[i];
				result.szDdy[i] = input.pPrior[nA].szDdy[i] + input.pPrior[nB].szDdy[i];
			} else {
				result.szValue[i] = fA * fB;
				result.szDdx[i] = fA * input.pPrior[nB].szDdx[i] + fB * input.pPrior[nA].szDdx[i];
				result.szDdy[i] = fA * input.pPrior[nB].szDdy[i] + fB * input.pPrior[nA].szDdy[i];
			}
		}
		break;
	case SIRMaterialIROp::StaticSwitch:
		if ( !sirDerivativeValidInput( input, node.iA, nWidth ) || !sirDerivativeValidInput( input, node.iB, nWidth ) ||
		     node.nSwitchBit == 0 || ( node.nSwitchBit & ( node.nSwitchBit - 1 ) ) != 0 ) {
			return SIRShaderCookResult::InvalidArgument;
		}
		result = input.pPrior[( input.nEnabledSwitches & node.nSwitchBit ) != 0 ? nA : nB];
		break;
	case SIRMaterialIROp::Select: {
		if ( !sirDerivativeValidInput( input, node.iA, 1 ) || !sirDerivativeValidInput( input, node.iB, nWidth ) ||
		     !sirDerivativeValidInput( input, node.iC, nWidth ) ) {
			return SIRShaderCookResult::InvalidArgument;
		}
		const SIRMaterialGradient& condition = input.pPrior[nA];
		result = input.pPrior[condition.szValue[0] != 0.0 ? nB : nC];
		const bool bUniform = condition.bValid && !condition.bDiscontinuous && condition.szDdx[0] == 0.0 && condition.szDdy[0] == 0.0;
		result.bValid = result.bValid && bUniform;
		result.bDiscontinuous = result.bDiscontinuous || !bUniform;
		break;
	}
	case SIRMaterialIROp::Output:
		if ( !sirDerivativeValidInput( input, node.iA, nWidth ) ) {
			return SIRShaderCookResult::InvalidArgument;
		}
		result = input.pPrior[nA];
		break;
	case SIRMaterialIROp::Sample2D:
		if ( nWidth != 4 || node.iB >= input.nPriorCount || !sirDerivativeValidInput( input, node.iB, 2 ) ||
		     node.iA >= input.nPriorCount ) {
			return SIRShaderCookResult::InvalidArgument;
		}
		// SampleGrad is emitted separately for this node. A texture's
		// output derivative requires its partials/texture samples, so
		// downstream arithmetic must use explicit fallback if needed.
		result = *pOutput;
		result.nComponents = 4;
		result.bValid = false;
		result.bDiscontinuous = input.pPrior[nB].bDiscontinuous;
		break;
	default:
		return SIRShaderCookResult::Unsupported;
	}
	if ( !sirDerivativeFinite( result ) ) {
		return SIRShaderCookResult::Unsupported;
	}
	*pOutput = result;
	return SIRShaderCookResult::Ok;
}

SIRShaderCookResult sirMaterialTriplanarGradients( const SIRMaterialGradient& worldPosition,
                                                     SIRMaterialTriplanarGradients *pOutput ) noexcept
{
	if ( pOutput == nullptr || worldPosition.nComponents < 3 || !sirDerivativeFinite( worldPosition ) ) {
		return SIRShaderCookResult::InvalidArgument;
	}
	SIRMaterialTriplanarGradients result = {};
	SIRMaterialGradient *szAxes[3] = { &result.xy, &result.xz, &result.yz };
	const uint32_t szCoord[3][2] = { { 0, 1 }, { 0, 2 }, { 1, 2 } };
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		SIRMaterialGradient& uv = *szAxes[iAxis];
		uv.nComponents = 2;
		uv.bValid = worldPosition.bValid;
		uv.bDiscontinuous = worldPosition.bDiscontinuous;
		for ( uint32_t i = 0; i < 2; ++i ) {
			const uint32_t j = szCoord[iAxis][i];
			uv.szValue[i] = worldPosition.szValue[j];
			uv.szDdx[i] = worldPosition.szDdx[j];
			uv.szDdy[i] = worldPosition.szDdy[j];
		}
	}
	*pOutput = result;
	return SIRShaderCookResult::Ok;
}

SIRShaderCookResult sirMaterialPlanTextureSample( const SIRMaterialGradient& uv, const SIRMaterialTextureFootprint& texture,
                                                    SIRMaterialSamplePlan *pOutput ) noexcept
{
	if ( pOutput == nullptr || texture.nWidth == 0 || texture.nHeight == 0 || texture.nMaximumMip > 31 || texture.nReserved != 0 ||
	     uv.nComponents != 2 || !sirDerivativeFinite( uv ) ) {
		return SIRShaderCookResult::InvalidArgument;
	}
	SIRMaterialSamplePlan result = {};
	if ( !uv.bValid || uv.bDiscontinuous ) {
		result.eMode = SIRMaterialSampleMode::ExplicitLod;
		result.fAnisotropy = 1.0;
		*pOutput = result;
		return SIRShaderCookResult::Ok;
	}
	// The SVD of the texture-space 2x2 Jacobian gives the actual
	// anisotropic ellipse. SIRColumn lengths alone are wrong for shear.
	const double fUx = uv.szDdx[0] * texture.nWidth;
	const double fVx = uv.szDdx[1] * texture.nHeight;
	const double fUy = uv.szDdy[0] * texture.nWidth;
	const double fVy = uv.szDdy[1] * texture.nHeight;
	const double fXX = fUx * fUx + fVx * fVx;
	const double fYY = fUy * fUy + fVy * fVy;
	const double fXY = fUx * fUy + fVx * fVy;
	const double fTrace = fXX + fYY;
	const double fDiscriminant = std::hypot( fXX - fYY, 2.0 * fXY );
	const double fMajorSquared = 0.5 * ( fTrace + fDiscriminant );
	const double fDeterminant = fUx * fVy - fUy * fVx;
	const double fMinorSquared = fMajorSquared > 0.0 ? ( fDeterminant * fDeterminant ) / fMajorSquared : 0.0;
	if ( !std::isfinite( fMajorSquared ) || !std::isfinite( fMinorSquared ) || fMajorSquared < 0.0 || fMinorSquared < 0.0 ) {
		return SIRShaderCookResult::Unsupported;
	}
	result.eMode = SIRMaterialSampleMode::Gradient;
	result.bDerivativeValid = true;
	result.fMajorAxis = std::sqrt( fMajorSquared );
	result.fMinorAxis = std::sqrt( fMinorSquared );
	result.fAnisotropy = result.fMajorAxis / std::fmax( result.fMinorAxis, 1e-12 );
	result.fMipLevel = std::fmax( 0.0, std::fmin( ( double )texture.nMaximumMip, std::log2( std::fmax( result.fMajorAxis, 1.0 ) ) ) );
	if ( !std::isfinite( result.fAnisotropy ) || !std::isfinite( result.fMipLevel ) ) {
		return SIRShaderCookResult::Unsupported;
	}
	*pOutput = result;
	return SIRShaderCookResult::Ok;
}

static bool sirDerivativeIdentifier( const char *pszName ) noexcept
{
	if ( pszName == nullptr ) {
		return false;
	}
	uint32_t nLength = 0;
	for ( ; nLength < 64 && pszName[nLength] != 0; ++nLength ) {
		const unsigned char c = ( unsigned char )pszName[nLength];
		const bool bLetter = ( c >= 'A' && c <= 'Z' ) || ( c >= 'a' && c <= 'z' );
		const bool bDigit = c >= '0' && c <= '9';
		if ( !bLetter && c != '_' && ( nLength == 0 || !bDigit ) ) {
			return false;
		}
	}
	return nLength != 0 && nLength < 64;
}

SIRShaderCookResult sirMaterialEmitSampleHLSL( const SIRMaterialSampleHLSL& input, char *pszOutput, uint32_t nCapacity,
                                                 uint32_t *pRequiredBytes ) noexcept
{
	if ( pRequiredBytes == nullptr || !sirDerivativeIdentifier( input.pszTexture ) || !sirDerivativeIdentifier( input.pszSampler ) ||
	     !sirDerivativeIdentifier( input.pszUV ) ||
	     ( input.eMode != SIRMaterialSampleMode::Gradient && input.eMode != SIRMaterialSampleMode::ExplicitLod ) ||
	     ( input.eMode == SIRMaterialSampleMode::Gradient &&
	       ( !sirDerivativeIdentifier( input.pszDdx ) || !sirDerivativeIdentifier( input.pszDdy ) ) ) ) {
		return SIRShaderCookResult::InvalidArgument;
	}
	const bool bGradient = input.eMode == SIRMaterialSampleMode::Gradient;
	const int nLength = bGradient
	                        ? snprintf( nullptr, 0, "%s.SampleGrad( %s, %s, %s, %s )", input.pszTexture, input.pszSampler, input.pszUV,
	                                    input.pszDdx, input.pszDdy )
	                        : snprintf( nullptr, 0, "%s.SampleLevel( %s, %s, 0.0 )", input.pszTexture, input.pszSampler, input.pszUV );
	if ( nLength < 0 || ( uint32_t )nLength == UINT32_MAX ) {
		return SIRShaderCookResult::Unsupported;
	}
	const uint32_t nRequired = ( uint32_t )nLength + 1;
	*pRequiredBytes = nRequired;
	if ( pszOutput == nullptr || nCapacity < nRequired ) {
		return SIRShaderCookResult::CapacityExceeded;
	}
	const int nWritten =
	    bGradient ? snprintf( pszOutput, nCapacity, "%s.SampleGrad( %s, %s, %s, %s )", input.pszTexture, input.pszSampler, input.pszUV,
		                      input.pszDdx, input.pszDdy )
		          : snprintf( pszOutput, nCapacity, "%s.SampleLevel( %s, %s, 0.0 )", input.pszTexture, input.pszSampler, input.pszUV );
	return nWritten == nLength ? SIRShaderCookResult::Ok : SIRShaderCookResult::Unsupported;
}
