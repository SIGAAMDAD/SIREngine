#include "SIRGLSampler.h"
#include "../SIRGLDevice.h"
#include "../SIRGLUtilities.h"

SIRGLSampler::SIRGLSampler( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderSamplerDesc& rDesc ) noexcept
	: SIRRenderSampler( pDevice, rDesc ),
	  m_hSamplerID( 0 )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.createSamplers( 1, &m_hSamplerID );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_MIN_FILTER, static_cast<GLint>( SIRGLUtilities::toGLFilter( rDesc.eMinFilter ) ) );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_MAG_FILTER, static_cast<GLint>( SIRGLUtilities::toGLFilter( rDesc.eMagFilter ) ) );
	glDevice.samplerParameterf( m_hSamplerID, GL_TEXTURE_MAX_ANISOTROPY, static_cast<GLfloat>( rDesc.nMaxAnisotropy ) );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_WRAP_S, static_cast<GLint>( SIRGLUtilities::toGLWrap( rDesc.eAddressU ) ) );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_WRAP_T, static_cast<GLint>( SIRGLUtilities::toGLWrap( rDesc.eAddressV ) ) );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_WRAP_R, static_cast<GLint>( SIRGLUtilities::toGLWrap( rDesc.eAddressW ) ) );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_COMPARE_MODE, rDesc.bCompareEnable ? GL_TRUE : GL_FALSE );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_COMPARE_FUNC, static_cast<GLint>( SIRGLUtilities::toGLCompareFunc( rDesc.eCompareOp ) ) );
	glDevice.samplerParameterf( m_hSamplerID, GL_TEXTURE_MIN_LOD, rDesc.fMinLOD );
	glDevice.samplerParameterf( m_hSamplerID, GL_TEXTURE_MAX_LOD, rDesc.fMaxLOD );
	glDevice.samplerParameterf( m_hSamplerID, GL_TEXTURE_LOD_BIAS, rDesc.fLODBias );
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_BORDER_COLOR, rDesc.nBorderColor );
}

SIRGLSampler::~SIRGLSampler() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hSamplerID != 0 ) {
		glDevice.deleteSamplers( 1, &m_hSamplerID );
		m_hSamplerID = 0;
	}
}

void SIRGLSampler::setMinFilter( const SIRRenderTextureFilter eMinFilter ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_MIN_FILTER, static_cast<GLint>( SIRGLUtilities::toGLFilter( eMinFilter ) ) );
}

void SIRGLSampler::setMagFilter( const SIRRenderTextureFilter eMagFilter ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_MAG_FILTER, static_cast<GLint>( SIRGLUtilities::toGLFilter( eMagFilter ) ) );
}

void SIRGLSampler::setMinLOD( const float fMinLOD ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameterf( m_hSamplerID, GL_TEXTURE_MIN_LOD, fMinLOD );
}

void SIRGLSampler::setMaxLOD( const float fMaxLOD ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameterf( m_hSamplerID, GL_TEXTURE_MAX_LOD, fMaxLOD );
}

void SIRGLSampler::setLODBias( const float fLODBias ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameterf( m_hSamplerID, GL_TEXTURE_LOD_BIAS, fLODBias );
}

void SIRGLSampler::setAddressModeU( const SIRRenderAddressMode eAddressMode ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_WRAP_S, static_cast<GLint>( SIRGLUtilities::toGLWrap( eAddressMode ) ) );
}

void SIRGLSampler::setAddressModeV( const SIRRenderAddressMode eAddressMode ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_WRAP_T, static_cast<GLint>( SIRGLUtilities::toGLWrap( eAddressMode ) ) );
}

void SIRGLSampler::setAddressModeW( const SIRRenderAddressMode eAddressMode ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_WRAP_R, static_cast<GLint>( SIRGLUtilities::toGLWrap( eAddressMode ) ) );
}

void SIRGLSampler::setMaxAnisotropy( const uint8_t nMaxAnisotropy ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_MAX_ANISOTROPY, nMaxAnisotropy );
}

void SIRGLSampler::setCompareOp( const SIRRenderCompareOp eCompareOp ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_COMPARE_FUNC, static_cast<GLint>( SIRGLUtilities::toGLCompareFunc( eCompareOp ) ) );
}

void SIRGLSampler::setBorderColor( const uint8_t nBorderColor ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.samplerParameteri( m_hSamplerID, GL_TEXTURE_BORDER_COLOR, nBorderColor );
}
