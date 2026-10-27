/*
 * gl_stubs.c -- GLES2 entry points Unity imports that vitaGL (lib/vitaGL) does not provide.
 * TODO(unity): implement for real (decompress + glTexSubImage2D, or extend vitaGL).
 */
#include <vitaGL.h>
#include "utils/logger.h"

void glCompressedTexSubImage2D_stub(GLenum target, GLint level, GLint xoffset, GLint yoffset,
                                    GLsizei width, GLsizei height, GLenum format,
                                    GLsizei imageSize, const void *data) {
    static int once;
    if (!once) { once = 1; l_warn("UNIMPLEMENTED glCompressedTexSubImage2D (fmt 0x%x %dx%d)", format, width, height); }
}
