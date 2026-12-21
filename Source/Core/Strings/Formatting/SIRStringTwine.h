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

#ifndef __SIR_STRINGTWINE_H__
#define __SIR_STRINGTWINE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRHashOps.h>

#include <Core/Base/SIRIndexViewOps.h>
#include <Core/Strings/SIRString.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <Core/Strings/Interning/SIRStringID.h>
#include <Core/Platform/Shared/Files/SIRPlatformFile.h>

// Bounded, flat lazy concatenation. Fragments borrow immutable bytes until render.
// The output must not alias any fragment. One final copy per fragment, no temporary string.
template <auto nFragmentsValue>
class SIRStringTwine final
{
	static constexpr uint32_t nFragments = SIRTemplateExtent<nFragmentsValue>::template as<uint32_t>();

public:
	explicit SIRStringTwine() noexcept = default;
	SIRStringTwine( const SIRStringTwine& ) noexcept = default;
	SIRStringTwine( SIRStringTwine&& ) noexcept = default;
	~SIRStringTwine() noexcept = default;
	SIRStringTwine& operator=( const SIRStringTwine& ) noexcept = default;
	SIRStringTwine& operator=( SIRStringTwine&& ) noexcept = default;

	[[nodiscard]] constexpr uint32_t getByteLength( void ) const noexcept
	{
		return m_nLength;
	}

	[[nodiscard]] bool tryAppend( SIRStringView view ) noexcept;
	[[nodiscard]] bool tryCopyTo( char *pszOutput, uint32_t nCapacity ) const noexcept;
	[[nodiscard]] bool tryAppendContiguous( SIRStringView backing, uint32_t iOffset, uint32_t nBytes ) noexcept;
	[[nodiscard]] uint64_t hash( void ) const noexcept;
	[[nodiscard]] bool visit( bool ( *pfnVisit )( SIRStringView, void * ) noexcept, void *pContext ) const noexcept;
	// The sink consumes all descriptors synchronously. A platform I/O adapter may
	// submit them as scatter/gather input without materializing the concatenation.
	[[nodiscard]] bool visitBatch( bool ( *pfnVisit )( const SIRStringView *, uint32_t, void * ) noexcept, void *pContext ) const noexcept;
	[[nodiscard]] SIRFileResult tryWriteTo( SIRPlatformFile& file, uint64_t& nTransferred ) const noexcept;
	[[nodiscard]] bool try_write_to( SIRPlatformFile& rFile, uint64_t& nTransferred ) const noexcept
	{
		return tryWriteTo( rFile, nTransferred ) == SIRFileResult::FileOk;
	}
	void clear( void ) noexcept;


	// Fallible STL-style aliases; legacy names remain source-compatible.
	[[nodiscard]] bool try_append( SIRStringView view ) noexcept
	{
		return tryAppend( view );
	}

	[[nodiscard]] bool try_copy_to( char *pszOutput, uint32_t nCapacity ) const noexcept
	{
		return tryCopyTo( pszOutput, nCapacity );
	}

	[[nodiscard]] bool try_append_contiguous( SIRStringView backing, uint32_t iOffset, uint32_t nBytes ) noexcept
	{
		return tryAppendContiguous( backing, iOffset, nBytes );
	}

private:
	static_assert( nFragments > 0, "At least one fragment required" );
	SIRStringView m_Fragments[nFragments]{};
	uint32_t m_nCount{};
	uint32_t m_nLength{};
};

template <auto nFragmentsValue>
bool SIRStringTwine<nFragmentsValue>::tryAppend( SIRStringView view ) noexcept
{
	if ( !SIRStringOps::isValid( view ) ) {
		return false;
	}
	if ( view.getSize() == 0 ) {
		return true;
	}
	if ( m_nCount == nFragments ) {
		return false;
	}
	if ( view.getSize() > UINT32_MAX - m_nLength ) {
		return false;
	}
	m_Fragments[m_nCount++] = view;
	m_nLength += view.getSize();
	return true;
}

