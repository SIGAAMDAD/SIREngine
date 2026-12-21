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

#ifndef __SIR_VFSPATHVIEW_H__
#define __SIR_VFSPATHVIEW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/VFS/Mounts/SIRVFSMountTable.h>
#include <Core/Strings/Interning/SIRStringPool.h>

class SIRVFSPathID;

// Borrowed canonical bytes; the owning path or string lease must outlive this view.
class SIRVFSPathView final
{
public:
	SIRVFSPathView( void ) noexcept = default;
	explicit SIRVFSPathView( const SIRVFSPath& rPath ) noexcept;

	[[nodiscard]] SIRStringView getView( void ) const noexcept
	{
		return m_Path;
	}

	[[nodiscard]] SIRStringView getNamespace( void ) const noexcept
	{
		return m_Path.substr( 0, m_nNamespaceBytes );
	}

	[[nodiscard]] SIRStringView getRelativePath( void ) const noexcept
	{
		return isValid() ? m_Path.substr( m_nNamespaceBytes + 3 ) : SIRStringView{};
	}

	[[nodiscard]] bool isValid( void ) const noexcept
	{
		return !m_Path.empty();
	}

	[[nodiscard]] bool isRoot( void ) const noexcept
	{
		return isValid() && getRelativePath().empty();
	}

	[[nodiscard]] SIRStringView getFilename( void ) const noexcept;
	[[nodiscard]] SIRStringView getStem( void ) const noexcept;
	[[nodiscard]] SIRStringView getExtension( void ) const noexcept;
	[[nodiscard]] uint64_t hash( void ) const noexcept;

	[[nodiscard]] bool operator==( const SIRVFSPathView& rOther ) const noexcept
	{
		return m_Path.equals( rOther.m_Path );
	}

	SIRVFSPath::SIRComponentIterator begin( void ) const noexcept
	{
		return SIRVFSPath::SIRComponentIterator( getRelativePath() );
	}

	SIRVFSPath::SIRComponentIterator end( void ) const noexcept
	{
		return SIRVFSPath::SIRComponentIterator( SIRStringView{} );
	}

private:
	friend SIRVFSResult acquirePath( SIRStringPool&, SIRVFSPathID, SIRStringLease&, SIRVFSPathView& ) noexcept;
	SIRStringView m_Path;
	uint32_t m_nNamespaceBytes = 0;
};

// Process-local identity. Do not serialize; serialize canonical bytes instead.
class SIRVFSPathID final
{
public:
	SIRVFSPathID( void ) noexcept = default;

	[[nodiscard]] bool isValid( void ) const noexcept
	{
		return m_Atom.isValid();
	}

	[[nodiscard]] bool operator==( const SIRVFSPathID& rOther ) const noexcept
	{
		return m_Atom == rOther.m_Atom;
	}

	[[nodiscard]] bool operator!=( const SIRVFSPathID& rOther ) const noexcept
	{
		return !( *this == rOther );
	}

	[[nodiscard]] uint64_t hash( void ) const noexcept
	{
		return m_Atom.hash();
	}

private:
	friend SIRVFSResult internPath( SIRStringPool&, const SIRVFSPath&, SIRVFSPathID& ) noexcept;
	friend SIRVFSResult acquirePath( SIRStringPool&, SIRVFSPathID, SIRStringLease&, SIRVFSPathView& ) noexcept;
	SIRStringAtom m_Atom;
};

[[nodiscard]] SIRVFSResult internPath( SIRStringPool& rPool, const SIRVFSPath& rPath, SIRVFSPathID& rID ) noexcept;
[[nodiscard]] SIRVFSResult acquirePath( SIRStringPool& rPool, SIRVFSPathID id, SIRStringLease& rLease, SIRVFSPathView& rView ) noexcept;

#endif // __SIR_VFSPATHVIEW_H__
