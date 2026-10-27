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
#include <stdint.h>
#include <stdio.h>
#include <psp2/kernel/clib.h>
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

static GLuint g_bound_fbo;
/* per-frame GL statistics (reset at every swap) */
static unsigned g_n_draw, g_n_clear, g_n_vert, g_frame;
static int g_trace_cur, g_trace_done;   /* trace the 2 frames after the first frame with >= 20 draws */

EGLBoolean eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    if (g_frame < 10 || g_frame % 300 == 0)
        l_debug("eglSwapBuffers: frame %u: %u draws (%u indices/verts), %u clears, fbo %u", g_frame, g_n_draw, g_n_vert, g_n_clear, g_bound_fbo);
#ifdef DQV_TRACE_GL
    if (g_trace_cur) { if (++g_trace_cur > 3) { g_trace_cur = 0; g_trace_done = 1; } }
    else if (!g_trace_done && g_n_draw >= 20) g_trace_cur = 1;
#endif
    g_n_draw = g_n_clear = g_n_vert = 0;
    g_frame++;
    vglSwapBuffers(GL_FALSE);
#ifdef DQV_SHOTS
    /* Vita3K saves the displayed frame when the guest prints this (see vita3k-test skill) */
    static const unsigned shot_frames[] = { 40, 100, 140, 200, 300, 450, 600, 900, 1200, 1800, 2400, 3000 };
    for (unsigned i = 0; i < sizeof(shot_frames) / sizeof(shot_frames[0]); i++)
        if (g_frame == shot_frames[i]) { char b[64]; snprintf(b, sizeof(b), "VITA3K_SCREENSHOT dqv_f%05u\n", g_frame); sceClibPrintf("%s", b); }
#endif
    return EGL_TRUE;
}

static GLuint g_cur_prog;
static GLuint g_array_buf;   /* current GL_ARRAY_BUFFER (glBindBuffer wrapper) */
static void apply_attribs(void);
#ifdef DQV_TRACE_GL
void dqv_dump_bound_buffer(void);
#else
#define dqv_dump_bound_buffer() ((void)0)
#endif
#ifdef DQV_TRACE_GL
#define TRACE_FRAME() (g_trace_cur || (g_frame >= 100 && g_frame < 102))
#define TRACE_TEX()   (g_frame < 3000)
#else
#define TRACE_FRAME() 0
#define TRACE_TEX()   0
#endif
void glDrawElements_soloader(GLenum mode, GLsizei count, GLenum type, const void *idx) {
    g_n_draw++; g_n_vert += count;
    apply_attribs();
    if (TRACE_FRAME()) { l_debug("  drawElements(mode=0x%x count=%d type=0x%x idx=%p) prog=%u fbo=%u", mode, count, type, idx, g_cur_prog, g_bound_fbo); dqv_dump_bound_buffer(); }
    glDrawElements(mode, count, type, idx);
}
void glDrawArrays_soloader(GLenum mode, GLint first, GLsizei count) {
    g_n_draw++; g_n_vert += count;
    apply_attribs();
    if (TRACE_FRAME()) l_debug("  drawArrays(mode=0x%x first=%d count=%d) prog=%u fbo=%u", mode, first, count, g_cur_prog, g_bound_fbo);
    glDrawArrays(mode, first, count);
}
void glClear_soloader(GLbitfield mask) {
    g_n_clear++;
#ifdef DQV_DEBUG_CLEAR
    if (g_bound_fbo == 0 && (mask & GL_COLOR_BUFFER_BIT)) glClearColor(0.8f, 0.0f, 0.8f, 1.0f);   /* debug: magenta back buffer */
#endif
    glClear(mask);
}

EGLBoolean eglBindAPI(EGLenum api) {
    return EGL_TRUE;
}

/* Unity asks eglGetProcAddress for ~14 optional entry points (EXT/NV/KHR/QCOM/OES). NULL for all of them:
 * the engine then treats the extension as missing (and the "procs differ" ES3 sanity test stays negative). */
