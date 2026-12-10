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

#ifndef __SIR_QUADTREE_H__
#define __SIR_QUADTREE_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Geometry/SIRCircle.h>
#include <Core/Math/Packing/SIRQuantization.h>

// Preorder nodes: every node stores its subtree range. A leaf has escape == index + 1.
// escape is the index immediately after the subtree.
struct SIRQuadtreeNode
{
	SIRAABB2D box;
	uint32_t iFirst;
	uint32_t nCount;
	uint32_t iEscape;
};

static_assert(sizeof(SIRQuadtreeNode) == 28);

struct SIRQuadtree
{
	const SIRVec2* pPoints = nullptr;
	const uint32_t* pIndices = nullptr;
	const SIRQuadtreeNode* pNodes = nullptr;
	uint32_t nPoints = 0;
	uint32_t nNodes = 0;
};

struct SIRQuadtreeStorage
{
	SIRQuadtreeNode* pNodes = nullptr;
	uint32_t* pIndices = nullptr;
	uint32_t nNodeCapacity = 0;
	uint32_t nIndexCapacity = 0;
};

struct SIRQuadtreeBuildOptions
{
	uint32_t nLeafCapacity = 8;
	uint32_t nMaxDepth = 24;
};

struct SIRQuadtreeBuildState
{
	const SIRVec2* pPoints;
	SIRQuadtreeStorage storage;
	SIRQuadtreeBuildOptions options;
	uint32_t nNodes = 0;
};

SIR_FORCEINLINE uint32_t partitionQuadtree(SIRQuadtreeBuildState& rState, uint32_t iBegin, uint32_t iEnd, uint32_t iAxis, float fSplit) noexcept
{
	uint32_t* pIndices = rState.storage.pIndices;
	uint32_t iLeft = iBegin;
	for (uint32_t i = iBegin; i < iEnd; ++i) {
		if (rState.pPoints[pIndices[i]][iAxis] < fSplit) {
			const uint32_t iTemp = pIndices[iLeft];
			pIndices[iLeft++] = pIndices[i];
			pIndices[i] = iTemp;
		}
	}
	return iLeft;
}

inline bool buildQuadtreeNode(SIRQuadtreeBuildState& rState, uint32_t iFirst, uint32_t nCount, uint32_t nDepth) noexcept
{
	if (rState.nNodes >= rState.storage.nNodeCapacity) {
		return false;
	}
	const uint32_t iNode = rState.nNodes++;
	SIRQuadtreeNode& rNode = rState.storage.pNodes[iNode];
	const uint32_t* pIndices = rState.storage.pIndices;
	const SIRVec2 first = rState.pPoints[pIndices[iFirst]];
	SIRAABB2D box{first, first};
	for (uint32_t i = 1; i < nCount; ++i) {
		const SIRVec2& rPoint = rState.pPoints[pIndices[iFirst + i]];
		box.min.x = rPoint.x < box.min.x ? rPoint.x : box.min.x;
		box.min.y = rPoint.y < box.min.y ? rPoint.y : box.min.y;
		box.max.x = rPoint.x > box.max.x ? rPoint.x : box.max.x;
		box.max.y = rPoint.y > box.max.y ? rPoint.y : box.max.y;
	}
	rNode = {box, iFirst, nCount, rState.nNodes};
	if (nCount <= rState.options.nLeafCapacity || nDepth >= rState.options.nMaxDepth) {
		return true;
	}
	const float fX = float((double(box.min.x) + box.max.x) * 0.5);
	const float fY = float((double(box.min.y) + box.max.y) * 0.5);
	const uint32_t iEnd = iFirst + nCount;
	const uint32_t iMid = partitionQuadtree(rState, iFirst, iEnd, 0, fX);
	const uint32_t iLower = partitionQuadtree(rState, iFirst, iMid, 1, fY);
	const uint32_t iUpper = partitionQuadtree(rState, iMid, iEnd, 1, fY);
	const uint32_t szRanges[5] = {iFirst, iLower, iMid, iUpper, iEnd};
	for (uint32_t i = 0; i < 4; ++i) {
		if (szRanges[i + 1] - szRanges[i] == nCount) {
			return true;
		}
	}
	for (uint32_t i = 0; i < 4; ++i) {
		const uint32_t nChild = szRanges[i + 1] - szRanges[i];
		if (nChild && !buildQuadtreeNode(rState, szRanges[i], nChild, nDepth + 1)) {
			return false;
		}
	}
	rNode.iEscape = rState.nNodes;
	return true;
}

