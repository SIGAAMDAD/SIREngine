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

#include <Core/SIRPCH.h>
#include <Core/Math/BVH/SIRBVHBuilder.h>

SIRBVHBinaryBuilder::SIRBVHBinaryBuilder( SIRBVHBuildState& rState ) noexcept
	: m_rState( rState )
{
}

double SIRBVHBinaryBuilder::centroid( const SIRAABB& b, uint32_t axis ) noexcept
{
	return ( double( b.min[axis] ) + b.max[axis] ) * 0.5;
}

uint32_t SIRBVHBinaryBuilder::getBin( double c, double lo, double hi ) noexcept
{
	return sirMin( uint32_t( ( c - lo ) / ( hi - lo ) * 16 ), 15u );
}

void SIRBVHBinaryBuilder::addToBin( SIRBVHBuildBin& bin, const SIRAABB& b, uint32_t n ) noexcept
{
	bin.box = bin.nCount ? sirUnion( bin.box, b ) : b;
	bin.nCount += n;
}

SIRAABB SIRBVHBinaryBuilder::unionRange( uint32_t first, uint32_t count ) const noexcept
{
	SIRAABB b = m_rState.bounds[m_rState.ids[first]];
	for ( uint32_t i = 1; i < count; ++i ) {
		b = sirUnion( b, m_rState.bounds[m_rState.ids[first + i]] );
	}
	return b;
}

SIRBVHSplit SIRBVHBinaryBuilder::findSplit( uint32_t first, uint32_t count, const SIRAABB& parent ) const noexcept
{
	SIRBVHSplit best;
	const double area = sirSurfaceArea( parent );
	if ( area == 0 ) {
		return best;
	}
	for ( uint32_t a = 0; a < 3; ++a ) {
		double lo = centroid( m_rState.bounds[m_rState.ids[first]], a );
		double hi = lo;
		for ( uint32_t i = 1; i < count; ++i ) {
			const double c = centroid( m_rState.bounds[m_rState.ids[first + i]], a );
			lo = std::fmin( lo, c );
			hi = std::fmax( hi, c );
		}
		if ( lo == hi ) {
			continue;
		}
		SIRBVHBuildBin bins[16]{};
		for ( uint32_t i = 0; i < count; ++i ) {
			const SIRAABB& b = m_rState.bounds[m_rState.ids[first + i]];
			addToBin( bins[getBin( centroid( b, a ), lo, hi )], b );
		}
		SIRBVHBuildBin prefix[16]{};
		SIRBVHBuildBin suffix[16]{};
		SIRBVHBuildBin acc{};
		for ( uint32_t i = 0; i < 16; ++i ) {
			if ( bins[i].nCount ) {
				addToBin( acc, bins[i].box, bins[i].nCount );
			}
			prefix[i] = acc;
		}
		acc = {};
		for ( uint32_t i = 16; i > 0; --i ) {
			if ( bins[i - 1].nCount ) {
				addToBin( acc, bins[i - 1].box, bins[i - 1].nCount );
			}
			suffix[i - 1] = acc;
		}
		for ( uint32_t i = 0; i < 15; ++i ) {
			if ( !prefix[i].nCount || !suffix[i + 1].nCount ) {
				continue;
			}
			const double cost = 1 + ( sirSurfaceArea( prefix[i].box ) * prefix[i].nCount + sirSurfaceArea( suffix[i + 1].box ) * suffix[i + 1].nCount ) / area;
			if ( cost < best.cost ) {
				best = { a, i, lo, hi, cost };
			}
		}
	}
	return best;
}

uint32_t SIRBVHBinaryBuilder::partition( uint32_t first, uint32_t count, const SIRBVHSplit& split ) noexcept
{
	if ( !std::isfinite( split.cost ) ) {
		return count / 2;
	}
	uint32_t n = 0;
	for ( uint32_t i = 0; i < count; ++i ) {
		const uint32_t id = m_rState.ids[first + i];
		if ( getBin( centroid( m_rState.bounds[id], split.axis ), split.lo, split.hi ) <= split.bin ) {
			m_rState.temp[n++] = id;
		}
	}
	uint32_t k = n;
	for ( uint32_t i = 0; i < count; ++i ) {
		const uint32_t id = m_rState.ids[first + i];
		if ( getBin( centroid( m_rState.bounds[id], split.axis ), split.lo, split.hi ) > split.bin ) {
			m_rState.temp[k++] = id;
		}
	}
	for ( uint32_t i = 0; i < count; ++i ) {
		m_rState.ids[first + i] = m_rState.temp[i];
	}
	return n == 0 || n == count ? count / 2 : n;
}

// Bounded recursive construction (maxDepth <= 64); no heap allocation.
bool SIRBVHBinaryBuilder::build( uint32_t nFirst, uint32_t nCount, uint32_t nDepth, uint32_t& rRef ) noexcept
{
	rRef = m_rState.used++;
	SIRBVHBinaryBuildNode& n = m_rState.nodes[rRef];
	n = { unionRange( nFirst, nCount ), nFirst, nCount, SIR_BVH_INVALID_REF, SIR_BVH_INVALID_REF };
	if ( nCount == 1 ) {
		return true;
	}
	const SIRBVHSplit split = findSplit( nFirst, nCount, n.box );
	if ( nCount <= m_rState.options.nMaxLeafPrimitives && ( split.cost >= nCount || nDepth == m_rState.options.nMaxDepth ) ) {
		return true;
	}
	if ( nDepth == m_rState.options.nMaxDepth ) {
		return false;
	}
	const uint32_t mid = partition( nFirst, nCount, split );
	return build( nFirst, mid, nDepth + 1, n.nLeft ) && build( nFirst + mid, nCount - mid, nDepth + 1, n.nRight );
}

uint32_t SIRBVHBinaryBuilder::getFrontier( const SIRBVHBinaryBuildNode *pNodes, uint32_t iRoot, uint32_t nWidth, uint32_t *pFrontier ) noexcept
{
	const SIRBVHBinaryBuildNode& b = pNodes[iRoot];
	if ( b.nLeft == SIR_BVH_INVALID_REF ) {
		return 0;
	}
	pFrontier[0] = b.nLeft;
	pFrontier[1] = b.nRight;
	uint32_t n = 2;
	while ( n < nWidth ) {
		uint32_t best = n;
		double score = -1;
		for ( uint32_t i = 0; i < n; ++i ) {
			const SIRBVHBinaryBuildNode& q = pNodes[pFrontier[i]];
			if ( q.nLeft == SIR_BVH_INVALID_REF ) {
				continue;
			}
			const double v = sirSurfaceArea( q.box ) * q.nCount;
			if ( v > score ) {
				best = i;
				score = v;
			}
		}
		if ( best == n ) {
			break;
		}
		const SIRBVHBinaryBuildNode& q = pNodes[pFrontier[best]];
		for ( uint32_t i = n; i > best + 1; --i ) {
			pFrontier[i] = pFrontier[i - 1];
		}
		pFrontier[best] = q.nLeft;
		pFrontier[best + 1] = q.nRight;
		++n;
	}
	return n;
}
