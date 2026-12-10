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

// Generated with tools/generate.py; do not edit.
// Intentionally guardless X-macro inventory.
// SIR_GL_VERSION(Major, Minor) / SIR_GL_EXTENSION(Name) select availability.
// SIR_GL_PROC(Method, glSymbol, PfnType, ReturnType, (params), (args)).

SIR_GL_EXTENSION( "GL_ARB_buffer_storage" )
SIR_GL_PROC(
	bufferStorage,
	glBufferStorage,
	PFNGLBUFFERSTORAGEPROC,
	void,
	( GLenum target, GLsizeiptr size, const void *data, GLbitfield flags ),
	( target, size, data, flags )
)

SIR_GL_EXTENSION( "GL_ARB_clear_texture" )
SIR_GL_PROC(
	clearTexImage,
	glClearTexImage,
	PFNGLCLEARTEXIMAGEPROC,
	void,
	( GLuint texture, GLint level, GLenum format, GLenum type, const void *data ),
	( texture, level, format, type, data )
)
SIR_GL_PROC(
	clearTexSubImage,
	glClearTexSubImage,
	PFNGLCLEARTEXSUBIMAGEPROC,
	void,
	( GLuint texture,
		GLint level,
		GLint xoffset,
		GLint yoffset,
		GLint zoffset,
		GLsizei width,
		GLsizei height,
		GLsizei depth,
		GLenum format,
		GLenum type,
		const void *data ),
	( texture, level, xoffset, yoffset, zoffset, width, height, depth, format, type, data )
)

SIR_GL_EXTENSION( "GL_ARB_clip_control" )
SIR_GL_PROC( clipControl, glClipControl, PFNGLCLIPCONTROLPROC, void, ( GLenum origin, GLenum depth ), ( origin, depth ) )

SIR_GL_EXTENSION( "GL_ARB_compute_shader" )
SIR_GL_PROC(
	dispatchCompute,
	glDispatchCompute,
	PFNGLDISPATCHCOMPUTEPROC,
	void,
	( GLuint num_groups_x, GLuint num_groups_y, GLuint num_groups_z ),
	( num_groups_x, num_groups_y, num_groups_z )
)
SIR_GL_PROC( dispatchComputeIndirect, glDispatchComputeIndirect, PFNGLDISPATCHCOMPUTEINDIRECTPROC, void, ( GLintptr indirect ), ( indirect ) )

