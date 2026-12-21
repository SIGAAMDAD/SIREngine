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

#include <Core/VFS/SIRVFSPathView.h>

#include <Core/Base/SIRHashOps.h>
#include <Core/Algorithms/SIRStringOps.h>

SIRVFSPathView::SIRVFSPathView( const SIRVFSPath& rPath ) noexcept
	: m_Path( rPath.getView() ),
	  m_nNamespaceBytes( rPath.getNamespace().size() )
{
}

SIRStringView SIRVFSPathView::getFilename( void ) const noexcept
{
	const SIRStringView relative = getRelativePath();
	const uint32_t iSlash = SIRStringOps::findLastByte( relative, '/' );
	return iSlash == UINT32_MAX ? relative : relative.substr( iSlash + 1 );
}

SIRStringView SIRVFSPathView::getExtension( void ) const noexcept
{
	const SIRStringView name = getFilename();
	const uint32_t iDot = SIRStringOps::findLastByte( name, '.' );
	return iDot == UINT32_MAX || iDot == 0 ? SIRStringView{} : name.substr( iDot );
}

SIRStringView SIRVFSPathView::getStem( void ) const noexcept
{
	const SIRStringView name = getFilename();
	return name.substr( 0, name.size() - getExtension().size() );
}

uint64_t SIRVFSPathView::hash( void ) const noexcept
{
	return SIRHashOps::fnv64( m_Path.data(), m_Path.size() );
}

SIRVFSResult internPath( SIRStringPool& rPool, const SIRVFSPath& rPath, SIRVFSPathID& rID ) noexcept
{
	if ( !rPath.isValid() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRStringAtom atom = rPool.intern( rPath.getView().getData(), rPath.getView().getSize() );
	if ( !atom.isValid() ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	rID.m_Atom = atom;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult acquirePath( SIRStringPool& rPool, SIRVFSPathID id, SIRStringLease& rLease, SIRVFSPathView& rView ) noexcept
{
	if ( !id.isValid() || rLease.isValid() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRStringStatus eResult = rPool.acquire( id.m_Atom, rLease );
	if ( eResult != SIRStringStatus::StringOk ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	const SIRStringView path( rLease.data(), rLease.bytes() );
	const uint32_t iNamespace = SIRStringOps::findByte( path, ':' );
	if ( iNamespace == UINT32_MAX || iNamespace + 3 > path.size() ) {
		rLease.release();
		return SIRVFSResult::VfsIoError;
	}
	rView.m_Path = path;
	rView.m_nNamespaceBytes = iNamespace;
	return SIRVFSResult::VfsOk;
}
