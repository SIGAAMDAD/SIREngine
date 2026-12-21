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

#ifndef __SIR_VFS_PATH_H__
#define __SIR_VFS_PATH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRStringView.h>

constexpr uint32_t SIR_VFS_MAX_PATH_BYTES = 1024;
constexpr uint32_t SIR_VFS_MAX_NAMESPACE_BYTES = 32;

enum class SIRVFSPathResult : uint8_t
{
	Ok = 0,
	InvalidArgument,
	InvalidNamespace,
	InvalidEncoding,
	Forbidden,
	TooLong,
	InvalidSegment
};

// Logical path syntax: namespace://relative/path. Default paths are invalid.
// Only tryAssign can establish the canonical-path invariant.
class SIRVFSPath final
{
public:
	class SIRComponentIterator final
	{
	public:
		explicit SIRComponentIterator( SIRStringView relative ) noexcept
			: m_Remaining( relative )
		{
		}

		SIRStringView operator*( void ) const noexcept
		{
			uint32_t nBytes = 0;
			while ( nBytes < m_Remaining.getSize() && m_Remaining.at( nBytes ) != '/' ) {
				++nBytes;
			}
			return m_Remaining.substr( 0, nBytes );
		}

		SIRComponentIterator& operator++( void ) noexcept
		{
			const uint32_t nBytes = ( **this ).getSize();
			m_Remaining = nBytes < m_Remaining.getSize() ? m_Remaining.substr( nBytes + 1 ) : SIRStringView{};
			return *this;
		}

		bool operator==( const SIRComponentIterator& rOther ) const noexcept
		{
			if ( m_Remaining.isEmpty() ) {
				return rOther.m_Remaining.isEmpty();
			}
			return m_Remaining.getData() == rOther.m_Remaining.getData() && m_Remaining.getSize() == rOther.m_Remaining.getSize();
		}

		bool operator!=( const SIRComponentIterator& rOther ) const noexcept
		{
			return !( *this == rOther );
		}

	private:
		SIRStringView m_Remaining;
	};

	SIRVFSPath( void ) noexcept = default;

	[[nodiscard]] SIRVFSPathResult tryAssign( SIRStringView path ) noexcept;
	[[nodiscard]] SIRVFSPathResult tryAssignRoot( SIRStringView name ) noexcept;
	[[nodiscard]] SIRVFSPathResult tryJoin( SIRStringView relative, SIRVFSPath& rOutput ) const noexcept;
	[[nodiscard]] SIRVFSPathResult tryAppend( SIRStringView relative ) noexcept;
	[[nodiscard]] SIRVFSPathResult getParentPath( SIRVFSPath& rOutput ) const noexcept;

	void clear( void ) noexcept
	{
		m_szPath[0] = '\0';
		m_nLength = 0;
		m_nNamespaceLength = 0;
	}

	bool operator==( const SIRVFSPath& rOther ) const noexcept
	{
		return getView().equals( rOther.getView() );
	}

	bool operator!=( const SIRVFSPath& rOther ) const noexcept
	{
		return !( *this == rOther );
	}

	[[nodiscard]] SIRStringView getView() const noexcept
	{
		return { m_szPath, m_nLength };
	}

	[[nodiscard]] SIRStringView getNamespace() const noexcept
	{
		return { m_szPath, m_nNamespaceLength };
	}

	[[nodiscard]] SIRStringView getRelativePath() const noexcept
	{
		return isValid() ? getView().substr( m_nNamespaceLength + 3 ) : SIRStringView{};
	}

	[[nodiscard]] bool isValid() const noexcept
	{
		return m_nLength != 0;
	}

	[[nodiscard]] bool isRoot() const noexcept
	{
		return isValid() && m_nLength == m_nNamespaceLength + 3;
	}

private:
	char m_szPath[SIR_VFS_MAX_PATH_BYTES]{};
	uint16_t m_nLength{};
	uint8_t m_nNamespaceLength{};
};

// Logical namespace policy shared by the mount table and filesystem.
inline bool sirVFSWritableNamespace( SIRStringView name, bool bEditor ) noexcept
{
	if ( name.equals( "user" ) || name.equals( "cache" ) || name.equals( "temp" ) ) {
		return true;
	}
	return bEditor && ( name.equals( "res" ) || name.equals( "imported" ) || name.equals( "exported" ) || name.equals( "editor" ) );
}

// ASCII-fold hidden root names so Windows case aliases cannot bypass them.
inline bool sirVFSPrivateNameEquals( SIRStringView lhs, SIRStringView rhs ) noexcept
{
	if ( lhs.size() != rhs.size() ) {
		return false;
	}
	for ( uint32_t i = 0; i < lhs.size(); ++i ) {
		char ch = lhs[i];
		if ( ch >= 'A' && ch <= 'Z' ) {
			ch = static_cast<char>( ch + 'a' - 'A' );
		}
		if ( ch != rhs[i] ) {
			return false;
		}
	}
	return true;
}

inline bool isProjectPrivatePath( const SIRVFSPath& path ) noexcept
{
	const SIRStringView relative = path.getRelativePath();
	if ( path.getNamespace().equals( "temp" ) ) {
		return relative.size() == 11 && ( relative[0] == '.' ) && sirVFSPrivateNameEquals( relative, ".owner.lock" );
	}
	if ( !path.getNamespace().equals( "res" ) ) {
		return false;
	}
	return relative.size() >= 4 && sirVFSPrivateNameEquals( relative.substr( 0, 4 ), ".sir" ) && ( relative.size() == 4 || relative[4] == '/' );
}

#endif // __SIR_VFS_PATH_H__