SIR_GL_EXTENSION( "GL_ARB_direct_state_access" )
SIR_GL_PROC( createTransformFeedbacks, glCreateTransformFeedbacks, PFNGLCREATETRANSFORMFEEDBACKSPROC, void, ( GLsizei n, GLuint *ids ), ( n, ids ) )
SIR_GL_PROC(
	transformFeedbackBufferBase,
	glTransformFeedbackBufferBase,
	PFNGLTRANSFORMFEEDBACKBUFFERBASEPROC,
	void,
	( GLuint xfb, GLuint index, GLuint buffer ),
	( xfb, index, buffer )
)
SIR_GL_PROC(
	transformFeedbackBufferRange,
	glTransformFeedbackBufferRange,
	PFNGLTRANSFORMFEEDBACKBUFFERRANGEPROC,
	void,
	( GLuint xfb, GLuint index, GLuint buffer, GLintptr offset, GLsizeiptr size ),
	( xfb, index, buffer, offset, size )
)
SIR_GL_PROC(
	getTransformFeedbackiv,
	glGetTransformFeedbackiv,
	PFNGLGETTRANSFORMFEEDBACKIVPROC,
	void,
	( GLuint xfb, GLenum pname, GLint *param ),
	( xfb, pname, param )
)
SIR_GL_PROC(
	getTransformFeedbacki_v,
	glGetTransformFeedbacki_v,
	PFNGLGETTRANSFORMFEEDBACKI_VPROC,
	void,
	( GLuint xfb, GLenum pname, GLuint index, GLint *param ),
	( xfb, pname, index, param )
)
SIR_GL_PROC(
	getTransformFeedbacki64_v,
	glGetTransformFeedbacki64_v,
	PFNGLGETTRANSFORMFEEDBACKI64_VPROC,
	void,
	( GLuint xfb, GLenum pname, GLuint index, GLint64 *param ),
	( xfb, pname, index, param )
)
SIR_GL_PROC( createBuffers, glCreateBuffers, PFNGLCREATEBUFFERSPROC, void, ( GLsizei n, GLuint *buffers ), ( n, buffers ) )
SIR_GL_PROC(
	namedBufferStorage,
	glNamedBufferStorage,
	PFNGLNAMEDBUFFERSTORAGEPROC,
	void,
	( GLuint buffer, GLsizeiptr size, const void *data, GLbitfield flags ),
	( buffer, size, data, flags )
)
SIR_GL_PROC(
	namedBufferData,
	glNamedBufferData,
	PFNGLNAMEDBUFFERDATAPROC,
	void,
	( GLuint buffer, GLsizeiptr size, const void *data, GLenum usage ),
	( buffer, size, data, usage )
)
SIR_GL_PROC(
	namedBufferSubData,
	glNamedBufferSubData,
	PFNGLNAMEDBUFFERSUBDATAPROC,
	void,
	( GLuint buffer, GLintptr offset, GLsizeiptr size, const void *data ),
	( buffer, offset, size, data )
)
SIR_GL_PROC(
	copyNamedBufferSubData,
	glCopyNamedBufferSubData,
	PFNGLCOPYNAMEDBUFFERSUBDATAPROC,
	void,
	( GLuint readBuffer, GLuint writeBuffer, GLintptr readOffset, GLintptr writeOffset, GLsizeiptr size ),
	( readBuffer, writeBuffer, readOffset, writeOffset, size )
)
SIR_GL_PROC(
	clearNamedBufferData,
	glClearNamedBufferData,
	PFNGLCLEARNAMEDBUFFERDATAPROC,
	void,
	( GLuint buffer, GLenum internalformat, GLenum format, GLenum type, const void *data ),
	( buffer, internalformat, format, type, data )
)
SIR_GL_PROC(
	clearNamedBufferSubData,
	glClearNamedBufferSubData,
	PFNGLCLEARNAMEDBUFFERSUBDATAPROC,
	void,
	( GLuint buffer, GLenum internalformat, GLintptr offset, GLsizeiptr size, GLenum format, GLenum type, const void *data ),
	( buffer, internalformat, offset, size, format, type, data )
)
SIR_GL_PROC( mapNamedBuffer, glMapNamedBuffer, PFNGLMAPNAMEDBUFFERPROC, void *, ( GLuint buffer, GLenum access ), ( buffer, access ) )
SIR_GL_PROC(
	mapNamedBufferRange,
	glMapNamedBufferRange,
	PFNGLMAPNAMEDBUFFERRANGEPROC,
	void *,
	( GLuint buffer, GLintptr offset, GLsizeiptr length, GLbitfield access ),
	( buffer, offset, length, access )
)
SIR_GL_PROC( unmapNamedBuffer, glUnmapNamedBuffer, PFNGLUNMAPNAMEDBUFFERPROC, GLboolean, ( GLuint buffer ), ( buffer ) )
SIR_GL_PROC(
	flushMappedNamedBufferRange,
	glFlushMappedNamedBufferRange,
	PFNGLFLUSHMAPPEDNAMEDBUFFERRANGEPROC,
	void,
	( GLuint buffer, GLintptr offset, GLsizeiptr length ),
	( buffer, offset, length )
)
SIR_GL_PROC(
	getNamedBufferParameteriv,
	glGetNamedBufferParameteriv,
	PFNGLGETNAMEDBUFFERPARAMETERIVPROC,
	void,
	( GLuint buffer, GLenum pname, GLint *params ),
	( buffer, pname, params )
)
SIR_GL_PROC(
	getNamedBufferParameteri64v,
	glGetNamedBufferParameteri64v,
	PFNGLGETNAMEDBUFFERPARAMETERI64VPROC,
	void,
	( GLuint buffer, GLenum pname, GLint64 *params ),
	( buffer, pname, params )
)
SIR_GL_PROC(
	getNamedBufferPointerv,
	glGetNamedBufferPointerv,
	PFNGLGETNAMEDBUFFERPOINTERVPROC,
	void,
	( GLuint buffer, GLenum pname, void **params ),
	( buffer, pname, params )
)
SIR_GL_PROC(
	getNamedBufferSubData,
	glGetNamedBufferSubData,
	PFNGLGETNAMEDBUFFERSUBDATAPROC,
	void,
	( GLuint buffer, GLintptr offset, GLsizeiptr size, void *data ),
	( buffer, offset, size, data )
)
SIR_GL_PROC( createFramebuffers, glCreateFramebuffers, PFNGLCREATEFRAMEBUFFERSPROC, void, ( GLsizei n, GLuint *framebuffers ), ( n, framebuffers ) )
SIR_GL_PROC(
	namedFramebufferRenderbuffer,
	glNamedFramebufferRenderbuffer,
	PFNGLNAMEDFRAMEBUFFERRENDERBUFFERPROC,
	void,
	( GLuint framebuffer, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer ),
	( framebuffer, attachment, renderbuffertarget, renderbuffer )
)
SIR_GL_PROC(
	namedFramebufferParameteri,
	glNamedFramebufferParameteri,
	PFNGLNAMEDFRAMEBUFFERPARAMETERIPROC,
	void,
	( GLuint framebuffer, GLenum pname, GLint param ),
	( framebuffer, pname, param )
)
SIR_GL_PROC(
	namedFramebufferTexture,
	glNamedFramebufferTexture,
	PFNGLNAMEDFRAMEBUFFERTEXTUREPROC,
	void,
	( GLuint framebuffer, GLenum attachment, GLuint texture, GLint level ),
	( framebuffer, attachment, texture, level )
)
SIR_GL_PROC(
	namedFramebufferTextureLayer,
	glNamedFramebufferTextureLayer,
	PFNGLNAMEDFRAMEBUFFERTEXTURELAYERPROC,
	void,
	( GLuint framebuffer, GLenum attachment, GLuint texture, GLint level, GLint layer ),
	( framebuffer, attachment, texture, level, layer )
)
SIR_GL_PROC(
	namedFramebufferDrawBuffer,
	glNamedFramebufferDrawBuffer,
	PFNGLNAMEDFRAMEBUFFERDRAWBUFFERPROC,
	void,
	( GLuint framebuffer, GLenum buf ),
	( framebuffer, buf )
)
SIR_GL_PROC(
	namedFramebufferDrawBuffers,
	glNamedFramebufferDrawBuffers,
	PFNGLNAMEDFRAMEBUFFERDRAWBUFFERSPROC,
	void,
	( GLuint framebuffer, GLsizei n, const GLenum *bufs ),
	( framebuffer, n, bufs )
)
SIR_GL_PROC(
	namedFramebufferReadBuffer,
	glNamedFramebufferReadBuffer,
	PFNGLNAMEDFRAMEBUFFERREADBUFFERPROC,
	void,
	( GLuint framebuffer, GLenum src ),
	( framebuffer, src )
)
SIR_GL_PROC(
	invalidateNamedFramebufferData,
	glInvalidateNamedFramebufferData,
	PFNGLINVALIDATENAMEDFRAMEBUFFERDATAPROC,
	void,
	( GLuint framebuffer, GLsizei numAttachments, const GLenum *attachments ),
	( framebuffer, numAttachments, attachments )
)
SIR_GL_PROC(
	invalidateNamedFramebufferSubData,
	glInvalidateNamedFramebufferSubData,
	PFNGLINVALIDATENAMEDFRAMEBUFFERSUBDATAPROC,
	void,
	( GLuint framebuffer, GLsizei numAttachments, const GLenum *attachments, GLint x, GLint y, GLsizei width, GLsizei height ),
	( framebuffer, numAttachments, attachments, x, y, width, height )
)
SIR_GL_PROC(
	clearNamedFramebufferiv,
	glClearNamedFramebufferiv,
	PFNGLCLEARNAMEDFRAMEBUFFERIVPROC,
	void,
	( GLuint framebuffer, GLenum buffer, GLint drawbuffer, const GLint *value ),
	( framebuffer, buffer, drawbuffer, value )
)
SIR_GL_PROC(
	clearNamedFramebufferuiv,
	glClearNamedFramebufferuiv,
	PFNGLCLEARNAMEDFRAMEBUFFERUIVPROC,
	void,
	( GLuint framebuffer, GLenum buffer, GLint drawbuffer, const GLuint *value ),
	( framebuffer, buffer, drawbuffer, value )
)
SIR_GL_PROC(
	clearNamedFramebufferfv,
	glClearNamedFramebufferfv,
	PFNGLCLEARNAMEDFRAMEBUFFERFVPROC,
	void,
	( GLuint framebuffer, GLenum buffer, GLint drawbuffer, const GLfloat *value ),
	( framebuffer, buffer, drawbuffer, value )
)
SIR_GL_PROC(
	clearNamedFramebufferfi,
	glClearNamedFramebufferfi,
	PFNGLCLEARNAMEDFRAMEBUFFERFIPROC,
	void,
	( GLuint framebuffer, GLenum buffer, GLint drawbuffer, GLfloat depth, GLint stencil ),
	( framebuffer, buffer, drawbuffer, depth, stencil )
)
SIR_GL_PROC(
	blitNamedFramebuffer,
	glBlitNamedFramebuffer,
	PFNGLBLITNAMEDFRAMEBUFFERPROC,
	void,
	( GLuint readFramebuffer,
		GLuint drawFramebuffer,
		GLint srcX0,
		GLint srcY0,
		GLint srcX1,
		GLint srcY1,
		GLint dstX0,
		GLint dstY0,
		GLint dstX1,
		GLint dstY1,
		GLbitfield mask,
		GLenum filter ),
	( readFramebuffer, drawFramebuffer, srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter )
)
SIR_GL_PROC(
	checkNamedFramebufferStatus,
	glCheckNamedFramebufferStatus,
	PFNGLCHECKNAMEDFRAMEBUFFERSTATUSPROC,
	GLenum,
	( GLuint framebuffer, GLenum target ),
	( framebuffer, target )
)
SIR_GL_PROC(
	getNamedFramebufferParameteriv,
	glGetNamedFramebufferParameteriv,
	PFNGLGETNAMEDFRAMEBUFFERPARAMETERIVPROC,
	void,
	( GLuint framebuffer, GLenum pname, GLint *param ),
	( framebuffer, pname, param )
)
SIR_GL_PROC(
	getNamedFramebufferAttachmentParameteriv,
	glGetNamedFramebufferAttachmentParameteriv,
	PFNGLGETNAMEDFRAMEBUFFERATTACHMENTPARAMETERIVPROC,
	void,
	( GLuint framebuffer, GLenum attachment, GLenum pname, GLint *params ),
	( framebuffer, attachment, pname, params )
)
SIR_GL_PROC( createRenderbuffers, glCreateRenderbuffers, PFNGLCREATERENDERBUFFERSPROC, void, ( GLsizei n, GLuint *renderbuffers ), ( n, renderbuffers ) )
SIR_GL_PROC(
	namedRenderbufferStorage,
	glNamedRenderbufferStorage,
	PFNGLNAMEDRENDERBUFFERSTORAGEPROC,
	void,
	( GLuint renderbuffer, GLenum internalformat, GLsizei width, GLsizei height ),
	( renderbuffer, internalformat, width, height )
)
SIR_GL_PROC(
	namedRenderbufferStorageMultisample,
	glNamedRenderbufferStorageMultisample,
	PFNGLNAMEDRENDERBUFFERSTORAGEMULTISAMPLEPROC,
	void,
	( GLuint renderbuffer, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height ),
	( renderbuffer, samples, internalformat, width, height )
)
SIR_GL_PROC(
	getNamedRenderbufferParameteriv,
	glGetNamedRenderbufferParameteriv,
	PFNGLGETNAMEDRENDERBUFFERPARAMETERIVPROC,
	void,
	( GLuint renderbuffer, GLenum pname, GLint *params ),
	( renderbuffer, pname, params )
)
SIR_GL_PROC( createTextures, glCreateTextures, PFNGLCREATETEXTURESPROC, void, ( GLenum target, GLsizei n, GLuint *textures ), ( target, n, textures ) )
SIR_GL_PROC(
	textureBuffer,
	glTextureBuffer,
	PFNGLTEXTUREBUFFERPROC,
	void,
	( GLuint texture, GLenum internalformat, GLuint buffer ),
	( texture, internalformat, buffer )
)
SIR_GL_PROC(
	textureBufferRange,
	glTextureBufferRange,
	PFNGLTEXTUREBUFFERRANGEPROC,
	void,
	( GLuint texture, GLenum internalformat, GLuint buffer, GLintptr offset, GLsizeiptr size ),
	( texture, internalformat, buffer, offset, size )
)
SIR_GL_PROC(
	textureStorage1D,
	glTextureStorage1D,
	PFNGLTEXTURESTORAGE1DPROC,
	void,
	( GLuint texture, GLsizei levels, GLenum internalformat, GLsizei width ),
	( texture, levels, internalformat, width )
)
SIR_GL_PROC(
	textureStorage2D,
	glTextureStorage2D,
	PFNGLTEXTURESTORAGE2DPROC,
	void,
	( GLuint texture, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height ),
	( texture, levels, internalformat, width, height )
)
SIR_GL_PROC(
	textureStorage3D,
	glTextureStorage3D,
	PFNGLTEXTURESTORAGE3DPROC,
	void,
	( GLuint texture, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth ),
	( texture, levels, internalformat, width, height, depth )
)
SIR_GL_PROC(
	textureStorage2DMultisample,
	glTextureStorage2DMultisample,
	PFNGLTEXTURESTORAGE2DMULTISAMPLEPROC,
	void,
	( GLuint texture, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLboolean fixedsamplelocations ),
	( texture, samples, internalformat, width, height, fixedsamplelocations )
)
SIR_GL_PROC(
	textureStorage3DMultisample,
	glTextureStorage3DMultisample,
	PFNGLTEXTURESTORAGE3DMULTISAMPLEPROC,
	void,
	( GLuint texture, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth, GLboolean fixedsamplelocations ),
	( texture, samples, internalformat, width, height, depth, fixedsamplelocations )
)
SIR_GL_PROC(
	textureSubImage1D,
	glTextureSubImage1D,
	PFNGLTEXTURESUBIMAGE1DPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLsizei width, GLenum format, GLenum type, const void *pixels ),
	( texture, level, xoffset, width, format, type, pixels )
)
SIR_GL_PROC(
	textureSubImage2D,
	glTextureSubImage2D,
	PFNGLTEXTURESUBIMAGE2DPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels ),
	( texture, level, xoffset, yoffset, width, height, format, type, pixels )
)
SIR_GL_PROC(
	textureSubImage3D,
	glTextureSubImage3D,
	PFNGLTEXTURESUBIMAGE3DPROC,
	void,
	( GLuint texture,
		GLint level,
		GLint xoffset,
		GLint yoffset,
		GLint zoffset,
		GLsizei width,
		GLsizei height,
		GLsizei depth,
		GLenum format,
		GLenum type,
		const void *pixels ),
	( texture, level, xoffset, yoffset, zoffset, width, height, depth, format, type, pixels )
)
SIR_GL_PROC(
	compressedTextureSubImage1D,
	glCompressedTextureSubImage1D,
	PFNGLCOMPRESSEDTEXTURESUBIMAGE1DPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLsizei width, GLenum format, GLsizei imageSize, const void *data ),
	( texture, level, xoffset, width, format, imageSize, data )
)
SIR_GL_PROC(
	compressedTextureSubImage2D,
	glCompressedTextureSubImage2D,
	PFNGLCOMPRESSEDTEXTURESUBIMAGE2DPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLsizei imageSize, const void *data ),
	( texture, level, xoffset, yoffset, width, height, format, imageSize, data )
)
SIR_GL_PROC(
	compressedTextureSubImage3D,
	glCompressedTextureSubImage3D,
	PFNGLCOMPRESSEDTEXTURESUBIMAGE3DPROC,
	void,
	( GLuint texture,
		GLint level,
		GLint xoffset,
		GLint yoffset,
		GLint zoffset,
		GLsizei width,
		GLsizei height,
		GLsizei depth,
		GLenum format,
		GLsizei imageSize,
		const void *data ),
	( texture, level, xoffset, yoffset, zoffset, width, height, depth, format, imageSize, data )
)
SIR_GL_PROC(
	copyTextureSubImage1D,
	glCopyTextureSubImage1D,
	PFNGLCOPYTEXTURESUBIMAGE1DPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLint x, GLint y, GLsizei width ),
	( texture, level, xoffset, x, y, width )
)
SIR_GL_PROC(
	copyTextureSubImage2D,
	glCopyTextureSubImage2D,
	PFNGLCOPYTEXTURESUBIMAGE2DPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height ),
	( texture, level, xoffset, yoffset, x, y, width, height )
)
SIR_GL_PROC(
	copyTextureSubImage3D,
	glCopyTextureSubImage3D,
	PFNGLCOPYTEXTURESUBIMAGE3DPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLint x, GLint y, GLsizei width, GLsizei height ),
	( texture, level, xoffset, yoffset, zoffset, x, y, width, height )
)
SIR_GL_PROC(
	textureParameterf,
	glTextureParameterf,
	PFNGLTEXTUREPARAMETERFPROC,
	void,
	( GLuint texture, GLenum pname, GLfloat param ),
	( texture, pname, param )
)
SIR_GL_PROC(
	textureParameterfv,
	glTextureParameterfv,
	PFNGLTEXTUREPARAMETERFVPROC,
	void,
	( GLuint texture, GLenum pname, const GLfloat *param ),
	( texture, pname, param )
)
SIR_GL_PROC(
	textureParameteri,
	glTextureParameteri,
	PFNGLTEXTUREPARAMETERIPROC,
	void,
	( GLuint texture, GLenum pname, GLint param ),
	( texture, pname, param )
)
SIR_GL_PROC(
	textureParameterIiv,
	glTextureParameterIiv,
	PFNGLTEXTUREPARAMETERIIVPROC,
	void,
	( GLuint texture, GLenum pname, const GLint *params ),
	( texture, pname, params )
)
SIR_GL_PROC(
	textureParameterIuiv,
	glTextureParameterIuiv,
	PFNGLTEXTUREPARAMETERIUIVPROC,
	void,
	( GLuint texture, GLenum pname, const GLuint *params ),
	( texture, pname, params )
)
SIR_GL_PROC(
	textureParameteriv,
	glTextureParameteriv,
	PFNGLTEXTUREPARAMETERIVPROC,
	void,
	( GLuint texture, GLenum pname, const GLint *param ),
	( texture, pname, param )
)
SIR_GL_PROC( generateTextureMipmap, glGenerateTextureMipmap, PFNGLGENERATETEXTUREMIPMAPPROC, void, ( GLuint texture ), ( texture ) )
SIR_GL_PROC( bindTextureUnit, glBindTextureUnit, PFNGLBINDTEXTUREUNITPROC, void, ( GLuint unit, GLuint texture ), ( unit, texture ) )
SIR_GL_PROC(
	getTextureImage,
	glGetTextureImage,
	PFNGLGETTEXTUREIMAGEPROC,
	void,
	( GLuint texture, GLint level, GLenum format, GLenum type, GLsizei bufSize, void *pixels ),
	( texture, level, format, type, bufSize, pixels )
)
SIR_GL_PROC(
	getCompressedTextureImage,
	glGetCompressedTextureImage,
	PFNGLGETCOMPRESSEDTEXTUREIMAGEPROC,
	void,
	( GLuint texture, GLint level, GLsizei bufSize, void *pixels ),
	( texture, level, bufSize, pixels )
)
SIR_GL_PROC(
	getTextureLevelParameterfv,
	glGetTextureLevelParameterfv,
	PFNGLGETTEXTURELEVELPARAMETERFVPROC,
	void,
	( GLuint texture, GLint level, GLenum pname, GLfloat *params ),
	( texture, level, pname, params )
)
SIR_GL_PROC(
	getTextureLevelParameteriv,
	glGetTextureLevelParameteriv,
	PFNGLGETTEXTURELEVELPARAMETERIVPROC,
	void,
	( GLuint texture, GLint level, GLenum pname, GLint *params ),
	( texture, level, pname, params )
)
SIR_GL_PROC(
	getTextureParameterfv,
	glGetTextureParameterfv,
	PFNGLGETTEXTUREPARAMETERFVPROC,
	void,
	( GLuint texture, GLenum pname, GLfloat *params ),
	( texture, pname, params )
)
SIR_GL_PROC(
	getTextureParameterIiv,
	glGetTextureParameterIiv,
	PFNGLGETTEXTUREPARAMETERIIVPROC,
	void,
	( GLuint texture, GLenum pname, GLint *params ),
	( texture, pname, params )
)
SIR_GL_PROC(
	getTextureParameterIuiv,
	glGetTextureParameterIuiv,
	PFNGLGETTEXTUREPARAMETERIUIVPROC,
	void,
	( GLuint texture, GLenum pname, GLuint *params ),
	( texture, pname, params )
)
SIR_GL_PROC(
	getTextureParameteriv,
	glGetTextureParameteriv,
	PFNGLGETTEXTUREPARAMETERIVPROC,
	void,
	( GLuint texture, GLenum pname, GLint *params ),
	( texture, pname, params )
)
SIR_GL_PROC( createVertexArrays, glCreateVertexArrays, PFNGLCREATEVERTEXARRAYSPROC, void, ( GLsizei n, GLuint *arrays ), ( n, arrays ) )
SIR_GL_PROC( disableVertexArrayAttrib, glDisableVertexArrayAttrib, PFNGLDISABLEVERTEXARRAYATTRIBPROC, void, ( GLuint vaobj, GLuint index ), ( vaobj, index ) )
SIR_GL_PROC( enableVertexArrayAttrib, glEnableVertexArrayAttrib, PFNGLENABLEVERTEXARRAYATTRIBPROC, void, ( GLuint vaobj, GLuint index ), ( vaobj, index ) )
SIR_GL_PROC( vertexArrayElementBuffer, glVertexArrayElementBuffer, PFNGLVERTEXARRAYELEMENTBUFFERPROC, void, ( GLuint vaobj, GLuint buffer ), ( vaobj, buffer ) )
SIR_GL_PROC(
	vertexArrayVertexBuffer,
	glVertexArrayVertexBuffer,
	PFNGLVERTEXARRAYVERTEXBUFFERPROC,
	void,
	( GLuint vaobj, GLuint bindingindex, GLuint buffer, GLintptr offset, GLsizei stride ),
	( vaobj, bindingindex, buffer, offset, stride )
)
SIR_GL_PROC(
	vertexArrayVertexBuffers,
	glVertexArrayVertexBuffers,
	PFNGLVERTEXARRAYVERTEXBUFFERSPROC,
	void,
	( GLuint vaobj, GLuint first, GLsizei count, const GLuint *buffers, const GLintptr *offsets, const GLsizei *strides ),
	( vaobj, first, count, buffers, offsets, strides )
)
SIR_GL_PROC(
	vertexArrayAttribBinding,
	glVertexArrayAttribBinding,
	PFNGLVERTEXARRAYATTRIBBINDINGPROC,
	void,
	( GLuint vaobj, GLuint attribindex, GLuint bindingindex ),
	( vaobj, attribindex, bindingindex )
)
SIR_GL_PROC(
	vertexArrayAttribFormat,
	glVertexArrayAttribFormat,
	PFNGLVERTEXARRAYATTRIBFORMATPROC,
	void,
	( GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLboolean normalized, GLuint relativeoffset ),
	( vaobj, attribindex, size, type, normalized, relativeoffset )
)
SIR_GL_PROC(
	vertexArrayAttribIFormat,
	glVertexArrayAttribIFormat,
	PFNGLVERTEXARRAYATTRIBIFORMATPROC,
	void,
	( GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLuint relativeoffset ),
	( vaobj, attribindex, size, type, relativeoffset )
)
SIR_GL_PROC(
	vertexArrayAttribLFormat,
	glVertexArrayAttribLFormat,
	PFNGLVERTEXARRAYATTRIBLFORMATPROC,
	void,
	( GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLuint relativeoffset ),
	( vaobj, attribindex, size, type, relativeoffset )
)
SIR_GL_PROC(
	vertexArrayBindingDivisor,
	glVertexArrayBindingDivisor,
	PFNGLVERTEXARRAYBINDINGDIVISORPROC,
	void,
	( GLuint vaobj, GLuint bindingindex, GLuint divisor ),
	( vaobj, bindingindex, divisor )
)
SIR_GL_PROC( getVertexArrayiv, glGetVertexArrayiv, PFNGLGETVERTEXARRAYIVPROC, void, ( GLuint vaobj, GLenum pname, GLint *param ), ( vaobj, pname, param ) )
SIR_GL_PROC(
	getVertexArrayIndexediv,
	glGetVertexArrayIndexediv,
	PFNGLGETVERTEXARRAYINDEXEDIVPROC,
	void,
	( GLuint vaobj, GLuint index, GLenum pname, GLint *param ),
	( vaobj, index, pname, param )
)
SIR_GL_PROC(
	getVertexArrayIndexed64iv,
	glGetVertexArrayIndexed64iv,
	PFNGLGETVERTEXARRAYINDEXED64IVPROC,
	void,
	( GLuint vaobj, GLuint index, GLenum pname, GLint64 *param ),
	( vaobj, index, pname, param )
)
SIR_GL_PROC( createSamplers, glCreateSamplers, PFNGLCREATESAMPLERSPROC, void, ( GLsizei n, GLuint *samplers ), ( n, samplers ) )
SIR_GL_PROC( createProgramPipelines, glCreateProgramPipelines, PFNGLCREATEPROGRAMPIPELINESPROC, void, ( GLsizei n, GLuint *pipelines ), ( n, pipelines ) )
SIR_GL_PROC( createQueries, glCreateQueries, PFNGLCREATEQUERIESPROC, void, ( GLenum target, GLsizei n, GLuint *ids ), ( target, n, ids ) )
SIR_GL_PROC(
	getQueryBufferObjecti64v,
	glGetQueryBufferObjecti64v,
	PFNGLGETQUERYBUFFEROBJECTI64VPROC,
	void,
	( GLuint id, GLuint buffer, GLenum pname, GLintptr offset ),
	( id, buffer, pname, offset )
)
SIR_GL_PROC(
	getQueryBufferObjectiv,
	glGetQueryBufferObjectiv,
	PFNGLGETQUERYBUFFEROBJECTIVPROC,
	void,
	( GLuint id, GLuint buffer, GLenum pname, GLintptr offset ),
	( id, buffer, pname, offset )
)
SIR_GL_PROC(
	getQueryBufferObjectui64v,
	glGetQueryBufferObjectui64v,
	PFNGLGETQUERYBUFFEROBJECTUI64VPROC,
	void,
	( GLuint id, GLuint buffer, GLenum pname, GLintptr offset ),
	( id, buffer, pname, offset )
)
SIR_GL_PROC(
	getQueryBufferObjectuiv,
	glGetQueryBufferObjectuiv,
	PFNGLGETQUERYBUFFEROBJECTUIVPROC,
	void,
	( GLuint id, GLuint buffer, GLenum pname, GLintptr offset ),
	( id, buffer, pname, offset )
)
SIR_GL_PROC(
	getnCompressedTexImage,
	glGetnCompressedTexImage,
	PFNGLGETNCOMPRESSEDTEXIMAGEPROC,
	void,
	( GLenum target, GLint lod, GLsizei bufSize, void *pixels ),
	( target, lod, bufSize, pixels )
)
SIR_GL_PROC(
	getnTexImage,
	glGetnTexImage,
	PFNGLGETNTEXIMAGEPROC,
	void,
	( GLenum target, GLint level, GLenum format, GLenum type, GLsizei bufSize, void *pixels ),
	( target, level, format, type, bufSize, pixels )
)
SIR_GL_PROC(
	getnUniformdv,
	glGetnUniformdv,
	PFNGLGETNUNIFORMDVPROC,
	void,
	( GLuint program, GLint location, GLsizei bufSize, GLdouble *params ),
	( program, location, bufSize, params )
)