SIR_FORCEINLINE bool tryBuildQuadtree(const SIRVec2* pPoints, uint32_t nCount, const SIRQuadtreeStorage& rStorage,
	const SIRQuadtreeBuildOptions& rOptions, SIRQuadtree& rOut) noexcept
{
	rOut = {};
	if (rOptions.nLeafCapacity == 0 || rOptions.nMaxDepth > 32) {
		return false;
	}
	if (nCount == 0) {
		return true;
	}
	if (!pPoints || !rStorage.pNodes || !rStorage.pIndices) {
		return false;
	}
	if (nCount > rStorage.nIndexCapacity || !rStorage.nNodeCapacity || nCount == UINT32_MAX) {
		return false;
	}
	for (uint32_t i = 0; i < nCount; ++i) {
		if (!sirAll(sirIsFinite(pPoints[i]), 2)) {
			return false;
		}
		rStorage.pIndices[i] = i;
	}
	SIRQuadtreeBuildState state{pPoints, rStorage, rOptions, 0};
	if (!buildQuadtreeNode(state, 0, nCount, 0)) {
		return false;
	}
	rOut = {pPoints, rStorage.pIndices, rStorage.pNodes, nCount, state.nNodes};
	return true;
}

// Append a contiguous subtree without inspecting its points. Output cannot alias the index array.
SIR_FORCEINLINE void appendQuadtreeRange(const SIRQuadtree& rTree, const SIRQuadtreeNode& rNode, uint32_t* pOutput,
	uint32_t nCapacity, uint32_t& nMatches) noexcept
{
	if (nMatches < nCapacity) {
		const uint32_t nCopy = sirMin(rNode.nCount, nCapacity - nMatches);
		std::memcpy(pOutput + nMatches, rTree.pIndices + rNode.iFirst, size_t(nCopy) * sizeof(uint32_t));
	}
	nMatches += rNode.nCount;
}

SIR_FORCEINLINE bool contains(const SIRCircle& rCircle, const SIRAABB2D& rBox) noexcept
{
	const double fX = sirMax(std::fabs(double(rBox.min.x) - rCircle.center.x), std::fabs(double(rBox.max.x) - rCircle.center.x));
	const double fY = sirMax(std::fabs(double(rBox.min.y) - rCircle.center.y), std::fabs(double(rBox.max.y) - rCircle.center.y));
	return fX * fX + fY * fY <= double(rCircle.radius) * rCircle.radius;
}

// Output capacity does not change the number returned. No writes beyond capacity.
SIR_FORCEINLINE uint32_t queryQuadtree(const SIRQuadtree& rTree, const SIRAABB2D& rBox, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	if (!isValid(rBox) || (!pOutput && nCapacity)) {
		return 0;
	}
	uint32_t nMatches = 0;
	uint32_t iNode = 0;
	while (iNode < rTree.nNodes) {
		const SIRQuadtreeNode& rNode = rTree.pNodes[iNode];
		if (!intersects(rNode.box, rBox)) {
			iNode = rNode.iEscape;
			continue;
		}
		if (rNode.nCount && contains(rBox, rNode.box)) {
			appendQuadtreeRange(rTree, rNode, pOutput, nCapacity, nMatches);
			iNode = rNode.iEscape;
			continue;
		}
		if (rNode.iEscape != iNode + 1) {
			++iNode;
			continue;
		}
		for (uint32_t i = 0; i < rNode.nCount; ++i) {
			const uint32_t iPoint = rTree.pIndices[rNode.iFirst + i];
			if (contains(rBox, rTree.pPoints[iPoint])) {
				if (nMatches < nCapacity) {
					pOutput[nMatches] = iPoint;
				}
				++nMatches;
			}
		}
		++iNode;
	}
	return nMatches;
}

