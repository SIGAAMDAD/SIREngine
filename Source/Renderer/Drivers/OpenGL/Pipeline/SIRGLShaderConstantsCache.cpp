#include "SIRGLShaderConstantsCache.h"
#include "Core/Platform/SIRCompiler.h"
#include "Renderer/Drivers/OpenGL/SIRGLDevice.h"
#include "Renderer/RHI/SIRRenderTypes.h"

SIRGLShaderConstantsCache::SIRGLShaderConstantsCache(
	const SIRSharedPtr<SIRRenderDevice>& pDevice,
	const GLuint hProgramID,
	const SIRRenderPipelineShaderConstantFlags eFlags
) noexcept
	: SIRRenderShaderConstantsCache( pDevice, eFlags ),
	  m_hProgramID( hProgramID ),
	  m_pBuffer()
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	if ( glDevice.supportsCapability( SIRGLExtension::UniformBufferObjects ) ) {
		return;
	}

	uint32_t nBufferSize = 0;

	if ( ( eFlags & SIRRenderPipelineShaderConstantFlags::View ) != SIRRenderPipelineShaderConstantFlags::None ) {
		nBufferSize += sizeof( SIRRenderShaderViewConstants );
	}
	if ( ( eFlags & SIRRenderPipelineShaderConstantFlags::Scene ) != SIRRenderPipelineShaderConstantFlags::None ) {
		nBufferSize += sizeof( SIRRenderShaderSceneConstants );
	}
	if ( ( eFlags & SIRRenderPipelineShaderConstantFlags::Lighting ) != SIRRenderPipelineShaderConstantFlags::None ) {
		nBufferSize += sizeof( SIRRenderShaderLightingConstants );
	}
	if ( ( eFlags & SIRRenderPipelineShaderConstantFlags::Visibility ) != SIRRenderPipelineShaderConstantFlags::None ) {
		nBufferSize += sizeof( SIRRenderShaderVisibilityConstants );
	}

	m_pBuffer = pDevice->createUploadBuffer(
		{ .data = {},
		  .nSizeBytes = nBufferSize,
		  .nStrideBytes = 0,
		  .eType = SIRRenderBufferType::UniformBuffer,
		  .eMemoryUsage = SIRRenderBufferMemoryUsage::Upload }
	);
}

template<typename T, typename SetterFn>
SIRRenderResult SIRGLShaderConstantsCache::setConstantImpl( const SIRString& constantID, const T& rValue, T& rField, SetterFn&& pfnSet ) noexcept
{
	if ( rField == rValue ) {
		return SIRRenderResult::InvalidArgument;
	}

	rField = rValue;

	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( glDevice.supportsCapability( SIRGLExtension::UniformBufferObjects ) ) {
		return SIRRenderResult::Success;
	}

	const GLint hUniformLocation = getCachedUniform( constantID );
	if ( hUniformLocation == -1 ) {
		return SIRRenderResult::InvalidArgument;
	}

	const bool bSeparate = glDevice.supportsCapability( SIRGLExtension::SeparateShaderObjects );
	if ( !bSeparate ) {
		glDevice.getState().bindProgram( m_hProgramID );
	}

	pfnSet( glDevice, bSeparate, hUniformLocation );

	return SIRRenderResult::Success;
}