SIR_GL_EXTENSION( "GL_ARB_draw_indirect" )
SIR_GL_PROC( drawArraysIndirect, glDrawArraysIndirect, PFNGLDRAWARRAYSINDIRECTPROC, void, ( GLenum mode, const void *indirect ), ( mode, indirect ) )
SIR_GL_PROC(
	drawElementsIndirect,
	glDrawElementsIndirect,
	PFNGLDRAWELEMENTSINDIRECTPROC,
	void,
	( GLenum mode, GLenum type, const void *indirect ),
	( mode, type, indirect )
)

SIR_GL_EXTENSION( "GL_ARB_get_texture_sub_image" )
SIR_GL_PROC(
	getTextureSubImage,
	glGetTextureSubImage,
	PFNGLGETTEXTURESUBIMAGEPROC,
	void,
	( GLuint texture,
		GLint level,
		GLint xoffset,
		GLint yoffset,
		GLint zoffset,
		GLsizei width,
		GLsizei height,
		GLsizei depth,
		GLenum format,
		GLenum type,
		GLsizei bufSize,
		void *pixels ),
	( texture, level, xoffset, yoffset, zoffset, width, height, depth, format, type, bufSize, pixels )
)
SIR_GL_PROC(
	getCompressedTextureSubImage,
	glGetCompressedTextureSubImage,
	PFNGLGETCOMPRESSEDTEXTURESUBIMAGEPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLsizei width, GLsizei height, GLsizei depth, GLsizei bufSize, void *pixels ),
	( texture, level, xoffset, yoffset, zoffset, width, height, depth, bufSize, pixels )
)

