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

#include "Importers/SIREditorAudioImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// dr_wav implementation
#define DR_WAV_IMPLEMENTATION
#include <ThirdParty/dr_libs/dr_wav.h>

// dr_flac implementation
#define DR_FLAC_IMPLEMENTATION
#include <ThirdParty/dr_libs/dr_flac.h>

// dr_mp3 implementation
#define DR_MP3_IMPLEMENTATION
#include <ThirdParty/dr_libs/dr_mp3.h>

// SDL3 audio for Vorbis/Opus
#include <SDL3/SDL_audio.h>

const SIRStringView SIREditorAudioImporter::s_SupportedExtensions[5] = {
    ".wav", ".flac", ".mp3", ".ogg", ".opus"
};

SIREditorAudioImporter::SIREditorAudioImporter( void ) noexcept
{
}

SIRAssetType SIREditorAudioImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Audio;
}

SIRSpan<const SIRStringView> SIREditorAudioImporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 5);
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

static SIRAssetResult readSourceFileBinary( SIRVirtualFileSystem *pVFS, const SIRStringView& sourcePath, SIRVector<uint8_t>& outData )
{
    SIRVFSPath vfsSourcePath = makeVFSPath( SIRStringOps::format( "project://{}", sourcePath ) );
    SIRVFSFile *pFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsSourcePath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    uint64_t fileSize = 0;
    SIRFileResult sizeResult = pFile->getSize( &fileSize );
    if ( sizeResult != SIRFileResult::FileOk ) {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    outData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( outData.data(), fileSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
}

static SIRAssetResult writeAudioData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pHeader, size_t headerSize, const void *pData, size_t dataSize )
{
    SIRVFSPath vfsImportedPath = makeVFSPath( importedPath );
    
    // Ensure directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( importedPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Combine header and data into single buffer for atomic write
    size_t totalSize = headerSize + dataSize;
    SIRVector<uint8_t> combinedData;
    combinedData.resize( totalSize );
    std::memcpy( combinedData.data(), pHeader, headerSize );
    std::memcpy( combinedData.data() + headerSize, pData, dataSize );

    // Use atomic write
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = vfsImportedPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( combinedData.data(), combinedData.size() );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult writeMetaFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, uint32_t sampleRate, uint32_t channels, uint32_t bitsPerSample, uint64_t totalFrames, bool isCompressed, const SIRString& sourcePath )
{
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "sample_rate={}\nchannels={}\nbits_per_sample={}\ntotal_frames={}\ncompressed={}\nsource={}\n",
        sampleRate, channels, bitsPerSample, totalFrames, isCompressed ? 1 : 0, sourcePath );

    SIRVFSPath metaPath = makeVFSPath( SIRStringOps::format( "{}.meta", importedPath ) );
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.meta.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = metaPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( reinterpret_cast<const uint8_t *>( metaBuilder.c_str() ), metaBuilder.size() );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult importWAV( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read file into memory
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Decode WAV with dr_wav
    drwav wav;
    if ( !drwav_init_memory( &wav, fileData.data(), static_cast<size_t>( fileData.size() ), NULL ) )
    {
        SIR_LOG_ERROR( "Asset", "Failed to parse WAV {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    uint32_t sampleRate = wav.sampleRate;
    uint32_t channels = wav.channels;
    uint32_t bitsPerSample = wav.bitsPerSample;
    uint64_t totalFrames = wav.totalPCMFrameCount;

    // Write audio header
    struct AudioHeader
    {
        char magic[8];      // "SIRAUD"
        uint32_t version;   // 1
        uint32_t sampleRate;
        uint32_t channels;
        uint32_t bitsPerSample;
        uint64_t totalFrames;
        uint32_t isCompressed;
        uint32_t reserved[2];
    };

    AudioHeader header;
    std::memcpy( header.magic, "SIRAUD  ", 8 );
    header.version = 1;
    header.sampleRate = sampleRate;
    header.channels = channels;
    header.bitsPerSample = bitsPerSample;
    header.totalFrames = totalFrames;
    header.isCompressed = 0;
    header.reserved[0] = 0;
    header.reserved[1] = 0;

    // Read and write PCM data in chunks
    const size_t chunkFrames = 4096;
    SIRVector<int16_t> pcmBuffer;
    pcmBuffer.resize( chunkFrames * channels );

    SIRVector<uint8_t> allPcmData;
    allPcmData.reserve( static_cast<size_t>( totalFrames ) * channels * sizeof( int16_t ) );

    while ( true )
    {
        uint64_t framesRead = drwav_read_pcm_frames_s16( &wav, chunkFrames, pcmBuffer.data() );
        if ( framesRead == 0 )
            break;

        size_t dataSize = static_cast<size_t>( framesRead ) * channels * sizeof( int16_t );
        size_t offset = allPcmData.size();
        allPcmData.resize( offset + dataSize );
        std::memcpy( allPcmData.data() + offset, pcmBuffer.data(), dataSize );
    }

    drwav_uninit( &wav );

    // Write audio data
    SIRAssetResult writeResult = writeAudioData( pVFS, rAsset.importedPath, &header, sizeof( header ), allPcmData.data(), allPcmData.size() );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    return writeMetaFile( pVFS, rAsset.importedPath, sampleRate, channels, bitsPerSample, totalFrames, false, rAsset.sourcePath );
}

static SIRAssetResult importFLAC( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read file into memory
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Decode FLAC with dr_flac
    drflac* flac = drflac_open_memory( fileData.data(), static_cast<size_t>( fileData.size() ), NULL );
    if ( !flac )
    {
        SIR_LOG_ERROR( "Asset", "Failed to parse FLAC {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    uint32_t sampleRate = flac->sampleRate;
    uint32_t channels = flac->channels;
    uint32_t bitsPerSample = flac->bitsPerSample;
    uint64_t totalFrames = flac->totalPCMFrameCount;

    // Write audio header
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
    std::memcpy( header.magic, "SIRAUD  ", 8 );
    header.version = 1;
    header.sampleRate = sampleRate;
    header.channels = channels;
    header.bitsPerSample = bitsPerSample;
    header.totalFrames = totalFrames;
    header.isCompressed = 0;
    header.reserved[0] = 0;
    header.reserved[1] = 0;

    // Read and write PCM data in chunks
    const size_t chunkFrames = 4096;
    SIRVector<int16_t> pcmBuffer;
    pcmBuffer.resize( chunkFrames * channels );

    SIRVector<uint8_t> allPcmData;
    allPcmData.reserve( static_cast<size_t>( totalFrames ) * channels * sizeof( int16_t ) );

    while ( true )
    {
        uint64_t framesRead = drflac_read_pcm_frames_s16( flac, chunkFrames, pcmBuffer.data() );
        if ( framesRead == 0 )
            break;

        size_t dataSize = static_cast<size_t>( framesRead ) * channels * sizeof( int16_t );
        size_t offset = allPcmData.size();
        allPcmData.resize( offset + dataSize );
        std::memcpy( allPcmData.data() + offset, pcmBuffer.data(), dataSize );
    }

    drflac_close( flac );

    // Write audio data
    SIRAssetResult writeResult = writeAudioData( pVFS, rAsset.importedPath, &header, sizeof( header ), allPcmData.data(), allPcmData.size() );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    return writeMetaFile( pVFS, rAsset.importedPath, sampleRate, channels, bitsPerSample, totalFrames, false, rAsset.sourcePath );
}

static SIRAssetResult importMP3( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read file into memory
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Decode MP3 with dr_mp3
    drmp3 mp3;
    if ( !drmp3_init_memory( &mp3, fileData.data(), static_cast<size_t>( fileData.size() ), NULL ) )
    {
        SIR_LOG_ERROR( "Asset", "Failed to parse MP3 {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    uint32_t sampleRate = mp3.sampleRate;
    uint32_t channels = mp3.channels;
    uint32_t bitsPerSample = 16; // dr_mp3 outputs 16-bit
    uint64_t totalFrames = mp3.totalPCMFrameCount;

    // Write audio header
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
    std::memcpy( header.magic, "SIRAUD  ", 8 );
    header.version = 1;
    header.sampleRate = sampleRate;
    header.channels = channels;
    header.bitsPerSample = bitsPerSample;
    header.totalFrames = totalFrames;
    header.isCompressed = 0;
    header.reserved[0] = 0;
    header.reserved[1] = 0;

    // Read and write PCM data in chunks
    const size_t chunkFrames = 4096;
    SIRVector<int16_t> pcmBuffer;
    pcmBuffer.resize( chunkFrames * channels );

    SIRVector<uint8_t> allPcmData;
    allPcmData.reserve( static_cast<size_t>( totalFrames ) * channels * sizeof( int16_t ) );

    while ( true )
    {
        uint64_t framesRead = drmp3_read_pcm_frames_s16( &mp3, chunkFrames, pcmBuffer.data() );
        if ( framesRead == 0 )
            break;

        size_t dataSize = static_cast<size_t>( framesRead ) * channels * sizeof( int16_t );
        size_t offset = allPcmData.size();
        allPcmData.resize( offset + dataSize );
        std::memcpy( allPcmData.data() + offset, pcmBuffer.data(), dataSize );
    }

    drmp3_uninit( &mp3 );

    // Write audio data
    SIRAssetResult writeResult = writeAudioData( pVFS, rAsset.importedPath, &header, sizeof( header ), allPcmData.data(), allPcmData.size() );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    return writeMetaFile( pVFS, rAsset.importedPath, sampleRate, channels, bitsPerSample, totalFrames, false, rAsset.sourcePath );
}

static SIRAssetResult importOGG( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // OGG Vorbis would use libvorbis + libogg or SDL3
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    SIR_LOG_ERROR( "Asset", "OGG Vorbis import requires libvorbis/libogg integration (not yet implemented)" );
    return SIRAssetResult::MissingDependency;
}

static SIRAssetResult importOpus( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // OGG Opus would use libopus + libogg
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    SIR_LOG_ERROR( "Asset", "Opus import requires libopus/libogg integration (not yet implemented)" );
    return SIRAssetResult::MissingDependency;
}

SIRAssetResult SIREditorAudioImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );

    // Dispatch based on extension
    if ( ext == ".wav" )
    {
        return importWAV( pVFS, rAsset );
    }
    else if ( ext == ".flac" )
    {
        return importFLAC( pVFS, rAsset );
    }
    else if ( ext == ".mp3" )
    {
        return importMP3( pVFS, rAsset );
    }
    else if ( ext == ".ogg" )
    {
        return importOGG( pVFS, rAsset );
    }
    else if ( ext == ".opus" )
    {
        return importOpus( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}