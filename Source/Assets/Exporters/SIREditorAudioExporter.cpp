/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include "Exporters/SIREditorAudioExporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// dr_wav for WAV export
#define DR_WAV_IMPLEMENTATION
#include <ThirdParty/dr_libs/dr_wav.h>

// dr_flac for FLAC export
#define DR_FLAC_IMPLEMENTATION
#include <ThirdParty/dr_libs/dr_flac.h>

const SIRStringView SIREditorAudioExporter::s_SupportedExtensions[3] = {
    ".wav", ".flac", ".ogg"
};

SIREditorAudioExporter::SIREditorAudioExporter( void ) noexcept
{
}

SIRAssetType SIREditorAudioExporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Audio;
}

SIRSpan<const SIRStringView> SIREditorAudioExporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 3);
}

static void toLowerInPlace(SIRString& str)
{
    for (char& c : str)
    {
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    }
}

static SIRVFSPath makeVFSPath( const SIRStringView& path )
{
    SIRVFSPath vfsPath;
    SIRVFSPathResult result = vfsPath.tryAssign( path );
    SIR_UNUSED( result );
    return vfsPath;
}

static SIRAssetResult readAudioFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, 
    uint32_t& outSampleRate, uint32_t& outChannels, uint32_t& outBitsPerSample, uint64_t& outTotalFrames, SIRVector<uint8_t>& outPcmData )
{
    SIRVFSPath vfsPath = makeVFSPath( importedPath );
    SIRVFSFile *pFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    // Read audio header
    struct AudioHeader
    {
        char magic[8];
        uint32_t version;
        uint32_t sampleRate;
        uint32_t channels;
        uint32_t bitsPerSample;
        uint64_t totalFrames;
        uint32_t isCompressed;
        uint32_t reserved[2];
    };

    AudioHeader header;
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( &header, sizeof( header ), &bytesRead );
    if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( header ) )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    // Validate magic
    if ( std::memcmp( header.magic, "SIRAUD", 6 ) != 0 || header.version != 1 )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::InvalidFormat;
    }

    outSampleRate = header.sampleRate;
    outChannels = header.channels;
    outBitsPerSample = header.bitsPerSample;
    outTotalFrames = header.totalFrames;

    // Read PCM data
    uint64_t fileSize = 0;
    pFile->getSize( &fileSize );
    size_t dataSize = static_cast<size_t>( fileSize ) - sizeof( header );
    outPcmData.resize( dataSize );
    readResult = pFile->read( outPcmData.data(), dataSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk || bytesRead != dataSize )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
}