SIR_GL_EXTENSION( "GL_ARB_gl_spirv" )
SIR_GL_PROC(
	specializeShader,
	glSpecializeShader,
	PFNGLSPECIALIZESHADERPROC,
	void,
	( GLuint shader, const GLchar *pEntryPoint, GLuint numSpecializationConstants, const GLuint *pConstantIndex, const GLuint *pConstantValue ),
	( shader, pEntryPoint, numSpecializationConstants, pConstantIndex, pConstantValue )
)

SIR_GL_EXTENSION( "GL_ARB_indirect_parameters" )
SIR_GL_PROC(
	multiDrawArraysIndirectCount,
	glMultiDrawArraysIndirectCount,
	PFNGLMULTIDRAWARRAYSINDIRECTCOUNTPROC,
	void,
	( GLenum mode, const void *indirect, GLintptr drawcount, GLsizei maxdrawcount, GLsizei stride ),
	( mode, indirect, drawcount, maxdrawcount, stride )
)
SIR_GL_PROC(
	multiDrawElementsIndirectCount,
	glMultiDrawElementsIndirectCount,
	PFNGLMULTIDRAWELEMENTSINDIRECTCOUNTPROC,
	void,
	( GLenum mode, GLenum type, const void *indirect, GLintptr drawcount, GLsizei maxdrawcount, GLsizei stride ),
	( mode, type, indirect, drawcount, maxdrawcount, stride )
)

