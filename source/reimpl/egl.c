/*
 * Copyright (C) 2022-2024 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include "reimpl/egl.h"

#include "utils/glutil.h"
#include "utils/logger.h"
#include "config.h"

#include <string.h>
#include <stdlib.h>

EGLBoolean eglInitialize(EGLDisplay dpy, EGLint *major, EGLint *minor) {
    l_debug("eglInitialize(0x%x)", (int)dpy);

    gl_init();   /* TODO(unity): vitaGL pool sizes / multisample / shader compiler setup */

    if (major) *major = 2;
    if (minor) *minor = 2;

    return EGL_TRUE;
}

EGLBoolean eglQueryContext(EGLDisplay dpy, EGLContext ctx, EGLint attribute,
                           EGLint *value) {
    EGLBoolean ret = EGL_TRUE;
    switch (attribute) {
        case EGL_CONFIG_ID:
            *value = 0;
            break;
        case EGL_CONTEXT_CLIENT_TYPE:
            *value = EGL_OPENGL_ES_API;
            break;
        case EGL_CONTEXT_CLIENT_VERSION:
            *value = 2;
            break;
        case EGL_RENDER_BUFFER:
            *value = EGL_BACK_BUFFER;
            break;
        default:
            l_error("eglQueryContext / EGL_BAD_ATTRIBUTE: 0x%x", attribute);
            ret = EGL_FALSE;
            break;
    }

    return ret;
}


EGLBoolean eglQuerySurface(EGLDisplay dpy, EGLSurface eglSurface,
                           EGLint attribute, EGLint *value) {
    EGLBoolean ret = EGL_TRUE;
    switch (attribute) {
        case EGL_CONFIG_ID:
            *value = 0;
            break;
        case EGL_WIDTH:
            *value = DQV_SCREEN_W;
            break;
        case EGL_HEIGHT:
            *value = DQV_SCREEN_H;
            break;
        case EGL_TEXTURE_FORMAT:
            *value = EGL_TEXTURE_RGBA;
            break;
        case EGL_TEXTURE_TARGET:
            *value = EGL_TEXTURE_2D;
            break;
        case EGL_SWAP_BEHAVIOR:
            *value = EGL_BUFFER_PRESERVED;
            break;
        case EGL_LARGEST_PBUFFER:
        case EGL_MIPMAP_TEXTURE:
            *value = EGL_FALSE;
            break;
        case EGL_MIPMAP_LEVEL:
            *value = 0;
            break;
        case EGL_MULTISAMPLE_RESOLVE:
            // ignored when creating the surface, return default
            *value = EGL_MULTISAMPLE_RESOLVE_DEFAULT;
            break;
        case EGL_HORIZONTAL_RESOLUTION:
        case EGL_VERTICAL_RESOLUTION:
            *value = 220 * EGL_DISPLAY_SCALING; // VITA DPI is 220
            break;
        case EGL_PIXEL_ASPECT_RATIO:
            // Please don't ask why * EGL_DISPLAY_SCALING, the document says it
            *value = EGL_DISPLAY_SCALING; /* square pixels */
            break;
        case EGL_RENDER_BUFFER:
            *value = EGL_BACK_BUFFER;
            break;
        case EGL_VG_COLORSPACE:
            // ignored when creating the surface, return default
            *value = EGL_VG_COLORSPACE_sRGB;
            break;
        case EGL_VG_ALPHA_FORMAT:
            // ignored when creating the surface, return default
            *value = EGL_VG_ALPHA_FORMAT_NONPRE;
            break;
        case EGL_TIMESTAMPS_ANDROID:
            *value = EGL_FALSE;
            break;
        default:
            l_error("eglQuerySurface / EGL_BAD_ATTRIBUTE: 0x%x", attribute);
            ret = EGL_FALSE;
            break;
    }

    return ret;
}