SIR_FORCEINLINE uint32_t queryQuadtree(const SIRQuadtree& rTree, const SIRCircle& rCircle, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	if (!isValid(rCircle) || (!pOutput && nCapacity)) {
		return 0;
	}
	uint32_t nMatches = 0;
	uint32_t iNode = 0;
	while (iNode < rTree.nNodes) {
		const SIRQuadtreeNode& rNode = rTree.pNodes[iNode];
		if (!intersects(rCircle, rNode.box)) {
			iNode = rNode.iEscape;
			continue;
		}
		if (rNode.nCount >= 32 && contains(rCircle, rNode.box)) {
			appendQuadtreeRange(rTree, rNode, pOutput, nCapacity, nMatches);
			iNode = rNode.iEscape;
			continue;
		}
		if (rNode.iEscape != iNode + 1) {
			++iNode;
			continue;
		}
		for (uint32_t i = 0; i < rNode.nCount; ++i) {
			const uint32_t iPoint = rTree.pIndices[rNode.iFirst + i];
			if (contains(rCircle, rTree.pPoints[iPoint])) {
				if (nMatches < nCapacity) {
					pOutput[nMatches] = iPoint;
				}
				++nMatches;
			}
		}
		++iNode;
	}
	return nMatches;
}

// Compact static trees have a common quantization frame and 16-bit range/escape indices.
// The input point array remains in its original order. Conversion requires a full precision build as scratch.
template<typename Code>
struct SIRCompactQuadtreeNode
{
	Code szMin[2];
	Code szMax[2];
	uint16_t iFirst;
	uint16_t nCount;
	uint16_t iEscape;
};

static_assert(sizeof(SIRCompactQuadtreeNode<uint8_t>) == 10);
static_assert(sizeof(SIRCompactQuadtreeNode<uint16_t>) == 14);

template<typename Code>
struct SIRCompactQuadtree
{
	static_assert(std::is_same<Code, uint8_t>::value || std::is_same<Code, uint16_t>::value, "Q8/Q16 only");
	const SIRVec2* pPoints = nullptr;
	const uint16_t* pIndices = nullptr;
	const SIRCompactQuadtreeNode<Code>* pNodes = nullptr;
	double szOrigin[2]{};
	double szScale[2]{};
	SIRAABB2D box{};
	uint32_t nPoints = 0;
	uint32_t nNodes = 0;
};

template<typename Code>
struct SIRCompactQuadtreeStorage
{
	SIRCompactQuadtreeNode<Code>* pNodes = nullptr;
	uint16_t* pIndices = nullptr;
	uint32_t nNodeCapacity = 0;
	uint32_t nIndexCapacity = 0;
};

// A trial code is cheap; check both decoded neighbors before accepting it.
// Duplicate decoded values or rounding uncertainty use the shared exact search.
SIR_FORCEINLINE SIRPackStatus quantizeQuadtreeBound(double fValue, double fOrigin, double fScale, uint32_t nBits, uint32_t& rCode, bool bUpper) noexcept
{
	const uint32_t nMax = maskBits<uint32_t>(nBits);
	const double fEstimate = (fValue - fOrigin) / fScale;
	if (fEstimate >= 0 && fEstimate <= nMax) {
		uint32_t iCode = uint32_t(fEstimate);
		if (bUpper && double(iCode) < fEstimate) {
			++iCode;
		}
		const double fDecoded = decodeQuantized(iCode, fOrigin, fScale);
		if (bUpper) {
			if (fDecoded >= fValue && (iCode == 0 || decodeQuantized(iCode - 1, fOrigin, fScale) < fValue)) {
				rCode = iCode;
				return SIRPackStatus::Ok;
			}
		} else {
			if (fDecoded <= fValue && (iCode == nMax || decodeQuantized(iCode + 1, fOrigin, fScale) > fValue)) {
				rCode = iCode;
				return SIRPackStatus::Ok;
			}
		}
	}
	return quantizeBound(fValue, fOrigin, fScale, nBits, rCode, bUpper);
}