SIR_GL_EXTENSION( "GL_ARB_instanced_arrays" )
SIR_GL_PROC( vertexAttribDivisor, glVertexAttribDivisor, PFNGLVERTEXATTRIBDIVISORPROC, void, ( GLuint index, GLuint divisor ), ( index, divisor ) )

SIR_GL_EXTENSION( "GL_ARB_multi_bind" )
SIR_GL_PROC(
	bindBuffersBase,
	glBindBuffersBase,
	PFNGLBINDBUFFERSBASEPROC,
	void,
	( GLenum target, GLuint first, GLsizei count, const GLuint *buffers ),
	( target, first, count, buffers )
)
SIR_GL_PROC(
	bindBuffersRange,
	glBindBuffersRange,
	PFNGLBINDBUFFERSRANGEPROC,
	void,
	( GLenum target, GLuint first, GLsizei count, const GLuint *buffers, const GLintptr *offsets, const GLsizeiptr *sizes ),
	( target, first, count, buffers, offsets, sizes )
)
SIR_GL_PROC( bindTextures, glBindTextures, PFNGLBINDTEXTURESPROC, void, ( GLuint first, GLsizei count, const GLuint *textures ), ( first, count, textures ) )
SIR_GL_PROC( bindSamplers, glBindSamplers, PFNGLBINDSAMPLERSPROC, void, ( GLuint first, GLsizei count, const GLuint *samplers ), ( first, count, samplers ) )
SIR_GL_PROC(
	bindImageTextures,
	glBindImageTextures,
	PFNGLBINDIMAGETEXTURESPROC,
	void,
	( GLuint first, GLsizei count, const GLuint *textures ),
	( first, count, textures )
)
SIR_GL_PROC(
	bindVertexBuffers,
	glBindVertexBuffers,
	PFNGLBINDVERTEXBUFFERSPROC,
	void,
	( GLuint first, GLsizei count, const GLuint *buffers, const GLintptr *offsets, const GLsizei *strides ),
	( first, count, buffers, offsets, strides )
)