EGLBoolean eglGetConfigAttrib(EGLDisplay display, EGLConfig config,
                              EGLint attribute, EGLint * value) {
    switch (attribute) {
        case EGL_ALPHA_SIZE: {
            *value = 8;
            break;
        }
        case EGL_ALPHA_MASK_SIZE: {
            *value = 8;
            break;
        }
        case EGL_BIND_TO_TEXTURE_RGB: {
            *value = EGL_TRUE;
            break;
        }
        case EGL_BIND_TO_TEXTURE_RGBA: {
            *value = EGL_TRUE;
            break;
        }
        case EGL_BLUE_SIZE: {
            *value = 8;
            break;
        }
        case EGL_BUFFER_SIZE: {
            *value = 32;
            break;
        }
        case EGL_COLOR_BUFFER_TYPE: {
            *value = EGL_RGB_BUFFER;
            break;
        }
        case EGL_CONFIG_CAVEAT: {
            *value = EGL_NONE;
            break;
        }
        case EGL_CONFIG_ID: {
            *value = 0;
            break;
        }
        case EGL_CONFORMANT: {
            *value = 0;
            break;
        }
        case EGL_DEPTH_SIZE: {
            *value = 24;
            break;
        }
        case EGL_GREEN_SIZE: {
            *value = 8;
            break;
        }
        case EGL_LEVEL: {
            *value = 0;
            break;
        }
        case EGL_LUMINANCE_SIZE: {
            *value = 0;
            break;
        }
        case EGL_MAX_PBUFFER_WIDTH: {
            *value = 0;
            break;
        }
        case EGL_MAX_PBUFFER_HEIGHT: {
            *value = 0;
            break;
        }
        case EGL_MAX_PBUFFER_PIXELS: {
            *value = 0;
            break;
        }
        case EGL_MAX_SWAP_INTERVAL: {
            *value = 0;
            break;
        }
        case EGL_MIN_SWAP_INTERVAL: {
            *value = 0;
            break;
        }
        case EGL_NATIVE_RENDERABLE: {
            *value = 0;
            break;
        }
        case EGL_NATIVE_VISUAL_ID: {
            *value = 0;
            break;
        }
        case EGL_NATIVE_VISUAL_TYPE: {
            *value = 0;
            break;
        }
        case EGL_RED_SIZE: {
            *value = 8;
            break;
        }
        case EGL_RENDERABLE_TYPE: {
            *value = EGL_OPENGL_ES_BIT | EGL_OPENGL_ES2_BIT | EGL_OPENGL_BIT;
            break;
        }
        case EGL_SAMPLE_BUFFERS: {
            *value = 0;
            break;
        }
        case EGL_SAMPLES: {
            *value = 0;
            break;
        }
        case EGL_STENCIL_SIZE: {
            *value = 8;
            break;
        }
        case EGL_SURFACE_TYPE: {
            *value = 0 | EGL_WINDOW_BIT;
            break;
        }
        case EGL_TRANSPARENT_TYPE: {
            *value = 0;
            break;
        }
        case EGL_TRANSPARENT_RED_VALUE: {
            *value = 0;
            break;
        }
        case EGL_TRANSPARENT_GREEN_VALUE: {
            *value = 0;
            break;
        }
        case EGL_TRANSPARENT_BLUE_VALUE: {
            *value = 0;
            break;
        }
        default:
            l_error("eglGetConfigAttrib / EGL_BAD_ATTRIBUTE: 0x%x", attribute);
            return EGL_FALSE;
    }
    return EGL_TRUE;
}

EGLBoolean eglChooseConfig(EGLDisplay dpy, const EGLint *attrib_list,
                           EGLConfig *configs, EGLint config_size,
                           EGLint *num_config) {
    if (!num_config) {
        return EGL_BAD_PARAMETER;
    }

    if (!configs) {
        *num_config = 1;
        return EGL_TRUE;
    }

    *configs = strdup("conf");
    *num_config = 1;

    return EGL_TRUE;
}

EGLContext eglCreateContext(EGLDisplay dpy, EGLConfig config,
                            EGLContext share_context,
                            const EGLint *attrib_list) {
    /* Unity 4.7 first asks for an ES 3.0 context (EGL_CONTEXT_CLIENT_VERSION 3) and then emits
     * "#version 300 es" shaders, which vitaGL's GLSL front end cannot take. Refuse it: Unity falls
     * back to ES 2.0 (it retries with version 2). */
    int ver = 1;
    for (const EGLint *a = attrib_list; a && *a != EGL_NONE; a += 2)
        if (a[0] == EGL_CONTEXT_CLIENT_VERSION) ver = a[1];
    l_debug("eglCreateContext(client version %d)", ver);
    if (ver >= 3) return EGL_NO_CONTEXT;
    // Just something that is a valid pointer which can be freed later
    return strdup("ctx");
}

