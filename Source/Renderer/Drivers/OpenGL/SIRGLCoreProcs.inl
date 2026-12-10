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

SIR_GL_VERSION( 1, 0 )
SIR_GL_PROC( cullFace, glCullFace, PFNGLCULLFACEPROC, void, ( GLenum mode ), ( mode ) )
SIR_GL_PROC( frontFace, glFrontFace, PFNGLFRONTFACEPROC, void, ( GLenum mode ), ( mode ) )
SIR_GL_PROC( hint, glHint, PFNGLHINTPROC, void, ( GLenum target, GLenum mode ), ( target, mode ) )
SIR_GL_PROC( lineWidth, glLineWidth, PFNGLLINEWIDTHPROC, void, ( GLfloat width ), ( width ) )
SIR_GL_PROC( pointSize, glPointSize, PFNGLPOINTSIZEPROC, void, ( GLfloat size ), ( size ) )
SIR_GL_PROC( polygonMode, glPolygonMode, PFNGLPOLYGONMODEPROC, void, ( GLenum face, GLenum mode ), ( face, mode ) )
SIR_GL_PROC( scissor, glScissor, PFNGLSCISSORPROC, void, ( GLint x, GLint y, GLsizei width, GLsizei height ), ( x, y, width, height ) )
SIR_GL_PROC( texParameterf, glTexParameterf, PFNGLTEXPARAMETERFPROC, void, ( GLenum target, GLenum pname, GLfloat param ), ( target, pname, param ) )
SIR_GL_PROC(
	texParameterfv,
	glTexParameterfv,
	PFNGLTEXPARAMETERFVPROC,
	void,
	( GLenum target, GLenum pname, const GLfloat *params ),
	( target, pname, params )
)
SIR_GL_PROC( texParameteri, glTexParameteri, PFNGLTEXPARAMETERIPROC, void, ( GLenum target, GLenum pname, GLint param ), ( target, pname, param ) )
SIR_GL_PROC( texParameteriv, glTexParameteriv, PFNGLTEXPARAMETERIVPROC, void, ( GLenum target, GLenum pname, const GLint *params ), ( target, pname, params ) )
SIR_GL_PROC(
	texImage1D,
	glTexImage1D,
	PFNGLTEXIMAGE1DPROC,
	void,
	( GLenum target, GLint level, GLint internalformat, GLsizei width, GLint border, GLenum format, GLenum type, const void *pixels ),
	( target, level, internalformat, width, border, format, type, pixels )
)
SIR_GL_PROC(
	texImage2D,
	glTexImage2D,
	PFNGLTEXIMAGE2DPROC,
	void,
	( GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels ),
	( target, level, internalformat, width, height, border, format, type, pixels )
)
SIR_GL_PROC( drawBuffer, glDrawBuffer, PFNGLDRAWBUFFERPROC, void, ( GLenum buf ), ( buf ) )
SIR_GL_PROC( clear, glClear, PFNGLCLEARPROC, void, ( GLbitfield mask ), ( mask ) )
SIR_GL_PROC( clearColor, glClearColor, PFNGLCLEARCOLORPROC, void, ( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ), ( red, green, blue, alpha ) )
SIR_GL_PROC( clearStencil, glClearStencil, PFNGLCLEARSTENCILPROC, void, ( GLint s ), ( s ) )
SIR_GL_PROC( clearDepth, glClearDepth, PFNGLCLEARDEPTHPROC, void, ( GLdouble depth ), ( depth ) )
SIR_GL_PROC( stencilMask, glStencilMask, PFNGLSTENCILMASKPROC, void, ( GLuint mask ), ( mask ) )
SIR_GL_PROC(
	colorMask,
	glColorMask,
	PFNGLCOLORMASKPROC,
	void,
	( GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha ),
	( red, green, blue, alpha )
)
SIR_GL_PROC( depthMask, glDepthMask, PFNGLDEPTHMASKPROC, void, ( GLboolean flag ), ( flag ) )
SIR_GL_PROC( disable, glDisable, PFNGLDISABLEPROC, void, ( GLenum cap ), ( cap ) )
SIR_GL_PROC( enable, glEnable, PFNGLENABLEPROC, void, ( GLenum cap ), ( cap ) )
SIR_GL_PROC( finish, glFinish, PFNGLFINISHPROC, void, ( void ), () )
SIR_GL_PROC( flush, glFlush, PFNGLFLUSHPROC, void, ( void ), () )
SIR_GL_PROC( blendFunc, glBlendFunc, PFNGLBLENDFUNCPROC, void, ( GLenum sfactor, GLenum dfactor ), ( sfactor, dfactor ) )
SIR_GL_PROC( logicOp, glLogicOp, PFNGLLOGICOPPROC, void, ( GLenum opcode ), ( opcode ) )
SIR_GL_PROC( stencilFunc, glStencilFunc, PFNGLSTENCILFUNCPROC, void, ( GLenum func, GLint ref, GLuint mask ), ( func, ref, mask ) )
SIR_GL_PROC( stencilOp, glStencilOp, PFNGLSTENCILOPPROC, void, ( GLenum fail, GLenum zfail, GLenum zpass ), ( fail, zfail, zpass ) )
SIR_GL_PROC( depthFunc, glDepthFunc, PFNGLDEPTHFUNCPROC, void, ( GLenum func ), ( func ) )
SIR_GL_PROC( pixelStoref, glPixelStoref, PFNGLPIXELSTOREFPROC, void, ( GLenum pname, GLfloat param ), ( pname, param ) )
SIR_GL_PROC( pixelStorei, glPixelStorei, PFNGLPIXELSTOREIPROC, void, ( GLenum pname, GLint param ), ( pname, param ) )
SIR_GL_PROC( readBuffer, glReadBuffer, PFNGLREADBUFFERPROC, void, ( GLenum src ), ( src ) )
SIR_GL_PROC(
	readPixels,
	glReadPixels,
	PFNGLREADPIXELSPROC,
	void,
	( GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void *pixels ),
	( x, y, width, height, format, type, pixels )
)
SIR_GL_PROC( getBooleanv, glGetBooleanv, PFNGLGETBOOLEANVPROC, void, ( GLenum pname, GLboolean *data ), ( pname, data ) )
SIR_GL_PROC( getDoublev, glGetDoublev, PFNGLGETDOUBLEVPROC, void, ( GLenum pname, GLdouble *data ), ( pname, data ) )
SIR_GL_PROC( getError, glGetError, PFNGLGETERRORPROC, GLenum, ( void ), () )
SIR_GL_PROC( getFloatv, glGetFloatv, PFNGLGETFLOATVPROC, void, ( GLenum pname, GLfloat *data ), ( pname, data ) )
SIR_GL_PROC( getIntegerv, glGetIntegerv, PFNGLGETINTEGERVPROC, void, ( GLenum pname, GLint *data ), ( pname, data ) )
SIR_GL_PROC( getString, glGetString, PFNGLGETSTRINGPROC, const GLubyte *, ( GLenum name ), ( name ) )
SIR_GL_PROC(
	getTexImage,
	glGetTexImage,
	PFNGLGETTEXIMAGEPROC,
	void,
	( GLenum target, GLint level, GLenum format, GLenum type, void *pixels ),
	( target, level, format, type, pixels )
)
SIR_GL_PROC(
	getTexParameterfv,
	glGetTexParameterfv,
	PFNGLGETTEXPARAMETERFVPROC,
	void,
	( GLenum target, GLenum pname, GLfloat *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	getTexParameteriv,
	glGetTexParameteriv,
	PFNGLGETTEXPARAMETERIVPROC,
	void,
	( GLenum target, GLenum pname, GLint *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	getTexLevelParameterfv,
	glGetTexLevelParameterfv,
	PFNGLGETTEXLEVELPARAMETERFVPROC,
	void,
	( GLenum target, GLint level, GLenum pname, GLfloat *params ),
	( target, level, pname, params )
)
SIR_GL_PROC(
	getTexLevelParameteriv,
	glGetTexLevelParameteriv,
	PFNGLGETTEXLEVELPARAMETERIVPROC,
	void,
	( GLenum target, GLint level, GLenum pname, GLint *params ),
	( target, level, pname, params )
)
SIR_GL_PROC( isEnabled, glIsEnabled, PFNGLISENABLEDPROC, GLboolean, ( GLenum cap ), ( cap ) )
SIR_GL_PROC( depthRange, glDepthRange, PFNGLDEPTHRANGEPROC, void, ( GLdouble n, GLdouble f ), ( n, f ) )
SIR_GL_PROC( viewport, glViewport, PFNGLVIEWPORTPROC, void, ( GLint x, GLint y, GLsizei width, GLsizei height ), ( x, y, width, height ) )

SIR_GL_VERSION( 1, 1 )
SIR_GL_PROC( drawArrays, glDrawArrays, PFNGLDRAWARRAYSPROC, void, ( GLenum mode, GLint first, GLsizei count ), ( mode, first, count ) )
SIR_GL_PROC(
	drawElements,
	glDrawElements,
	PFNGLDRAWELEMENTSPROC,
	void,
	( GLenum mode, GLsizei count, GLenum type, const void *indices ),
	( mode, count, type, indices )
)
SIR_GL_PROC( getPointerv, glGetPointerv, PFNGLGETPOINTERVPROC, void, ( GLenum pname, void **params ), ( pname, params ) )
SIR_GL_PROC( polygonOffset, glPolygonOffset, PFNGLPOLYGONOFFSETPROC, void, ( GLfloat factor, GLfloat units ), ( factor, units ) )
SIR_GL_PROC(
	copyTexImage1D,
	glCopyTexImage1D,
	PFNGLCOPYTEXIMAGE1DPROC,
	void,
	( GLenum target, GLint level, GLenum internalformat, GLint x, GLint y, GLsizei width, GLint border ),
	( target, level, internalformat, x, y, width, border )
)
SIR_GL_PROC(
	copyTexImage2D,
	glCopyTexImage2D,
	PFNGLCOPYTEXIMAGE2DPROC,
	void,
	( GLenum target, GLint level, GLenum internalformat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border ),
	( target, level, internalformat, x, y, width, height, border )
)
SIR_GL_PROC(
	copyTexSubImage1D,
	glCopyTexSubImage1D,
	PFNGLCOPYTEXSUBIMAGE1DPROC,
	void,
	( GLenum target, GLint level, GLint xoffset, GLint x, GLint y, GLsizei width ),
	( target, level, xoffset, x, y, width )
)
SIR_GL_PROC(
	copyTexSubImage2D,
	glCopyTexSubImage2D,
	PFNGLCOPYTEXSUBIMAGE2DPROC,
	void,
	( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height ),
	( target, level, xoffset, yoffset, x, y, width, height )
)
SIR_GL_PROC(
	texSubImage1D,
	glTexSubImage1D,
	PFNGLTEXSUBIMAGE1DPROC,
	void,
	( GLenum target, GLint level, GLint xoffset, GLsizei width, GLenum format, GLenum type, const void *pixels ),
	( target, level, xoffset, width, format, type, pixels )
)
SIR_GL_PROC(
	texSubImage2D,
	glTexSubImage2D,
	PFNGLTEXSUBIMAGE2DPROC,
	void,
	( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels ),
	( target, level, xoffset, yoffset, width, height, format, type, pixels )
)
SIR_GL_PROC( bindTexture, glBindTexture, PFNGLBINDTEXTUREPROC, void, ( GLenum target, GLuint texture ), ( target, texture ) )
SIR_GL_PROC( deleteTextures, glDeleteTextures, PFNGLDELETETEXTURESPROC, void, ( GLsizei n, const GLuint *textures ), ( n, textures ) )
SIR_GL_PROC( genTextures, glGenTextures, PFNGLGENTEXTURESPROC, void, ( GLsizei n, GLuint *textures ), ( n, textures ) )
SIR_GL_PROC( isTexture, glIsTexture, PFNGLISTEXTUREPROC, GLboolean, ( GLuint texture ), ( texture ) )

SIR_GL_VERSION( 1, 2 )
SIR_GL_PROC(
	drawRangeElements,
	glDrawRangeElements,
	PFNGLDRAWRANGEELEMENTSPROC,
	void,
	( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const void *indices ),
	( mode, start, end, count, type, indices )
)
SIR_GL_PROC(
	texImage3D,
	glTexImage3D,
	PFNGLTEXIMAGE3DPROC,
	void,
	( GLenum target,
		GLint level,
		GLint internalformat,
		GLsizei width,
		GLsizei height,
		GLsizei depth,
		GLint border,
		GLenum format,
		GLenum type,
		const void *pixels ),
	( target, level, internalformat, width, height, depth, border, format, type, pixels )
)
SIR_GL_PROC(
	texSubImage3D,
	glTexSubImage3D,
	PFNGLTEXSUBIMAGE3DPROC,
	void,
	( GLenum target,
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
	( target, level, xoffset, yoffset, zoffset, width, height, depth, format, type, pixels )
)
SIR_GL_PROC(
	copyTexSubImage3D,
	glCopyTexSubImage3D,
	PFNGLCOPYTEXSUBIMAGE3DPROC,
	void,
	( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLint x, GLint y, GLsizei width, GLsizei height ),
	( target, level, xoffset, yoffset, zoffset, x, y, width, height )
)

SIR_GL_VERSION( 1, 3 )
SIR_GL_PROC( activeTexture, glActiveTexture, PFNGLACTIVETEXTUREPROC, void, ( GLenum texture ), ( texture ) )
SIR_GL_PROC( sampleCoverage, glSampleCoverage, PFNGLSAMPLECOVERAGEPROC, void, ( GLfloat value, GLboolean invert ), ( value, invert ) )
SIR_GL_PROC(
	compressedTexImage3D,
	glCompressedTexImage3D,
	PFNGLCOMPRESSEDTEXIMAGE3DPROC,
	void,
	( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLsizei imageSize, const void *data ),
	( target, level, internalformat, width, height, depth, border, imageSize, data )
)
SIR_GL_PROC(
	compressedTexImage2D,
	glCompressedTexImage2D,
	PFNGLCOMPRESSEDTEXIMAGE2DPROC,
	void,
	( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLint border, GLsizei imageSize, const void *data ),
	( target, level, internalformat, width, height, border, imageSize, data )
)
SIR_GL_PROC(
	compressedTexImage1D,
	glCompressedTexImage1D,
	PFNGLCOMPRESSEDTEXIMAGE1DPROC,
	void,
	( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLint border, GLsizei imageSize, const void *data ),
	( target, level, internalformat, width, border, imageSize, data )
)
SIR_GL_PROC(
	compressedTexSubImage3D,
	glCompressedTexSubImage3D,
	PFNGLCOMPRESSEDTEXSUBIMAGE3DPROC,
	void,
	( GLenum target,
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
	( target, level, xoffset, yoffset, zoffset, width, height, depth, format, imageSize, data )
)
SIR_GL_PROC(
	compressedTexSubImage2D,
	glCompressedTexSubImage2D,
	PFNGLCOMPRESSEDTEXSUBIMAGE2DPROC,
	void,
	( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLsizei imageSize, const void *data ),
	( target, level, xoffset, yoffset, width, height, format, imageSize, data )
)
SIR_GL_PROC(
	compressedTexSubImage1D,
	glCompressedTexSubImage1D,
	PFNGLCOMPRESSEDTEXSUBIMAGE1DPROC,
	void,
	( GLenum target, GLint level, GLint xoffset, GLsizei width, GLenum format, GLsizei imageSize, const void *data ),
	( target, level, xoffset, width, format, imageSize, data )
)
SIR_GL_PROC(
	getCompressedTexImage,
	glGetCompressedTexImage,
	PFNGLGETCOMPRESSEDTEXIMAGEPROC,
	void,
	( GLenum target, GLint level, void *img ),
	( target, level, img )
)

SIR_GL_VERSION( 1, 4 )
SIR_GL_PROC(
	blendFuncSeparate,
	glBlendFuncSeparate,
	PFNGLBLENDFUNCSEPARATEPROC,
	void,
	( GLenum sfactorRGB, GLenum dfactorRGB, GLenum sfactorAlpha, GLenum dfactorAlpha ),
	( sfactorRGB, dfactorRGB, sfactorAlpha, dfactorAlpha )
)
SIR_GL_PROC(
	multiDrawArrays,
	glMultiDrawArrays,
	PFNGLMULTIDRAWARRAYSPROC,
	void,
	( GLenum mode, const GLint *first, const GLsizei *count, GLsizei drawcount ),
	( mode, first, count, drawcount )
)
SIR_GL_PROC(
	multiDrawElements,
	glMultiDrawElements,
	PFNGLMULTIDRAWELEMENTSPROC,
	void,
	( GLenum mode, const GLsizei *count, GLenum type, const void *const *indices, GLsizei drawcount ),
	( mode, count, type, indices, drawcount )
)
SIR_GL_PROC( pointParameterf, glPointParameterf, PFNGLPOINTPARAMETERFPROC, void, ( GLenum pname, GLfloat param ), ( pname, param ) )
SIR_GL_PROC( pointParameterfv, glPointParameterfv, PFNGLPOINTPARAMETERFVPROC, void, ( GLenum pname, const GLfloat *params ), ( pname, params ) )
SIR_GL_PROC( pointParameteri, glPointParameteri, PFNGLPOINTPARAMETERIPROC, void, ( GLenum pname, GLint param ), ( pname, param ) )
SIR_GL_PROC( pointParameteriv, glPointParameteriv, PFNGLPOINTPARAMETERIVPROC, void, ( GLenum pname, const GLint *params ), ( pname, params ) )
SIR_GL_PROC( blendColor, glBlendColor, PFNGLBLENDCOLORPROC, void, ( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ), ( red, green, blue, alpha ) )
SIR_GL_PROC( blendEquation, glBlendEquation, PFNGLBLENDEQUATIONPROC, void, ( GLenum mode ), ( mode ) )

SIR_GL_VERSION( 1, 5 )
SIR_GL_PROC( genQueries, glGenQueries, PFNGLGENQUERIESPROC, void, ( GLsizei n, GLuint *ids ), ( n, ids ) )
SIR_GL_PROC( deleteQueries, glDeleteQueries, PFNGLDELETEQUERIESPROC, void, ( GLsizei n, const GLuint *ids ), ( n, ids ) )
SIR_GL_PROC( isQuery, glIsQuery, PFNGLISQUERYPROC, GLboolean, ( GLuint id ), ( id ) )
SIR_GL_PROC( beginQuery, glBeginQuery, PFNGLBEGINQUERYPROC, void, ( GLenum target, GLuint id ), ( target, id ) )
SIR_GL_PROC( endQuery, glEndQuery, PFNGLENDQUERYPROC, void, ( GLenum target ), ( target ) )
SIR_GL_PROC( getQueryiv, glGetQueryiv, PFNGLGETQUERYIVPROC, void, ( GLenum target, GLenum pname, GLint *params ), ( target, pname, params ) )
SIR_GL_PROC( getQueryObjectiv, glGetQueryObjectiv, PFNGLGETQUERYOBJECTIVPROC, void, ( GLuint id, GLenum pname, GLint *params ), ( id, pname, params ) )
SIR_GL_PROC( getQueryObjectuiv, glGetQueryObjectuiv, PFNGLGETQUERYOBJECTUIVPROC, void, ( GLuint id, GLenum pname, GLuint *params ), ( id, pname, params ) )
SIR_GL_PROC( bindBuffer, glBindBuffer, PFNGLBINDBUFFERPROC, void, ( GLenum target, GLuint buffer ), ( target, buffer ) )
SIR_GL_PROC( deleteBuffers, glDeleteBuffers, PFNGLDELETEBUFFERSPROC, void, ( GLsizei n, const GLuint *buffers ), ( n, buffers ) )
SIR_GL_PROC( genBuffers, glGenBuffers, PFNGLGENBUFFERSPROC, void, ( GLsizei n, GLuint *buffers ), ( n, buffers ) )
SIR_GL_PROC( isBuffer, glIsBuffer, PFNGLISBUFFERPROC, GLboolean, ( GLuint buffer ), ( buffer ) )
SIR_GL_PROC(
	bufferData,
	glBufferData,
	PFNGLBUFFERDATAPROC,
	void,
	( GLenum target, GLsizeiptr size, const void *data, GLenum usage ),
	( target, size, data, usage )
)
SIR_GL_PROC(
	bufferSubData,
	glBufferSubData,
	PFNGLBUFFERSUBDATAPROC,
	void,
	( GLenum target, GLintptr offset, GLsizeiptr size, const void *data ),
	( target, offset, size, data )
)
SIR_GL_PROC(
	getBufferSubData,
	glGetBufferSubData,
	PFNGLGETBUFFERSUBDATAPROC,
	void,
	( GLenum target, GLintptr offset, GLsizeiptr size, void *data ),
	( target, offset, size, data )
)
SIR_GL_PROC( mapBuffer, glMapBuffer, PFNGLMAPBUFFERPROC, void *, ( GLenum target, GLenum access ), ( target, access ) )
SIR_GL_PROC( unmapBuffer, glUnmapBuffer, PFNGLUNMAPBUFFERPROC, GLboolean, ( GLenum target ), ( target ) )
SIR_GL_PROC(
	getBufferParameteriv,
	glGetBufferParameteriv,
	PFNGLGETBUFFERPARAMETERIVPROC,
	void,
	( GLenum target, GLenum pname, GLint *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	getBufferPointerv,
	glGetBufferPointerv,
	PFNGLGETBUFFERPOINTERVPROC,
	void,
	( GLenum target, GLenum pname, void **params ),
	( target, pname, params )
)

SIR_GL_VERSION( 2, 0 )
SIR_GL_PROC(
	blendEquationSeparate,
	glBlendEquationSeparate,
	PFNGLBLENDEQUATIONSEPARATEPROC,
	void,
	( GLenum modeRGB, GLenum modeAlpha ),
	( modeRGB, modeAlpha )
)
SIR_GL_PROC( drawBuffers, glDrawBuffers, PFNGLDRAWBUFFERSPROC, void, ( GLsizei n, const GLenum *bufs ), ( n, bufs ) )
SIR_GL_PROC(
	stencilOpSeparate,
	glStencilOpSeparate,
	PFNGLSTENCILOPSEPARATEPROC,
	void,
	( GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass ),
	( face, sfail, dpfail, dppass )
)
SIR_GL_PROC(
	stencilFuncSeparate,
	glStencilFuncSeparate,
	PFNGLSTENCILFUNCSEPARATEPROC,
	void,
	( GLenum face, GLenum func, GLint ref, GLuint mask ),
	( face, func, ref, mask )
)
SIR_GL_PROC( stencilMaskSeparate, glStencilMaskSeparate, PFNGLSTENCILMASKSEPARATEPROC, void, ( GLenum face, GLuint mask ), ( face, mask ) )
SIR_GL_PROC( attachShader, glAttachShader, PFNGLATTACHSHADERPROC, void, ( GLuint program, GLuint shader ), ( program, shader ) )
SIR_GL_PROC(
	bindAttribLocation,
	glBindAttribLocation,
	PFNGLBINDATTRIBLOCATIONPROC,
	void,
	( GLuint program, GLuint index, const GLchar *name ),
	( program, index, name )
)
SIR_GL_PROC( compileShader, glCompileShader, PFNGLCOMPILESHADERPROC, void, ( GLuint shader ), ( shader ) )
SIR_GL_PROC( createProgram, glCreateProgram, PFNGLCREATEPROGRAMPROC, GLuint, ( void ), () )
SIR_GL_PROC( createShader, glCreateShader, PFNGLCREATESHADERPROC, GLuint, ( GLenum type ), ( type ) )
SIR_GL_PROC( deleteProgram, glDeleteProgram, PFNGLDELETEPROGRAMPROC, void, ( GLuint program ), ( program ) )
SIR_GL_PROC( deleteShader, glDeleteShader, PFNGLDELETESHADERPROC, void, ( GLuint shader ), ( shader ) )
SIR_GL_PROC( detachShader, glDetachShader, PFNGLDETACHSHADERPROC, void, ( GLuint program, GLuint shader ), ( program, shader ) )
SIR_GL_PROC( disableVertexAttribArray, glDisableVertexAttribArray, PFNGLDISABLEVERTEXATTRIBARRAYPROC, void, ( GLuint index ), ( index ) )
SIR_GL_PROC( enableVertexAttribArray, glEnableVertexAttribArray, PFNGLENABLEVERTEXATTRIBARRAYPROC, void, ( GLuint index ), ( index ) )
SIR_GL_PROC(
	getActiveAttrib,
	glGetActiveAttrib,
	PFNGLGETACTIVEATTRIBPROC,
	void,
	( GLuint program, GLuint index, GLsizei bufSize, GLsizei *length, GLint *size, GLenum *type, GLchar *name ),
	( program, index, bufSize, length, size, type, name )
)
SIR_GL_PROC(
	getActiveUniform,
	glGetActiveUniform,
	PFNGLGETACTIVEUNIFORMPROC,
	void,
	( GLuint program, GLuint index, GLsizei bufSize, GLsizei *length, GLint *size, GLenum *type, GLchar *name ),
	( program, index, bufSize, length, size, type, name )
)
SIR_GL_PROC(
	getAttachedShaders,
	glGetAttachedShaders,
	PFNGLGETATTACHEDSHADERSPROC,
	void,
	( GLuint program, GLsizei maxCount, GLsizei *count, GLuint *shaders ),
	( program, maxCount, count, shaders )
)
SIR_GL_PROC( getAttribLocation, glGetAttribLocation, PFNGLGETATTRIBLOCATIONPROC, GLint, ( GLuint program, const GLchar *name ), ( program, name ) )
SIR_GL_PROC( getProgramiv, glGetProgramiv, PFNGLGETPROGRAMIVPROC, void, ( GLuint program, GLenum pname, GLint *params ), ( program, pname, params ) )
SIR_GL_PROC(
	getProgramInfoLog,
	glGetProgramInfoLog,
	PFNGLGETPROGRAMINFOLOGPROC,
	void,
	( GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog ),
	( program, bufSize, length, infoLog )
)
SIR_GL_PROC( getShaderiv, glGetShaderiv, PFNGLGETSHADERIVPROC, void, ( GLuint shader, GLenum pname, GLint *params ), ( shader, pname, params ) )
SIR_GL_PROC(
	getShaderInfoLog,
	glGetShaderInfoLog,
	PFNGLGETSHADERINFOLOGPROC,
	void,
	( GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog ),
	( shader, bufSize, length, infoLog )
)
SIR_GL_PROC(
	getShaderSource,
	glGetShaderSource,
	PFNGLGETSHADERSOURCEPROC,
	void,
	( GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *source ),
	( shader, bufSize, length, source )
)
SIR_GL_PROC( getUniformLocation, glGetUniformLocation, PFNGLGETUNIFORMLOCATIONPROC, GLint, ( GLuint program, const GLchar *name ), ( program, name ) )
SIR_GL_PROC( getUniformfv, glGetUniformfv, PFNGLGETUNIFORMFVPROC, void, ( GLuint program, GLint location, GLfloat *params ), ( program, location, params ) )
SIR_GL_PROC( getUniformiv, glGetUniformiv, PFNGLGETUNIFORMIVPROC, void, ( GLuint program, GLint location, GLint *params ), ( program, location, params ) )
SIR_GL_PROC(
	getVertexAttribdv,
	glGetVertexAttribdv,
	PFNGLGETVERTEXATTRIBDVPROC,
	void,
	( GLuint index, GLenum pname, GLdouble *params ),
	( index, pname, params )
)
SIR_GL_PROC(
	getVertexAttribfv,
	glGetVertexAttribfv,
	PFNGLGETVERTEXATTRIBFVPROC,
	void,
	( GLuint index, GLenum pname, GLfloat *params ),
	( index, pname, params )
)
SIR_GL_PROC( getVertexAttribiv, glGetVertexAttribiv, PFNGLGETVERTEXATTRIBIVPROC, void, ( GLuint index, GLenum pname, GLint *params ), ( index, pname, params ) )
SIR_GL_PROC(
	getVertexAttribPointerv,
	glGetVertexAttribPointerv,
	PFNGLGETVERTEXATTRIBPOINTERVPROC,
	void,
	( GLuint index, GLenum pname, void **pointer ),
	( index, pname, pointer )
)
SIR_GL_PROC( isProgram, glIsProgram, PFNGLISPROGRAMPROC, GLboolean, ( GLuint program ), ( program ) )
SIR_GL_PROC( isShader, glIsShader, PFNGLISSHADERPROC, GLboolean, ( GLuint shader ), ( shader ) )
SIR_GL_PROC( linkProgram, glLinkProgram, PFNGLLINKPROGRAMPROC, void, ( GLuint program ), ( program ) )
SIR_GL_PROC(
	shaderSource,
	glShaderSource,
	PFNGLSHADERSOURCEPROC,
	void,
	( GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length ),
	( shader, count, string, length )
)
SIR_GL_PROC( useProgram, glUseProgram, PFNGLUSEPROGRAMPROC, void, ( GLuint program ), ( program ) )
SIR_GL_PROC( uniform1f, glUniform1f, PFNGLUNIFORM1FPROC, void, ( GLint location, GLfloat v0 ), ( location, v0 ) )
SIR_GL_PROC( uniform2f, glUniform2f, PFNGLUNIFORM2FPROC, void, ( GLint location, GLfloat v0, GLfloat v1 ), ( location, v0, v1 ) )
SIR_GL_PROC( uniform3f, glUniform3f, PFNGLUNIFORM3FPROC, void, ( GLint location, GLfloat v0, GLfloat v1, GLfloat v2 ), ( location, v0, v1, v2 ) )
SIR_GL_PROC(
	uniform4f,
	glUniform4f,
	PFNGLUNIFORM4FPROC,
	void,
	( GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3 ),
	( location, v0, v1, v2, v3 )
)
SIR_GL_PROC( uniform1i, glUniform1i, PFNGLUNIFORM1IPROC, void, ( GLint location, GLint v0 ), ( location, v0 ) )
SIR_GL_PROC( uniform2i, glUniform2i, PFNGLUNIFORM2IPROC, void, ( GLint location, GLint v0, GLint v1 ), ( location, v0, v1 ) )
SIR_GL_PROC( uniform3i, glUniform3i, PFNGLUNIFORM3IPROC, void, ( GLint location, GLint v0, GLint v1, GLint v2 ), ( location, v0, v1, v2 ) )
SIR_GL_PROC( uniform4i, glUniform4i, PFNGLUNIFORM4IPROC, void, ( GLint location, GLint v0, GLint v1, GLint v2, GLint v3 ), ( location, v0, v1, v2, v3 ) )
SIR_GL_PROC( uniform1fv, glUniform1fv, PFNGLUNIFORM1FVPROC, void, ( GLint location, GLsizei count, const GLfloat *value ), ( location, count, value ) )
SIR_GL_PROC( uniform2fv, glUniform2fv, PFNGLUNIFORM2FVPROC, void, ( GLint location, GLsizei count, const GLfloat *value ), ( location, count, value ) )
SIR_GL_PROC( uniform3fv, glUniform3fv, PFNGLUNIFORM3FVPROC, void, ( GLint location, GLsizei count, const GLfloat *value ), ( location, count, value ) )
SIR_GL_PROC( uniform4fv, glUniform4fv, PFNGLUNIFORM4FVPROC, void, ( GLint location, GLsizei count, const GLfloat *value ), ( location, count, value ) )
SIR_GL_PROC( uniform1iv, glUniform1iv, PFNGLUNIFORM1IVPROC, void, ( GLint location, GLsizei count, const GLint *value ), ( location, count, value ) )
SIR_GL_PROC( uniform2iv, glUniform2iv, PFNGLUNIFORM2IVPROC, void, ( GLint location, GLsizei count, const GLint *value ), ( location, count, value ) )
SIR_GL_PROC( uniform3iv, glUniform3iv, PFNGLUNIFORM3IVPROC, void, ( GLint location, GLsizei count, const GLint *value ), ( location, count, value ) )
SIR_GL_PROC( uniform4iv, glUniform4iv, PFNGLUNIFORM4IVPROC, void, ( GLint location, GLsizei count, const GLint *value ), ( location, count, value ) )
SIR_GL_PROC(
	uniformMatrix2fv,
	glUniformMatrix2fv,
	PFNGLUNIFORMMATRIX2FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix3fv,
	glUniformMatrix3fv,
	PFNGLUNIFORMMATRIX3FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix4fv,
	glUniformMatrix4fv,
	PFNGLUNIFORMMATRIX4FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC( validateProgram, glValidateProgram, PFNGLVALIDATEPROGRAMPROC, void, ( GLuint program ), ( program ) )
SIR_GL_PROC( vertexAttrib1d, glVertexAttrib1d, PFNGLVERTEXATTRIB1DPROC, void, ( GLuint index, GLdouble x ), ( index, x ) )
SIR_GL_PROC( vertexAttrib1dv, glVertexAttrib1dv, PFNGLVERTEXATTRIB1DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib1f, glVertexAttrib1f, PFNGLVERTEXATTRIB1FPROC, void, ( GLuint index, GLfloat x ), ( index, x ) )
SIR_GL_PROC( vertexAttrib1fv, glVertexAttrib1fv, PFNGLVERTEXATTRIB1FVPROC, void, ( GLuint index, const GLfloat *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib1s, glVertexAttrib1s, PFNGLVERTEXATTRIB1SPROC, void, ( GLuint index, GLshort x ), ( index, x ) )
SIR_GL_PROC( vertexAttrib1sv, glVertexAttrib1sv, PFNGLVERTEXATTRIB1SVPROC, void, ( GLuint index, const GLshort *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib2d, glVertexAttrib2d, PFNGLVERTEXATTRIB2DPROC, void, ( GLuint index, GLdouble x, GLdouble y ), ( index, x, y ) )
SIR_GL_PROC( vertexAttrib2dv, glVertexAttrib2dv, PFNGLVERTEXATTRIB2DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib2f, glVertexAttrib2f, PFNGLVERTEXATTRIB2FPROC, void, ( GLuint index, GLfloat x, GLfloat y ), ( index, x, y ) )
SIR_GL_PROC( vertexAttrib2fv, glVertexAttrib2fv, PFNGLVERTEXATTRIB2FVPROC, void, ( GLuint index, const GLfloat *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib2s, glVertexAttrib2s, PFNGLVERTEXATTRIB2SPROC, void, ( GLuint index, GLshort x, GLshort y ), ( index, x, y ) )
SIR_GL_PROC( vertexAttrib2sv, glVertexAttrib2sv, PFNGLVERTEXATTRIB2SVPROC, void, ( GLuint index, const GLshort *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib3d, glVertexAttrib3d, PFNGLVERTEXATTRIB3DPROC, void, ( GLuint index, GLdouble x, GLdouble y, GLdouble z ), ( index, x, y, z ) )
SIR_GL_PROC( vertexAttrib3dv, glVertexAttrib3dv, PFNGLVERTEXATTRIB3DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib3f, glVertexAttrib3f, PFNGLVERTEXATTRIB3FPROC, void, ( GLuint index, GLfloat x, GLfloat y, GLfloat z ), ( index, x, y, z ) )
SIR_GL_PROC( vertexAttrib3fv, glVertexAttrib3fv, PFNGLVERTEXATTRIB3FVPROC, void, ( GLuint index, const GLfloat *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib3s, glVertexAttrib3s, PFNGLVERTEXATTRIB3SPROC, void, ( GLuint index, GLshort x, GLshort y, GLshort z ), ( index, x, y, z ) )
SIR_GL_PROC( vertexAttrib3sv, glVertexAttrib3sv, PFNGLVERTEXATTRIB3SVPROC, void, ( GLuint index, const GLshort *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4Nbv, glVertexAttrib4Nbv, PFNGLVERTEXATTRIB4NBVPROC, void, ( GLuint index, const GLbyte *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4Niv, glVertexAttrib4Niv, PFNGLVERTEXATTRIB4NIVPROC, void, ( GLuint index, const GLint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4Nsv, glVertexAttrib4Nsv, PFNGLVERTEXATTRIB4NSVPROC, void, ( GLuint index, const GLshort *v ), ( index, v ) )
SIR_GL_PROC(
	vertexAttrib4Nub,
	glVertexAttrib4Nub,
	PFNGLVERTEXATTRIB4NUBPROC,
	void,
	( GLuint index, GLubyte x, GLubyte y, GLubyte z, GLubyte w ),
	( index, x, y, z, w )
)
SIR_GL_PROC( vertexAttrib4Nubv, glVertexAttrib4Nubv, PFNGLVERTEXATTRIB4NUBVPROC, void, ( GLuint index, const GLubyte *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4Nuiv, glVertexAttrib4Nuiv, PFNGLVERTEXATTRIB4NUIVPROC, void, ( GLuint index, const GLuint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4Nusv, glVertexAttrib4Nusv, PFNGLVERTEXATTRIB4NUSVPROC, void, ( GLuint index, const GLushort *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4bv, glVertexAttrib4bv, PFNGLVERTEXATTRIB4BVPROC, void, ( GLuint index, const GLbyte *v ), ( index, v ) )
SIR_GL_PROC(
	vertexAttrib4d,
	glVertexAttrib4d,
	PFNGLVERTEXATTRIB4DPROC,
	void,
	( GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ),
	( index, x, y, z, w )
)
SIR_GL_PROC( vertexAttrib4dv, glVertexAttrib4dv, PFNGLVERTEXATTRIB4DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC(
	vertexAttrib4f,
	glVertexAttrib4f,
	PFNGLVERTEXATTRIB4FPROC,
	void,
	( GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w ),
	( index, x, y, z, w )
)
SIR_GL_PROC( vertexAttrib4fv, glVertexAttrib4fv, PFNGLVERTEXATTRIB4FVPROC, void, ( GLuint index, const GLfloat *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4iv, glVertexAttrib4iv, PFNGLVERTEXATTRIB4IVPROC, void, ( GLuint index, const GLint *v ), ( index, v ) )
SIR_GL_PROC(
	vertexAttrib4s,
	glVertexAttrib4s,
	PFNGLVERTEXATTRIB4SPROC,
	void,
	( GLuint index, GLshort x, GLshort y, GLshort z, GLshort w ),
	( index, x, y, z, w )
)
SIR_GL_PROC( vertexAttrib4sv, glVertexAttrib4sv, PFNGLVERTEXATTRIB4SVPROC, void, ( GLuint index, const GLshort *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4ubv, glVertexAttrib4ubv, PFNGLVERTEXATTRIB4UBVPROC, void, ( GLuint index, const GLubyte *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4uiv, glVertexAttrib4uiv, PFNGLVERTEXATTRIB4UIVPROC, void, ( GLuint index, const GLuint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttrib4usv, glVertexAttrib4usv, PFNGLVERTEXATTRIB4USVPROC, void, ( GLuint index, const GLushort *v ), ( index, v ) )
SIR_GL_PROC(
	vertexAttribPointer,
	glVertexAttribPointer,
	PFNGLVERTEXATTRIBPOINTERPROC,
	void,
	( GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer ),
	( index, size, type, normalized, stride, pointer )
)

SIR_GL_VERSION( 2, 1 )
SIR_GL_PROC(
	uniformMatrix2x3fv,
	glUniformMatrix2x3fv,
	PFNGLUNIFORMMATRIX2X3FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix3x2fv,
	glUniformMatrix3x2fv,
	PFNGLUNIFORMMATRIX3X2FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix2x4fv,
	glUniformMatrix2x4fv,
	PFNGLUNIFORMMATRIX2X4FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix4x2fv,
	glUniformMatrix4x2fv,
	PFNGLUNIFORMMATRIX4X2FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix3x4fv,
	glUniformMatrix3x4fv,
	PFNGLUNIFORMMATRIX3X4FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix4x3fv,
	glUniformMatrix4x3fv,
	PFNGLUNIFORMMATRIX4X3FVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( location, count, transpose, value )
)

SIR_GL_VERSION( 3, 0 )
SIR_GL_PROC( colorMaski, glColorMaski, PFNGLCOLORMASKIPROC, void, ( GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a ), ( index, r, g, b, a ) )
SIR_GL_PROC( getBooleani_v, glGetBooleani_v, PFNGLGETBOOLEANI_VPROC, void, ( GLenum target, GLuint index, GLboolean *data ), ( target, index, data ) )
SIR_GL_PROC( getIntegeri_v, glGetIntegeri_v, PFNGLGETINTEGERI_VPROC, void, ( GLenum target, GLuint index, GLint *data ), ( target, index, data ) )
SIR_GL_PROC( enablei, glEnablei, PFNGLENABLEIPROC, void, ( GLenum target, GLuint index ), ( target, index ) )
SIR_GL_PROC( disablei, glDisablei, PFNGLDISABLEIPROC, void, ( GLenum target, GLuint index ), ( target, index ) )
SIR_GL_PROC( isEnabledi, glIsEnabledi, PFNGLISENABLEDIPROC, GLboolean, ( GLenum target, GLuint index ), ( target, index ) )
SIR_GL_PROC( beginTransformFeedback, glBeginTransformFeedback, PFNGLBEGINTRANSFORMFEEDBACKPROC, void, ( GLenum primitiveMode ), ( primitiveMode ) )
SIR_GL_PROC( endTransformFeedback, glEndTransformFeedback, PFNGLENDTRANSFORMFEEDBACKPROC, void, ( void ), () )
SIR_GL_PROC(
	bindBufferRange,
	glBindBufferRange,
	PFNGLBINDBUFFERRANGEPROC,
	void,
	( GLenum target, GLuint index, GLuint buffer, GLintptr offset, GLsizeiptr size ),
	( target, index, buffer, offset, size )
)
SIR_GL_PROC( bindBufferBase, glBindBufferBase, PFNGLBINDBUFFERBASEPROC, void, ( GLenum target, GLuint index, GLuint buffer ), ( target, index, buffer ) )
SIR_GL_PROC(
	transformFeedbackVaryings,
	glTransformFeedbackVaryings,
	PFNGLTRANSFORMFEEDBACKVARYINGSPROC,
	void,
	( GLuint program, GLsizei count, const GLchar *const *varyings, GLenum bufferMode ),
	( program, count, varyings, bufferMode )
)
SIR_GL_PROC(
	getTransformFeedbackVarying,
	glGetTransformFeedbackVarying,
	PFNGLGETTRANSFORMFEEDBACKVARYINGPROC,
	void,
	( GLuint program, GLuint index, GLsizei bufSize, GLsizei *length, GLsizei *size, GLenum *type, GLchar *name ),
	( program, index, bufSize, length, size, type, name )
)
SIR_GL_PROC( clampColor, glClampColor, PFNGLCLAMPCOLORPROC, void, ( GLenum target, GLenum clamp ), ( target, clamp ) )
SIR_GL_PROC( beginConditionalRender, glBeginConditionalRender, PFNGLBEGINCONDITIONALRENDERPROC, void, ( GLuint id, GLenum mode ), ( id, mode ) )
SIR_GL_PROC( endConditionalRender, glEndConditionalRender, PFNGLENDCONDITIONALRENDERPROC, void, ( void ), () )
SIR_GL_PROC(
	vertexAttribIPointer,
	glVertexAttribIPointer,
	PFNGLVERTEXATTRIBIPOINTERPROC,
	void,
	( GLuint index, GLint size, GLenum type, GLsizei stride, const void *pointer ),
	( index, size, type, stride, pointer )
)
SIR_GL_PROC(
	getVertexAttribIiv,
	glGetVertexAttribIiv,
	PFNGLGETVERTEXATTRIBIIVPROC,
	void,
	( GLuint index, GLenum pname, GLint *params ),
	( index, pname, params )
)
SIR_GL_PROC(
	getVertexAttribIuiv,
	glGetVertexAttribIuiv,
	PFNGLGETVERTEXATTRIBIUIVPROC,
	void,
	( GLuint index, GLenum pname, GLuint *params ),
	( index, pname, params )
)
SIR_GL_PROC( vertexAttribI1i, glVertexAttribI1i, PFNGLVERTEXATTRIBI1IPROC, void, ( GLuint index, GLint x ), ( index, x ) )
SIR_GL_PROC( vertexAttribI2i, glVertexAttribI2i, PFNGLVERTEXATTRIBI2IPROC, void, ( GLuint index, GLint x, GLint y ), ( index, x, y ) )
SIR_GL_PROC( vertexAttribI3i, glVertexAttribI3i, PFNGLVERTEXATTRIBI3IPROC, void, ( GLuint index, GLint x, GLint y, GLint z ), ( index, x, y, z ) )
SIR_GL_PROC( vertexAttribI4i, glVertexAttribI4i, PFNGLVERTEXATTRIBI4IPROC, void, ( GLuint index, GLint x, GLint y, GLint z, GLint w ), ( index, x, y, z, w ) )
SIR_GL_PROC( vertexAttribI1ui, glVertexAttribI1ui, PFNGLVERTEXATTRIBI1UIPROC, void, ( GLuint index, GLuint x ), ( index, x ) )
SIR_GL_PROC( vertexAttribI2ui, glVertexAttribI2ui, PFNGLVERTEXATTRIBI2UIPROC, void, ( GLuint index, GLuint x, GLuint y ), ( index, x, y ) )
SIR_GL_PROC( vertexAttribI3ui, glVertexAttribI3ui, PFNGLVERTEXATTRIBI3UIPROC, void, ( GLuint index, GLuint x, GLuint y, GLuint z ), ( index, x, y, z ) )
SIR_GL_PROC(
	vertexAttribI4ui,
	glVertexAttribI4ui,
	PFNGLVERTEXATTRIBI4UIPROC,
	void,
	( GLuint index, GLuint x, GLuint y, GLuint z, GLuint w ),
	( index, x, y, z, w )
)
SIR_GL_PROC( vertexAttribI1iv, glVertexAttribI1iv, PFNGLVERTEXATTRIBI1IVPROC, void, ( GLuint index, const GLint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI2iv, glVertexAttribI2iv, PFNGLVERTEXATTRIBI2IVPROC, void, ( GLuint index, const GLint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI3iv, glVertexAttribI3iv, PFNGLVERTEXATTRIBI3IVPROC, void, ( GLuint index, const GLint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI4iv, glVertexAttribI4iv, PFNGLVERTEXATTRIBI4IVPROC, void, ( GLuint index, const GLint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI1uiv, glVertexAttribI1uiv, PFNGLVERTEXATTRIBI1UIVPROC, void, ( GLuint index, const GLuint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI2uiv, glVertexAttribI2uiv, PFNGLVERTEXATTRIBI2UIVPROC, void, ( GLuint index, const GLuint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI3uiv, glVertexAttribI3uiv, PFNGLVERTEXATTRIBI3UIVPROC, void, ( GLuint index, const GLuint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI4uiv, glVertexAttribI4uiv, PFNGLVERTEXATTRIBI4UIVPROC, void, ( GLuint index, const GLuint *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI4bv, glVertexAttribI4bv, PFNGLVERTEXATTRIBI4BVPROC, void, ( GLuint index, const GLbyte *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI4sv, glVertexAttribI4sv, PFNGLVERTEXATTRIBI4SVPROC, void, ( GLuint index, const GLshort *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI4ubv, glVertexAttribI4ubv, PFNGLVERTEXATTRIBI4UBVPROC, void, ( GLuint index, const GLubyte *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribI4usv, glVertexAttribI4usv, PFNGLVERTEXATTRIBI4USVPROC, void, ( GLuint index, const GLushort *v ), ( index, v ) )
SIR_GL_PROC( getUniformuiv, glGetUniformuiv, PFNGLGETUNIFORMUIVPROC, void, ( GLuint program, GLint location, GLuint *params ), ( program, location, params ) )
SIR_GL_PROC(
	bindFragDataLocation,
	glBindFragDataLocation,
	PFNGLBINDFRAGDATALOCATIONPROC,
	void,
	( GLuint program, GLuint color, const GLchar *name ),
	( program, color, name )
)
SIR_GL_PROC( getFragDataLocation, glGetFragDataLocation, PFNGLGETFRAGDATALOCATIONPROC, GLint, ( GLuint program, const GLchar *name ), ( program, name ) )
SIR_GL_PROC( uniform1ui, glUniform1ui, PFNGLUNIFORM1UIPROC, void, ( GLint location, GLuint v0 ), ( location, v0 ) )
SIR_GL_PROC( uniform2ui, glUniform2ui, PFNGLUNIFORM2UIPROC, void, ( GLint location, GLuint v0, GLuint v1 ), ( location, v0, v1 ) )
SIR_GL_PROC( uniform3ui, glUniform3ui, PFNGLUNIFORM3UIPROC, void, ( GLint location, GLuint v0, GLuint v1, GLuint v2 ), ( location, v0, v1, v2 ) )
SIR_GL_PROC( uniform4ui, glUniform4ui, PFNGLUNIFORM4UIPROC, void, ( GLint location, GLuint v0, GLuint v1, GLuint v2, GLuint v3 ), ( location, v0, v1, v2, v3 ) )
SIR_GL_PROC( uniform1uiv, glUniform1uiv, PFNGLUNIFORM1UIVPROC, void, ( GLint location, GLsizei count, const GLuint *value ), ( location, count, value ) )
SIR_GL_PROC( uniform2uiv, glUniform2uiv, PFNGLUNIFORM2UIVPROC, void, ( GLint location, GLsizei count, const GLuint *value ), ( location, count, value ) )
SIR_GL_PROC( uniform3uiv, glUniform3uiv, PFNGLUNIFORM3UIVPROC, void, ( GLint location, GLsizei count, const GLuint *value ), ( location, count, value ) )
SIR_GL_PROC( uniform4uiv, glUniform4uiv, PFNGLUNIFORM4UIVPROC, void, ( GLint location, GLsizei count, const GLuint *value ), ( location, count, value ) )
SIR_GL_PROC(
	texParameterIiv,
	glTexParameterIiv,
	PFNGLTEXPARAMETERIIVPROC,
	void,
	( GLenum target, GLenum pname, const GLint *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	texParameterIuiv,
	glTexParameterIuiv,
	PFNGLTEXPARAMETERIUIVPROC,
	void,
	( GLenum target, GLenum pname, const GLuint *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	getTexParameterIiv,
	glGetTexParameterIiv,
	PFNGLGETTEXPARAMETERIIVPROC,
	void,
	( GLenum target, GLenum pname, GLint *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	getTexParameterIuiv,
	glGetTexParameterIuiv,
	PFNGLGETTEXPARAMETERIUIVPROC,
	void,
	( GLenum target, GLenum pname, GLuint *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	clearBufferiv,
	glClearBufferiv,
	PFNGLCLEARBUFFERIVPROC,
	void,
	( GLenum buffer, GLint drawbuffer, const GLint *value ),
	( buffer, drawbuffer, value )
)
SIR_GL_PROC(
	clearBufferuiv,
	glClearBufferuiv,
	PFNGLCLEARBUFFERUIVPROC,
	void,
	( GLenum buffer, GLint drawbuffer, const GLuint *value ),
	( buffer, drawbuffer, value )
)
SIR_GL_PROC(
	clearBufferfv,
	glClearBufferfv,
	PFNGLCLEARBUFFERFVPROC,
	void,
	( GLenum buffer, GLint drawbuffer, const GLfloat *value ),
	( buffer, drawbuffer, value )
)
SIR_GL_PROC(
	clearBufferfi,
	glClearBufferfi,
	PFNGLCLEARBUFFERFIPROC,
	void,
	( GLenum buffer, GLint drawbuffer, GLfloat depth, GLint stencil ),
	( buffer, drawbuffer, depth, stencil )
)
SIR_GL_PROC( getStringi, glGetStringi, PFNGLGETSTRINGIPROC, const GLubyte *, ( GLenum name, GLuint index ), ( name, index ) )
SIR_GL_PROC( isRenderbuffer, glIsRenderbuffer, PFNGLISRENDERBUFFERPROC, GLboolean, ( GLuint renderbuffer ), ( renderbuffer ) )
SIR_GL_PROC( bindRenderbuffer, glBindRenderbuffer, PFNGLBINDRENDERBUFFERPROC, void, ( GLenum target, GLuint renderbuffer ), ( target, renderbuffer ) )
SIR_GL_PROC( deleteRenderbuffers, glDeleteRenderbuffers, PFNGLDELETERENDERBUFFERSPROC, void, ( GLsizei n, const GLuint *renderbuffers ), ( n, renderbuffers ) )
SIR_GL_PROC( genRenderbuffers, glGenRenderbuffers, PFNGLGENRENDERBUFFERSPROC, void, ( GLsizei n, GLuint *renderbuffers ), ( n, renderbuffers ) )
SIR_GL_PROC(
	renderbufferStorage,
	glRenderbufferStorage,
	PFNGLRENDERBUFFERSTORAGEPROC,
	void,
	( GLenum target, GLenum internalformat, GLsizei width, GLsizei height ),
	( target, internalformat, width, height )
)
SIR_GL_PROC(
	getRenderbufferParameteriv,
	glGetRenderbufferParameteriv,
	PFNGLGETRENDERBUFFERPARAMETERIVPROC,
	void,
	( GLenum target, GLenum pname, GLint *params ),
	( target, pname, params )
)
SIR_GL_PROC( isFramebuffer, glIsFramebuffer, PFNGLISFRAMEBUFFERPROC, GLboolean, ( GLuint framebuffer ), ( framebuffer ) )
SIR_GL_PROC( bindFramebuffer, glBindFramebuffer, PFNGLBINDFRAMEBUFFERPROC, void, ( GLenum target, GLuint framebuffer ), ( target, framebuffer ) )
SIR_GL_PROC( deleteFramebuffers, glDeleteFramebuffers, PFNGLDELETEFRAMEBUFFERSPROC, void, ( GLsizei n, const GLuint *framebuffers ), ( n, framebuffers ) )
SIR_GL_PROC( genFramebuffers, glGenFramebuffers, PFNGLGENFRAMEBUFFERSPROC, void, ( GLsizei n, GLuint *framebuffers ), ( n, framebuffers ) )
SIR_GL_PROC( checkFramebufferStatus, glCheckFramebufferStatus, PFNGLCHECKFRAMEBUFFERSTATUSPROC, GLenum, ( GLenum target ), ( target ) )
SIR_GL_PROC(
	framebufferTexture1D,
	glFramebufferTexture1D,
	PFNGLFRAMEBUFFERTEXTURE1DPROC,
	void,
	( GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level ),
	( target, attachment, textarget, texture, level )
)
SIR_GL_PROC(
	framebufferTexture2D,
	glFramebufferTexture2D,
	PFNGLFRAMEBUFFERTEXTURE2DPROC,
	void,
	( GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level ),
	( target, attachment, textarget, texture, level )
)
SIR_GL_PROC(
	framebufferTexture3D,
	glFramebufferTexture3D,
	PFNGLFRAMEBUFFERTEXTURE3DPROC,
	void,
	( GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level, GLint zoffset ),
	( target, attachment, textarget, texture, level, zoffset )
)
SIR_GL_PROC(
	framebufferRenderbuffer,
	glFramebufferRenderbuffer,
	PFNGLFRAMEBUFFERRENDERBUFFERPROC,
	void,
	( GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer ),
	( target, attachment, renderbuffertarget, renderbuffer )
)
SIR_GL_PROC(
	getFramebufferAttachmentParameteriv,
	glGetFramebufferAttachmentParameteriv,
	PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC,
	void,
	( GLenum target, GLenum attachment, GLenum pname, GLint *params ),
	( target, attachment, pname, params )
)
SIR_GL_PROC( generateMipmap, glGenerateMipmap, PFNGLGENERATEMIPMAPPROC, void, ( GLenum target ), ( target ) )
SIR_GL_PROC(
	blitFramebuffer,
	glBlitFramebuffer,
	PFNGLBLITFRAMEBUFFERPROC,
	void,
	( GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter ),
	( srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter )
)
SIR_GL_PROC(
	renderbufferStorageMultisample,
	glRenderbufferStorageMultisample,
	PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC,
	void,
	( GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height ),
	( target, samples, internalformat, width, height )
)
SIR_GL_PROC(
	framebufferTextureLayer,
	glFramebufferTextureLayer,
	PFNGLFRAMEBUFFERTEXTURELAYERPROC,
	void,
	( GLenum target, GLenum attachment, GLuint texture, GLint level, GLint layer ),
	( target, attachment, texture, level, layer )
)
SIR_GL_PROC(
	mapBufferRange,
	glMapBufferRange,
	PFNGLMAPBUFFERRANGEPROC,
	void *,
	( GLenum target, GLintptr offset, GLsizeiptr length, GLbitfield access ),
	( target, offset, length, access )
)
SIR_GL_PROC(
	flushMappedBufferRange,
	glFlushMappedBufferRange,
	PFNGLFLUSHMAPPEDBUFFERRANGEPROC,
	void,
	( GLenum target, GLintptr offset, GLsizeiptr length ),
	( target, offset, length )
)
SIR_GL_PROC( bindVertexArray, glBindVertexArray, PFNGLBINDVERTEXARRAYPROC, void, ( GLuint array ), ( array ) )
SIR_GL_PROC( deleteVertexArrays, glDeleteVertexArrays, PFNGLDELETEVERTEXARRAYSPROC, void, ( GLsizei n, const GLuint *arrays ), ( n, arrays ) )
SIR_GL_PROC( genVertexArrays, glGenVertexArrays, PFNGLGENVERTEXARRAYSPROC, void, ( GLsizei n, GLuint *arrays ), ( n, arrays ) )
SIR_GL_PROC( isVertexArray, glIsVertexArray, PFNGLISVERTEXARRAYPROC, GLboolean, ( GLuint array ), ( array ) )

SIR_GL_VERSION( 3, 1 )
SIR_GL_PROC(
	drawArraysInstanced,
	glDrawArraysInstanced,
	PFNGLDRAWARRAYSINSTANCEDPROC,
	void,
	( GLenum mode, GLint first, GLsizei count, GLsizei instancecount ),
	( mode, first, count, instancecount )
)
SIR_GL_PROC(
	drawElementsInstanced,
	glDrawElementsInstanced,
	PFNGLDRAWELEMENTSINSTANCEDPROC,
	void,
	( GLenum mode, GLsizei count, GLenum type, const void *indices, GLsizei instancecount ),
	( mode, count, type, indices, instancecount )
)
SIR_GL_PROC( texBuffer, glTexBuffer, PFNGLTEXBUFFERPROC, void, ( GLenum target, GLenum internalformat, GLuint buffer ), ( target, internalformat, buffer ) )
SIR_GL_PROC( primitiveRestartIndex, glPrimitiveRestartIndex, PFNGLPRIMITIVERESTARTINDEXPROC, void, ( GLuint index ), ( index ) )
SIR_GL_PROC(
	copyBufferSubData,
	glCopyBufferSubData,
	PFNGLCOPYBUFFERSUBDATAPROC,
	void,
	( GLenum readTarget, GLenum writeTarget, GLintptr readOffset, GLintptr writeOffset, GLsizeiptr size ),
	( readTarget, writeTarget, readOffset, writeOffset, size )
)
SIR_GL_PROC(
	getUniformIndices,
	glGetUniformIndices,
	PFNGLGETUNIFORMINDICESPROC,
	void,
	( GLuint program, GLsizei uniformCount, const GLchar *const *uniformNames, GLuint *uniformIndices ),
	( program, uniformCount, uniformNames, uniformIndices )
)
SIR_GL_PROC(
	getActiveUniformsiv,
	glGetActiveUniformsiv,
	PFNGLGETACTIVEUNIFORMSIVPROC,
	void,
	( GLuint program, GLsizei uniformCount, const GLuint *uniformIndices, GLenum pname, GLint *params ),
	( program, uniformCount, uniformIndices, pname, params )
)
SIR_GL_PROC(
	getActiveUniformName,
	glGetActiveUniformName,
	PFNGLGETACTIVEUNIFORMNAMEPROC,
	void,
	( GLuint program, GLuint uniformIndex, GLsizei bufSize, GLsizei *length, GLchar *uniformName ),
	( program, uniformIndex, bufSize, length, uniformName )
)
SIR_GL_PROC(
	getUniformBlockIndex,
	glGetUniformBlockIndex,
	PFNGLGETUNIFORMBLOCKINDEXPROC,
	GLuint,
	( GLuint program, const GLchar *uniformBlockName ),
	( program, uniformBlockName )
)
SIR_GL_PROC(
	getActiveUniformBlockiv,
	glGetActiveUniformBlockiv,
	PFNGLGETACTIVEUNIFORMBLOCKIVPROC,
	void,
	( GLuint program, GLuint uniformBlockIndex, GLenum pname, GLint *params ),
	( program, uniformBlockIndex, pname, params )
)
SIR_GL_PROC(
	getActiveUniformBlockName,
	glGetActiveUniformBlockName,
	PFNGLGETACTIVEUNIFORMBLOCKNAMEPROC,
	void,
	( GLuint program, GLuint uniformBlockIndex, GLsizei bufSize, GLsizei *length, GLchar *uniformBlockName ),
	( program, uniformBlockIndex, bufSize, length, uniformBlockName )
)
SIR_GL_PROC(
	uniformBlockBinding,
	glUniformBlockBinding,
	PFNGLUNIFORMBLOCKBINDINGPROC,
	void,
	( GLuint program, GLuint uniformBlockIndex, GLuint uniformBlockBinding ),
	( program, uniformBlockIndex, uniformBlockBinding )
)

SIR_GL_VERSION( 3, 2 )
SIR_GL_PROC(
	drawElementsBaseVertex,
	glDrawElementsBaseVertex,
	PFNGLDRAWELEMENTSBASEVERTEXPROC,
	void,
	( GLenum mode, GLsizei count, GLenum type, const void *indices, GLint basevertex ),
	( mode, count, type, indices, basevertex )
)
SIR_GL_PROC(
	drawRangeElementsBaseVertex,
	glDrawRangeElementsBaseVertex,
	PFNGLDRAWRANGEELEMENTSBASEVERTEXPROC,
	void,
	( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const void *indices, GLint basevertex ),
	( mode, start, end, count, type, indices, basevertex )
)
SIR_GL_PROC(
	drawElementsInstancedBaseVertex,
	glDrawElementsInstancedBaseVertex,
	PFNGLDRAWELEMENTSINSTANCEDBASEVERTEXPROC,
	void,
	( GLenum mode, GLsizei count, GLenum type, const void *indices, GLsizei instancecount, GLint basevertex ),
	( mode, count, type, indices, instancecount, basevertex )
)
SIR_GL_PROC(
	multiDrawElementsBaseVertex,
	glMultiDrawElementsBaseVertex,
	PFNGLMULTIDRAWELEMENTSBASEVERTEXPROC,
	void,
	( GLenum mode, const GLsizei *count, GLenum type, const void *const *indices, GLsizei drawcount, const GLint *basevertex ),
	( mode, count, type, indices, drawcount, basevertex )
)
SIR_GL_PROC( provokingVertex, glProvokingVertex, PFNGLPROVOKINGVERTEXPROC, void, ( GLenum mode ), ( mode ) )
SIR_GL_PROC( fenceSync, glFenceSync, PFNGLFENCESYNCPROC, GLsync, ( GLenum condition, GLbitfield flags ), ( condition, flags ) )
SIR_GL_PROC( isSync, glIsSync, PFNGLISSYNCPROC, GLboolean, ( GLsync sync ), ( sync ) )
SIR_GL_PROC( deleteSync, glDeleteSync, PFNGLDELETESYNCPROC, void, ( GLsync sync ), ( sync ) )
SIR_GL_PROC( clientWaitSync, glClientWaitSync, PFNGLCLIENTWAITSYNCPROC, GLenum, ( GLsync sync, GLbitfield flags, GLuint64 timeout ), ( sync, flags, timeout ) )
SIR_GL_PROC( waitSync, glWaitSync, PFNGLWAITSYNCPROC, void, ( GLsync sync, GLbitfield flags, GLuint64 timeout ), ( sync, flags, timeout ) )
SIR_GL_PROC( getInteger64v, glGetInteger64v, PFNGLGETINTEGER64VPROC, void, ( GLenum pname, GLint64 *data ), ( pname, data ) )
SIR_GL_PROC(
	getSynciv,
	glGetSynciv,
	PFNGLGETSYNCIVPROC,
	void,
	( GLsync sync, GLenum pname, GLsizei count, GLsizei *length, GLint *values ),
	( sync, pname, count, length, values )
)
SIR_GL_PROC( getInteger64i_v, glGetInteger64i_v, PFNGLGETINTEGER64I_VPROC, void, ( GLenum target, GLuint index, GLint64 *data ), ( target, index, data ) )
SIR_GL_PROC(
	getBufferParameteri64v,
	glGetBufferParameteri64v,
	PFNGLGETBUFFERPARAMETERI64VPROC,
	void,
	( GLenum target, GLenum pname, GLint64 *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	framebufferTexture,
	glFramebufferTexture,
	PFNGLFRAMEBUFFERTEXTUREPROC,
	void,
	( GLenum target, GLenum attachment, GLuint texture, GLint level ),
	( target, attachment, texture, level )
)
SIR_GL_PROC(
	texImage2DMultisample,
	glTexImage2DMultisample,
	PFNGLTEXIMAGE2DMULTISAMPLEPROC,
	void,
	( GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLboolean fixedsamplelocations ),
	( target, samples, internalformat, width, height, fixedsamplelocations )
)
SIR_GL_PROC(
	texImage3DMultisample,
	glTexImage3DMultisample,
	PFNGLTEXIMAGE3DMULTISAMPLEPROC,
	void,
	( GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth, GLboolean fixedsamplelocations ),
	( target, samples, internalformat, width, height, depth, fixedsamplelocations )
)
SIR_GL_PROC( getMultisamplefv, glGetMultisamplefv, PFNGLGETMULTISAMPLEFVPROC, void, ( GLenum pname, GLuint index, GLfloat *val ), ( pname, index, val ) )
SIR_GL_PROC( sampleMaski, glSampleMaski, PFNGLSAMPLEMASKIPROC, void, ( GLuint maskNumber, GLbitfield mask ), ( maskNumber, mask ) )

SIR_GL_VERSION( 3, 3 )
SIR_GL_PROC(
	bindFragDataLocationIndexed,
	glBindFragDataLocationIndexed,
	PFNGLBINDFRAGDATALOCATIONINDEXEDPROC,
	void,
	( GLuint program, GLuint colorNumber, GLuint index, const GLchar *name ),
	( program, colorNumber, index, name )
)
SIR_GL_PROC( getFragDataIndex, glGetFragDataIndex, PFNGLGETFRAGDATAINDEXPROC, GLint, ( GLuint program, const GLchar *name ), ( program, name ) )
SIR_GL_PROC( genSamplers, glGenSamplers, PFNGLGENSAMPLERSPROC, void, ( GLsizei count, GLuint *samplers ), ( count, samplers ) )
SIR_GL_PROC( deleteSamplers, glDeleteSamplers, PFNGLDELETESAMPLERSPROC, void, ( GLsizei count, const GLuint *samplers ), ( count, samplers ) )
SIR_GL_PROC( isSampler, glIsSampler, PFNGLISSAMPLERPROC, GLboolean, ( GLuint sampler ), ( sampler ) )
SIR_GL_PROC( bindSampler, glBindSampler, PFNGLBINDSAMPLERPROC, void, ( GLuint unit, GLuint sampler ), ( unit, sampler ) )
SIR_GL_PROC(
	samplerParameteri,
	glSamplerParameteri,
	PFNGLSAMPLERPARAMETERIPROC,
	void,
	( GLuint sampler, GLenum pname, GLint param ),
	( sampler, pname, param )
)
SIR_GL_PROC(
	samplerParameteriv,
	glSamplerParameteriv,
	PFNGLSAMPLERPARAMETERIVPROC,
	void,
	( GLuint sampler, GLenum pname, const GLint *param ),
	( sampler, pname, param )
)
SIR_GL_PROC(
	samplerParameterf,
	glSamplerParameterf,
	PFNGLSAMPLERPARAMETERFPROC,
	void,
	( GLuint sampler, GLenum pname, GLfloat param ),
	( sampler, pname, param )
)
SIR_GL_PROC(
	samplerParameterfv,
	glSamplerParameterfv,
	PFNGLSAMPLERPARAMETERFVPROC,
	void,
	( GLuint sampler, GLenum pname, const GLfloat *param ),
	( sampler, pname, param )
)
SIR_GL_PROC(
	samplerParameterIiv,
	glSamplerParameterIiv,
	PFNGLSAMPLERPARAMETERIIVPROC,
	void,
	( GLuint sampler, GLenum pname, const GLint *param ),
	( sampler, pname, param )
)
SIR_GL_PROC(
	samplerParameterIuiv,
	glSamplerParameterIuiv,
	PFNGLSAMPLERPARAMETERIUIVPROC,
	void,
	( GLuint sampler, GLenum pname, const GLuint *param ),
	( sampler, pname, param )
)
SIR_GL_PROC(
	getSamplerParameteriv,
	glGetSamplerParameteriv,
	PFNGLGETSAMPLERPARAMETERIVPROC,
	void,
	( GLuint sampler, GLenum pname, GLint *params ),
	( sampler, pname, params )
)
SIR_GL_PROC(
	getSamplerParameterIiv,
	glGetSamplerParameterIiv,
	PFNGLGETSAMPLERPARAMETERIIVPROC,
	void,
	( GLuint sampler, GLenum pname, GLint *params ),
	( sampler, pname, params )
)
SIR_GL_PROC(
	getSamplerParameterfv,
	glGetSamplerParameterfv,
	PFNGLGETSAMPLERPARAMETERFVPROC,
	void,
	( GLuint sampler, GLenum pname, GLfloat *params ),
	( sampler, pname, params )
)
SIR_GL_PROC(
	getSamplerParameterIuiv,
	glGetSamplerParameterIuiv,
	PFNGLGETSAMPLERPARAMETERIUIVPROC,
	void,
	( GLuint sampler, GLenum pname, GLuint *params ),
	( sampler, pname, params )
)
SIR_GL_PROC( queryCounter, glQueryCounter, PFNGLQUERYCOUNTERPROC, void, ( GLuint id, GLenum target ), ( id, target ) )
SIR_GL_PROC( getQueryObjecti64v, glGetQueryObjecti64v, PFNGLGETQUERYOBJECTI64VPROC, void, ( GLuint id, GLenum pname, GLint64 *params ), ( id, pname, params ) )
SIR_GL_PROC(
	getQueryObjectui64v,
	glGetQueryObjectui64v,
	PFNGLGETQUERYOBJECTUI64VPROC,
	void,
	( GLuint id, GLenum pname, GLuint64 *params ),
	( id, pname, params )
)
SIR_GL_PROC( vertexAttribDivisor, glVertexAttribDivisor, PFNGLVERTEXATTRIBDIVISORPROC, void, ( GLuint index, GLuint divisor ), ( index, divisor ) )
SIR_GL_PROC(
	vertexAttribP1ui,
	glVertexAttribP1ui,
	PFNGLVERTEXATTRIBP1UIPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, GLuint value ),
	( index, type, normalized, value )
)
SIR_GL_PROC(
	vertexAttribP1uiv,
	glVertexAttribP1uiv,
	PFNGLVERTEXATTRIBP1UIVPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, const GLuint *value ),
	( index, type, normalized, value )
)
SIR_GL_PROC(
	vertexAttribP2ui,
	glVertexAttribP2ui,
	PFNGLVERTEXATTRIBP2UIPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, GLuint value ),
	( index, type, normalized, value )
)
SIR_GL_PROC(
	vertexAttribP2uiv,
	glVertexAttribP2uiv,
	PFNGLVERTEXATTRIBP2UIVPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, const GLuint *value ),
	( index, type, normalized, value )
)
SIR_GL_PROC(
	vertexAttribP3ui,
	glVertexAttribP3ui,
	PFNGLVERTEXATTRIBP3UIPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, GLuint value ),
	( index, type, normalized, value )
)
SIR_GL_PROC(
	vertexAttribP3uiv,
	glVertexAttribP3uiv,
	PFNGLVERTEXATTRIBP3UIVPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, const GLuint *value ),
	( index, type, normalized, value )
)
SIR_GL_PROC(
	vertexAttribP4ui,
	glVertexAttribP4ui,
	PFNGLVERTEXATTRIBP4UIPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, GLuint value ),
	( index, type, normalized, value )
)
SIR_GL_PROC(
	vertexAttribP4uiv,
	glVertexAttribP4uiv,
	PFNGLVERTEXATTRIBP4UIVPROC,
	void,
	( GLuint index, GLenum type, GLboolean normalized, const GLuint *value ),
	( index, type, normalized, value )
)

SIR_GL_VERSION( 4, 0 )
SIR_GL_PROC( minSampleShading, glMinSampleShading, PFNGLMINSAMPLESHADINGPROC, void, ( GLfloat value ), ( value ) )
SIR_GL_PROC( blendEquationi, glBlendEquationi, PFNGLBLENDEQUATIONIPROC, void, ( GLuint buf, GLenum mode ), ( buf, mode ) )
SIR_GL_PROC(
	blendEquationSeparatei,
	glBlendEquationSeparatei,
	PFNGLBLENDEQUATIONSEPARATEIPROC,
	void,
	( GLuint buf, GLenum modeRGB, GLenum modeAlpha ),
	( buf, modeRGB, modeAlpha )
)
SIR_GL_PROC( blendFunci, glBlendFunci, PFNGLBLENDFUNCIPROC, void, ( GLuint buf, GLenum src, GLenum dst ), ( buf, src, dst ) )
SIR_GL_PROC(
	blendFuncSeparatei,
	glBlendFuncSeparatei,
	PFNGLBLENDFUNCSEPARATEIPROC,
	void,
	( GLuint buf, GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha, GLenum dstAlpha ),
	( buf, srcRGB, dstRGB, srcAlpha, dstAlpha )
)
SIR_GL_PROC( drawArraysIndirect, glDrawArraysIndirect, PFNGLDRAWARRAYSINDIRECTPROC, void, ( GLenum mode, const void *indirect ), ( mode, indirect ) )
SIR_GL_PROC(
	drawElementsIndirect,
	glDrawElementsIndirect,
	PFNGLDRAWELEMENTSINDIRECTPROC,
	void,
	( GLenum mode, GLenum type, const void *indirect ),
	( mode, type, indirect )
)
SIR_GL_PROC( uniform1d, glUniform1d, PFNGLUNIFORM1DPROC, void, ( GLint location, GLdouble x ), ( location, x ) )
SIR_GL_PROC( uniform2d, glUniform2d, PFNGLUNIFORM2DPROC, void, ( GLint location, GLdouble x, GLdouble y ), ( location, x, y ) )
SIR_GL_PROC( uniform3d, glUniform3d, PFNGLUNIFORM3DPROC, void, ( GLint location, GLdouble x, GLdouble y, GLdouble z ), ( location, x, y, z ) )
SIR_GL_PROC( uniform4d, glUniform4d, PFNGLUNIFORM4DPROC, void, ( GLint location, GLdouble x, GLdouble y, GLdouble z, GLdouble w ), ( location, x, y, z, w ) )
SIR_GL_PROC( uniform1dv, glUniform1dv, PFNGLUNIFORM1DVPROC, void, ( GLint location, GLsizei count, const GLdouble *value ), ( location, count, value ) )
SIR_GL_PROC( uniform2dv, glUniform2dv, PFNGLUNIFORM2DVPROC, void, ( GLint location, GLsizei count, const GLdouble *value ), ( location, count, value ) )
SIR_GL_PROC( uniform3dv, glUniform3dv, PFNGLUNIFORM3DVPROC, void, ( GLint location, GLsizei count, const GLdouble *value ), ( location, count, value ) )
SIR_GL_PROC( uniform4dv, glUniform4dv, PFNGLUNIFORM4DVPROC, void, ( GLint location, GLsizei count, const GLdouble *value ), ( location, count, value ) )
SIR_GL_PROC(
	uniformMatrix2dv,
	glUniformMatrix2dv,
	PFNGLUNIFORMMATRIX2DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix3dv,
	glUniformMatrix3dv,
	PFNGLUNIFORMMATRIX3DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix4dv,
	glUniformMatrix4dv,
	PFNGLUNIFORMMATRIX4DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix2x3dv,
	glUniformMatrix2x3dv,
	PFNGLUNIFORMMATRIX2X3DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix2x4dv,
	glUniformMatrix2x4dv,
	PFNGLUNIFORMMATRIX2X4DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix3x2dv,
	glUniformMatrix3x2dv,
	PFNGLUNIFORMMATRIX3X2DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix3x4dv,
	glUniformMatrix3x4dv,
	PFNGLUNIFORMMATRIX3X4DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix4x2dv,
	glUniformMatrix4x2dv,
	PFNGLUNIFORMMATRIX4X2DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC(
	uniformMatrix4x3dv,
	glUniformMatrix4x3dv,
	PFNGLUNIFORMMATRIX4X3DVPROC,
	void,
	( GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( location, count, transpose, value )
)
SIR_GL_PROC( getUniformdv, glGetUniformdv, PFNGLGETUNIFORMDVPROC, void, ( GLuint program, GLint location, GLdouble *params ), ( program, location, params ) )
SIR_GL_PROC(
	getSubroutineUniformLocation,
	glGetSubroutineUniformLocation,
	PFNGLGETSUBROUTINEUNIFORMLOCATIONPROC,
	GLint,
	( GLuint program, GLenum shadertype, const GLchar *name ),
	( program, shadertype, name )
)
SIR_GL_PROC(
	getSubroutineIndex,
	glGetSubroutineIndex,
	PFNGLGETSUBROUTINEINDEXPROC,
	GLuint,
	( GLuint program, GLenum shadertype, const GLchar *name ),
	( program, shadertype, name )
)
SIR_GL_PROC(
	getActiveSubroutineUniformiv,
	glGetActiveSubroutineUniformiv,
	PFNGLGETACTIVESUBROUTINEUNIFORMIVPROC,
	void,
	( GLuint program, GLenum shadertype, GLuint index, GLenum pname, GLint *values ),
	( program, shadertype, index, pname, values )
)
SIR_GL_PROC(
	getActiveSubroutineUniformName,
	glGetActiveSubroutineUniformName,
	PFNGLGETACTIVESUBROUTINEUNIFORMNAMEPROC,
	void,
	( GLuint program, GLenum shadertype, GLuint index, GLsizei bufSize, GLsizei *length, GLchar *name ),
	( program, shadertype, index, bufSize, length, name )
)
SIR_GL_PROC(
	getActiveSubroutineName,
	glGetActiveSubroutineName,
	PFNGLGETACTIVESUBROUTINENAMEPROC,
	void,
	( GLuint program, GLenum shadertype, GLuint index, GLsizei bufSize, GLsizei *length, GLchar *name ),
	( program, shadertype, index, bufSize, length, name )
)
SIR_GL_PROC(
	uniformSubroutinesuiv,
	glUniformSubroutinesuiv,
	PFNGLUNIFORMSUBROUTINESUIVPROC,
	void,
	( GLenum shadertype, GLsizei count, const GLuint *indices ),
	( shadertype, count, indices )
)
SIR_GL_PROC(
	getUniformSubroutineuiv,
	glGetUniformSubroutineuiv,
	PFNGLGETUNIFORMSUBROUTINEUIVPROC,
	void,
	( GLenum shadertype, GLint location, GLuint *params ),
	( shadertype, location, params )
)
SIR_GL_PROC(
	getProgramStageiv,
	glGetProgramStageiv,
	PFNGLGETPROGRAMSTAGEIVPROC,
	void,
	( GLuint program, GLenum shadertype, GLenum pname, GLint *values ),
	( program, shadertype, pname, values )
)
SIR_GL_PROC( patchParameteri, glPatchParameteri, PFNGLPATCHPARAMETERIPROC, void, ( GLenum pname, GLint value ), ( pname, value ) )
SIR_GL_PROC( patchParameterfv, glPatchParameterfv, PFNGLPATCHPARAMETERFVPROC, void, ( GLenum pname, const GLfloat *values ), ( pname, values ) )
SIR_GL_PROC( bindTransformFeedback, glBindTransformFeedback, PFNGLBINDTRANSFORMFEEDBACKPROC, void, ( GLenum target, GLuint id ), ( target, id ) )
SIR_GL_PROC( deleteTransformFeedbacks, glDeleteTransformFeedbacks, PFNGLDELETETRANSFORMFEEDBACKSPROC, void, ( GLsizei n, const GLuint *ids ), ( n, ids ) )
SIR_GL_PROC( genTransformFeedbacks, glGenTransformFeedbacks, PFNGLGENTRANSFORMFEEDBACKSPROC, void, ( GLsizei n, GLuint *ids ), ( n, ids ) )
SIR_GL_PROC( isTransformFeedback, glIsTransformFeedback, PFNGLISTRANSFORMFEEDBACKPROC, GLboolean, ( GLuint id ), ( id ) )
SIR_GL_PROC( pauseTransformFeedback, glPauseTransformFeedback, PFNGLPAUSETRANSFORMFEEDBACKPROC, void, ( void ), () )
SIR_GL_PROC( resumeTransformFeedback, glResumeTransformFeedback, PFNGLRESUMETRANSFORMFEEDBACKPROC, void, ( void ), () )
SIR_GL_PROC( drawTransformFeedback, glDrawTransformFeedback, PFNGLDRAWTRANSFORMFEEDBACKPROC, void, ( GLenum mode, GLuint id ), ( mode, id ) )
SIR_GL_PROC(
	drawTransformFeedbackStream,
	glDrawTransformFeedbackStream,
	PFNGLDRAWTRANSFORMFEEDBACKSTREAMPROC,
	void,
	( GLenum mode, GLuint id, GLuint stream ),
	( mode, id, stream )
)
SIR_GL_PROC( beginQueryIndexed, glBeginQueryIndexed, PFNGLBEGINQUERYINDEXEDPROC, void, ( GLenum target, GLuint index, GLuint id ), ( target, index, id ) )
SIR_GL_PROC( endQueryIndexed, glEndQueryIndexed, PFNGLENDQUERYINDEXEDPROC, void, ( GLenum target, GLuint index ), ( target, index ) )
SIR_GL_PROC(
	getQueryIndexediv,
	glGetQueryIndexediv,
	PFNGLGETQUERYINDEXEDIVPROC,
	void,
	( GLenum target, GLuint index, GLenum pname, GLint *params ),
	( target, index, pname, params )
)

SIR_GL_VERSION( 4, 1 )
SIR_GL_PROC( releaseShaderCompiler, glReleaseShaderCompiler, PFNGLRELEASESHADERCOMPILERPROC, void, ( void ), () )
SIR_GL_PROC(
	shaderBinary,
	glShaderBinary,
	PFNGLSHADERBINARYPROC,
	void,
	( GLsizei count, const GLuint *shaders, GLenum binaryFormat, const void *binary, GLsizei length ),
	( count, shaders, binaryFormat, binary, length )
)
SIR_GL_PROC(
	getShaderPrecisionFormat,
	glGetShaderPrecisionFormat,
	PFNGLGETSHADERPRECISIONFORMATPROC,
	void,
	( GLenum shadertype, GLenum precisiontype, GLint *range, GLint *precision ),
	( shadertype, precisiontype, range, precision )
)
SIR_GL_PROC( depthRangef, glDepthRangef, PFNGLDEPTHRANGEFPROC, void, ( GLfloat n, GLfloat f ), ( n, f ) )
SIR_GL_PROC( clearDepthf, glClearDepthf, PFNGLCLEARDEPTHFPROC, void, ( GLfloat d ), ( d ) )
SIR_GL_PROC(
	getProgramBinary,
	glGetProgramBinary,
	PFNGLGETPROGRAMBINARYPROC,
	void,
	( GLuint program, GLsizei bufSize, GLsizei *length, GLenum *binaryFormat, void *binary ),
	( program, bufSize, length, binaryFormat, binary )
)
SIR_GL_PROC(
	programBinary,
	glProgramBinary,
	PFNGLPROGRAMBINARYPROC,
	void,
	( GLuint program, GLenum binaryFormat, const void *binary, GLsizei length ),
	( program, binaryFormat, binary, length )
)
SIR_GL_PROC(
	programParameteri,
	glProgramParameteri,
	PFNGLPROGRAMPARAMETERIPROC,
	void,
	( GLuint program, GLenum pname, GLint value ),
	( program, pname, value )
)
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
SIR_GL_PROC( programUniform1i, glProgramUniform1i, PFNGLPROGRAMUNIFORM1IPROC, void, ( GLuint program, GLint location, GLint v0 ), ( program, location, v0 ) )
SIR_GL_PROC(
	programUniform1iv,
	glProgramUniform1iv,
	PFNGLPROGRAMUNIFORM1IVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLint *value ),
	( program, location, count, value )
)
SIR_GL_PROC( programUniform1f, glProgramUniform1f, PFNGLPROGRAMUNIFORM1FPROC, void, ( GLuint program, GLint location, GLfloat v0 ), ( program, location, v0 ) )
SIR_GL_PROC(
	programUniform1fv,
	glProgramUniform1fv,
	PFNGLPROGRAMUNIFORM1FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLfloat *value ),
	( program, location, count, value )
)
SIR_GL_PROC( programUniform1d, glProgramUniform1d, PFNGLPROGRAMUNIFORM1DPROC, void, ( GLuint program, GLint location, GLdouble v0 ), ( program, location, v0 ) )
SIR_GL_PROC(
	programUniform1dv,
	glProgramUniform1dv,
	PFNGLPROGRAMUNIFORM1DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLdouble *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform1ui,
	glProgramUniform1ui,
	PFNGLPROGRAMUNIFORM1UIPROC,
	void,
	( GLuint program, GLint location, GLuint v0 ),
	( program, location, v0 )
)
SIR_GL_PROC(
	programUniform1uiv,
	glProgramUniform1uiv,
	PFNGLPROGRAMUNIFORM1UIVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLuint *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform2i,
	glProgramUniform2i,
	PFNGLPROGRAMUNIFORM2IPROC,
	void,
	( GLuint program, GLint location, GLint v0, GLint v1 ),
	( program, location, v0, v1 )
)
SIR_GL_PROC(
	programUniform2iv,
	glProgramUniform2iv,
	PFNGLPROGRAMUNIFORM2IVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLint *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform2f,
	glProgramUniform2f,
	PFNGLPROGRAMUNIFORM2FPROC,
	void,
	( GLuint program, GLint location, GLfloat v0, GLfloat v1 ),
	( program, location, v0, v1 )
)
SIR_GL_PROC(
	programUniform2fv,
	glProgramUniform2fv,
	PFNGLPROGRAMUNIFORM2FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLfloat *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform2d,
	glProgramUniform2d,
	PFNGLPROGRAMUNIFORM2DPROC,
	void,
	( GLuint program, GLint location, GLdouble v0, GLdouble v1 ),
	( program, location, v0, v1 )
)
SIR_GL_PROC(
	programUniform2dv,
	glProgramUniform2dv,
	PFNGLPROGRAMUNIFORM2DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLdouble *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform2ui,
	glProgramUniform2ui,
	PFNGLPROGRAMUNIFORM2UIPROC,
	void,
	( GLuint program, GLint location, GLuint v0, GLuint v1 ),
	( program, location, v0, v1 )
)
SIR_GL_PROC(
	programUniform2uiv,
	glProgramUniform2uiv,
	PFNGLPROGRAMUNIFORM2UIVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLuint *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform3i,
	glProgramUniform3i,
	PFNGLPROGRAMUNIFORM3IPROC,
	void,
	( GLuint program, GLint location, GLint v0, GLint v1, GLint v2 ),
	( program, location, v0, v1, v2 )
)
SIR_GL_PROC(
	programUniform3iv,
	glProgramUniform3iv,
	PFNGLPROGRAMUNIFORM3IVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLint *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform3f,
	glProgramUniform3f,
	PFNGLPROGRAMUNIFORM3FPROC,
	void,
	( GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2 ),
	( program, location, v0, v1, v2 )
)
SIR_GL_PROC(
	programUniform3fv,
	glProgramUniform3fv,
	PFNGLPROGRAMUNIFORM3FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLfloat *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform3d,
	glProgramUniform3d,
	PFNGLPROGRAMUNIFORM3DPROC,
	void,
	( GLuint program, GLint location, GLdouble v0, GLdouble v1, GLdouble v2 ),
	( program, location, v0, v1, v2 )
)
SIR_GL_PROC(
	programUniform3dv,
	glProgramUniform3dv,
	PFNGLPROGRAMUNIFORM3DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLdouble *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform3ui,
	glProgramUniform3ui,
	PFNGLPROGRAMUNIFORM3UIPROC,
	void,
	( GLuint program, GLint location, GLuint v0, GLuint v1, GLuint v2 ),
	( program, location, v0, v1, v2 )
)
SIR_GL_PROC(
	programUniform3uiv,
	glProgramUniform3uiv,
	PFNGLPROGRAMUNIFORM3UIVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLuint *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform4i,
	glProgramUniform4i,
	PFNGLPROGRAMUNIFORM4IPROC,
	void,
	( GLuint program, GLint location, GLint v0, GLint v1, GLint v2, GLint v3 ),
	( program, location, v0, v1, v2, v3 )
)
SIR_GL_PROC(
	programUniform4iv,
	glProgramUniform4iv,
	PFNGLPROGRAMUNIFORM4IVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLint *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform4f,
	glProgramUniform4f,
	PFNGLPROGRAMUNIFORM4FPROC,
	void,
	( GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3 ),
	( program, location, v0, v1, v2, v3 )
)
SIR_GL_PROC(
	programUniform4fv,
	glProgramUniform4fv,
	PFNGLPROGRAMUNIFORM4FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLfloat *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform4d,
	glProgramUniform4d,
	PFNGLPROGRAMUNIFORM4DPROC,
	void,
	( GLuint program, GLint location, GLdouble v0, GLdouble v1, GLdouble v2, GLdouble v3 ),
	( program, location, v0, v1, v2, v3 )
)
SIR_GL_PROC(
	programUniform4dv,
	glProgramUniform4dv,
	PFNGLPROGRAMUNIFORM4DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLdouble *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniform4ui,
	glProgramUniform4ui,
	PFNGLPROGRAMUNIFORM4UIPROC,
	void,
	( GLuint program, GLint location, GLuint v0, GLuint v1, GLuint v2, GLuint v3 ),
	( program, location, v0, v1, v2, v3 )
)
SIR_GL_PROC(
	programUniform4uiv,
	glProgramUniform4uiv,
	PFNGLPROGRAMUNIFORM4UIVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, const GLuint *value ),
	( program, location, count, value )
)
SIR_GL_PROC(
	programUniformMatrix2fv,
	glProgramUniformMatrix2fv,
	PFNGLPROGRAMUNIFORMMATRIX2FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix3fv,
	glProgramUniformMatrix3fv,
	PFNGLPROGRAMUNIFORMMATRIX3FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix4fv,
	glProgramUniformMatrix4fv,
	PFNGLPROGRAMUNIFORMMATRIX4FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix2dv,
	glProgramUniformMatrix2dv,
	PFNGLPROGRAMUNIFORMMATRIX2DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix3dv,
	glProgramUniformMatrix3dv,
	PFNGLPROGRAMUNIFORMMATRIX3DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix4dv,
	glProgramUniformMatrix4dv,
	PFNGLPROGRAMUNIFORMMATRIX4DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix2x3fv,
	glProgramUniformMatrix2x3fv,
	PFNGLPROGRAMUNIFORMMATRIX2X3FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix3x2fv,
	glProgramUniformMatrix3x2fv,
	PFNGLPROGRAMUNIFORMMATRIX3X2FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix2x4fv,
	glProgramUniformMatrix2x4fv,
	PFNGLPROGRAMUNIFORMMATRIX2X4FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix4x2fv,
	glProgramUniformMatrix4x2fv,
	PFNGLPROGRAMUNIFORMMATRIX4X2FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix3x4fv,
	glProgramUniformMatrix3x4fv,
	PFNGLPROGRAMUNIFORMMATRIX3X4FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix4x3fv,
	glProgramUniformMatrix4x3fv,
	PFNGLPROGRAMUNIFORMMATRIX4X3FVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix2x3dv,
	glProgramUniformMatrix2x3dv,
	PFNGLPROGRAMUNIFORMMATRIX2X3DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix3x2dv,
	glProgramUniformMatrix3x2dv,
	PFNGLPROGRAMUNIFORMMATRIX3X2DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix2x4dv,
	glProgramUniformMatrix2x4dv,
	PFNGLPROGRAMUNIFORMMATRIX2X4DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix4x2dv,
	glProgramUniformMatrix4x2dv,
	PFNGLPROGRAMUNIFORMMATRIX4X2DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix3x4dv,
	glProgramUniformMatrix3x4dv,
	PFNGLPROGRAMUNIFORMMATRIX3X4DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
)
SIR_GL_PROC(
	programUniformMatrix4x3dv,
	glProgramUniformMatrix4x3dv,
	PFNGLPROGRAMUNIFORMMATRIX4X3DVPROC,
	void,
	( GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLdouble *value ),
	( program, location, count, transpose, value )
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
SIR_GL_PROC( vertexAttribL1d, glVertexAttribL1d, PFNGLVERTEXATTRIBL1DPROC, void, ( GLuint index, GLdouble x ), ( index, x ) )
SIR_GL_PROC( vertexAttribL2d, glVertexAttribL2d, PFNGLVERTEXATTRIBL2DPROC, void, ( GLuint index, GLdouble x, GLdouble y ), ( index, x, y ) )
SIR_GL_PROC( vertexAttribL3d, glVertexAttribL3d, PFNGLVERTEXATTRIBL3DPROC, void, ( GLuint index, GLdouble x, GLdouble y, GLdouble z ), ( index, x, y, z ) )
SIR_GL_PROC(
	vertexAttribL4d,
	glVertexAttribL4d,
	PFNGLVERTEXATTRIBL4DPROC,
	void,
	( GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ),
	( index, x, y, z, w )
)
SIR_GL_PROC( vertexAttribL1dv, glVertexAttribL1dv, PFNGLVERTEXATTRIBL1DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribL2dv, glVertexAttribL2dv, PFNGLVERTEXATTRIBL2DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribL3dv, glVertexAttribL3dv, PFNGLVERTEXATTRIBL3DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC( vertexAttribL4dv, glVertexAttribL4dv, PFNGLVERTEXATTRIBL4DVPROC, void, ( GLuint index, const GLdouble *v ), ( index, v ) )
SIR_GL_PROC(
	vertexAttribLPointer,
	glVertexAttribLPointer,
	PFNGLVERTEXATTRIBLPOINTERPROC,
	void,
	( GLuint index, GLint size, GLenum type, GLsizei stride, const void *pointer ),
	( index, size, type, stride, pointer )
)
SIR_GL_PROC(
	getVertexAttribLdv,
	glGetVertexAttribLdv,
	PFNGLGETVERTEXATTRIBLDVPROC,
	void,
	( GLuint index, GLenum pname, GLdouble *params ),
	( index, pname, params )
)
SIR_GL_PROC( viewportArrayv, glViewportArrayv, PFNGLVIEWPORTARRAYVPROC, void, ( GLuint first, GLsizei count, const GLfloat *v ), ( first, count, v ) )
SIR_GL_PROC(
	viewportIndexedf,
	glViewportIndexedf,
	PFNGLVIEWPORTINDEXEDFPROC,
	void,
	( GLuint index, GLfloat x, GLfloat y, GLfloat w, GLfloat h ),
	( index, x, y, w, h )
)
SIR_GL_PROC( viewportIndexedfv, glViewportIndexedfv, PFNGLVIEWPORTINDEXEDFVPROC, void, ( GLuint index, const GLfloat *v ), ( index, v ) )
SIR_GL_PROC( scissorArrayv, glScissorArrayv, PFNGLSCISSORARRAYVPROC, void, ( GLuint first, GLsizei count, const GLint *v ), ( first, count, v ) )
SIR_GL_PROC(
	scissorIndexed,
	glScissorIndexed,
	PFNGLSCISSORINDEXEDPROC,
	void,
	( GLuint index, GLint left, GLint bottom, GLsizei width, GLsizei height ),
	( index, left, bottom, width, height )
)
SIR_GL_PROC( scissorIndexedv, glScissorIndexedv, PFNGLSCISSORINDEXEDVPROC, void, ( GLuint index, const GLint *v ), ( index, v ) )
SIR_GL_PROC( depthRangeArrayv, glDepthRangeArrayv, PFNGLDEPTHRANGEARRAYVPROC, void, ( GLuint first, GLsizei count, const GLdouble *v ), ( first, count, v ) )
SIR_GL_PROC( depthRangeIndexed, glDepthRangeIndexed, PFNGLDEPTHRANGEINDEXEDPROC, void, ( GLuint index, GLdouble n, GLdouble f ), ( index, n, f ) )
SIR_GL_PROC( getFloati_v, glGetFloati_v, PFNGLGETFLOATI_VPROC, void, ( GLenum target, GLuint index, GLfloat *data ), ( target, index, data ) )
SIR_GL_PROC( getDoublei_v, glGetDoublei_v, PFNGLGETDOUBLEI_VPROC, void, ( GLenum target, GLuint index, GLdouble *data ), ( target, index, data ) )

SIR_GL_VERSION( 4, 2 )
SIR_GL_PROC(
	drawArraysInstancedBaseInstance,
	glDrawArraysInstancedBaseInstance,
	PFNGLDRAWARRAYSINSTANCEDBASEINSTANCEPROC,
	void,
	( GLenum mode, GLint first, GLsizei count, GLsizei instancecount, GLuint baseinstance ),
	( mode, first, count, instancecount, baseinstance )
)
SIR_GL_PROC(
	drawElementsInstancedBaseInstance,
	glDrawElementsInstancedBaseInstance,
	PFNGLDRAWELEMENTSINSTANCEDBASEINSTANCEPROC,
	void,
	( GLenum mode, GLsizei count, GLenum type, const void *indices, GLsizei instancecount, GLuint baseinstance ),
	( mode, count, type, indices, instancecount, baseinstance )
)
SIR_GL_PROC(
	drawElementsInstancedBaseVertexBaseInstance,
	glDrawElementsInstancedBaseVertexBaseInstance,
	PFNGLDRAWELEMENTSINSTANCEDBASEVERTEXBASEINSTANCEPROC,
	void,
	( GLenum mode, GLsizei count, GLenum type, const void *indices, GLsizei instancecount, GLint basevertex, GLuint baseinstance ),
	( mode, count, type, indices, instancecount, basevertex, baseinstance )
)
SIR_GL_PROC(
	getInternalformativ,
	glGetInternalformativ,
	PFNGLGETINTERNALFORMATIVPROC,
	void,
	( GLenum target, GLenum internalformat, GLenum pname, GLsizei count, GLint *params ),
	( target, internalformat, pname, count, params )
)
SIR_GL_PROC(
	getActiveAtomicCounterBufferiv,
	glGetActiveAtomicCounterBufferiv,
	PFNGLGETACTIVEATOMICCOUNTERBUFFERIVPROC,
	void,
	( GLuint program, GLuint bufferIndex, GLenum pname, GLint *params ),
	( program, bufferIndex, pname, params )
)
SIR_GL_PROC(
	bindImageTexture,
	glBindImageTexture,
	PFNGLBINDIMAGETEXTUREPROC,
	void,
	( GLuint unit, GLuint texture, GLint level, GLboolean layered, GLint layer, GLenum access, GLenum format ),
	( unit, texture, level, layered, layer, access, format )
)
SIR_GL_PROC( memoryBarrier, glMemoryBarrier, PFNGLMEMORYBARRIERPROC, void, ( GLbitfield barriers ), ( barriers ) )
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
SIR_GL_PROC(
	drawTransformFeedbackInstanced,
	glDrawTransformFeedbackInstanced,
	PFNGLDRAWTRANSFORMFEEDBACKINSTANCEDPROC,
	void,
	( GLenum mode, GLuint id, GLsizei instancecount ),
	( mode, id, instancecount )
)
SIR_GL_PROC(
	drawTransformFeedbackStreamInstanced,
	glDrawTransformFeedbackStreamInstanced,
	PFNGLDRAWTRANSFORMFEEDBACKSTREAMINSTANCEDPROC,
	void,
	( GLenum mode, GLuint id, GLuint stream, GLsizei instancecount ),
	( mode, id, stream, instancecount )
)

SIR_GL_VERSION( 4, 3 )
SIR_GL_PROC(
	clearBufferData,
	glClearBufferData,
	PFNGLCLEARBUFFERDATAPROC,
	void,
	( GLenum target, GLenum internalformat, GLenum format, GLenum type, const void *data ),
	( target, internalformat, format, type, data )
)
SIR_GL_PROC(
	clearBufferSubData,
	glClearBufferSubData,
	PFNGLCLEARBUFFERSUBDATAPROC,
	void,
	( GLenum target, GLenum internalformat, GLintptr offset, GLsizeiptr size, GLenum format, GLenum type, const void *data ),
	( target, internalformat, offset, size, format, type, data )
)
SIR_GL_PROC(
	dispatchCompute,
	glDispatchCompute,
	PFNGLDISPATCHCOMPUTEPROC,
	void,
	( GLuint num_groups_x, GLuint num_groups_y, GLuint num_groups_z ),
	( num_groups_x, num_groups_y, num_groups_z )
)
SIR_GL_PROC( dispatchComputeIndirect, glDispatchComputeIndirect, PFNGLDISPATCHCOMPUTEINDIRECTPROC, void, ( GLintptr indirect ), ( indirect ) )
SIR_GL_PROC(
	copyImageSubData,
	glCopyImageSubData,
	PFNGLCOPYIMAGESUBDATAPROC,
	void,
	( GLuint srcName,
		GLenum srcTarget,
		GLint srcLevel,
		GLint srcX,
		GLint srcY,
		GLint srcZ,
		GLuint dstName,
		GLenum dstTarget,
		GLint dstLevel,
		GLint dstX,
		GLint dstY,
		GLint dstZ,
		GLsizei srcWidth,
		GLsizei srcHeight,
		GLsizei srcDepth ),
	( srcName, srcTarget, srcLevel, srcX, srcY, srcZ, dstName, dstTarget, dstLevel, dstX, dstY, dstZ, srcWidth, srcHeight, srcDepth )
)
SIR_GL_PROC(
	framebufferParameteri,
	glFramebufferParameteri,
	PFNGLFRAMEBUFFERPARAMETERIPROC,
	void,
	( GLenum target, GLenum pname, GLint param ),
	( target, pname, param )
)
SIR_GL_PROC(
	getFramebufferParameteriv,
	glGetFramebufferParameteriv,
	PFNGLGETFRAMEBUFFERPARAMETERIVPROC,
	void,
	( GLenum target, GLenum pname, GLint *params ),
	( target, pname, params )
)
SIR_GL_PROC(
	getInternalformati64v,
	glGetInternalformati64v,
	PFNGLGETINTERNALFORMATI64VPROC,
	void,
	( GLenum target, GLenum internalformat, GLenum pname, GLsizei count, GLint64 *params ),
	( target, internalformat, pname, count, params )
)
SIR_GL_PROC(
	invalidateTexSubImage,
	glInvalidateTexSubImage,
	PFNGLINVALIDATETEXSUBIMAGEPROC,
	void,
	( GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLsizei width, GLsizei height, GLsizei depth ),
	( texture, level, xoffset, yoffset, zoffset, width, height, depth )
)
SIR_GL_PROC( invalidateTexImage, glInvalidateTexImage, PFNGLINVALIDATETEXIMAGEPROC, void, ( GLuint texture, GLint level ), ( texture, level ) )
SIR_GL_PROC(
	invalidateBufferSubData,
	glInvalidateBufferSubData,
	PFNGLINVALIDATEBUFFERSUBDATAPROC,
	void,
	( GLuint buffer, GLintptr offset, GLsizeiptr length ),
	( buffer, offset, length )
)
SIR_GL_PROC( invalidateBufferData, glInvalidateBufferData, PFNGLINVALIDATEBUFFERDATAPROC, void, ( GLuint buffer ), ( buffer ) )
SIR_GL_PROC(
	invalidateFramebuffer,
	glInvalidateFramebuffer,
	PFNGLINVALIDATEFRAMEBUFFERPROC,
	void,
	( GLenum target, GLsizei numAttachments, const GLenum *attachments ),
	( target, numAttachments, attachments )
)
SIR_GL_PROC(
	invalidateSubFramebuffer,
	glInvalidateSubFramebuffer,
	PFNGLINVALIDATESUBFRAMEBUFFERPROC,
	void,
	( GLenum target, GLsizei numAttachments, const GLenum *attachments, GLint x, GLint y, GLsizei width, GLsizei height ),
	( target, numAttachments, attachments, x, y, width, height )
)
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
SIR_GL_PROC(
	getProgramInterfaceiv,
	glGetProgramInterfaceiv,
	PFNGLGETPROGRAMINTERFACEIVPROC,
	void,
	( GLuint program, GLenum programInterface, GLenum pname, GLint *params ),
	( program, programInterface, pname, params )
)
SIR_GL_PROC(
	getProgramResourceIndex,
	glGetProgramResourceIndex,
	PFNGLGETPROGRAMRESOURCEINDEXPROC,
	GLuint,
	( GLuint program, GLenum programInterface, const GLchar *name ),
	( program, programInterface, name )
)
SIR_GL_PROC(
	getProgramResourceName,
	glGetProgramResourceName,
	PFNGLGETPROGRAMRESOURCENAMEPROC,
	void,
	( GLuint program, GLenum programInterface, GLuint index, GLsizei bufSize, GLsizei *length, GLchar *name ),
	( program, programInterface, index, bufSize, length, name )
)
SIR_GL_PROC(
	getProgramResourceiv,
	glGetProgramResourceiv,
	PFNGLGETPROGRAMRESOURCEIVPROC,
	void,
	( GLuint program, GLenum programInterface, GLuint index, GLsizei propCount, const GLenum *props, GLsizei count, GLsizei *length, GLint *params ),
	( program, programInterface, index, propCount, props, count, length, params )
)
SIR_GL_PROC(
	getProgramResourceLocation,
	glGetProgramResourceLocation,
	PFNGLGETPROGRAMRESOURCELOCATIONPROC,
	GLint,
	( GLuint program, GLenum programInterface, const GLchar *name ),
	( program, programInterface, name )
)
SIR_GL_PROC(
	getProgramResourceLocationIndex,
	glGetProgramResourceLocationIndex,
	PFNGLGETPROGRAMRESOURCELOCATIONINDEXPROC,
	GLint,
	( GLuint program, GLenum programInterface, const GLchar *name ),
	( program, programInterface, name )
)
SIR_GL_PROC(
	shaderStorageBlockBinding,
	glShaderStorageBlockBinding,
	PFNGLSHADERSTORAGEBLOCKBINDINGPROC,
	void,
	( GLuint program, GLuint storageBlockIndex, GLuint storageBlockBinding ),
	( program, storageBlockIndex, storageBlockBinding )
)
SIR_GL_PROC(
	texBufferRange,
	glTexBufferRange,
	PFNGLTEXBUFFERRANGEPROC,
	void,
	( GLenum target, GLenum internalformat, GLuint buffer, GLintptr offset, GLsizeiptr size ),
	( target, internalformat, buffer, offset, size )
)
SIR_GL_PROC(
	texStorage2DMultisample,
	glTexStorage2DMultisample,
	PFNGLTEXSTORAGE2DMULTISAMPLEPROC,
	void,
	( GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLboolean fixedsamplelocations ),
	( target, samples, internalformat, width, height, fixedsamplelocations )
)
SIR_GL_PROC(
	texStorage3DMultisample,
	glTexStorage3DMultisample,
	PFNGLTEXSTORAGE3DMULTISAMPLEPROC,
	void,
	( GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth, GLboolean fixedsamplelocations ),
	( target, samples, internalformat, width, height, depth, fixedsamplelocations )
)
SIR_GL_PROC(
	textureView,
	glTextureView,
	PFNGLTEXTUREVIEWPROC,
	void,
	( GLuint texture, GLenum target, GLuint origtexture, GLenum internalformat, GLuint minlevel, GLuint numlevels, GLuint minlayer, GLuint numlayers ),
	( texture, target, origtexture, internalformat, minlevel, numlevels, minlayer, numlayers )
)
SIR_GL_PROC(
	bindVertexBuffer,
	glBindVertexBuffer,
	PFNGLBINDVERTEXBUFFERPROC,
	void,
	( GLuint bindingindex, GLuint buffer, GLintptr offset, GLsizei stride ),
	( bindingindex, buffer, offset, stride )
)
SIR_GL_PROC(
	vertexAttribFormat,
	glVertexAttribFormat,
	PFNGLVERTEXATTRIBFORMATPROC,
	void,
	( GLuint attribindex, GLint size, GLenum type, GLboolean normalized, GLuint relativeoffset ),
	( attribindex, size, type, normalized, relativeoffset )
)
SIR_GL_PROC(
	vertexAttribIFormat,
	glVertexAttribIFormat,
	PFNGLVERTEXATTRIBIFORMATPROC,
	void,
	( GLuint attribindex, GLint size, GLenum type, GLuint relativeoffset ),
	( attribindex, size, type, relativeoffset )
)
SIR_GL_PROC(
	vertexAttribLFormat,
	glVertexAttribLFormat,
	PFNGLVERTEXATTRIBLFORMATPROC,
	void,
	( GLuint attribindex, GLint size, GLenum type, GLuint relativeoffset ),
	( attribindex, size, type, relativeoffset )
)
SIR_GL_PROC(
	vertexAttribBinding,
	glVertexAttribBinding,
	PFNGLVERTEXATTRIBBINDINGPROC,
	void,
	( GLuint attribindex, GLuint bindingindex ),
	( attribindex, bindingindex )
)
SIR_GL_PROC(
	vertexBindingDivisor,
	glVertexBindingDivisor,
	PFNGLVERTEXBINDINGDIVISORPROC,
	void,
	( GLuint bindingindex, GLuint divisor ),
	( bindingindex, divisor )
)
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

SIR_GL_VERSION( 4, 4 )
SIR_GL_PROC(
	bufferStorage,
	glBufferStorage,
	PFNGLBUFFERSTORAGEPROC,
	void,
	( GLenum target, GLsizeiptr size, const void *data, GLbitfield flags ),
	( target, size, data, flags )
)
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

SIR_GL_VERSION( 4, 5 )
SIR_GL_PROC( clipControl, glClipControl, PFNGLCLIPCONTROLPROC, void, ( GLenum origin, GLenum depth ), ( origin, depth ) )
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
SIR_GL_PROC( memoryBarrierByRegion, glMemoryBarrierByRegion, PFNGLMEMORYBARRIERBYREGIONPROC, void, ( GLbitfield barriers ), ( barriers ) )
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
SIR_GL_PROC( getGraphicsResetStatus, glGetGraphicsResetStatus, PFNGLGETGRAPHICSRESETSTATUSPROC, GLenum, ( void ), () )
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
SIR_GL_PROC(
	getnUniformfv,
	glGetnUniformfv,
	PFNGLGETNUNIFORMFVPROC,
	void,
	( GLuint program, GLint location, GLsizei bufSize, GLfloat *params ),
	( program, location, bufSize, params )
)
SIR_GL_PROC(
	getnUniformiv,
	glGetnUniformiv,
	PFNGLGETNUNIFORMIVPROC,
	void,
	( GLuint program, GLint location, GLsizei bufSize, GLint *params ),
	( program, location, bufSize, params )
)
SIR_GL_PROC(
	getnUniformuiv,
	glGetnUniformuiv,
	PFNGLGETNUNIFORMUIVPROC,
	void,
	( GLuint program, GLint location, GLsizei bufSize, GLuint *params ),
	( program, location, bufSize, params )
)
SIR_GL_PROC(
	readnPixels,
	glReadnPixels,
	PFNGLREADNPIXELSPROC,
	void,
	( GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLsizei bufSize, void *data ),
	( x, y, width, height, format, type, bufSize, data )
)
SIR_GL_PROC( textureBarrier, glTextureBarrier, PFNGLTEXTUREBARRIERPROC, void, ( void ), () )

SIR_GL_VERSION( 4, 6 )
SIR_GL_PROC(
	specializeShader,
	glSpecializeShader,
	PFNGLSPECIALIZESHADERPROC,
	void,
	( GLuint shader, const GLchar *pEntryPoint, GLuint numSpecializationConstants, const GLuint *pConstantIndex, const GLuint *pConstantValue ),
	( shader, pEntryPoint, numSpecializationConstants, pConstantIndex, pConstantValue )
)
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
SIR_GL_PROC(
	polygonOffsetClamp,
	glPolygonOffsetClamp,
	PFNGLPOLYGONOFFSETCLAMPPROC,
	void,
	( GLfloat factor, GLfloat units, GLfloat clamp ),
	( factor, units, clamp )
)