template<typename Code>
inline bool tryCompressQuadtree(const SIRQuadtree& rTree, const SIRCompactQuadtreeStorage<Code>& rStorage, SIRCompactQuadtree<Code>& rOut) noexcept
{
	rOut = {};
	if (!rTree.nNodes) {
		return rTree.nPoints == 0;
	}
	if (!rTree.pNodes || !rTree.pIndices || !rTree.pPoints) {
		return false;
	}
	if (!rStorage.pNodes || !rStorage.pIndices || !rTree.nPoints) {
		return false;
	}
	if (rTree.nNodes > UINT16_MAX || rTree.nPoints > UINT16_MAX) {
		return false;
	}
	if (rTree.nNodes > rStorage.nNodeCapacity || rTree.nPoints > rStorage.nIndexCapacity) {
		return false;
	}
	SIRCompactQuadtree<Code> tree{};
	tree.box = rTree.pNodes[0].box;
	if (!isValid(tree.box)) {
		return false;
	}
	constexpr uint32_t N_BITS = sizeof(Code) * 8;
	constexpr uint32_t MAX_CODE = std::numeric_limits<Code>::max();
	for (uint32_t i = 0; i < 2; ++i) {
		tree.szOrigin[i] = tree.box.min[i];
		const double fExtent = double(tree.box.max[i]) - tree.box.min[i];
		// Reserve the final code to absorb rounding in the frame construction.
		tree.szScale[i] = fExtent > 0 ? fExtent / (MAX_CODE - 1) : 1;
	}
	for (uint32_t i = 0; i < rTree.nNodes; ++i) {
		const SIRQuadtreeNode& rNode = rTree.pNodes[i];
		if (rNode.iEscape <= i || rNode.iEscape > rTree.nNodes || rNode.iFirst > rTree.nPoints) {
			return false;
		}
		if (!rNode.nCount || rNode.nCount > rTree.nPoints - rNode.iFirst || !isValid(rNode.box)) {
			return false;
		}
		SIRCompactQuadtreeNode<Code>& rPacked = rStorage.pNodes[i];
		for (uint32_t j = 0; j < 2; ++j) {
			uint32_t iMin = 0;
			uint32_t iMax = 0;
			if (quantizeQuadtreeBound(rNode.box.min[j], tree.szOrigin[j], tree.szScale[j], N_BITS, iMin, false) != SIRPackStatus::Ok ||
				quantizeQuadtreeBound(rNode.box.max[j], tree.szOrigin[j], tree.szScale[j], N_BITS, iMax, true) != SIRPackStatus::Ok) {
				return false;
			}
			// Degenerate axes can decode multiple equal codes; order the encoded endpoints.
			rPacked.szMin[j] = Code(sirMin(iMin, iMax));
			rPacked.szMax[j] = Code(sirMax(iMin, iMax));
		}
		rPacked.iFirst = uint16_t(rNode.iFirst);
		rPacked.nCount = uint16_t(rNode.nCount);
		rPacked.iEscape = uint16_t(rNode.iEscape);
	}
	for (uint32_t i = 0; i < rTree.nPoints; ++i) {
		if (rTree.pIndices[i] >= rTree.nPoints) {
			return false;
		}
		rStorage.pIndices[i] = uint16_t(rTree.pIndices[i]);
	}
	tree.pPoints = rTree.pPoints;
	tree.pNodes = rStorage.pNodes;
	tree.pIndices = rStorage.pIndices;
	tree.nNodes = rTree.nNodes;
	tree.nPoints = rTree.nPoints;
	rOut = tree;
	return true;
}

template<typename Code>
SIR_FORCEINLINE void appendQuadtreeRange(const SIRCompactQuadtree<Code>& rTree, const SIRCompactQuadtreeNode<Code>& rNode, uint32_t* pOutput,
	uint32_t nCapacity, uint32_t& nMatches) noexcept
{
	if (nMatches < nCapacity) {
		const uint32_t nCopy = sirMin(uint32_t(rNode.nCount), nCapacity - nMatches);
		for (uint32_t i = 0; i < nCopy; ++i) {
			pOutput[nMatches + i] = rTree.pIndices[rNode.iFirst + i];
		}
	}
	nMatches += rNode.nCount;
}

