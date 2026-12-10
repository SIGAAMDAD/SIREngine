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

#ifndef __SIR_BEZIERCURVE_H__
#define __SIR_BEZIERCURVE_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Vectors/SIRVectorMath.h>
#include <Core/Math/Geometry/SIRAABB2D.h>
#include <Core/Math/Geometry/SIRAABB.h>

template<typename V, uint32_t Degree = 3>
struct SIRBezierCurve
{
	static_assert(Degree >= 1 && Degree <= 16, "Bezier degree must be 1..16");
	static_assert(std::is_floating_point<typename V::component_type>::value, "Bezier requires floating point components");
	V szControl[Degree + 1];
};

template<typename V, uint32_t Degree>
constexpr V evaluate(const SIRBezierCurve<V, Degree>& rCurve, typename V::component_type fT) noexcept
{
	V szWork[Degree + 1]{};
	for (uint32_t i = 0; i <= Degree; ++i) {
		szWork[i] = rCurve.szControl[i];
	}
	for (uint32_t n = Degree; n > 0; --n) {
		for (uint32_t i = 0; i < n; ++i) {
			szWork[i] = szWork[i] * (1 - fT) + szWork[i + 1] * fT;
		}
	}
	return szWork[0];
}

template<typename V, uint32_t Degree>
constexpr V derivative(const SIRBezierCurve<V, Degree>& rCurve, typename V::component_type fT) noexcept
{
	using T = typename V::component_type;
	if constexpr (Degree == 1) {
		return rCurve.szControl[1] - rCurve.szControl[0];
	} else {
		SIRBezierCurve<V, Degree - 1> curve{};
		for (uint32_t i = 0; i < Degree; ++i) {
			curve.szControl[i] = (rCurve.szControl[i + 1] - rCurve.szControl[i]) * T(Degree);
		}
		return evaluate(curve, fT);
	}
}

template<typename V, uint32_t Degree>
constexpr void split(const SIRBezierCurve<V, Degree>& rCurve, typename V::component_type fT,
	SIRBezierCurve<V, Degree>& rLeft, SIRBezierCurve<V, Degree>& rRight) noexcept
{
	// Work and both results are local; input may alias one output, outputs must be distinct.
	V szWork[Degree + 1]{};
	SIRBezierCurve<V, Degree> left{};
	SIRBezierCurve<V, Degree> right{};
	for (uint32_t i = 0; i <= Degree; ++i) {
		szWork[i] = rCurve.szControl[i];
	}
	left.szControl[0] = szWork[0];
	right.szControl[Degree] = szWork[Degree];
	for (uint32_t n = Degree; n > 0; --n) {
		for (uint32_t i = 0; i < n; ++i) {
			szWork[i] = szWork[i] * (1 - fT) + szWork[i + 1] * fT;
		}
		left.szControl[Degree - n + 1] = szWork[0];
		right.szControl[n - 1] = szWork[n - 1];
	}
	rLeft = left;
	rRight = right;
}

template<typename V, uint32_t Degree>
constexpr void controlBounds(const SIRBezierCurve<V, Degree>& rCurve, V& rMin, V& rMax) noexcept
{
	V lo = rCurve.szControl[0];
	V hi = lo;
	for (uint32_t i = 1; i <= Degree; ++i) {
		for (uint32_t j = 0; j < V::Dimensions; ++j) {
			lo[j] = sirMin(lo[j], rCurve.szControl[i][j]);
			hi[j] = sirMax(hi[j], rCurve.szControl[i][j]);
		}
	}
	rMin = lo;
	rMax = hi;
}

template<uint32_t Degree>
SIR_FORCEINLINE SIRAABB2D bounds(const SIRBezierCurve<SIRVec2, Degree>& rCurve) noexcept
{
	SIRAABB2D box;
	controlBounds(rCurve, box.min, box.max);
	return box;
}

template<uint32_t Degree>
SIR_FORCEINLINE SIRAABB bounds(const SIRBezierCurve<SIRVec3, Degree>& rCurve) noexcept
{
	SIRAABB box;
	controlBounds(rCurve, box.min, box.max);
	return box;
}

template<typename V, uint32_t Degree>
double approximateLength(const SIRBezierCurve<V, Degree>& rCurve, uint32_t nSegments) noexcept
{
	using T = typename V::component_type;
	if (!nSegments || nSegments == UINT32_MAX) {
		return 0;
	}
	V previous = rCurve.szControl[0];
	double fLength = 0;
	for (uint32_t i = 1; i <= nSegments; ++i) {
		const V point = evaluate(rCurve, T(i) / T(nSegments));
		double fSquared = 0;
		for (uint32_t j = 0; j < V::Dimensions; ++j) {
			const double fDelta = double(point[j]) - previous[j];
			fSquared += fDelta * fDelta;
		}
		fLength += std::sqrt(fSquared);
		previous = point;
	}
	return fLength;
}

// Prepared cubic power-basis coefficients; use de Casteljau for sensitive/high-degree evaluation.
template<typename V>
struct SIRPreparedBezier
{
	V szCoefficients[4];
};

template<typename V>
constexpr SIRPreparedBezier<V> prepare(const SIRBezierCurve<V, 3>& rCurve) noexcept
{
	using T = typename V::component_type;
	const V a = rCurve.szControl[1] - rCurve.szControl[0];
	const V b = rCurve.szControl[2] - rCurve.szControl[1];
	const V c = rCurve.szControl[3] - rCurve.szControl[2];
	return {{rCurve.szControl[0], a * T(3), (b - a) * T(3), c - b - b + a}};
}

template<typename V>
constexpr V evaluate(const SIRPreparedBezier<V>& rCurve, typename V::component_type fT) noexcept
{
	return ((rCurve.szCoefficients[3] * fT + rCurve.szCoefficients[2]) * fT + rCurve.szCoefficients[1]) * fT + rCurve.szCoefficients[0];
}

// nSamples includes both endpoints. Periodic restart limits accumulated drift.
template<typename V>
void sampleBezier(const SIRBezierCurve<V, 3>& rCurve, V* pOutput, uint32_t nSamples) noexcept
{
	using T = typename V::component_type;
	if (!pOutput || !nSamples) {
		return;
	}
	pOutput[0] = rCurve.szControl[0];
	if (nSamples == 1) {
		return;
	}
	const SIRPreparedBezier<V> prepared = prepare(rCurve);
	const T fStep = T(1) / T(nSamples - 1);
	const T fStep2 = fStep * fStep;
	const T fStep3 = fStep2 * fStep;
	const V third = prepared.szCoefficients[3] * (T(6) * fStep3);
	for (uint32_t i = 1; i < nSamples - 1;) {
		const T fT = T(i) * fStep;
		const V& a = prepared.szCoefficients[3];
		const V& b = prepared.szCoefficients[2];
		const V& c = prepared.szCoefficients[1];
		V point = evaluate(rCurve, fT);
		V delta = (a * (T(3) * fT * fT) + b * (T(2) * fT) + c) * fStep + (a * (T(3) * fT) + b) * fStep2 + a * fStep3;
		V second = (a * (T(6) * fT) + b * T(2)) * fStep2 + third;
		const uint32_t nBlock = sirMin(uint32_t(32), nSamples - 1 - i);
		for (uint32_t j = 0; j < nBlock; ++j) {
			pOutput[i++] = point;
			point = point + delta;
			delta = delta + second;
			second = second + third;
		}
	}
	pOutput[nSamples - 1] = rCurve.szControl[3];
}

#endif // __SIR_BEZIERCURVE_H__
