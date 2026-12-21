#include "SIRGLTexture.h"
#include "SIRGLDevice.h"
#include "SIRGLUtilities.h"

static GLenum toGLDimension( SIRRenderTextureDimension eDimension )
{
	switch ( eDimension ) {
		case SIRRenderTextureDimension::Texture1D:
			return GL_TEXTURE_1D;
		case SIRRenderTextureDimension::Texture2D:
			return GL_TEXTURE_2D;
		case SIRRenderTextureDimension::Texture3D:
			return GL_TEXTURE_3D;
		case SIRRenderTextureDimension::Cube:
			return GL_TEXTURE_CUBE_MAP;
		case SIRRenderTextureDimension::Texture1DArray:
			return GL_TEXTURE_1D_ARRAY;
		case SIRRenderTextureDimension::Texture2DArray:
			return GL_TEXTURE_2D_ARRAY;
		case SIRRenderTextureDimension::CubeArray:
			return GL_TEXTURE_CUBE_MAP_ARRAY;
	}
	return GL_INVALID_ENUM;
}

SIRGLTexture::SIRGLTexture( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
	: SIRRenderResource( pDevice ),
	  SIRRenderTexture( pDevice, rDesc ),
	  m_hTextureID( 0 )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	const GLenum eDimension = toGLDimension( rDesc.eDimension );
	const GLenum eMinFilter = SIRGLUtilities::toGLFilter( rDesc.eFilter );
	const GLenum eMagFilter = SIRGLUtilities::toGLFilter( rDesc.eFilter );

	glDevice.createTextures( eDimension, 1, &m_hTextureID );
	glDevice.textureParameteri( eDimension, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glDevice.textureParameteri( eDimension, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glDevice.textureParameteri( eDimension, GL_TEXTURE_MIN_FILTER, static_cast<GLint>( eMinFilter ) );
	glDevice.textureParameteri( eDimension, GL_TEXTURE_MAG_FILTER, static_cast<GLint>( eMagFilter ) );

	if ( glDevice.supportsCapability( SIRGLExtension::SparseTexture ) ) {
		glDevice.textureParameteri( eDimension, GL_TEXTURE_SPARSE_ARB, GL_FALSE );
	}

	glDevice.textureStorage2D(
		m_hTextureID,
		static_cast<GLsizei>( rDesc.nMipCount ),
		SIRGLUtilities::toGLFormat( rDesc.eFormat ),
		static_cast<GLsizei>( rDesc.nWidth ),
		static_cast<GLsizei>( rDesc.nHeight )
	);

	if ( !rDesc.data.empty() ) {
	}
}

SIRGLTexture::~SIRGLTexture() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hTextureID != 0 ) {
		glDevice.deleteTextures( 1, &m_hTextureID );
		m_hTextureID = 0;
	}
}

SIRRenderResult SIRGLTexture::clear( const SIRRenderRect& rRegion ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	// TODO: implement

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLTexture::copy( SIRResourceWritePtr<SIRRenderTexture>& pDest, const SIRRenderRect& rBox ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLTexture::read( SIRSpan<uint8_t>& rDest, const SIRRenderRect& rRegion ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLTexture::upload( const SIRSpan<const uint8_t>& rSource, const SIRRenderRect& rSourceRegion, const SIRRenderRect& rTargetRegion ) noexcept
{
	return SIRRenderResult::Success;
}