SIR_GL_EXTENSION( "GL_ARB_multi_draw_indirect" )
SIR_GL_PROC(
	multiDrawArraysIndirect,
	glMultiDrawArraysIndirect,
	PFNGLMULTIDRAWARRAYSINDIRECTPROC,
	void,
	( GLenum mode, const void *indirect, GLsizei drawcount, GLsizei stride ),
	( mode, indirect, drawcount, stride )
)
SIR_GL_PROC(
	multiDrawElementsIndirect,
	glMultiDrawElementsIndirect,
	PFNGLMULTIDRAWELEMENTSINDIRECTPROC,
	void,
	( GLenum mode, GLenum type, const void *indirect, GLsizei drawcount, GLsizei stride ),
	( mode, type, indirect, drawcount, stride )
)

SIR_GL_EXTENSION( "GL_ARB_separate_shader_objects" )
SIR_GL_PROC(
	useProgramStages,
	glUseProgramStages,
	PFNGLUSEPROGRAMSTAGESPROC,
	void,
	( GLuint pipeline, GLbitfield stages, GLuint program ),
	( pipeline, stages, program )
)
SIR_GL_PROC( activeShaderProgram, glActiveShaderProgram, PFNGLACTIVESHADERPROGRAMPROC, void, ( GLuint pipeline, GLuint program ), ( pipeline, program ) )
SIR_GL_PROC(
	createShaderProgramv,
	glCreateShaderProgramv,
	PFNGLCREATESHADERPROGRAMVPROC,
	GLuint,
	( GLenum type, GLsizei count, const GLchar *const *strings ),
	( type, count, strings )
)
SIR_GL_PROC( bindProgramPipeline, glBindProgramPipeline, PFNGLBINDPROGRAMPIPELINEPROC, void, ( GLuint pipeline ), ( pipeline ) )
SIR_GL_PROC( deleteProgramPipelines, glDeleteProgramPipelines, PFNGLDELETEPROGRAMPIPELINESPROC, void, ( GLsizei n, const GLuint *pipelines ), ( n, pipelines ) )
SIR_GL_PROC( genProgramPipelines, glGenProgramPipelines, PFNGLGENPROGRAMPIPELINESPROC, void, ( GLsizei n, GLuint *pipelines ), ( n, pipelines ) )
SIR_GL_PROC( isProgramPipeline, glIsProgramPipeline, PFNGLISPROGRAMPIPELINEPROC, GLboolean, ( GLuint pipeline ), ( pipeline ) )
SIR_GL_PROC(
	getProgramPipelineiv,
	glGetProgramPipelineiv,
	PFNGLGETPROGRAMPIPELINEIVPROC,
	void,
	( GLuint pipeline, GLenum pname, GLint *params ),
	( pipeline, pname, params )
)
SIR_GL_PROC( validateProgramPipeline, glValidateProgramPipeline, PFNGLVALIDATEPROGRAMPIPELINEPROC, void, ( GLuint pipeline ), ( pipeline ) )
SIR_GL_PROC(
	getProgramPipelineInfoLog,
	glGetProgramPipelineInfoLog,
	PFNGLGETPROGRAMPIPELINEINFOLOGPROC,
	void,
	( GLuint pipeline, GLsizei bufSize, GLsizei *length, GLchar *infoLog ),
	( pipeline, bufSize, length, infoLog )
)

