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

#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>

#include <winternl.h>

#include <string.h>

// These documented native create flags avoid rebuilding absolute paths
// between directory opens; FILE_OPEN_REPARSE_POINT permits inspecting the
// actual opened entry rather than traversing a reparse target.
constexpr ULONG SIR_ROOT_OPEN_REPARSE_POINT = 0x00200000UL;
constexpr ULONG SIR_ROOT_DIRECTORY_FILE = 0x00000001UL;
constexpr ULONG SIR_ROOT_NON_DIRECTORY_FILE = 0x00000040UL;
constexpr ULONG SIR_ROOT_DONT_REPARSE = 0x00001000UL;
constexpr ULONG SIR_ROOT_SYNCHRONOUS = 0x00000020UL;
constexpr ULONG SIR_ROOT_OPEN_EXISTING = 1UL;
constexpr ULONG SIR_ROOT_CREATE_NEW = 2UL;
constexpr ULONG SIR_ROOT_OPEN_OR_CREATE = 3UL;

typedef NTSTATUS(
	NTAPI *sirRootNtCreateFile_t )( PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG );

static SIRFileResult sirRootNativeErrorWindows( NTSTATUS nStatus ) noexcept
{
	if ( nStatus == ( NTSTATUS )0xC0000035L ) {
		return SIRFileResult::FileAlreadyExists;
	}
	if ( nStatus == ( NTSTATUS )0xC000007FL ) {
		return SIRFileResult::FileNoSpace;
	}
	// NTSTATUS values are intentionally tested as numbers: the normal Windows
	// SDK does not always make ntstatus.h constants available alongside Windows.h.
	if ( nStatus == ( NTSTATUS )0xC0000034L || nStatus == ( NTSTATUS )0xC000003AL ) {
		return SIRFileResult::FileNotFound;
	}
	if ( nStatus == ( NTSTATUS )0xC0000022L || nStatus == ( NTSTATUS )0xC000050BL || nStatus == ( NTSTATUS )0xC000000DL || nStatus == ( NTSTATUS )0xC0000103L ||
		 nStatus == ( NTSTATUS )0xC00000BAL ) {
		return SIRFileResult::FileAccessDenied;
	}
	return SIRFileResult::FileIoError;
}

