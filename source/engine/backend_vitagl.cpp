// engine/backend_vitagl.cpp -- vitaGL backend (WP2): init, logical-surface FBO, present, fixed-function draw, texture glue.
//
// Logical surface (06 §1): ONE persistent FBO (viewW x viewH, RGBA8 + depth) that every camera renders into; Present() blits it
// centred onto the 960x544 display. Screen.width/height = logical size, touch coordinates are converted by platform/vita_input.
// GL-state hygiene (01 §5): libdq5core's TextCanvasTransfer (UnityRenderEvent) binds its own texture and changes the error state;
// every Draw() re-binds its texture and sets the full state, nothing is cached across draws.
#include "engine/backend.hpp"
#include "config.h"
#include "pack/dqv_pack.h"
#include "utils/logger.h"

#include <vitaGL.h>
extern "C" volatile int dqv_common_dialog_active;   // game/ApplicationQuit.cpp (WP3)
#include <algorithm>
#include <cstring>
#include <vector>

namespace miniunity { namespace backend {

static int g_viewW, g_viewH, g_viewX0, g_viewY0;
static bool g_rot90;
static GLuint g_fbo, g_fboTex, g_fboDepth;
static GLuint g_boundFbo;                // 0 = default
static bool g_inited;

static GLuint MakeTexture(int w, int h, int fmt, const void* px) {
  GLuint id = 0;
  glGenTextures(1, &id);
  glBindTexture(GL_TEXTURE_2D, id);
  GLenum ifmt = GL_RGBA, f = GL_RGBA, type = GL_UNSIGNED_BYTE;
  switch (fmt) {
    case DQV_TF_A8:       ifmt = f = GL_ALPHA; break;
    case DQV_TF_RGB565:   ifmt = f = GL_RGB; type = GL_UNSIGNED_SHORT_5_6_5; break;
    case DQV_TF_RGBA4444: type = GL_UNSIGNED_SHORT_4_4_4_4; break;
    case DQV_TF_RGBA8888: default: break;
  }
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, f, type, px);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return id;
}

bool Init(int viewW, int viewH, int viewX0, int viewY0, bool rotated90) {
  if (g_inited) return true;
  g_viewW = viewW; g_viewH = viewH; g_viewX0 = viewX0; g_viewY0 = viewY0; g_rot90 = rotated90;

  // FFP only for now: no libshacccg needed. (CG/GXP programs for the remaining shaders: see 04_SHADERS §4.)
  vglSetupGarbageCollector(0x40, 0);
  // NB: vglInit*() returns GL_TRUE only when the requested resolution had to be reduced (not a success flag).
  if (vglInitExtended(0, DQV_DISPLAY_W, DQV_DISPLAY_H, 6 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE))
    l_warn("vglInitExtended: display resolution fallback");
  eglSwapInterval(EGL_NO_DISPLAY, 2);          // 60 Hz panel -> 30 Hz: one GameUpdate per rendered frame (01 §1.3)

  // logical surface FBO
  glGenFramebuffers(1, &g_fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
  glGenTextures(1, &g_fboTex);
  glBindTexture(GL_TEXTURE_2D, g_fboTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_viewW, g_viewH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_fboTex, 0);
  glGenRenderbuffers(1, &g_fboDepth);
  glBindRenderbuffer(GL_RENDERBUFFER, g_fboDepth);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, g_viewW, g_viewH);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_fboDepth);
  GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  l_info("logical surface FBO %dx%d: id=%u tex=%u status=0x%x", g_viewW, g_viewH, g_fbo, g_fboTex, st);
  g_boundFbo = g_fbo;

  // Initialise all display buffers to black (otherwise the first frames show uninitialised memory in the pillars).
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  g_boundFbo = 0;
  glClearColor(0, 0, 0, 1);
  for (int i = 0; i < 4; i++) { glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT); vglSwapBuffers(GL_FALSE); }
  g_inited = true;
  return true;
}

void Shutdown() {}