static SIRAssetResult writeWAVToVFS( SIRVirtualFileSystem *pVFS, const SIRStringView& destPath, 
    uint32_t sampleRate, uint32_t channels, uint32_t bitsPerSample, const uint8_t* pcmData, size_t pcmDataSize )
{
    // Use dr_wav to write WAV format to memory, then use VFS
    // For simplicity, write to temp file then use VFS
    
    SIRString tempPathStr = SIRStringOps::format( "{}.tmp", destPath );
    
    drwav_data_format format;
    format.container = drwav_container_riff;
    format.format = DR_WAVE_FORMAT_PCM;
    format.channels = channels;
    format.sampleRate = sampleRate;
    format.bitsPerSample = bitsPerSample;

    drwav wav;
    if ( !drwav_init_file_write( &wav, tempPathStr.c_str(), &format, NULL ) )
    {
        return SIRAssetResult::WriteFailed;
    }

    uint64_t framesWritten = drwav_write_pcm_frames( &wav, pcmDataSize / ( channels * ( bitsPerSample / 8 ) ), pcmData );
    drwav_uninit( &wav );

    if ( framesWritten == 0 )
    {
        SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    // Read temp file and write via VFS
    SIRVFSPath vfsTempPath = makeVFSPath( tempPathStr );
    SIRVFSFile *pTempFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsTempPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pTempFile );
    if ( openResult != SIRFileResult::FileOk )
    {
        SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    uint64_t fileSize = 0;
    pTempFile->getSize( &fileSize );
    SIRVector<uint8_t> fileData;
    fileData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pTempFile->read( fileData.data(), fileSize, &bytesRead );
    pVFS->close( &pTempFile );
    
    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
    {
        SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    SIRVFSPath vfsDestPath = makeVFSPath( destPath );
    SIRVFSPath vfsAtomicTempPath = makeVFSPath( SIRStringOps::format( "{}.sir-tmp", destPath ) );
    
    SIRVFSAtomicWriteRequest request{};
    request.Destination = vfsDestPath;
    request.Temporary = vfsAtomicTempPath;
    request.Bytes = SIRSpan<const uint8_t>( fileData.data(), fileData.size() );
    
    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    
    // Clean up temp file
    SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
    
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult writeFLACToVFS( SIRVirtualFileSystem *pVFS, const SIRStringView& destPath, 
    uint32_t sampleRate, uint32_t channels, uint32_t bitsPerSample, const uint8_t* pcmData, size_t pcmDataSize )
{
    // Use dr_flac to write FLAC format to memory, then use VFS
    // dr_flac doesn't have a built-in encoder, so we'll write WAV instead for now
    SIR_LOG_WARNING( "Asset", "FLAC export not fully implemented, falling back to WAV" );
    return writeWAVToVFS( pVFS, destPath, sampleRate, channels, bitsPerSample, pcmData, pcmDataSize );
}

static SIRAssetResult copyMetaFile( SIRVirtualFileSystem *pVFS, const SIRStringView& srcImportedPath, const SIRStringView& destPath )
{
    SIRVFSPath srcMetaPath = makeVFSPath( SIRStringOps::format( "{}.meta", srcImportedPath ) );
    SIRVFSFile *pSrcFile = nullptr;
    SIRFileResult openResult = pVFS->open( srcMetaPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pSrcFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::Success; // Metadata is optional

    uint64_t fileSize = 0;
    pSrcFile->getSize( &fileSize );
    SIRVector<uint8_t> metaData;
    metaData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pSrcFile->read( metaData.data(), fileSize, &bytesRead );
    pVFS->close( &pSrcFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::Success;

    SIRVFSPath destMetaPath = makeVFSPath( SIRStringOps::format( "{}.meta", destPath ) );
    SIRVFSPath tempMetaPath = makeVFSPath( SIRStringOps::format( "{}.meta.tmp", destPath ) );
    
    SIRVFSAtomicWriteRequest request{};
    request.Destination = destMetaPath;
    request.Temporary = tempMetaPath;
    request.Bytes = SIRSpan<const uint8_t>( metaData.data(), metaData.size() );
    
    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

SIRAssetResult SIREditorAudioExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
{
    if ( rAsset.importedPath.empty() )
        return SIRAssetResult::NotImported;

    if ( rDestination.empty() )
        return SIRAssetResult::InvalidPath;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString destPath( rDestination );
    SIRString ext = SIRStringOps::getExtension( destPath );
    toLowerInPlace( ext );

    // Read the imported audio data
    uint32_t sampleRate = 0, channels = 0, bitsPerSample = 0;
    uint64_t totalFrames = 0;
    SIRVector<uint8_t> pcmData;

    SIRAssetResult readResult = readAudioFile( pVFS, rAsset.importedPath, sampleRate, channels, bitsPerSample, totalFrames, pcmData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Ensure destination directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( destPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Dispatch based on output format
    SIRAssetResult result = SIRAssetResult::UnsupportedFormat;
    if ( ext == ".wav" )
    {
        result = writeWAVToVFS( pVFS, destPath, sampleRate, channels, bitsPerSample, pcmData.data(), pcmData.size() );
    }
    else if ( ext == ".flac" )
    {
        result = writeFLACToVFS( pVFS, destPath, sampleRate, channels, bitsPerSample, pcmData.data(), pcmData.size() );
    }
    else if ( ext == ".ogg" )
    {
        // OGG Vorbis export would need libvorbis
        SIR_LOG_ERROR( "Asset", "OGG Vorbis export requires libvorbis integration (not yet implemented)" );
        return SIRAssetResult::MissingDependency;
    }
    else
    {
        return SIRAssetResult::UnsupportedFormat;
    }

    // Copy companion metadata if it exists
    if ( result == SIRAssetResult::Success )
    {
        copyMetaFile( pVFS, rAsset.importedPath, destPath );
    }

    return result;
}