EGLSurface eglCreateWindowSurface(EGLDisplay dpy, EGLConfig config,
                                  void * win, const EGLint *attrib_list) {
    // Just something that is a valid pointer which can be freed later
    return strdup("surface");
}

EGLBoolean eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read,
                          EGLContext ctx) {
    return EGL_TRUE;
}

EGLBoolean eglDestroyContext (EGLDisplay dpy, EGLContext ctx) {
    if (ctx) free(ctx);
    return EGL_TRUE;
}

EGLBoolean eglDestroySurface (EGLDisplay dpy, EGLSurface surface) {
    if (surface) free(surface);
    return EGL_TRUE;
}

EGLBoolean eglTerminate(EGLDisplay dpy) {
    return EGL_TRUE;
}

EGLContext eglGetCurrentContext (void) {
    return strdup("ctx");
}

char const * eglQueryString(EGLDisplay display, EGLint name) {
    switch (name) {
    case EGL_CLIENT_APIS:
        return "OpenGL OpenGL_ES";
    case EGL_VENDOR:
        return "Rinnegatamante";
    case EGL_VERSION:
        return "2.2 VitaGL";
    case EGL_EXTENSIONS:
        return "EGL_KHR_image "
               "EGL_KHR_image_base "
               "EGL_KHR_image_pixmap "
               "EGL_KHR_gl_texture_2D_image "
               "EGL_KHR_gl_texture_cubemap_image "
               "EGL_KHR_gl_renderbuffer_image "
               "EGL_KHR_fence_sync "
               "EGL_NV_system_time "
               "EGL_ANDROID_image_native_buffer ";
    default:
        return NULL;
    }
}

EGLBoolean eglGetConfigs(EGLDisplay display, EGLConfig * configs,
                         EGLint config_size, EGLint * num_config) {
    if (!num_config) {
        l_error("eglGetConfigs / EGL_BAD_PARAMETER");
        return EGL_FALSE;
    }

    if (configs && config_size > 0) {
        *configs = strdup("conf");
    }

    *num_config = 1;

    return EGL_TRUE;
}

EGLDisplay eglGetDisplay(NativeDisplayType native_display) {
    // Any non-NULL value works as an EGLDisplay for the game
    return (EGLDisplay)0x1;
}

EGLint eglGetError(void) {
    return EGL_SUCCESS;
}

EGLBoolean eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    vglSwapBuffers(GL_FALSE);
    return EGL_TRUE;
}

EGLBoolean eglBindAPI(EGLenum api) {
    return EGL_TRUE;
}

/* Unity asks eglGetProcAddress for extension entry points (glDiscardFramebufferEXT, VAO, ...).
 * Answer from our dynlib table; unknown -> NULL (the engine then treats the extension as missing). */
extern uintptr_t dynlib_lookup(const char *symbol);

void *eglGetProcAddress(const char *procname) {
    uintptr_t a = dynlib_lookup(procname);
    l_debug("eglGetProcAddress(%s): %p", procname, (void *)a);
    return (void *)a;
}

/* ------------------------------------------------------------------------------------------ */
/* Centred DQV_SCREEN_W x DQV_SCREEN_H rectangle inside the 960x544 display                    */
/*                                                                                             */
/* The window the game sees (eglQuerySurface, ANativeWindow, nativeResize) is 306x544, but vitaGL's  */
/* default framebuffer is the whole 960x544 screen. While the default framebuffer (FBO 0) is   */
/* bound we shift glViewport/glScissor by the rectangle's origin; render-to-texture FBOs are   */
/* untouched. Everything outside the rectangle keeps the black the display was cleared to.     */
/* glReadPixels/glCopyTex* on the default framebuffer are NOT shifted (TODO(runtime) if used). */
/* ------------------------------------------------------------------------------------------ */
static GLuint g_bound_fbo;

void glBindFramebuffer_soloader(GLenum target, GLuint fbo) {
    g_bound_fbo = fbo;
    glBindFramebuffer(target, fbo);
}

void glViewport_soloader(GLint x, GLint y, GLsizei w, GLsizei h) {
    if (g_bound_fbo == 0) { x += DQV_SCREEN_X0; y += DQV_SCREEN_Y0; }
    glViewport(x, y, w, h);
}