void BindTarget(RenderTexture* rt) {
  GLuint fbo = rt ? rt->fbo : g_fbo;
  if (fbo != g_boundFbo) { glBindFramebuffer(GL_FRAMEBUFFER, fbo); g_boundFbo = fbo; }
}

void BeginCamera(int x, int y, int w, int h, bool clearColor, bool clearDepth, Color bg, const Matrix4x4& view, const Matrix4x4& proj) {
  glViewport(x, y, w, h);
  glEnable(GL_SCISSOR_TEST);
  glScissor(x, y, w, h);
  GLbitfield mask = 0;
  if (clearColor) { glClearColor(bg.r, bg.g, bg.b, bg.a); mask |= GL_COLOR_BUFFER_BIT; }
  if (clearDepth) { glDepthMask(GL_TRUE); glClearDepthf(1.0f); mask |= GL_DEPTH_BUFFER_BIT; }
  if (mask) glClear(mask);
  glMatrixMode(GL_PROJECTION); glLoadMatrixf(proj.m);
  glMatrixMode(GL_MODELVIEW);  glLoadMatrixf(view.m);
  glFrontFace(GL_CW);          // Unity front-face definition (03 §2.3); most game shaders are Cull Off anyway
}

static std::vector<uint16_t> s_idx;
static std::vector<Color32> s_col;
static std::vector<Vector2> s_uv;

void Draw(const DrawCall& dc) {
  const ShaderDesc& s = *dc.sd;
  if (dc.vertexCount <= 0 || dc.indexCount <= 0) return;

  // ---- fixed state from the shader desc
  if (s.cull) { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); } else glDisable(GL_CULL_FACE);
  glDepthMask(s.zwrite ? GL_TRUE : GL_FALSE);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(s.ztest == 0 ? GL_ALWAYS : s.ztest == 1 ? GL_LEQUAL : GL_LESS);
  if (s.blend) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, s.blend == 2 ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
  if (s.atest == 1)      { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.0f); }
  else if (s.atest == 2) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_EQUAL, 1.0f); }
  else glDisable(GL_ALPHA_TEST);

  // ---- matrices (model; view/projection were loaded by BeginCamera). Clip-space shaders ignore all of them.
  glMatrixMode(GL_MODELVIEW);
  glPushMatrix();
  if (s.noMVP) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
  } else {
    glMultMatrixf(dc.model.m);
  }

  // ---- texture
  bool textured = s.op != OP_FLAT && dc.texture && dc.uvs;
  if (textured) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, dc.texture);                // never trust the previously bound texture (dq5core's glBindTexture)
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  } else {
    glDisable(GL_TEXTURE_2D);
  }

  // ---- arrays
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(3, GL_FLOAT, sizeof(Vector3), dc.positions);
  if (textured) {
    const Vector2* uv = dc.uvs;
    if (s.useST && (dc.stScale.x != 1.f || dc.stScale.y != 1.f || dc.stOffset.x != 0.f || dc.stOffset.y != 0.f)) {
      s_uv.resize(dc.vertexCount);
      for (int i = 0; i < dc.vertexCount; i++) s_uv[i] = Vector2(dc.uvs[i].x * dc.stScale.x + dc.stOffset.x, dc.uvs[i].y * dc.stScale.y + dc.stOffset.y);
      uv = s_uv.data();
    }
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vector2), uv);
  } else {
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
  }
  Color tint = s.useTint ? dc.tint : Color::white;
  if (s.useVertexColor && dc.colors) {
    const Color32* col = dc.colors;
    if (s.useTint && (tint.r != 1.f || tint.g != 1.f || tint.b != 1.f || tint.a != 1.f)) {
      s_col.resize(dc.vertexCount);
      for (int i = 0; i < dc.vertexCount; i++)
        s_col[i] = Color32((uint8_t)(dc.colors[i].r * tint.r), (uint8_t)(dc.colors[i].g * tint.g), (uint8_t)(dc.colors[i].b * tint.b), (uint8_t)(dc.colors[i].a * tint.a));
      col = s_col.data();
    }
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Color32), col);
  } else {
    glDisableClientState(GL_COLOR_ARRAY);
    glColor4f(tint.r, tint.g, tint.b, tint.a);
  }

  // ---- indices (u16)
  s_idx.resize(dc.indexCount);
  for (int i = 0; i < dc.indexCount; i++) s_idx[i] = (uint16_t)dc.indices[i];
  glDrawElements(GL_TRIANGLES, dc.indexCount, GL_UNSIGNED_SHORT, s_idx.data());

  if (s.noMVP) { glMatrixMode(GL_PROJECTION); glPopMatrix(); }
  glMatrixMode(GL_MODELVIEW);
  glPopMatrix();
}