SIR_GL_EXTENSION( "GL_ARB_shader_image_load_store" )
SIR_GL_PROC(
	bindImageTexture,
	glBindImageTexture,
	PFNGLBINDIMAGETEXTUREPROC,
	void,
	( GLuint unit, GLuint texture, GLint level, GLboolean layered, GLint layer, GLenum access, GLenum format ),
	( unit, texture, level, layered, layer, access, format )
)
SIR_GL_PROC( memoryBarrier, glMemoryBarrier, PFNGLMEMORYBARRIERPROC, void, ( GLbitfield barriers ), ( barriers ) )

SIR_GL_EXTENSION( "GL_ARB_texture_barrier" )
SIR_GL_PROC( textureBarrier, glTextureBarrier, PFNGLTEXTUREBARRIERPROC, void, ( void ), () )

SIR_GL_EXTENSION( "GL_ARB_texture_storage" )
SIR_GL_PROC(
	texStorage1D,
	glTexStorage1D,
	PFNGLTEXSTORAGE1DPROC,
	void,
	( GLenum target, GLsizei levels, GLenum internalformat, GLsizei width ),
	( target, levels, internalformat, width )
)
SIR_GL_PROC(
	texStorage2D,
	glTexStorage2D,
	PFNGLTEXSTORAGE2DPROC,
	void,
	( GLenum target, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height ),
	( target, levels, internalformat, width, height )
)
SIR_GL_PROC(
	texStorage3D,
	glTexStorage3D,
	PFNGLTEXSTORAGE3DPROC,
	void,
	( GLenum target, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth ),
	( target, levels, internalformat, width, height, depth )
)