static bool sirRootSafeAttributesWindows( HANDLE hObject, bool bDirectory ) noexcept
{
	FILE_ATTRIBUTE_TAG_INFO info{};
	if ( !GetFileInformationByHandleEx( hObject, FileAttributeTagInfo, &info, sizeof( info ) ) ||
		 ( info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 ) {
		return false;
	}
	return bDirectory ? ( info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0
					  : ( info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY ) == 0 && GetFileType( hObject ) == FILE_TYPE_DISK;
}

SIRPlatformRootDirectory::SIRPlatformRootDirectory( void ) noexcept
	: m_hNativeDirectory( INVALID_HANDLE_VALUE )
{
}

SIRPlatformRootDirectory::SIRPlatformRootDirectory( SIRPlatformRootDirectory&& other ) noexcept
	: m_hNativeDirectory( other.m_hNativeDirectory )
{
	other.m_hNativeDirectory = INVALID_HANDLE_VALUE;
}

SIRPlatformRootDirectory::~SIRPlatformRootDirectory( void ) noexcept
{
	static_cast<void>( close() );
}

bool SIRPlatformRootDirectory::isOpen( void ) const noexcept
{
	return m_hNativeDirectory != INVALID_HANDLE_VALUE;
}

SIRFileResult SIRPlatformRootDirectory::openRoot( const char *pszRootPath ) noexcept
{
	if ( isOpen() || pszRootPath == nullptr || pszRootPath[0] == '\0' ) {
		return SIRFileResult::FileInvalidArgument;
	}
	wchar_t szRoot[32768];
	if ( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, pszRootPath, -1, szRoot, 32768 ) == 0 ) {
		return SIRFileResult::FileInvalidArgument;
	}
	HANDLE hRoot = CreateFileW( szRoot,
		FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		nullptr,
		OPEN_EXISTING,
		FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,
		nullptr );
	if ( hRoot == INVALID_HANDLE_VALUE ) {
		return SIRPlatformFile::nativeError( GetLastError(), true );
	}
	if ( !sirRootSafeAttributesWindows( hRoot, true ) ) {
		CloseHandle( hRoot );
		return SIRFileResult::FileAccessDenied;
	}
	m_hNativeDirectory = hRoot;
	return SIRFileResult::FileOk;
}

// All relative opens use one validated component and never a native absolute path.
struct SIRRootOpenOptions
{
	ACCESS_MASK nAccess;
	ULONG nDisposition;
	ULONG nOptions;
};

static SIRFileResult sirRootOpenWindows( HANDLE hParent, SIRStringView leaf, const SIRRootOpenOptions& rOptions, HANDLE *pHandle ) noexcept
{
	HMODULE hNtdll = GetModuleHandleW( L"ntdll.dll" );
	const sirRootNtCreateFile_t pfnCreate = hNtdll ? reinterpret_cast<sirRootNtCreateFile_t>( GetProcAddress( hNtdll, "NtCreateFile" ) ) : nullptr;
	if ( !pfnCreate ) {
		return SIRFileResult::FileIoError;
	}
	wchar_t szWide[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
	const int nWide = MultiByteToWideChar(
		CP_UTF8, MB_ERR_INVALID_CHARS, leaf.getData(), static_cast<int>( leaf.getSize() ), szWide, SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES );
	if ( nWide <= 0 ) {
		return SIRFileResult::FileInvalidArgument;
	}
	UNICODE_STRING component{};
	component.Buffer = szWide;
	component.Length = component.MaximumLength = static_cast<USHORT>( nWide * sizeof( wchar_t ) );
	OBJECT_ATTRIBUTES attributes{};
	attributes.Length = sizeof( attributes );
	attributes.RootDirectory = hParent;
	attributes.ObjectName = &component;
	attributes.Attributes = OBJ_CASE_INSENSITIVE | SIR_ROOT_DONT_REPARSE;
	IO_STATUS_BLOCK io{};
	HANDLE hChild = nullptr;
	const NTSTATUS nStatus = pfnCreate( &hChild,
		rOptions.nAccess | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
		&attributes,
		&io,
		nullptr,
		FILE_ATTRIBUTE_NORMAL,
		FILE_SHARE_READ | FILE_SHARE_WRITE | ( ( rOptions.nOptions & SIR_ROOT_DIRECTORY_FILE ) ? 0 : FILE_SHARE_DELETE ),
		rOptions.nDisposition,
		rOptions.nOptions | SIR_ROOT_OPEN_REPARSE_POINT,
		nullptr,
		0 );
	if ( nStatus < 0 ) {
		return sirRootNativeErrorWindows( nStatus );
	}
	FILE_ATTRIBUTE_TAG_INFO info{};
	if ( !hChild || !GetFileInformationByHandleEx( hChild, FileAttributeTagInfo, &info, sizeof( info ) ) ||
		 ( info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) || GetFileType( hChild ) != FILE_TYPE_DISK ) {
		if ( hChild ) {
			CloseHandle( hChild );
		}
		return SIRFileResult::FileAccessDenied;
	}
	*pHandle = hChild;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformRootDirectory::openDirectory( SIRStringView path, bool bCreate, SIRPlatformRootDirectory *pDirectory ) const noexcept
{
	if ( !pDirectory || pDirectory->isOpen() || ( !path.isEmpty() && !validRelative( path ) ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	HANDLE hParent = INVALID_HANDLE_VALUE;
	if ( !DuplicateHandle( GetCurrentProcess(), m_hNativeDirectory, GetCurrentProcess(), &hParent, 0, FALSE, DUPLICATE_SAME_ACCESS ) ) {
		return SIRPlatformFile::nativeError( GetLastError(), true );
	}
	const SIRRootOpenOptions options{
		FILE_LIST_DIRECTORY | FILE_TRAVERSE, bCreate ? SIR_ROOT_OPEN_OR_CREATE : SIR_ROOT_OPEN_EXISTING, SIR_ROOT_DIRECTORY_FILE | SIR_ROOT_SYNCHRONOUS };
	for ( uint32_t nStart = 0; nStart < path.getSize(); ) {
		uint32_t nEnd = nStart;
		while ( nEnd < path.getSize() && path.at( nEnd ) != '/' ) {
			++nEnd;
		}
		HANDLE hChild = nullptr;
		const SIRFileResult eOpen = sirRootOpenWindows( hParent, path.substr( nStart, nEnd - nStart ), options, &hChild );
		CloseHandle( hParent );
		if ( eOpen != SIRFileResult::FileOk ) {
			return eOpen;
		}
		hParent = hChild;
		nStart = nEnd + 1;
	}
	pDirectory->m_hNativeDirectory = hParent;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformRootDirectory::openFile( SIRStringView path, SIRFileOpenFlag eFlags, SIRPlatformFile *pFile ) const noexcept
{
	const uint32_t nFlags = static_cast<uint32_t>( eFlags );
	if ( !pFile || pFile->isOpen() || !SIRPlatformFile::validFlags( nFlags ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory parent;
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( path, &parent, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	const bool bRead = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ) ) != 0;
	const bool bWrite = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) ) != 0;
	const bool bCreate = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) ) != 0;
	const bool bExclusive = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenExclusive ) ) != 0;
	const SIRRootOpenOptions options{ ( bRead ? GENERIC_READ : 0u ) | ( bWrite ? GENERIC_WRITE : 0u ),
		bExclusive ? SIR_ROOT_CREATE_NEW
		: bCreate  ? SIR_ROOT_OPEN_OR_CREATE
				   : SIR_ROOT_OPEN_EXISTING,
		SIR_ROOT_NON_DIRECTORY_FILE };
	HANDLE hFile = nullptr;
	const SIRFileResult eOpen = sirRootOpenWindows( parent.m_hNativeDirectory, leaf, options, &hFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	LARGE_INTEGER size{};
	if ( !GetFileSizeEx( hFile, &size ) || size.QuadPart < 0 ) {
		CloseHandle( hFile );
		return SIRFileResult::FileIoError;
	}
	pFile->m_hNativeHandle = hFile;
	pFile->m_nFlags = nFlags;
	pFile->m_nCursor = ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenAppend ) ) ? static_cast<uint64_t>( size.QuadPart ) : 0;
	if ( nFlags & static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) ) {
		const SIRFileResult eTruncate = pFile->truncate( 0 );
		if ( eTruncate != SIRFileResult::FileOk ) {
			static_cast<void>( pFile->close() );
			return eTruncate;
		}
	}
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformRootDirectory::query( SIRStringView path, SIRFileInfo *pInfo ) const noexcept
{
	if ( !pInfo ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !isOpen() ) {
		return SIRFileResult::FileClosed;
	}
	HANDLE hFile = m_hNativeDirectory;
	SIRPlatformRootDirectory parent;
	if ( !path.isEmpty() ) {
		SIRStringView leaf;
		const SIRFileResult eParent = openParent( path, &parent, &leaf );
		if ( eParent != SIRFileResult::FileOk ) {
			return eParent;
		}
		const SIRRootOpenOptions options{ FILE_READ_ATTRIBUTES, SIR_ROOT_OPEN_EXISTING, SIR_ROOT_SYNCHRONOUS };
		const SIRFileResult eOpen = sirRootOpenWindows( parent.m_hNativeDirectory, leaf, options, &hFile );
		if ( eOpen != SIRFileResult::FileOk ) {
			return eOpen;
		}
	}
	BY_HANDLE_FILE_INFORMATION info{};
	const BOOL bOk = GetFileInformationByHandle( hFile, &info );
	const DWORD nError = GetLastError();
	if ( hFile != m_hNativeDirectory ) {
		CloseHandle( hFile );
	}
	if ( !bOk ) {
		return SIRPlatformFile::nativeError( nError, true );
	}
	pInfo->nSizeBytes = ( static_cast<uint64_t>( info.nFileSizeHigh ) << 32 ) | info.nFileSizeLow;
	pInfo->nModifiedUnixNanoseconds =
		SIRPlatformFile::unixNanoseconds( ( static_cast<uint64_t>( info.ftLastWriteTime.dwHighDateTime ) << 32 ) | info.ftLastWriteTime.dwLowDateTime );
	pInfo->bDirectory = ( info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
	pInfo->bRegularFile = !pInfo->bDirectory;
	pInfo->bSymlink = ( info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRPlatformRootDirectory::resolveRead(
	SIRStringView logicalPath,
	bool bHideProjectPrivate,
	char *pszResolvedPath,
	uint32_t nResolvedCapacity,
	uint32_t *pnResolvedBytes,
	uint64_t *pnDevice,
	uint64_t *pnFileId,
	bool *pbDirectory,
	bool *pbEncounteredLink,
	bool bHideOwnerLock
) const noexcept
{
	static_cast<void>( bHideProjectPrivate );
	static_cast<void>( bHideOwnerLock );
	if ( !validRelative( logicalPath ) || !pszResolvedPath || !nResolvedCapacity || !pnResolvedBytes || !pnDevice || !pnFileId || !pbDirectory ||
			 !pbEncounteredLink ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return SIRFileResult::FileUnsupported;
}

SIRFileResult SIRPlatformRootDirectory::openReadResolved(
	SIRStringView logicalPath,
	SIRStringView expectedTargetPath,
	bool bHideProjectPrivate,
	uint64_t nDevice,
	uint64_t nFileId,
	SIRPlatformFile *pFile,
	bool bHideOwnerLock
) const noexcept
{
	static_cast<void>( logicalPath );
	static_cast<void>( expectedTargetPath );
	static_cast<void>( bHideProjectPrivate );
	static_cast<void>( bHideOwnerLock );
	static_cast<void>( nDevice );
	static_cast<void>( nFileId );
	return pFile && !pFile->isOpen() ? SIRFileResult::FileUnsupported : SIRFileResult::FileInvalidArgument;
}

SIRFileResult SIRPlatformRootDirectory::enumerateResolved(
	SIRStringView logicalPath,
	SIRStringView expectedTargetPath,
	bool bHideProjectPrivate,
	uint64_t nDevice,
	uint64_t nFileId,
	sirRootVisitor_t pVisitor,
	void *pContext,
	bool bHideOwnerLock
) const noexcept
{
	static_cast<void>( logicalPath );
	static_cast<void>( expectedTargetPath );
	static_cast<void>( bHideProjectPrivate );
	static_cast<void>( bHideOwnerLock );
	static_cast<void>( nDevice );
	static_cast<void>( nFileId );
	static_cast<void>( pContext );
	return pVisitor ? SIRFileResult::FileUnsupported : SIRFileResult::FileInvalidArgument;
}

SIRFileResult SIRPlatformRootDirectory::enumerate( SIRStringView path, sirRootVisitor_t pVisitor, void *pContext ) const noexcept
{
	if ( !pVisitor ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory directory;
	const SIRFileResult eOpen = openDirectory( path, false, &directory );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	alignas( FILE_ID_BOTH_DIR_INFO ) uint8_t szBuffer[8192];
	FILE_INFO_BY_HANDLE_CLASS eClass = FileIdBothDirectoryRestartInfo;
	for ( ;; ) {
		if ( !GetFileInformationByHandleEx( directory.m_hNativeDirectory, eClass, szBuffer, sizeof( szBuffer ) ) ) {
			const DWORD nError = GetLastError();
			return nError == ERROR_NO_MORE_FILES ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( nError, true );
		}
		eClass = FileIdBothDirectoryInfo;
		for ( uint32_t nOffset = 0;; ) {
			const FILE_ID_BOTH_DIR_INFO *pEntry = reinterpret_cast<const FILE_ID_BOTH_DIR_INFO *>( szBuffer + nOffset );
			char szName[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES];
			const int nName = WideCharToMultiByte(
				CP_UTF8, 0, pEntry->FileName, static_cast<int>( pEntry->FileNameLength / sizeof( wchar_t ) ), szName, sizeof( szName ), nullptr, nullptr );
			const SIRStringView name( szName, nName > 0 ? static_cast<uint32_t>( nName ) : 0 );
			if ( validRelative( name ) ) {
				SIRFileInfo info{};
				info.nSizeBytes = pEntry->EndOfFile.QuadPart >= 0 ? static_cast<uint64_t>( pEntry->EndOfFile.QuadPart ) : 0;
				info.nModifiedUnixNanoseconds = SIRPlatformFile::unixNanoseconds( static_cast<uint64_t>( pEntry->LastWriteTime.QuadPart ) );
				info.bDirectory = ( pEntry->FileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
				info.bRegularFile = !info.bDirectory;
				info.bSymlink = ( pEntry->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0;
				if ( !pVisitor( name, &info, pContext ) ) {
					return SIRFileResult::FileOk;
				}
			}
			if ( !pEntry->NextEntryOffset ) {
				break;
			}
			nOffset += pEntry->NextEntryOffset;
		}
	}
}

SIRFileResult SIRPlatformRootDirectory::createDirectory( SIRStringView path, bool bRecursive ) const noexcept
{
	if ( !validRelative( path ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory parent;
	if ( bRecursive ) {
		return openDirectory( path, true, &parent );
	}
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( path, &parent, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	const SIRRootOpenOptions options{ FILE_TRAVERSE, SIR_ROOT_CREATE_NEW, SIR_ROOT_DIRECTORY_FILE | SIR_ROOT_SYNCHRONOUS };
	HANDLE hDirectory = nullptr;
	const SIRFileResult eOpen = sirRootOpenWindows( parent.m_hNativeDirectory, leaf, options, &hDirectory );
	if ( eOpen == SIRFileResult::FileOk ) {
		CloseHandle( hDirectory );
	}
	return eOpen;
}

SIRFileResult SIRPlatformRootDirectory::remove( SIRStringView path ) const noexcept
{
	SIRPlatformRootDirectory parent;
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( path, &parent, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	const SIRRootOpenOptions options{ DELETE, SIR_ROOT_OPEN_EXISTING, SIR_ROOT_SYNCHRONOUS };
	HANDLE hFile = nullptr;
	const SIRFileResult eOpen = sirRootOpenWindows( parent.m_hNativeDirectory, leaf, options, &hFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	FILE_DISPOSITION_INFO info{};
	info.DeleteFile = TRUE;
	const BOOL bOk = SetFileInformationByHandle( hFile, FileDispositionInfo, &info, sizeof( info ) );
	const DWORD nError = GetLastError();
	CloseHandle( hFile );
	return bOk ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( nError, true );
}

SIRFileResult SIRPlatformRootDirectory::removeLink( SIRStringView path ) const noexcept
{
	if ( !validRelative( path ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRPlatformRootDirectory parent;
	SIRStringView leaf;
	const SIRFileResult eParent = openParent( path, &parent, &leaf );
	if ( eParent != SIRFileResult::FileOk ) {
		return eParent;
	}
	const SIRRootOpenOptions options{ DELETE | FILE_READ_ATTRIBUTES, SIR_ROOT_OPEN_EXISTING, SIR_ROOT_SYNCHRONOUS };
	HANDLE hFile = nullptr;
	const SIRFileResult eOpen = sirRootOpenWindows( parent.m_hNativeDirectory, leaf, options, &hFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen;
	}
	BY_HANDLE_FILE_INFORMATION entry{};
	const BOOL bInfo = GetFileInformationByHandle( hFile, &entry );
	if ( !bInfo || !( entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) ) {
		const DWORD nError = bInfo ? ERROR_INVALID_PARAMETER : GetLastError();
		CloseHandle( hFile );
		return bInfo ? SIRFileResult::FileInvalidArgument : SIRPlatformFile::nativeError( nError, true );
	}
	FILE_DISPOSITION_INFO disposition{};
	disposition.DeleteFile = TRUE;
	const BOOL bDeleted = SetFileInformationByHandle( hFile, FileDispositionInfo, &disposition, sizeof( disposition ) );
	const DWORD nError = GetLastError();
	CloseHandle( hFile );
	return bDeleted ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( nError, true );
}

SIRFileResult SIRPlatformRootDirectory::createLink( SIRStringView linkPath, SIRStringView targetPath ) const noexcept
{
	if ( !validRelative( linkPath ) || !validRelative( targetPath ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	return SIRFileResult::FileUnsupported;
}

SIRFileResult SIRPlatformRootDirectory::rename( SIRStringView source, SIRStringView destination ) const noexcept
{
	SIRPlatformRootDirectory sourceParent, destParent;
	SIRStringView sourceLeaf, destLeaf;
	SIRFileResult eResult = openParent( source, &sourceParent, &sourceLeaf );
	if ( eResult != SIRFileResult::FileOk ) {
		return eResult;
	}
	eResult = openParent( destination, &destParent, &destLeaf );
	if ( eResult != SIRFileResult::FileOk ) {
		return eResult;
	}
	SIRFileInfo existing{};
	eResult = destParent.query( destLeaf, &existing );
	if ( eResult != SIRFileResult::FileOk && eResult != SIRFileResult::FileNotFound ) {
		return eResult;
	}
	const SIRRootOpenOptions options{ DELETE, SIR_ROOT_OPEN_EXISTING, SIR_ROOT_SYNCHRONOUS };
	HANDLE hFile = nullptr;
	eResult = sirRootOpenWindows( sourceParent.m_hNativeDirectory, sourceLeaf, options, &hFile );
	if ( eResult != SIRFileResult::FileOk ) {
		return eResult;
	}
	alignas( FILE_RENAME_INFO ) uint8_t szBuffer[sizeof( FILE_RENAME_INFO ) + SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES * sizeof( wchar_t )]{};
	FILE_RENAME_INFO *pInfo = reinterpret_cast<FILE_RENAME_INFO *>( szBuffer );
	const int nWide = MultiByteToWideChar(
		CP_UTF8, MB_ERR_INVALID_CHARS, destLeaf.getData(), static_cast<int>( destLeaf.getSize() ), pInfo->FileName, SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES );
	if ( nWide <= 0 ) {
		CloseHandle( hFile );
		return SIRFileResult::FileInvalidArgument;
	}
	pInfo->ReplaceIfExists = TRUE;
	pInfo->RootDirectory = destParent.m_hNativeDirectory;
	pInfo->FileNameLength = static_cast<DWORD>( nWide * sizeof( wchar_t ) );
	const BOOL bOk = SetFileInformationByHandle( hFile, FileRenameInfo, pInfo, static_cast<DWORD>( sizeof( FILE_RENAME_INFO ) + pInfo->FileNameLength ) );
	const DWORD nError = GetLastError();
	CloseHandle( hFile );
	return bOk ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( nError, true );
}

bool SIRPlatformRootDirectory::prepareReplacement( SIRStringView, SIRPlatformFile& ) const noexcept
{
	// The staging file inherits its parent directory's security descriptor.
	return true;
}

bool SIRPlatformRootDirectory::syncDirectory() const noexcept
{
	// Some Windows filesystems do not support flushing directory handles.
	return isOpen() && FlushFileBuffers( m_hNativeDirectory ) != FALSE;
}

SIRFileResult SIRPlatformRootDirectory::close( void ) noexcept
{
	if ( !isOpen() ) {
		return SIRFileResult::FileOk;
	}
	HANDLE hRoot = m_hNativeDirectory;
	m_hNativeDirectory = INVALID_HANDLE_VALUE;
	return CloseHandle( hRoot ) ? SIRFileResult::FileOk : SIRPlatformFile::nativeError( GetLastError(), true );
}