template <auto nFragmentsValue>
bool SIRStringTwine<nFragmentsValue>::tryCopyTo( char *pszOutput, uint32_t nCapacity ) const noexcept
{
	if ( pszOutput == nullptr ) {
		return false;
	}
	if ( nCapacity <= m_nLength ) {
		return false;
	}
	const SIRStringView output{ pszOutput, m_nLength + 1 };
	for ( uint32_t iFragment = 0; iFragment < m_nCount; ++iFragment ) {
		if ( SIRStringOps::overlaps( output, m_Fragments[iFragment] ) ) {
			return false;
		}
	}
	uint32_t iOutput = 0;
	for ( uint32_t iFragment = 0; iFragment < m_nCount; ++iFragment ) {
		const SIRStringView fragment = m_Fragments[iFragment];
		memcpy( pszOutput + iOutput, fragment.getData(), fragment.getSize() );
		iOutput += fragment.getSize();
	}
	pszOutput[iOutput] = '\0';
	return true;
}

template <auto nFragmentsValue>
void SIRStringTwine<nFragmentsValue>::clear( void ) noexcept
{
	m_nLength = 0;
	m_nCount = 0;
}

template <auto nFragmentsValue>
uint64_t SIRStringTwine<nFragmentsValue>::hash( void ) const noexcept
{
	uint64_t nHash = SIRHashOps::FNV64_SEED;
	for ( uint32_t iFragment = 0; iFragment < m_nCount; ++iFragment ) {
		const SIRStringView view = m_Fragments[iFragment];
		nHash = SIRHashOps::fnv64( view.getData(), view.getSize(), nHash );
	}
	return nHash;
}

template <auto nFragmentsValue>
bool SIRStringTwine<nFragmentsValue>::visit( bool ( *pfnVisit )( SIRStringView, void * ) noexcept, void *pContext ) const noexcept
{
	if ( pfnVisit == nullptr ) {
		return false;
	}
	for ( uint32_t iFragment = 0; iFragment < m_nCount; ++iFragment ) {
		const bool eResult = pfnVisit( m_Fragments[iFragment], pContext );
		if ( !eResult ) {
			return eResult;
		}
	}
	return true;
}

template <auto nFragmentsValue>
bool SIRStringTwine<nFragmentsValue>::tryAppendContiguous( SIRStringView backing, uint32_t iOffset, uint32_t nBytes ) noexcept
{
	if ( !SIRStringOps::isValid( backing ) || iOffset > backing.getSize() || nBytes > backing.getSize() - iOffset ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	if ( nBytes > UINT32_MAX - m_nLength ) {
		return false;
	}
	if ( m_nCount != 0 ) {
		SIRStringView& last = m_Fragments[m_nCount - 1];
		if ( last.getSize() <= iOffset && last.getData() == backing.getData() + iOffset - last.getSize() ) {
			last = { last.getData(), last.getSize() + nBytes };
			m_nLength += nBytes;
			return true;
		}
	}
	return tryAppend( { backing.getData() + iOffset, nBytes } );
}

template <auto nFragmentsValue>
bool SIRStringTwine<nFragmentsValue>::visitBatch( bool ( *pfnVisit )( const SIRStringView *, uint32_t, void * ) noexcept, void *pContext ) const noexcept
{
	if ( pfnVisit == nullptr ) {
		return false;
	}
	return pfnVisit( m_Fragments, m_nCount, pContext );
}

template <auto nFragmentsValue>
SIRFileResult SIRStringTwine<nFragmentsValue>::tryWriteTo( SIRPlatformFile& file, uint64_t& nTransferred ) const noexcept
{
	nTransferred = 0;
	if ( !file.isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	for ( uint32_t iFragment = 0; iFragment < m_nCount; ++iFragment ) {
		uint64_t nWritten = 0;
		const SIRStringView& rFragment = m_Fragments[iFragment];
		const SIRFileResult eResult = file.write( rFragment.getData(), rFragment.getSize(), &nWritten );
		nTransferred += nWritten;
		if ( eResult != SIRFileResult::FileOk ) {
			return eResult;
		}
	}
	return SIRFileResult::FileOk;
}

#endif // __SIR_STRINGTWINE_H__
