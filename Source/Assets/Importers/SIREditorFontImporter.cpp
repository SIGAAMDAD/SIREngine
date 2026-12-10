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

#include "Importers/SIREditorFontImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// FreeType
#include <ThirdParty/FreeType/include/freetype/freetype.h>
#include <ThirdParty/FreeType/include/freetype/ftglyph.h>
#include <ThirdParty/FreeType/include/freetype/ftoutln.h>
#include <ThirdParty/FreeType/include/freetype/fttrigon.h>

// HarfBuzz
#include <ThirdParty/HarfBuzz/src/hb.h>
#include <ThirdParty/HarfBuzz/src/hb-ft.h>

// msdfgen
#define MSDFGEN_PUBLIC
#include <ThirdParty/msdfgen/msdfgen.h>
#include <ThirdParty/msdfgen/msdfgen-ext.h>

// stb_rect_pack for atlas packing
#define STB_RECT_PACK_IMPLEMENTATION
#include <ThirdParty/stb/stb_rect_pack.h>

// stb_image_write for atlas output
#include <ThirdParty/stb/stb_image_write.h>

const SIRStringView SIREditorFontImporter::s_SupportedExtensions[2] = {
    ".ttf", ".otf"
};

SIREditorFontImporter::SIREditorFontImporter( void ) noexcept
{
}

SIRAssetType SIREditorFontImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Font;
}

SIRSpan<const SIRStringView> SIREditorFontImporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 2);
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