template<typename Code>
SIR_FORCEINLINE uint32_t queryQuadtree(const SIRCompactQuadtree<Code>& rTree, const SIRAABB2D& rBox, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	if (!rTree.nNodes || !isValid(rBox) || (!pOutput && nCapacity)) {
		return 0;
	}
	if (!intersects(rTree.box, rBox)) {
		return 0;
	}
	if (contains(rBox, rTree.box)) {
		uint32_t nMatches = 0;
		appendQuadtreeRange(rTree, rTree.pNodes[0], pOutput, nCapacity, nMatches);
		return nMatches;
	}
	uint32_t szMin[2];
	uint32_t szMax[2];
	constexpr uint32_t N_BITS = sizeof(Code) * 8;
	for (uint32_t i = 0; i < 2; ++i) {
		const double fMin = sirMax(double(rBox.min[i]), double(rTree.box.min[i]));
		const double fMax = sirMin(double(rBox.max[i]), double(rTree.box.max[i]));
		if (quantizeQuadtreeBound(fMin, rTree.szOrigin[i], rTree.szScale[i], N_BITS, szMin[i], true) != SIRPackStatus::Ok ||
			quantizeQuadtreeBound(fMax, rTree.szOrigin[i], rTree.szScale[i], N_BITS, szMax[i], false) != SIRPackStatus::Ok) {
			return 0;
		}
	}
	uint32_t nMatches = 0;
	for (uint32_t iNode = 0; iNode < rTree.nNodes;) {
		const SIRCompactQuadtreeNode<Code>& rNode = rTree.pNodes[iNode];
		const bool bOverlap = (rNode.szMax[0] >= szMin[0]) & (rNode.szMax[1] >= szMin[1]) &
			(rNode.szMin[0] <= szMax[0]) & (rNode.szMin[1] <= szMax[1]);
		if (!bOverlap) {
			iNode = rNode.iEscape;
			continue;
		}
		const bool bContained = (rNode.szMin[0] >= szMin[0]) & (rNode.szMin[1] >= szMin[1]) &
			(rNode.szMax[0] <= szMax[0]) & (rNode.szMax[1] <= szMax[1]);
		if (bContained) {
			appendQuadtreeRange(rTree, rNode, pOutput, nCapacity, nMatches);
			iNode = rNode.iEscape;
			continue;
		}
		if (rNode.iEscape == iNode + 1) {
			for (uint32_t i = 0; i < rNode.nCount; ++i) {
				const uint32_t iPoint = rTree.pIndices[rNode.iFirst + i];
				if (contains(rBox, rTree.pPoints[iPoint])) {
					if (nMatches < nCapacity) {
						pOutput[nMatches] = iPoint;
					}
					++nMatches;
				}
			}
		}
		++iNode;
	}
	return nMatches;
}

template<typename Code>
SIR_FORCEINLINE uint32_t queryQuadtree(const SIRCompactQuadtree<Code>& rTree, const SIRCircle& rCircle, uint32_t* pOutput, uint32_t nCapacity) noexcept
{
	if (!rTree.nNodes || !isValid(rCircle) || (!pOutput && nCapacity)) {
		return 0;
	}
	const double fRadiusSquared = double(rCircle.radius) * rCircle.radius;
	uint32_t nMatches = 0;
	for (uint32_t iNode = 0; iNode < rTree.nNodes;) {
		const SIRCompactQuadtreeNode<Code>& rNode = rTree.pNodes[iNode];
		double fNear = 0;
		double fFar = 0;
		for (uint32_t i = 0; i < 2; ++i) {
			const double fMin = decodeQuantized(rNode.szMin[i], rTree.szOrigin[i], rTree.szScale[i]) - rCircle.center[i];
			const double fMax = decodeQuantized(rNode.szMax[i], rTree.szOrigin[i], rTree.szScale[i]) - rCircle.center[i];
			const double fNearest = sirMax(0.0, sirMax(fMin, -fMax));
			const double fFarthest = sirMax(std::fabs(fMin), std::fabs(fMax));
			fNear += fNearest * fNearest;
			fFar += fFarthest * fFarthest;
		}
		if (fNear > fRadiusSquared) {
			iNode = rNode.iEscape;
			continue;
		}
		if (fFar <= fRadiusSquared) {
			appendQuadtreeRange(rTree, rNode, pOutput, nCapacity, nMatches);
			iNode = rNode.iEscape;
			continue;
		}
		if (rNode.iEscape == iNode + 1) {
			for (uint32_t i = 0; i < rNode.nCount; ++i) {
				const uint32_t iPoint = rTree.pIndices[rNode.iFirst + i];
				if (contains(rCircle, rTree.pPoints[iPoint])) {
					if (nMatches < nCapacity) {
						pOutput[nMatches] = iPoint;
					}
					++nMatches;
				}
			}
		}
		++iNode;
	}
	return nMatches;
}

#endif // __SIR_QUADTREE_H__