SIR_GL_EXTENSION( "GL_ARB_texture_view" )
SIR_GL_PROC(
	textureView,
	glTextureView,
	PFNGLTEXTUREVIEWPROC,
	void,
	( GLuint texture, GLenum target, GLuint origtexture, GLenum internalformat, GLuint minlevel, GLuint numlevels, GLuint minlayer, GLuint numlayers ),
	( texture, target, origtexture, internalformat, minlevel, numlevels, minlayer, numlayers )
)

SIR_GL_EXTENSION( "GL_ARB_vertex_array_object" )
SIR_GL_PROC( bindVertexArray, glBindVertexArray, PFNGLBINDVERTEXARRAYPROC, void, ( GLuint array ), ( array ) )
SIR_GL_PROC( deleteVertexArrays, glDeleteVertexArrays, PFNGLDELETEVERTEXARRAYSPROC, void, ( GLsizei n, const GLuint *arrays ), ( n, arrays ) )
SIR_GL_PROC( genVertexArrays, glGenVertexArrays, PFNGLGENVERTEXARRAYSPROC, void, ( GLsizei n, GLuint *arrays ), ( n, arrays ) )
SIR_GL_PROC( isVertexArray, glIsVertexArray, PFNGLISVERTEXARRAYPROC, GLboolean, ( GLuint array ), ( array ) )

SIR_GL_EXTENSION( "GL_KHR_debug" )
SIR_GL_PROC(
	debugMessageControl,
	glDebugMessageControl,
	PFNGLDEBUGMESSAGECONTROLPROC,
	void,
	( GLenum source, GLenum type, GLenum severity, GLsizei count, const GLuint *ids, GLboolean SIREnabled ),
	( source, type, severity, count, ids, SIREnabled )
)
SIR_GL_PROC(
	debugMessageInsert,
	glDebugMessageInsert,
	PFNGLDEBUGMESSAGEINSERTPROC,
	void,
	( GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar *buf ),
	( source, type, id, severity, length, buf )
)
SIR_GL_PROC(
	debugMessageCallback,
	glDebugMessageCallback,
	PFNGLDEBUGMESSAGECALLBACKPROC,
	void,
	( GLDEBUGPROC callback, const void *userParam ),
	( callback, userParam )
)
SIR_GL_PROC(
	getDebugMessageLog,
	glGetDebugMessageLog,
	PFNGLGETDEBUGMESSAGELOGPROC,
	GLuint,
	( GLuint count, GLsizei bufSize, GLenum *sources, GLenum *types, GLuint *ids, GLenum *severities, GLsizei *lengths, GLchar *messageLog ),
	( count, bufSize, sources, types, ids, severities, lengths, messageLog )
)
SIR_GL_PROC(
	pushDebugGroup,
	glPushDebugGroup,
	PFNGLPUSHDEBUGGROUPPROC,
	void,
	( GLenum source, GLuint id, GLsizei length, const GLchar *message ),
	( source, id, length, message )
)
SIR_GL_PROC( popDebugGroup, glPopDebugGroup, PFNGLPOPDEBUGGROUPPROC, void, ( void ), () )
SIR_GL_PROC(
	objectLabel,
	glObjectLabel,
	PFNGLOBJECTLABELPROC,
	void,
	( GLenum identifier, GLuint name, GLsizei length, const GLchar *label ),
	( identifier, name, length, label )
)
SIR_GL_PROC(
	getObjectLabel,
	glGetObjectLabel,
	PFNGLGETOBJECTLABELPROC,
	void,
	( GLenum identifier, GLuint name, GLsizei bufSize, GLsizei *length, GLchar *label ),
	( identifier, name, bufSize, length, label )
)
SIR_GL_PROC( objectPtrLabel, glObjectPtrLabel, PFNGLOBJECTPTRLABELPROC, void, ( const void *ptr, GLsizei length, const GLchar *label ), ( ptr, length, label ) )
SIR_GL_PROC(
	getObjectPtrLabel,
	glGetObjectPtrLabel,
	PFNGLGETOBJECTPTRLABELPROC,
	void,
	( const void *ptr, GLsizei bufSize, GLsizei *length, GLchar *label ),
	( ptr, bufSize, length, label )
)
SIR_GL_PROC( getPointerv, glGetPointerv, PFNGLGETPOINTERVPROC, void, ( GLenum pname, void **params ), ( pname, params ) )