static SIRAssetResult writeFontData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pData, size_t size )
{
    SIRVFSPath vfsImportedPath = makeVFSPath( importedPath );
    
    // Ensure directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( importedPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Use atomic write
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = vfsImportedPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( static_cast<const uint8_t *>( pData ), size );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult writeMetaFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const SIRString& content )
{
    SIRVFSPath metaPath = makeVFSPath( SIRStringOps::format( "{}.meta", importedPath ) );
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.meta.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = metaPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( reinterpret_cast<const uint8_t *>( content.c_str() ), content.size() );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

struct GlyphRect
{
    uint32_t codepoint;
    int x, y, width, height;
    int xOffset, yOffset;
    int advanceX, advanceY;
};

static SIRAssetResult importFontTTF( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read font file
    SIRVector<uint8_t> fontData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fontData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Write font file to temp location for FreeType (which needs a file path)
    SIRString tempFontPath = SIRStringOps::format( "{}.tmp.font", rAsset.importedPath );
    
    SIRPlatformFile tempFontFile;
    SIRFileResult openResult = tempFontFile.open( tempFontPath.c_str(),
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) |
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) |
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) );
    
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::WriteFailed;

    uint64_t bytesWritten = 0;
    SIRFileResult writeResult = tempFontFile.write( fontData.data(), fontData.size(), &bytesWritten );
    tempFontFile.close();

    if ( writeResult != SIRFileResult::FileOk || bytesWritten != fontData.size() )
    {
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    // Initialize FreeType
    FT_Library ftLibrary;
    FT_Error error = FT_Init_FreeType( &ftLibrary );
    if ( error )
    {
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        SIR_LOG_ERROR( "Asset", "Failed to initialize FreeType for {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    // Load font face
    FT_Face face;
    error = FT_New_Face( ftLibrary, tempFontPath.c_str(), 0, &face );
    if ( error == FT_Err_Unknown_File_Format )
    {
        FT_Done_FreeType( ftLibrary );
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        SIR_LOG_ERROR( "Asset", "Unknown font format for {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }
    else if ( error )
    {
        FT_Done_FreeType( ftLibrary );
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        SIR_LOG_ERROR( "Asset", "Failed to load font face for {}", rAsset.sourcePath );
        return SIRAssetResult::ReadFailed;
    }

    // Select Unicode charmap
    error = FT_Select_Charmap( face, FT_ENCODING_UNICODE );
    if ( error )
    {
        FT_Done_Face( face );
        FT_Done_FreeType( ftLibrary );
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        SIR_LOG_ERROR( "Asset", "Failed to select Unicode charmap for {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    // Font metrics
    int unitsPerEm = face->units_per_EM;
    int ascender = face->ascender;
    int descender = face->descender;
    int faceCount = face->num_faces;

    // Create HarfBuzz font for shaping (optional, for future use)
    hb_font_t* hbFont = hb_ft_font_create( face, NULL );
    hb_buffer_t* hbBuffer = hb_buffer_create();

    // Initialize msdfgen
    msdfgen::FreetypeHandle* msdfFt = msdfgen::initializeFreetype();
    if ( !msdfFt )
    {
        hb_buffer_destroy( hbBuffer );
        hb_font_destroy( hbFont );
        FT_Done_Face( face );
        FT_Done_FreeType( ftLibrary );
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        SIR_LOG_ERROR( "Asset", "Failed to initialize msdfgen FreeType handle" );
        return SIRAssetResult::InvalidFormat;
    }

    msdfgen::FontHandle* msdfFont = msdfgen::loadFont( msdfFt, tempFontPath.c_str() );
    if ( !msdfFont )
    {
        msdfgen::deinitializeFreetype( msdfFt );
        hb_buffer_destroy( hbBuffer );
        hb_font_destroy( hbFont );
        FT_Done_Face( face );
        FT_Done_FreeType( ftLibrary );
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        SIR_LOG_ERROR( "Asset", "Failed to load font in msdfgen for {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    // Determine glyphs to render (basic ASCII + common Unicode)
    SIRVector<uint32_t> glyphCodepoints;
    glyphCodepoints.reserve( 256 );
    
    // ASCII printable (32-126)
    for ( uint32_t cp = 32; cp <= 126; ++cp )
    {
        glyphCodepoints.push_back( cp );
    }
    
    // Extended Latin (160-255)
    for ( uint32_t cp = 160; cp <= 255; ++cp )
    {
        glyphCodepoints.push_back( cp );
    }

    // Get glyph indices
    SIRVector<GlyphRect> glyphs;
    glyphs.reserve( glyphCodepoints.size() );

    // Set font size for rendering (arbitrary 48pt for atlas generation)
    FT_Set_Pixel_Sizes( face, 0, 48 );
    msdfgen::FontHandle* msdfFontSized = msdfgen::loadFont( msdfFt, tempFontPath.c_str() );
    
    // For simplicity, we'll use a fixed atlas size and pack glyphs
    const int atlasWidth = 1024;
    const int atlasHeight = 1024;
    const int padding = 1;

    // Create atlas texture
    SIRVector<uint8_t> atlasData( atlasWidth * atlasHeight, 0 );
    
    // Pack glyphs using stb_rect_pack
    stbrp_context packContext;
    SIRVector<stbrp_node> nodes;
    nodes.resize( atlasWidth );
    stbrp_init_target( &packContext, atlasWidth, atlasHeight, nodes.data(), atlasWidth );

    SIRVector<stbrp_rect> rects;
    rects.resize( glyphCodepoints.size() );

    for ( size_t i = 0; i < glyphCodepoints.size(); ++i )
    {
        uint32_t codepoint = glyphCodepoints[i];
        FT_UInt glyphIndex = FT_Get_Char_Index( face, codepoint );
        if ( glyphIndex == 0 ) continue;

        error = FT_Load_Glyph( face, glyphIndex, FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL );
        if ( error ) continue;

        FT_GlyphSlot slot = face->glyph;
        int width = slot->bitmap.width;
        int height = slot->bitmap.rows;
        if ( width == 0 || height == 0 ) continue;

        rects[i].w = width + padding * 2;
        rects[i].h = height + padding * 2;
        rects[i].id = static_cast<int>( i );
    }

    stbrp_pack_rects( &packContext, rects.data(), static_cast<int>( rects.size() ) );

    // Render glyphs to atlas
    int glyphCount = 0;
    for ( size_t i = 0; i < glyphCodepoints.size(); ++i )
    {
        if ( !rects[i].was_packed ) continue;

        uint32_t codepoint = glyphCodepoints[i];
        FT_UInt glyphIndex = FT_Get_Char_Index( face, codepoint );
        if ( glyphIndex == 0 ) continue;

        error = FT_Load_Glyph( face, glyphIndex, FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL );
        if ( error ) continue;

        FT_GlyphSlot slot = face->glyph;
        int width = slot->bitmap.width;
        int height = slot->bitmap.rows;
        if ( width == 0 || height == 0 ) continue;

        int x = rects[i].x + padding;
        int y = rects[i].y + padding;

        // Copy glyph bitmap to atlas
        for ( int gy = 0; gy < height; ++gy )
        {
            for ( int gx = 0; gx < width; ++gx )
            {
                int atlasX = x + gx;
                int atlasY = y + gy;
                if ( atlasX >= 0 && atlasX < atlasWidth && atlasY >= 0 && atlasY < atlasHeight )
                {
                    atlasData[atlasY * atlasWidth + atlasX] = slot->bitmap.buffer[gy * slot->bitmap.pitch + gx];
                }
            }
        }

        // Store glyph metrics
        GlyphRect glyphRect;
        glyphRect.codepoint = codepoint;
        glyphRect.x = rects[i].x + padding;
        glyphRect.y = rects[i].y + padding;
        glyphRect.width = width;
        glyphRect.height = height;
        glyphRect.xOffset = slot->bitmap_left;
        glyphRect.yOffset = -slot->bitmap_top; // Negative because FreeType Y is up
        glyphRect.advanceX = slot->advance.x >> 6; // Convert from 26.6 fixed point
        glyphRect.advanceY = slot->advance.y >> 6;
        glyphs.push_back( glyphRect );
        ++glyphCount;
    }

    // Write atlas as PNG using VFS
    SIRString atlasPath = SIRStringOps::format( "{}_atlas.png", rAsset.importedPath );
    
    // Write to temp file then use VFS
    SIRString tempAtlasPath = SIRStringOps::format( "{}.tmp", atlasPath );
    int pngResult = stbi_write_png( tempAtlasPath.c_str(), atlasWidth, atlasHeight, 1, atlasData.data(), atlasWidth );
    if ( !pngResult )
    {
        SIR_LOG_ERROR( "Asset", "Failed to write font atlas PNG for {}", rAsset.sourcePath );
        msdfgen::destroyFont( msdfFont );
        msdfgen::destroyFont( msdfFontSized );
        msdfgen::deinitializeFreetype( msdfFt );
        hb_buffer_destroy( hbBuffer );
        hb_font_destroy( hbFont );
        FT_Done_Face( face );
        FT_Done_FreeType( ftLibrary );
        SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    // Read temp file and write via VFS
    SIRVFSPath vfsTempAtlasPath = makeVFSPath( tempAtlasPath );
    SIRVFSFile *pTempAtlasFile = nullptr;
    SIRFileResult openAtlasResult = pVFS->open( vfsTempAtlasPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pTempAtlasFile );
    if ( openAtlasResult == SIRFileResult::FileOk )
    {
        uint64_t fileSize = 0;
        pTempAtlasFile->getSize( &fileSize );
        SIRVector<uint8_t> fileData;
        fileData.resize( static_cast<uint32_t>( fileSize ) );
        uint64_t bytesRead = 0;
        SIRFileResult readResult = pTempAtlasFile->read( fileData.data(), fileSize, &bytesRead );
        pVFS->close( &pTempAtlasFile );
        
        if ( readResult == SIRFileResult::FileOk || readResult == SIRFileResult::FileEndOfFile )
        {
            SIRVFSPath vfsAtlasPath = makeVFSPath( atlasPath );
            SIRVFSPath vfsAtomicTempPath = makeVFSPath( SIRStringOps::format( "{}.sir-tmp", atlasPath ) );
            
            SIRVFSAtomicWriteRequest request{};
            request.Destination = vfsAtlasPath;
            request.Temporary = vfsAtomicTempPath;
            request.Bytes = SIRSpan<const uint8_t>( fileData.data(), fileData.size() );
            
            SIRVFSResult writeResult = pVFS->writeAtomically( request );
            if ( writeResult != SIRVFSResult::VfsOk && writeResult != SIRVFSResult::VfsCommittedNotDurable )
            {
                SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
                SIRPlatformFileSystem::deleteFile( tempAtlasPath.c_str() );
                return SIRAssetResult::WriteFailed;
            }
        }
    }
    
    // Clean up temp files
    SIRPlatformFileSystem::deleteFile( tempFontPath.c_str() );
    SIRPlatformFileSystem::deleteFile( tempAtlasPath.c_str() );

    // Write glyph data binary
    SIRString glyphDataPath = SIRStringOps::format( "{}_glyphs.bin", rAsset.importedPath );
    
    // Build glyph data in memory
    size_t glyphDataSize = sizeof( uint32_t ) + glyphs.size() * sizeof( GlyphRect );
    SIRVector<uint8_t> glyphData;
    glyphData.resize( glyphDataSize );
    uint8_t* ptr = glyphData.data();

    uint32_t glyphCount32 = static_cast<uint32_t>( glyphs.size() );
    std::memcpy( ptr, &glyphCount32, sizeof( glyphCount32 ) );
    ptr += sizeof( glyphCount32 );

    for ( const auto& glyph : glyphs )
    {
        std::memcpy( ptr, &glyph, sizeof( GlyphRect ) );
        ptr += sizeof( GlyphRect );
    }

    SIRAssetResult glyphWriteResult = writeFontData( pVFS, glyphDataPath, glyphData.data(), glyphData.size() );
    if ( glyphWriteResult != SIRAssetResult::Success )
    {
        msdfgen::destroyFont( msdfFont );
        msdfgen::destroyFont( msdfFontSized );
        msdfgen::deinitializeFreetype( msdfFt );
        hb_buffer_destroy( hbBuffer );
        hb_font_destroy( hbFont );
        FT_Done_Face( face );
        FT_Done_FreeType( ftLibrary );
        return glyphWriteResult;
    }

    // Write metadata
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "source={}\n", rAsset.sourcePath );
    metaBuilder.appendFormat( "units_per_em={}\n", unitsPerEm );
    metaBuilder.appendFormat( "ascender={}\n", ascender );
    metaBuilder.appendFormat( "descender={}\n", descender );
    metaBuilder.appendFormat( "face_count={}\n", faceCount );
    metaBuilder.appendFormat( "atlas_width={}\n", atlasWidth );
    metaBuilder.appendFormat( "atlas_height={}\n", atlasHeight );
    metaBuilder.appendFormat( "glyph_count={}\n", glyphCount );

    SIRAssetResult metaResult = writeMetaFile( pVFS, rAsset.importedPath, metaBuilder );

    // Cleanup
    msdfgen::destroyFont( msdfFont );
    msdfgen::destroyFont( msdfFontSized );
    msdfgen::deinitializeFreetype( msdfFt );
    hb_buffer_destroy( hbBuffer );
    hb_font_destroy( hbFont );
    FT_Done_Face( face );
    FT_Done_FreeType( ftLibrary );

    return metaResult;
}

SIRAssetResult SIREditorFontImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );

    // Dispatch based on extension
    if ( ext == ".ttf" || ext == ".otf" )
    {
        return importFontTTF( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}