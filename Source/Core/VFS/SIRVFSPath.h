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

#include <Core/Strings/SIRStringView.h>

constexpr uint32_t SIR_VFS_MAX_PATH_BYTES = 1024;
constexpr uint32_t SIR_VFS_MAX_NAMESPACE_BYTES = 32;

enum class SIRVFSPathResult : uint8_t
{
	VfsPathOk = 0,
	VfsPathInvalidArgument,
	VfsPathInvalidNamespace,
	VfsPathInvalidEncoding,
	VfsPathForbidden,
	VfsPathTooLong,
	VfsPathInvalidSegment
};

// Logical path syntax: namespace://relative/path. Default paths are invalid.
// Only tryAssign can establish the canonical-path invariant.
class SIRVFSPath final
{
public:
	SIRVFSPath() noexcept = default;
	[[nodiscard]] SIRVFSPathResult tryAssign( SIRStringView path ) noexcept;
	[[nodiscard]] SIRVFSPathResult tryAssignRoot( SIRStringView name ) noexcept;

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

#endif // __SIR_VFS_PATH_H__
