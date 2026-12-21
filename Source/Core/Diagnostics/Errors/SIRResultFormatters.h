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

#ifndef __SIR_RESULTFORMATTERS_H__
#define __SIR_RESULTFORMATTERS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <fmt/format.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/VFS/Mounts/SIRVFSMountTable.h>
#include <Core/Platform/Shared/Files/SIRPlatformFile.h>
#include <Core/Config/SIRConfigTypes.h>
#include <Core/Jobs/SIRTaskTypes.h>
#include <Core/Objects/SIRObjectRegistry.h>
#include <Core/Systems/SIREngineSystem.h>
#include <Core/Hardware/SIRHardwareTypes.h>
#include <Core/Compression/SIRCompressionCodec.h>
#include <Core/Platform/Shared/Files/SIRPlatformFileSystem.h>
#include <Core/Platform/Shared/Window/SIRWindowTypes.h>

template <>
struct fmt::formatter<SIRVFSResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRVFSResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRVFSResult::VfsOk:
			name = "VfsOk";
			break;
		case SIRVFSResult::VfsInvalidArgument:
			name = "VfsInvalidArgument";
			break;
		case SIRVFSResult::VfsForbidden:
			name = "VfsForbidden";
			break;
		case SIRVFSResult::VfsNotFound:
			name = "VfsNotFound";
			break;
		case SIRVFSResult::VfsNoCapacity:
			name = "VfsNoCapacity";
			break;
		case SIRVFSResult::VfsStaleHandle:
			name = "VfsStaleHandle";
			break;
		case SIRVFSResult::VfsIoError:
			name = "VfsIoError";
			break;
		case SIRVFSResult::VfsBusy:
			name = "VfsBusy";
			break;
		case SIRVFSResult::VfsStopped:
			name = "VfsStopped";
			break;
		case SIRVFSResult::VfsCommittedNotDurable:
			name = "VfsCommittedNotDurable";
			break;
		case SIRVFSResult::VfsUnsupported:
			name = "VfsUnsupported";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRFileResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRFileResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRFileResult::FileOk:
			name = "FileOk";
			break;
		case SIRFileResult::FileEndOfFile:
			name = "FileEndOfFile";
			break;
		case SIRFileResult::FileClosed:
			name = "FileClosed";
			break;
		case SIRFileResult::FileInvalidArgument:
			name = "FileInvalidArgument";
			break;
		case SIRFileResult::FileOutOfRange:
			name = "FileOutOfRange";
			break;
		case SIRFileResult::FileNotFound:
			name = "FileNotFound";
			break;
		case SIRFileResult::FileAlreadyExists:
			name = "FileAlreadyExists";
			break;
		case SIRFileResult::FileAccessDenied:
			name = "FileAccessDenied";
			break;
		case SIRFileResult::FileNoSpace:
			name = "FileNoSpace";
			break;
		case SIRFileResult::FileIoError:
			name = "FileIoError";
			break;
		case SIRFileResult::FileUnsupported:
			name = "FileUnsupported";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRConfigResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRConfigResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRConfigResult::ConfigOk:
			name = "ConfigOk";
			break;
		case SIRConfigResult::ConfigEnd:
			name = "ConfigEnd";
			break;
		case SIRConfigResult::ConfigNotFound:
			name = "ConfigNotFound";
			break;
		case SIRConfigResult::ConfigInvalidArgument:
			name = "ConfigInvalidArgument";
			break;
		case SIRConfigResult::ConfigInvalidEncoding:
			name = "ConfigInvalidEncoding";
			break;
		case SIRConfigResult::ConfigSyntaxError:
			name = "ConfigSyntaxError";
			break;
		case SIRConfigResult::ConfigTypeMismatch:
			name = "ConfigTypeMismatch";
			break;
		case SIRConfigResult::ConfigDuplicateKey:
			name = "ConfigDuplicateKey";
			break;
		case SIRConfigResult::ConfigInvalidHandle:
			name = "ConfigInvalidHandle";
			break;
		case SIRConfigResult::ConfigLimitExceeded:
			name = "ConfigLimitExceeded";
			break;
		case SIRConfigResult::ConfigOutOfMemory:
			name = "ConfigOutOfMemory";
			break;
		case SIRConfigResult::ConfigIoError:
			name = "ConfigIoError";
			break;
		case SIRConfigResult::ConfigResolutionError:
			name = "ConfigResolutionError";
			break;
		case SIRConfigResult::ConfigCancelled:
			name = "ConfigCancelled";
			break;
		case SIRConfigResult::ConfigUnsupportedFeature:
			name = "ConfigUnsupportedFeature";
			break;
		case SIRConfigResult::ConfigUnsupportedVersion:
			name = "ConfigUnsupportedVersion";
			break;
		case SIRConfigResult::ConfigInternalError:
			name = "ConfigInternalError";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRTaskResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRTaskResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRTaskResult::TaskResultSuccess:
			name = "TaskResultSuccess";
			break;
		case SIRTaskResult::TaskResultFailure:
			name = "TaskResultFailure";
			break;
		case SIRTaskResult::TaskResultPending:
			name = "TaskResultPending";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRObjectResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRObjectResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRObjectResult::ObjectOk:
			name = "ObjectOk";
			break;
		case SIRObjectResult::ObjectInvalidArgument:
			name = "ObjectInvalidArgument";
			break;
		case SIRObjectResult::ObjectNotInitialized:
			name = "ObjectNotInitialized";
			break;
		case SIRObjectResult::ObjectDuplicateId:
			name = "ObjectDuplicateId";
			break;
		case SIRObjectResult::ObjectNotFound:
			name = "ObjectNotFound";
			break;
		case SIRObjectResult::ObjectOutOfCapacity:
			name = "ObjectOutOfCapacity";
			break;
		case SIRObjectResult::ObjectSealed:
			name = "ObjectSealed";
			break;
		case SIRObjectResult::ObjectTypeMismatch:
			name = "ObjectTypeMismatch";
			break;
		case SIRObjectResult::ObjectStaleHandle:
			name = "ObjectStaleHandle";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRSystemResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRSystemResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRSystemResult::SystemOk:
			name = "SystemOk";
			break;
		case SIRSystemResult::SystemBusy:
			name = "SystemBusy";
			break;
		case SIRSystemResult::SystemError:
			name = "SystemError";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRHardwareResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRHardwareResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRHardwareResult::HardwareOk:
			name = "HardwareOk";
			break;
		case SIRHardwareResult::HardwarePartial:
			name = "HardwarePartial";
			break;
		case SIRHardwareResult::HardwareUnknown:
			name = "HardwareUnknown";
			break;
		case SIRHardwareResult::HardwareUnsupported:
			name = "HardwareUnsupported";
			break;
		case SIRHardwareResult::HardwareAccessDenied:
			name = "HardwareAccessDenied";
			break;
		case SIRHardwareResult::HardwareStale:
			name = "HardwareStale";
			break;
		case SIRHardwareResult::HardwareOutOfCapacity:
			name = "HardwareOutOfCapacity";
			break;
		case SIRHardwareResult::HardwareInvalid:
			name = "HardwareInvalid";
			break;
		case SIRHardwareResult::HardwareOsError:
			name = "HardwareOsError";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRCompressionResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRCompressionResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRCompressionResult::CompressionSuccess:
			name = "CompressionSuccess";
			break;
		case SIRCompressionResult::CompressionInvalidArgument:
			name = "CompressionInvalidArgument";
			break;
		case SIRCompressionResult::CompressionUnsupportedCodec:
			name = "CompressionUnsupportedCodec";
			break;
		case SIRCompressionResult::CompressionUnsupportedVersion:
			name = "CompressionUnsupportedVersion";
			break;
		case SIRCompressionResult::CompressionUnsupportedLevel:
			name = "CompressionUnsupportedLevel";
			break;
		case SIRCompressionResult::CompressionInsufficientCapacity:
			name = "CompressionInsufficientCapacity";
			break;
		case SIRCompressionResult::CompressionInsufficientScratch:
			name = "CompressionInsufficientScratch";
			break;
		case SIRCompressionResult::CompressionOutOfMemory:
			name = "CompressionOutOfMemory";
			break;
		case SIRCompressionResult::CompressionCorruptedData:
			name = "CompressionCorruptedData";
			break;
		case SIRCompressionResult::CompressionTruncatedData:
			name = "CompressionTruncatedData";
			break;
		case SIRCompressionResult::CompressionSizeMismatch:
			name = "CompressionSizeMismatch";
			break;
		case SIRCompressionResult::CompressionDictionaryRequired:
			name = "CompressionDictionaryRequired";
			break;
		case SIRCompressionResult::CompressionDictionaryMismatch:
			name = "CompressionDictionaryMismatch";
			break;
		case SIRCompressionResult::CompressionEncodingFailed:
			name = "CompressionEncodingFailed";
			break;
		case SIRCompressionResult::CompressionDecodingFailed:
			name = "CompressionDecodingFailed";
			break;
		case SIRCompressionResult::CompressionInternalError:
			name = "CompressionInternalError";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRFileSystemResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRFileSystemResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRFileSystemResult::FilesystemOk:
			name = "FilesystemOk";
			break;
		case SIRFileSystemResult::FilesystemInvalidArgument:
			name = "FilesystemInvalidArgument";
			break;
		case SIRFileSystemResult::FilesystemNotFound:
			name = "FilesystemNotFound";
			break;
		case SIRFileSystemResult::FilesystemAlreadyExists:
			name = "FilesystemAlreadyExists";
			break;
		case SIRFileSystemResult::FilesystemAccessDenied:
			name = "FilesystemAccessDenied";
			break;
		case SIRFileSystemResult::FilesystemBufferTooSmall:
			name = "FilesystemBufferTooSmall";
			break;
		case SIRFileSystemResult::FilesystemStopped:
			name = "FilesystemStopped";
			break;
		case SIRFileSystemResult::FilesystemIoError:
			name = "FilesystemIoError";
			break;
		case SIRFileSystemResult::FilesystemInvalidPath:
			name = "FilesystemInvalidPath";
			break;
		case SIRFileSystemResult::FilesystemOutOfCapacity:
			name = "FilesystemOutOfCapacity";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRWindowResult> : fmt::formatter<fmt::string_view>
{
	template <typename Context>
	typename Context::iterator format( SIRWindowResult value, Context& context ) const
	{
		fmt::string_view name;
		switch ( value ) {
		case SIRWindowResult::Ok:
			name = "Ok";
			break;
		case SIRWindowResult::InvalidArgument:
			name = "InvalidArgument";
			break;
		case SIRWindowResult::InvalidHandle:
			name = "InvalidHandle";
			break;
		case SIRWindowResult::WrongThread:
			name = "WrongThread";
			break;
		case SIRWindowResult::OutOfCapacity:
			name = "OutOfCapacity";
			break;
		case SIRWindowResult::EventsLost:
			name = "EventsLost";
			break;
		case SIRWindowResult::NotReady:
			name = "NotReady";
			break;
		case SIRWindowResult::Unsupported:
			name = "Unsupported";
			break;
		case SIRWindowResult::Busy:
			name = "Busy";
			break;
		case SIRWindowResult::NativeFailure:
			name = "NativeFailure";
			break;
		case SIRWindowResult::Stopped:
			name = "Stopped";
			break;
		default:
			name = "Unknown";
			break;
		}
		return fmt::formatter<fmt::string_view>::format( name, context );
	}
};

template <>
struct fmt::formatter<SIRTaskHandle>
{
	constexpr fmt::format_parse_context::iterator parse( fmt::format_parse_context& context )
	{
		return context.begin();
	}

	template <typename Context>
	typename Context::iterator format( const SIRTaskHandle& handle, Context& context ) const
	{
		return fmt::format_to( context.out(), FMT_STRING( "Task({}:{})" ), handle.nSlot, handle.nGeneration );
	}
};

template <>
struct fmt::formatter<SIRObjectHandle>
{
	constexpr fmt::format_parse_context::iterator parse( fmt::format_parse_context& context )
	{
		return context.begin();
	}

	template <typename Context>
	typename Context::iterator format( const SIRObjectHandle& handle, Context& context ) const
	{
		return fmt::format_to( context.out(), FMT_STRING( "Object({}:{}:{})" ), handle.nStableId, handle.iSlot, handle.nGeneration );
	}
};
#endif // __SIR_RESULTFORMATTERS_H__