void glScissor_soloader(GLint x, GLint y, GLsizei w, GLsizei h) {
    if (g_bound_fbo == 0) { x += DQV_SCREEN_X0; y += DQV_SCREEN_Y0; }
    glScissor(x, y, w, h);
}

/* ------------------------------------------------------------------------------------------ */
/* glGetString: hide extensions Unity would use and vitaGL cannot honour                       */
/*                                                                                             */
/* vitaGL advertises GL_(OES|ARB)_get_program_binary but glGetProgramiv(GL_PROGRAM_BINARY_LENGTH_OES) */
/* leaves its output untouched, so Unity (UnityShaderCache/<hash> save path) allocates an   */
/* uninitialised, random 3.x GB buffer ("Could not allocate memory ... MemoryLabel: Shader"). */
/* ------------------------------------------------------------------------------------------ */
const GLubyte *glGetString_soloader(GLenum name) {
    static char ext[4096];
    const GLubyte *orig = glGetString(name);
    if (name != GL_EXTENSIONS || !orig) return orig;
    if (ext[0]) return (const GLubyte *)ext;
    size_t o = 0;
    const char *p = (const char *)orig;
    while (*p) {
        const char *e = strchr(p, ' ');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        char tok[128];
        if (l && l < sizeof(tok)) {
            memcpy(tok, p, l); tok[l] = 0;
            if (!strstr(tok, "program_binary") && o + l + 2 < sizeof(ext)) {
                memcpy(ext + o, tok, l); o += l; ext[o++] = ' ';
            }
        }
        p += l;
        while (*p == ' ') p++;
    }
    ext[o] = 0;
    return (const GLubyte *)ext;
}

/* ------------------------------------------------------------------------------------------ */
/* glGet* tracing: vitaGL leaves `params` untouched for pnames it does not know (and only sets a */
/* GL error); the caller then uses stack garbage. Pre-set the first output to 0 and log.         */
/* ------------------------------------------------------------------------------------------ */
void glGetIntegerv_soloader(GLenum pname, GLint *params) {
    if (params) *params = 0;
    glGetIntegerv(pname, params);
    l_debug("glGetIntegerv(0x%x) -> %d", pname, params ? *params : 0);
}
void glGetShaderiv_soloader(GLuint shader, GLenum pname, GLint *params) {
    if (params) *params = 0;
    glGetShaderiv(shader, pname, params);
    l_debug("glGetShaderiv(%u, 0x%x) -> %d", shader, pname, params ? *params : 0);
}
void glGetProgramiv_soloader(GLuint prog, GLenum pname, GLint *params) {
    if (params) *params = 0;
    glGetProgramiv(prog, pname, params);
    l_debug("glGetProgramiv(%u, 0x%x) -> %d", prog, pname, params ? *params : 0);
}
void glLinkProgram_soloader(GLuint prog) {
    l_debug("glLinkProgram(%u)", prog);
    glLinkProgram(prog);
}

void glGetActiveUniform_soloader(GLuint prog, GLuint index, GLsizei bufSize, GLsizei *length, GLint *size, GLenum *type, GLchar *name) {
    GLsizei l0 = -1; GLint s0 = -1; GLenum t0 = 0;
    if (!length) length = &l0;
    glGetActiveUniform(prog, index, bufSize, length, size ? size : &s0, type ? type : &t0, name);
    l_debug("glGetActiveUniform(%u, %u, buf=%d) -> len=%d size=%d type=0x%x name=%s", prog, index, bufSize,
            (int)*length, size ? (int)*size : -1, type ? (unsigned)*type : 0, name);
}
void glGetActiveAttrib_soloader(GLuint prog, GLuint index, GLsizei bufSize, GLsizei *length, GLint *size, GLenum *type, GLchar *name) {
    GLsizei l0 = -1; GLint s0 = -1; GLenum t0 = 0;
    if (!length) length = &l0;
    glGetActiveAttrib(prog, index, bufSize, length, size ? size : &s0, type ? type : &t0, name);
    l_debug("glGetActiveAttrib(%u, %u, buf=%d) -> len=%d size=%d type=0x%x name=%s", prog, index, bufSize,
            (int)*length, size ? (int)*size : -1, type ? (unsigned)*type : 0, name);
}
