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

#ifndef __SIR_NORMALCONE_H__
#define __SIR_NORMALCONE_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Vectors/SIRVectorMath.h>

// Axis and cosine of the maximum deviation. A nonpositive cosine disables culling.
struct SIRNormalCone
{
	SIRVec3 axis{0, 0, 1};
	float cosine = -1;
};

static_assert(sizeof(SIRNormalCone) == 16);

SIR_FORCEINLINE bool tryBuildNormalCone(const SIRVec3* pNormals, uint32_t nCount, SIRNormalCone& rOut) noexcept
{
	rOut = {};
	if (!pNormals || nCount == 0) {
		return false;
	}
	double szSum[3]{};
	for (uint32_t i = 0; i < nCount; ++i) {
		const SIRVec3& rNormal = pNormals[i];
		if (!sirAll(sirIsFinite(rNormal), 3) || std::fabs(sirLengthSquared(rNormal) - 1) > 1e-5f) {
			return false;
		}
		for (uint32_t j = 0; j < 3; ++j) {
			szSum[j] += rNormal[j];
		}
	}
	const double fLength = std::sqrt(szSum[0] * szSum[0] + szSum[1] * szSum[1] + szSum[2] * szSum[2]);
	if (!(fLength > 0)) {
		return true;
	}
	rOut.axis = SIRVec3(float(szSum[0] / fLength), float(szSum[1] / fLength), float(szSum[2] / fLength));
	double fCosine = 1;
	const double fAxisLength = std::sqrt(double(rOut.axis.x) * rOut.axis.x + double(rOut.axis.y) * rOut.axis.y + double(rOut.axis.z) * rOut.axis.z);
	for (uint32_t i = 0; i < nCount; ++i) {
		const SIRVec3& rN = pNormals[i];
		const double fNLength = std::sqrt(double(rN.x) * rN.x + double(rN.y) * rN.y + double(rN.z) * rN.z);
		const double fDot = double(rOut.axis.x) * rN.x + double(rOut.axis.y) * rN.y + double(rOut.axis.z) * rN.z;
		fCosine = sirMin(fCosine, fDot / (fAxisLength * fNLength));
	}
	rOut.cosine = std::nextafter(float(fCosine), -std::numeric_limits<float>::infinity());
	return true;
}

// Direction points from the surface towards the viewer (orthographic/common direction).
SIR_FORCEINLINE bool isBackfacing(const SIRNormalCone& rCone, const SIRVec3& rDirection) noexcept
{
	if (!(rCone.cosine > 0) || rCone.cosine > 1 || !sirAll(sirIsFinite(rDirection), 3)) {
		return false;
	}
	const double fDot = double(rCone.axis.x) * rDirection.x + double(rCone.axis.y) * rDirection.y + double(rCone.axis.z) * rDirection.z;
	if (!(fDot < 0)) {
		return false;
	}
	const double fLengthSquared = double(rDirection.x) * rDirection.x + double(rDirection.y) * rDirection.y + double(rDirection.z) * rDirection.z;
	const double fAxisSquared = double(rCone.axis.x) * rCone.axis.x + double(rCone.axis.y) * rCone.axis.y + double(rCone.axis.z) * rCone.axis.z;
	const double fLimitSquared = 1.0 - double(rCone.cosine) * rCone.cosine;
	// Widen the rejection threshold in squared space; retain the original expression in the uncertainty interval.
	const double fScale = fLengthSquared * fAxisSquared;
	const double fThreshold = fScale * fLimitSquared;
	const double fMargin = fScale * (64 * std::numeric_limits<double>::epsilon());
	const double fDotSquared = fDot * fDot;
	if (fDotSquared > fThreshold + fMargin) {
		return true;
	}
	if (fDotSquared < fThreshold - fMargin) {
		return false;
	}
	return fDot / (std::sqrt(fLengthSquared) * std::sqrt(fAxisSquared)) < -std::sqrt(fLimitSquared) - 8 * std::numeric_limits<double>::epsilon();
}

// Signed normalized axis and an outward-rounded unsigned sine cutoff. 255 disables culling.
struct SIRPackedNormalCone
{
	int8_t szAxis[3] = {0, 0, 127};
	uint8_t nCutoff = 255;
};

static_assert(sizeof(SIRPackedNormalCone) == 4);

SIR_FORCEINLINE SIRPackedNormalCone packNormalCone(const SIRNormalCone& rCone) noexcept
{
	SIRPackedNormalCone packed{};
	if (!(rCone.cosine > 0) || rCone.cosine > 1) {
		return packed;
	}
	const double fLength = std::sqrt(double(rCone.axis.x) * rCone.axis.x + double(rCone.axis.y) * rCone.axis.y + double(rCone.axis.z) * rCone.axis.z);
	if (!(fLength > 0) || !std::isfinite(fLength)) {
		return packed;
	}
	double szAxis[3];
	double fPackedSquared = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		szAxis[i] = double(rCone.axis[i]) / fLength;
		packed.szAxis[i] = int8_t(std::round(sirClamp(szAxis[i], -1.0, 1.0) * 127));
		fPackedSquared += double(packed.szAxis[i]) * packed.szAxis[i];
	}
	const double fPackedLength = std::sqrt(fPackedSquared);
	if (!(fPackedLength > 0)) {
		return SIRPackedNormalCone{};
	}
	double fErrorSquared = 0;
	for (uint32_t i = 0; i < 3; ++i) {
		const double fError = szAxis[i] - packed.szAxis[i] / fPackedLength;
		fErrorSquared += fError * fError;
	}
	// Cauchy-Schwarz bounds the dot-product error for every normalized view direction.
	const double fCutoff = std::sqrt(1 - double(rCone.cosine) * rCone.cosine) + std::sqrt(fErrorSquared) + 64 * std::numeric_limits<double>::epsilon();
	packed.nCutoff = uint8_t(std::ceil(sirClamp(fCutoff, 0.0, 1.0) * 255));
	return packed;
}

SIR_FORCEINLINE bool isBackfacing(const SIRPackedNormalCone& rCone, const SIRVec3& rDirection) noexcept
{
	if (rCone.nCutoff == 255 || !sirAll(sirIsFinite(rDirection), 3)) {
		return false;
	}
	const double fDot = double(rCone.szAxis[0]) * rDirection.x + double(rCone.szAxis[1]) * rDirection.y + double(rCone.szAxis[2]) * rDirection.z;
	if (!(fDot < 0)) {
		return false;
	}
	const double fAxisSquared = double(rCone.szAxis[0]) * rCone.szAxis[0] + double(rCone.szAxis[1]) * rCone.szAxis[1] + double(rCone.szAxis[2]) * rCone.szAxis[2];
	const double fDirectionSquared = double(rDirection.x) * rDirection.x + double(rDirection.y) * rDirection.y + double(rDirection.z) * rDirection.z;
	const double fCutoff = double(rCone.nCutoff) / 255;
	return fDot * fDot > fAxisSquared * fDirectionSquared * (fCutoff * fCutoff + 64 * std::numeric_limits<double>::epsilon());
}

#endif // __SIR_NORMALCONE_H__