void EndFrameAndPresent() {
  // blit the logical surface, centred, onto the display
  if (g_boundFbo != 0) { glBindFramebuffer(GL_FRAMEBUFFER, 0); g_boundFbo = 0; }
  glViewport(0, 0, DQV_DISPLAY_W, DQV_DISPLAY_H);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);                       // pillars

  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrthof(0, DQV_DISPLAY_W, 0, DQV_DISPLAY_H, -1, 1);
  glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, g_fboTex);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
  float x0 = (float)g_viewX0, x1 = (float)(g_viewX0 + g_viewW), y0 = (float)g_viewY0, y1 = (float)(g_viewY0 + g_viewH);
  const float v[8] = { x0, y0,  x1, y0,  x0, y1,  x1, y1 };
  const float t[8] = { 0, 0,  1, 0,  0, 1,  1, 1 };
  glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
  glVertexPointer(2, GL_FLOAT, 0, v);
  glTexCoordPointer(2, GL_FLOAT, 0, t);
  glColor4f(1, 1, 1, 1);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glDisable(GL_TEXTURE_2D);

  vglSwapBuffers(dqv_common_dialog_active ? GL_TRUE : GL_FALSE);    // WP3: sceMsgDialog (ApplicationQuit) needs the common-dialog swap
}

// ------------------------------------------------------------------------------------------------ textures
unsigned CreateTexture(int w, int h, int packFormat, const void* pixels) { return MakeTexture(w, h, packFormat, pixels); }
void UpdateTexture(unsigned id, int w, int h, int packFormat, const void* pixels) {
  glBindTexture(GL_TEXTURE_2D, id);
  GLenum f = GL_RGBA, type = GL_UNSIGNED_BYTE;
  switch (packFormat) {
    case DQV_TF_A8: f = GL_ALPHA; break;
    case DQV_TF_RGB565: f = GL_RGB; type = GL_UNSIGNED_SHORT_5_6_5; break;
    case DQV_TF_RGBA4444: type = GL_UNSIGNED_SHORT_4_4_4_4; break;
    default: break;
  }
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, f, type, pixels);
}
void DeleteTexture(unsigned id) { GLuint i = id; glDeleteTextures(1, &i); }
void SetTextureSampler(unsigned id, int filter, int wrap) {
  glBindTexture(GL_TEXTURE_2D, id);
  GLint mag = filter == 0 ? GL_NEAREST : GL_LINEAR;
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mag);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag);
  GLint w = wrap == 0 ? GL_REPEAT : GL_CLAMP_TO_EDGE;
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, w);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, w);
}
bool CreateRenderTexture(int w, int h, unsigned* fbo, unsigned* colorTex, unsigned* depthRb) {
  GLuint f = 0, t = 0, d = 0;
  glGenFramebuffers(1, &f);
  glBindFramebuffer(GL_FRAMEBUFFER, f);
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
  glGenRenderbuffers(1, &d);
  glBindRenderbuffer(GL_RENDERBUFFER, d);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, w, h);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, d);
  glBindFramebuffer(GL_FRAMEBUFFER, g_boundFbo);
  *fbo = f; *colorTex = t; *depthRb = d;
  return true;
}
void DestroyRenderTexture(unsigned fbo, unsigned colorTex, unsigned depthRb) {
  GLuint f = fbo, t = colorTex, d = depthRb;
  glDeleteFramebuffers(1, &f); glDeleteTextures(1, &t); glDeleteRenderbuffers(1, &d);
}

}}  // namespace miniunity::backend