void *eglGetProcAddress(const char *procname) {
    l_debug("eglGetProcAddress(%s): NULL", procname);
    return NULL;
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
static GLint  g_scissor[4];
static int    g_scissor_on;

/* On the back buffer keep a scissor == the game rectangle at all times so nothing leaks into the bars
 * (vitaGL's viewport does not clip). */
static void apply_scissor_default(void) {
    GLint x = g_scissor_on ? g_scissor[0] : 0, y = g_scissor_on ? g_scissor[1] : 0;
    GLint w = g_scissor_on ? g_scissor[2] : DQV_SCREEN_W, h = g_scissor_on ? g_scissor[3] : DQV_SCREEN_H;
    glScissor(x + DQV_SCREEN_X0, y + DQV_SCREEN_Y0, w, h);
    glEnable(GL_SCISSOR_TEST);
}

void glBindFramebuffer_soloader(GLenum target, GLuint fbo) {
    glBindFramebuffer(target, fbo);
    g_bound_fbo = fbo;
    if (fbo) {
        if (!g_scissor_on) glDisable(GL_SCISSOR_TEST);
        else { glScissor(g_scissor[0], g_scissor[1], g_scissor[2], g_scissor[3]); glEnable(GL_SCISSOR_TEST); }
    } else apply_scissor_default();
}

void glViewport_soloader(GLint x, GLint y, GLsizei w, GLsizei h) {
    if (g_bound_fbo == 0) { x += DQV_SCREEN_X0; y += DQV_SCREEN_Y0; }
    glViewport(x, y, w, h);
}

void glScissor_soloader(GLint x, GLint y, GLsizei w, GLsizei h) {
    g_scissor[0] = x; g_scissor[1] = y; g_scissor[2] = w; g_scissor[3] = h;
    if (g_bound_fbo == 0) apply_scissor_default(); else glScissor(x, y, w, h);
}

#if defined(DQV_DBG_CULLOFF)
#define DBG_SKIP_ENABLE(cap) ((cap) == GL_CULL_FACE)
#elif defined(DQV_DBG_DEPTHOFF)
#define DBG_SKIP_ENABLE(cap) ((cap) == GL_DEPTH_TEST)
#else
#define DBG_SKIP_ENABLE(cap) 0
#endif
void glEnable_soloader(GLenum cap) {
    if (DBG_SKIP_ENABLE(cap)) return;
    if (TRACE_FRAME()) l_debug("  glEnable(0x%x)", cap);
    if (cap == GL_SCISSOR_TEST) { g_scissor_on = 1; if (g_bound_fbo == 0) apply_scissor_default(); else glEnable(cap); return; }
    glEnable(cap);
}
void glDisable_soloader(GLenum cap) {
    if (TRACE_FRAME()) l_debug("  glDisable(0x%x)", cap);
    if (cap == GL_SCISSOR_TEST) { g_scissor_on = 0; if (g_bound_fbo == 0) apply_scissor_default(); else glDisable(cap); return; }
    glDisable(cap);
}
void glReadPixels_soloader(GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type, void *px) {
    if (g_bound_fbo == 0) { x += DQV_SCREEN_X0; y += DQV_SCREEN_Y0; }
    glReadPixels(x, y, w, h, fmt, type, px);
}
/* vitaGL latches errors for pnames it does not know; do not leak them into Unity's probes */
GLenum glGetError_soloader(void) {
    GLenum e = glGetError();
#ifdef DQV_TRACE_GL
    if (e != GL_NO_ERROR) l_debug("glGetError -> 0x%x (swallowed, caller %p)", e, __builtin_return_address(0));
#endif
    return GL_NO_ERROR;
}

/* Curated ES2 list (runtime report C.2): what vitaGL really implements and what the game's data needs
 * (ETC1 sky textures, BGRA textures, 16/24 bit depth). Absent on purpose: program_binary, debug_marker, mapbuffer,
 * VAO, queries, desktop ARB/EXT names. */
static const char dqv_extensions[] =
    "GL_OES_compressed_ETC1_RGB8_texture GL_OES_depth24 GL_OES_packed_depth_stencil GL_OES_rgb8_rgba8 "
    "GL_OES_texture_npot GL_EXT_texture_format_BGRA8888 GL_OES_element_index_uint";

const GLubyte *glGetString_soloader(GLenum name) {
    switch (name) {
    case GL_EXTENSIONS:               return (const GLubyte *)dqv_extensions;
    case GL_VERSION:                  return (const GLubyte *)"OpenGL ES 2.0 VitaGL";
    case GL_SHADING_LANGUAGE_VERSION: return (const GLubyte *)"OpenGL ES GLSL ES 1.00";
    default:                          return glGetString(name);   /* renderer "SGX543MP4+": POWERVR/SGX => dq5core deviceInfo|=1 */
    }
}

/* ------------------------------------------------------------------------------------------ */
/* glGet* tracing: vitaGL leaves `params` untouched for pnames it does not know (and only sets a */
/* GL error); the caller then uses stack garbage. Pre-set the first output to 0 and log.         */
/* ------------------------------------------------------------------------------------------ */
void glGetIntegerv_soloader(GLenum pname, GLint *params) {
    if (params) *params = 0;
    glGetIntegerv(pname, params);
    if (g_bound_fbo == 0 && pname == GL_VIEWPORT && params) { params[0] -= DQV_SCREEN_X0; params[1] -= DQV_SCREEN_Y0; }
    if (pname == GL_FRAMEBUFFER_BINDING && params) *params = g_bound_fbo;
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
/* ------------------------------------------------------------------------------------------ */
/* Vertex attribute compaction                                                                   */
/*                                                                                               */
/* Unity binds fixed attribute indices (0 vertex, 1 colour, 2 normal, 3 uv0, 4 uv1 ...) and enables */
/* only the ones a shader uses, e.g. {0, 3}. With such gaps vitaGL's "unaligned attributes" draw    */
/* path delivers zeros for the later attributes (logo/terrain UV = 0 -> black, flat shading).      */
/* Remap per program: the k-th used attribute (ascending Unity index) becomes vitaGL index k; the  */
/* vertex array state is kept here and applied to vitaGL lazily at draw time.                       */
/* ------------------------------------------------------------------------------------------ */
#define MAX_PROGS 1024
#define MAX_ATTRS 16
typedef struct { uint8_t n; uint8_t idx[MAX_ATTRS]; char name[MAX_ATTRS][40]; } prog_attrs;
static prog_attrs g_pattrs[MAX_PROGS];

typedef struct { GLint size; GLenum type; GLboolean norm; GLsizei stride; const void *ptr; GLuint buf; } attr_state;
static attr_state g_astate[MAX_ATTRS];
static uint32_t g_aenabled;          /* Unity-side enable bits */
static int g_adirty = 1;
static GLuint g_applied_prog;
static uint32_t g_applied_bits;      /* vitaGL-side enable bits we set (by vitaGL index) */

void glBindAttribLocation_soloader(GLuint prog, GLuint idx, const GLchar *name) {
    if (prog < MAX_PROGS && idx < MAX_ATTRS) {
        prog_attrs *pa = &g_pattrs[prog];
        if (pa->n < MAX_ATTRS) {
            int i = pa->n++;
            pa->idx[i] = idx;
            strncpy(pa->name[i], name, sizeof(pa->name[i]) - 1);
            pa->name[i][sizeof(pa->name[i]) - 1] = 0;
        }
    }
}

void glLinkProgram_soloader(GLuint prog) {
    if (prog < MAX_PROGS) {
        prog_attrs *pa = &g_pattrs[prog];
        /* rank of each bound attribute among the program's bound indices */
        for (int i = 0; i < pa->n; i++) {
            int rank = 0;
            for (int j = 0; j < pa->n; j++) if (pa->idx[j] < pa->idx[i]) rank++;
            l_debug("glBindAttribLocation(%u, %u -> %d, %s)", prog, pa->idx[i], rank, pa->name[i]);
            glBindAttribLocation(prog, rank, pa->name[i]);
        }
    }
    l_debug("glLinkProgram(%u)", prog);
    glLinkProgram(prog);
    g_adirty = 1;
}

void glVertexAttribPointer_soloader(GLuint idx, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void *ptr) {
#ifdef DQV_TRACE_GL
    static unsigned n;
    if (n++ < 60) l_debug("vertexAttribPointer(%u size=%d type=0x%x norm=%d stride=%d ptr=%p)", idx, size, type, norm, stride, ptr);
#endif
    if (idx >= MAX_ATTRS) return;
    g_astate[idx] = (attr_state){ size, type, norm, stride, ptr, g_array_buf };
    g_adirty = 1;
}
void glEnableVertexAttribArray_soloader(GLuint i)  { if (i < MAX_ATTRS) { g_aenabled |=  (1u << i); g_adirty = 1; } }
void glDisableVertexAttribArray_soloader(GLuint i) { if (i < MAX_ATTRS) { g_aenabled &= ~(1u << i); g_adirty = 1; } }

/* push the Unity vertex array state to vitaGL using the compacted indices of the current program */
static void apply_attribs(void) {
    if (!g_adirty && g_applied_prog == g_cur_prog) return;
    GLuint saved = g_array_buf;
    prog_attrs *pa = g_cur_prog < MAX_PROGS ? &g_pattrs[g_cur_prog] : NULL;
    uint32_t want = 0;
    if (pa) {
        for (int k = 0; k < pa->n; k++) {
            /* k-th smallest Unity index */
            int best = -1;
            for (int i = 0; i < pa->n; i++) {
                int rank = 0;
                for (int j = 0; j < pa->n; j++) if (pa->idx[j] < pa->idx[i]) rank++;
                if (rank == k) { best = pa->idx[i]; break; }
            }
            if (best < 0) continue;
            if (g_aenabled & (1u << best)) {
                const attr_state *a = &g_astate[best];
                glBindBuffer(GL_ARRAY_BUFFER, a->buf);
                glVertexAttribPointer(k, a->size, a->type, a->norm, a->stride, a->ptr);
                glEnableVertexAttribArray(k);
                want |= 1u << k;
            }
        }
    }
    for (int k = 0; k < MAX_ATTRS; k++)
        if ((g_applied_bits & (1u << k)) && !(want & (1u << k))) glDisableVertexAttribArray(k);
    g_applied_bits = want;
    glBindBuffer(GL_ARRAY_BUFFER, saved);
    g_adirty = 0;
    g_applied_prog = g_cur_prog;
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

/* vitaGL's glGetUniformLocation returns the address of its internal uniform record (a 0x7xxxxxxx "int").
 * Unity treats locations as small indices (sizes tables from them: "Could not allocate memory ... Shader" with a
 * 2-3 GB request). Hand out small ids and translate back in the glUniform* wrappers. */
#define ULOC_MAX 8192
static GLint g_uloc[ULOC_MAX];
static int g_uloc_n;

GLint glGetUniformLocation_soloader(GLuint prog, const GLchar *name) {
    GLint r = glGetUniformLocation(prog, name);
    GLint id = r;
    if (r != -1) {
        int i;
        for (i = 0; i < g_uloc_n; i++) if (g_uloc[i] == r) break;
        if (i == g_uloc_n) {
            if (g_uloc_n >= ULOC_MAX) { l_error("uniform location table full"); return -1; }
            g_uloc[g_uloc_n++] = r;
        }
        id = i + 1;
    }
    l_debug("glGetUniformLocation(%u, %s) -> %d (vitaGL %d)", prog, name, id, r);
    return id;
}
static inline GLint uloc(GLint id) { return (id >= 1 && id <= g_uloc_n) ? g_uloc[id - 1] : -1; }

void glUniform1fv_soloader(GLint l, GLsizei n, const GLfloat *v) { glUniform1fv(uloc(l), n, v); }
void glUniform1i_soloader(GLint l, GLint v) {
    if (TRACE_TEX()) l_debug("uniform1i(%d [vg %d]) = %d  prog=%u", l, uloc(l), v, g_cur_prog);
    glUniform1i(uloc(l), v);
}
void glUniform1iv_soloader(GLint l, GLsizei n, const GLint *v) { glUniform1iv(uloc(l), n, v); }
void glUniform2fv_soloader(GLint l, GLsizei n, const GLfloat *v) { glUniform2fv(uloc(l), n, v); }
void glUniform2iv_soloader(GLint l, GLsizei n, const GLint *v) { glUniform2iv(uloc(l), n, v); }
void glUniform3fv_soloader(GLint l, GLsizei n, const GLfloat *v) { glUniform3fv(uloc(l), n, v); }
void glUniform3iv_soloader(GLint l, GLsizei n, const GLint *v) { glUniform3iv(uloc(l), n, v); }
void glUniform4fv_soloader(GLint l, GLsizei n, const GLfloat *v) {
    if (TRACE_TEX() && g_frame < 120) l_debug("uniform4fv(%d [vg %d], n=%d) prog=%u = %f %f %f %f", l, uloc(l), n, g_cur_prog, v[0], v[1], v[2], v[3]);
    glUniform4fv(uloc(l), n, v);
}
void glUniform4iv_soloader(GLint l, GLsizei n, const GLint *v) { glUniform4iv(uloc(l), n, v); }
void glUniformMatrix3fv_soloader(GLint l, GLsizei n, GLboolean t, const GLfloat *v) { glUniformMatrix3fv(uloc(l), n, t, v); }
void glUniformMatrix4fv_soloader(GLint l, GLsizei n, GLboolean t, const GLfloat *v) {
    if (TRACE_FRAME()) l_debug("  uniformMatrix4fv(%d, n=%d, T=%d) = [%f %f %f %f | %f %f %f %f | ...]", l, n, t, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
    glUniformMatrix4fv(uloc(l), n, t, v);
}
GLint glGetAttribLocation_soloader(GLuint prog, const GLchar *name) {
    GLint r = glGetAttribLocation(prog, name);
    l_debug("glGetAttribLocation(%u, %s) -> %d", prog, name, r);
    return r;
}
void glUseProgram_soloader(GLuint prog) {
    g_cur_prog = prog;
    glUseProgram(prog);
}

/* texture traces (first frames only) */
static GLuint g_tex2d;
void glBindTexture_soloader(GLenum target, GLuint tex) {
    if (target == GL_TEXTURE_2D) g_tex2d = tex;
    if (TRACE_FRAME()) l_debug("  bindTexture(0x%x, %u)", target, tex);
    glBindTexture(target, tex);
}
/* optional (-DDQV_RGB_EXPAND): expand GL_RGB / GL_UNSIGNED_BYTE (24 bit) uploads to RGBA8888. Not needed: the earlier
 * "black logo" was the vertex attribute gap bug (see glBindAttribLocation_soloader). */
static uint8_t *rgb8_to_rgba8(const uint8_t *src, int w, int h) {
    uint8_t *dst = malloc((size_t)w * h * 4);
    if (!dst) return NULL;
    for (size_t i = 0, n = (size_t)w * h; i < n; i++) {
        dst[i * 4 + 0] = src[i * 3 + 0]; dst[i * 4 + 1] = src[i * 3 + 1]; dst[i * 4 + 2] = src[i * 3 + 2]; dst[i * 4 + 3] = 255;
    }
    return dst;
}

void glTexImage2D_soloader(GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum fmt, GLenum type, const void *px) {
    if (TRACE_TEX()) l_debug("texImage2D(tex %u lvl %d ifmt=0x%x %dx%d fmt=0x%x type=0x%x data=%p)", g_tex2d, level, ifmt, w, h, fmt, type, px);
#ifdef DQV_RGB_EXPAND
    if (fmt == GL_RGB && type == GL_UNSIGNED_BYTE && px && w > 0 && h > 0) {
        uint8_t *t = rgb8_to_rgba8(px, w, h);
        if (t) { glTexImage2D(target, level, GL_RGBA, w, h, border, GL_RGBA, GL_UNSIGNED_BYTE, t); free(t); return; }
    }
#endif
    glTexImage2D(target, level, ifmt, w, h, border, fmt, type, px);
}

#ifdef DQV_TRACE_GL
void glCompressedTexImage2D_soloader(GLenum t, GLint lvl, GLenum fmt, GLsizei w, GLsizei h, GLint b, GLsizei sz, const void *d) {
    if (TRACE_TEX()) l_debug("compressedTexImage2D(tex %u lvl %d fmt=0x%x %dx%d size=%d)", g_tex2d, lvl, fmt, w, h, sz);
    glCompressedTexImage2D(t, lvl, fmt, w, h, b, sz, d);
}
void glTexSubImage2D_soloader(GLenum t, GLint lvl, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type, const void *d) {
    if (TRACE_TEX()) l_debug("texSubImage2D(tex %u lvl %d %d,%d %dx%d fmt=0x%x type=0x%x)", g_tex2d, lvl, x, y, w, h, fmt, type);
    glTexSubImage2D(t, lvl, x, y, w, h, fmt, type, d);
}
void glTexParameteri_soloader(GLenum t, GLenum pn, GLint v) {
    if (TRACE_TEX()) l_debug("texParameteri(tex %u 0x%x = 0x%x)", g_tex2d, pn, v);
    glTexParameteri(t, pn, v);
}
void glGenerateMipmap_soloader(GLenum t) {
    if (TRACE_TEX()) l_debug("generateMipmap(tex %u)", g_tex2d);
    glGenerateMipmap(t);
}
void glActiveTexture_soloader(GLenum u) {
    if (TRACE_TEX()) l_debug("activeTexture(0x%x)", u);
    glActiveTexture(u);
}
#endif

#ifdef DQV_TRACE_GL
void glClearColor_soloader(GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
    if (g_frame < 110) l_debug("glClearColor(%f %f %f %f) frame %u", r, g, b, a, g_frame);
    glClearColor(r, g, b, a);
}
void glBlendFuncSeparate_soloader(GLenum a, GLenum b, GLenum c, GLenum d) {
    if (TRACE_FRAME()) l_debug("  blendFuncSeparate(0x%x 0x%x 0x%x 0x%x)", a, b, c, d);
    glBlendFuncSeparate(a, b, c, d);
}
#endif

void glBindBuffer_soloader(GLenum target, GLuint buf) {
    if (target == GL_ARRAY_BUFFER) g_array_buf = buf;
    glBindBuffer(target, buf);
}

#ifdef DQV_TRACE_GL
/* keep the first bytes of every buffer to dump what a draw reads */
#define BUFS 4096
static unsigned char g_buf_head[BUFS][192];
static int g_buf_len[BUFS];
void glBufferData_soloader(GLenum target, GLsizeiptr size, const void *data, GLenum usage) {
    if (target == GL_ARRAY_BUFFER && data) {
        g_buf_len[g_array_buf % BUFS] = size < 192 ? (int)size : 192;
        memcpy(g_buf_head[g_array_buf % BUFS], data, g_buf_len[g_array_buf % BUFS]);
    }
    glBufferData(target, size, data, usage);
}
void glBufferSubData_soloader(GLenum target, GLintptr off, GLsizeiptr size, const void *data) {
    if (target == GL_ARRAY_BUFFER && data && off < 192) {
        int n = size + off < 192 ? (int)size : (int)(192 - off);
        memcpy(g_buf_head[g_array_buf % BUFS] + off, data, n);
        if (g_buf_len[g_array_buf % BUFS] < off + n) g_buf_len[g_array_buf % BUFS] = off + n;
    }
    glBufferSubData(target, off, size, data);
}
void dqv_dump_bound_buffer(void) {
    for (int a = 0; a < 4; a += 3) {
        GLuint b = g_astate[a].buf;
        const float *f = (const float *)g_buf_head[b % BUFS];
        l_debug("    attr %d buffer 0x%x (%d bytes head): %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f", a, b, g_buf_len[b % BUFS],
            f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11], f[12], f[13], f[14], f[15], f[16], f[17]);
    }
}
#endif