GLint SIRGLShaderConstantsCache::getCachedUniform( const SIRString& constantID ) noexcept
{
	GLint *pUniformID = m_Bindings.find( constantID );
	if ( pUniformID != nullptr ) {
		return *pUniformID;
	}

	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	*pUniformID = glDevice.getUniformLocation( m_hProgramID, constantID.c_str() );
	if ( *pUniformID == -1 ) {
		// TODO: error
	}

	return *pUniformID;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const bool bValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform1ui( m_hProgramID, hUniformLocation, bValue ? 1 : 0 );
		} else {
			glDevice.uniform1ui( hUniformLocation, bValue ? 1 : 0 );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, bValue, pConstant->Constant.boolean, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const float fValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform1f( m_hProgramID, hUniformLocation, fValue );
		} else {
			glDevice.uniform1f( hUniformLocation, fValue );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, fValue, pConstant->Constant.f32, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const int32_t iValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform1i( m_hProgramID, hUniformLocation, iValue );
		} else {
			glDevice.uniform1i( hUniformLocation, iValue );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, iValue, pConstant->Constant.i32, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const uint32_t uValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform1ui( m_hProgramID, hUniformLocation, uValue );
		} else {
			glDevice.uniform1ui( hUniformLocation, uValue );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, uValue, pConstant->Constant.u32, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRVec2& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform2f( m_hProgramID, hUniformLocation, rValue.x, rValue.y );
		} else {
			glDevice.uniform2f( hUniformLocation, rValue.x, rValue.y );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.vec2, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRVec3& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform3f( m_hProgramID, hUniformLocation, rValue.x, rValue.y, rValue.z );
		} else {
			glDevice.uniform3f( hUniformLocation, rValue.x, rValue.y, rValue.z );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.vec3, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRVec4& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform4f( m_hProgramID, hUniformLocation, rValue.x, rValue.y, rValue.z, rValue.w );
		} else {
			glDevice.uniform4f( hUniformLocation, rValue.x, rValue.y, rValue.z, rValue.w );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.vec4, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRuVec2& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform2ui( m_hProgramID, hUniformLocation, rValue.x, rValue.y );
		} else {
			glDevice.uniform2ui( hUniformLocation, rValue.x, rValue.y );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.uvec2, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRuVec3& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform3ui( m_hProgramID, hUniformLocation, rValue.x, rValue.y, rValue.z );
		} else {
			glDevice.uniform3ui( hUniformLocation, rValue.x, rValue.y, rValue.z );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.uvec3, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRuVec4& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform4ui( m_hProgramID, hUniformLocation, rValue.x, rValue.y, rValue.z, rValue.w );
		} else {
			glDevice.uniform4ui( hUniformLocation, rValue.x, rValue.y, rValue.z, rValue.w );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.uvec4, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRiVec2& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform2i( m_hProgramID, hUniformLocation, rValue.x, rValue.y );
		} else {
			glDevice.uniform2i( hUniformLocation, rValue.x, rValue.y );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.ivec2, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRiVec3& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform3i( m_hProgramID, hUniformLocation, rValue.x, rValue.y, rValue.z );
		} else {
			glDevice.uniform3i( hUniformLocation, rValue.x, rValue.y, rValue.z );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.ivec3, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRiVec4& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform4i( m_hProgramID, hUniformLocation, rValue.x, rValue.y, rValue.z, rValue.w );
		} else {
			glDevice.uniform4i( hUniformLocation, rValue.x, rValue.y, rValue.z, rValue.w );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.ivec4, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRMatrix3x3& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform3fv( m_hProgramID, hUniformLocation, 1, rValue.data() );
		} else {
			glDevice.uniform3fv( hUniformLocation, 1, rValue.data() );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.mat3x3, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::setConstant( const SIRString& constantID, const SIRMatrix4x4& rValue ) noexcept
{
	SIRRenderPipelineShaderConstant *pConstant = m_Constants.find( constantID );
	const auto pfnSet = [&]( const SIRGLDevice& glDevice, const bool bSeparate, const GLint hUniformLocation ) {
		if ( bSeparate ) {
			glDevice.programUniform4fv( m_hProgramID, hUniformLocation, 1, rValue.data() );
		} else {
			glDevice.uniform4fv( hUniformLocation, 1, rValue.data() );
		}
	};
	return pConstant != nullptr ? setConstantImpl( constantID, rValue, pConstant->Constant.mat4x4, pfnSet ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRGLShaderConstantsCache::flush( void ) noexcept
{
	if ( !m_pBuffer.isValid() ) {
		return SIRRenderResult::Success;
	}

	SIRResourceWritePtr<SIRRenderUploadBuffer> pBufferWriter = m_pBuffer.write();
	const SIRRenderBufferRange writeRange = { .nOffset = 0, .nSize = 0 };
	void *pMapping = nullptr;

	SIRRenderResult eResult = pBufferWriter->map( writeRange, &pMapping );
	if ( SIR_UNLIKELY( eResult != SIRRenderResult::Success ) ) {
		SIR_LOG_ERROR( LogGLDriver, "Error when mapping GLShaderConstantsCache UBO: {}", eResult );
		return eResult;
	}

	if ( ( m_eDirtyFlags & SIRRenderPipelineShaderConstantFlags::View ) != SIRRenderPipelineShaderConstantFlags::None ) {
	}

	for ( const auto& constants : m_Constants ) {
	}

	eResult = pBufferWriter->flush( { .nOffset = 0, .nSize = pBufferWriter->getSize() } );
	if ( SIR_UNLIKELY( eResult != SIRRenderResult::Success ) ) {
		SIR_LOG_ERROR( LogGLDriver, "Error when flushing GLShaderConstantsCache UBO: {}", eResult );
		return eResult;
	}

	return SIRRenderResult::Success;
}
