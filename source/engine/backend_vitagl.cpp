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
static int g_tgtW, g_tgtH;               // size of the bound render target
static bool g_inited;
static GLuint s_white = 0;               // 1x1 white texture: stands in for Unity's default white sampler where the op needs a texture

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
  { const uint8_t w4[4] = {255,255,255,255}; s_white = MakeTexture(1, 1, DQV_TF_RGBA8888, w4); }
  g_inited = true;
  return true;
}

void Shutdown() {}

void BindTarget(RenderTexture* rt) {
  GLuint fbo = rt ? rt->fbo : g_fbo;
  if (fbo != g_boundFbo) { glBindFramebuffer(GL_FRAMEBUFFER, fbo); g_boundFbo = fbo; }
  g_tgtW = rt ? rt->width : g_viewW; g_tgtH = rt ? rt->height : g_viewH;
}

void BeginFrame() {
  BindTarget(nullptr);
  glDisable(GL_SCISSOR_TEST);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glDepthMask(GL_TRUE);
  glClearColor(0, 0, 0, 1);
  glClearDepthf(1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

// Partial-rect clear (camera.rect != full target): drawn as a quad at the far plane inside the scissor rect, vitaGL's glClear covers the whole target.
static void ClearRect(bool color, bool depth, Color bg) {
  glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
  glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
  glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_TEXTURE_2D);
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(depth ? GL_TRUE : GL_FALSE);
  glColorMask(color, color, color, color);
  glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_VERTEX_ARRAY);
  static const float q[12] = { -1, -1, 1,  1, -1, 1,  -1, 1, 1,  1, 1, 1 };
  glVertexPointer(3, GL_FLOAT, 0, q);
  glColor4f(bg.r, bg.g, bg.b, bg.a);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

void BeginCamera(int x, int y, int w, int h, bool clearColor, bool clearDepth, Color bg, const Matrix4x4& view, const Matrix4x4& proj) {
  glViewport(x, y, w, h);
  glEnable(GL_SCISSOR_TEST);
  glScissor(x, y, w, h);
  bool full = x == 0 && y == 0 && w >= g_tgtW && h >= g_tgtH;
  if (clearColor || clearDepth) {
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (full) {
      GLbitfield mask = 0;
      if (clearColor) { glClearColor(bg.r, bg.g, bg.b, bg.a); mask |= GL_COLOR_BUFFER_BIT; }
      if (clearDepth) { glDepthMask(GL_TRUE); glClearDepthf(1.0f); mask |= GL_DEPTH_BUFFER_BIT; }
      glDisable(GL_SCISSOR_TEST);
      glClear(mask);
      glEnable(GL_SCISSOR_TEST);
    } else {
      ClearRect(clearColor, clearDepth, bg);
    }
  }
  glMatrixMode(GL_PROJECTION); glLoadMatrixf(proj.m);
  glMatrixMode(GL_MODELVIEW);  glLoadMatrixf(view.m);
  glFrontFace(GL_CW);          // Unity front-face definition (03 §2.3); most game shaders are Cull Off anyway
}

static std::vector<uint16_t> s_idx;
static std::vector<Color32> s_col;
static std::vector<Vector2> s_uv;

static void SetCombine(GLint rgbFn, GLint rs0, GLint ro0, GLint rs1, GLint ro1, GLint aFn, GLint as0, GLint ao0, GLint as1, GLint ao1) {
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, rgbFn);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, rs0); glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, ro0);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, rs1); glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, ro1);
  glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, aFn);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, as0); glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, ao0);
  glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, as1); glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, ao1);
}

// Fixed-function realisation of the fragment op (04_SHADERS §1) for a textured draw.
static void SetupTexEnv(int op) {
  switch (op) {
    case OP_A8:       // (C.rgb, C.a * tex.a)  -- independent of the texture format
      SetCombine(GL_REPLACE, GL_PRIMARY_COLOR, GL_SRC_COLOR, GL_PRIMARY_COLOR, GL_SRC_COLOR,
                 GL_MODULATE, GL_TEXTURE, GL_SRC_ALPHA, GL_PRIMARY_COLOR, GL_SRC_ALPHA); break;
    case OP_RGB_A1:   // (tex.rgb * C.rgb, C.a)
      SetCombine(GL_MODULATE, GL_TEXTURE, GL_SRC_COLOR, GL_PRIMARY_COLOR, GL_SRC_COLOR,
                 GL_REPLACE, GL_PRIMARY_COLOR, GL_SRC_ALPHA, GL_PRIMARY_COLOR, GL_SRC_ALPHA); break;
    case OP_INV_A:    // (C.rgb, (1 - tex.a) * C.a)
      SetCombine(GL_REPLACE, GL_PRIMARY_COLOR, GL_SRC_COLOR, GL_PRIMARY_COLOR, GL_SRC_COLOR,
                 GL_MODULATE, GL_TEXTURE, GL_ONE_MINUS_SRC_ALPHA, GL_PRIMARY_COLOR, GL_SRC_ALPHA); break;
    case OP_POST_A:   // (C.rgb, tex.a * C.a)
      SetCombine(GL_REPLACE, GL_PRIMARY_COLOR, GL_SRC_COLOR, GL_PRIMARY_COLOR, GL_SRC_COLOR,
                 GL_MODULATE, GL_TEXTURE, GL_SRC_ALPHA, GL_PRIMARY_COLOR, GL_SRC_ALPHA); break;
    case OP_INVERT:   // (1 - tex.rgb, tex.a)
      SetCombine(GL_REPLACE, GL_TEXTURE, GL_ONE_MINUS_SRC_COLOR, GL_PRIMARY_COLOR, GL_SRC_COLOR,
                 GL_REPLACE, GL_TEXTURE, GL_SRC_ALPHA, GL_PRIMARY_COLOR, GL_SRC_ALPHA); break;
    default:          // MUL, LIT (lighting is in the vertex colours) and the CG-only ops (GRAY, SEPIA_*: MODULATE until their programs are in)
      glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); break;
  }
}

static inline uint8_t Mul8(uint8_t a, float t) { float v = a * t + 0.5f; return v >= 255.f ? 255 : v <= 0.f ? 0 : (uint8_t)v; }

void Draw(const DrawCall& dc) {
  const ShaderDesc& s = *dc.sd;
  const PassDesc& ps = s.pass[dc.pass < s.npass ? dc.pass : 0];
  if (dc.vertexCount <= 0 || dc.indexCount <= 0) return;

  // ---- fixed state from the pass
  if (ps.cull) { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); } else glDisable(GL_CULL_FACE);
  glDepthMask(ps.zwrite ? GL_TRUE : GL_FALSE);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(ps.ztest == CMP_ALWAYS ? GL_ALWAYS : ps.ztest == CMP_LEQUAL ? GL_LEQUAL : GL_LESS);
  if (ps.blend) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, ps.blend == BLEND_ADD ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
  if (ps.atest == AT_GREATER0)    { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.0f); }
  else if (ps.atest == AT_EQUAL1) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_EQUAL, 1.0f); }
  else glDisable(GL_ALPHA_TEST);
  if (ps.colorMask != 15) glColorMask((ps.colorMask & 1) != 0, (ps.colorMask & 2) != 0, (ps.colorMask & 4) != 0, (ps.colorMask & 8) != 0);

  // ---- matrices (model; view/projection were loaded by BeginCamera). Clip-space shaders ignore all of them.
  glMatrixMode(GL_MODELVIEW);
  glPushMatrix();
  if (s.noMVP) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
  } else {
    glMultMatrixf(dc.model.m);
  }

  // ---- texture: a missing texture samples white in Unity (tex*C == C for MUL/A8; INV_A then yields alpha 0)
  bool textured = ps.op != OP_FLAT && dc.uvs && (dc.texture || ps.op == OP_INV_A || ps.op == OP_POST_A || ps.op == OP_INVERT || ps.op == OP_RGB_A1);
  if (textured) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, dc.texture ? dc.texture : s_white);     // never trust the previously bound texture (dq5core's glBindTexture)
    SetupTexEnv(ps.op);
  } else {
    glDisable(GL_TEXTURE_2D);
  }

  // ---- arrays
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(3, GL_FLOAT, sizeof(Vector3), dc.positions);
  if (textured) {
    const Vector2* uv = dc.uvs;
    float sx = s.st ? dc.stScale.x : 1.f, sy = s.st ? dc.stScale.y : 1.f, ox = s.st == 2 ? dc.stOffset.x : 0.f, oy = s.st == 2 ? dc.stOffset.y : 0.f;
    if (sx != 1.f || sy != 1.f || ox != 0.f || oy != 0.f) {
      s_uv.resize(dc.vertexCount);
      for (int i = 0; i < dc.vertexCount; i++) s_uv[i] = Vector2(dc.uvs[i].x * sx + ox, dc.uvs[i].y * sy + oy);
      uv = s_uv.data();
    }
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vector2), uv);
  } else {
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
  }
  // C = vertexColor * _Color (the parts the shader has); white where the mesh has no colours (Unity default attribute)
  Color tint = s.useTint && ps.op != OP_INVERT ? dc.tint : Color::white;
  bool tinted = tint.r != 1.f || tint.g != 1.f || tint.b != 1.f || tint.a != 1.f;
  if (s.useVertexColor && dc.colors) {
    const Color32* col = dc.colors;
    if (tinted) {
      s_col.resize(dc.vertexCount);
      for (int i = 0; i < dc.vertexCount; i++)
        s_col[i] = Color32(Mul8(dc.colors[i].r, tint.r), Mul8(dc.colors[i].g, tint.g), Mul8(dc.colors[i].b, tint.b), Mul8(dc.colors[i].a, tint.a));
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
  int maxIdx = 0;
  for (int i = 0; i < dc.indexCount; i++) { int v = dc.indices[i]; maxIdx = v > maxIdx ? v : maxIdx; s_idx[i] = (uint16_t)v; }
  if (maxIdx < dc.vertexCount && maxIdx < 65536) glDrawElements(GL_TRIANGLES, dc.indexCount, GL_UNSIGNED_SHORT, s_idx.data());   // stale triangle lists must not read past the vertex arrays

  if (textured) glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  if (ps.colorMask != 15) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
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

void CopyTargetTo(unsigned tex, int w, int h) {
  glBindTexture(GL_TEXTURE_2D, tex);
  glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, std::min(w, g_tgtW), std::min(h, g_tgtH));
}

void BlitFullscreen(unsigned srcTex, const ShaderDesc* sd, Color tint, float brightness) {
  static const Vector3 pos[4] = { Vector3(-1, -1, 0), Vector3(1, -1, 0), Vector3(1, 1, 0), Vector3(-1, 1, 0) };
  static const Vector2 uv[4] = { Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 1) };
  static const int idx[6] = { 0, 2, 1, 0, 3, 2 };
  glViewport(0, 0, g_tgtW, g_tgtH);
  glEnable(GL_SCISSOR_TEST); glScissor(0, 0, g_tgtW, g_tgtH);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  DrawCall dc{};
  dc.sd = sd; dc.texture = srcTex; dc.tint = tint; dc.brightness = brightness; dc.stScale = Vector2(1, 1);
  dc.positions = pos; dc.uvs = uv; dc.colors = nullptr; dc.vertexCount = 4; dc.indices = idx; dc.indexCount = 6; dc.model = Matrix4x4::identity();
  for (int p = 0; p < sd->npass; p++) { dc.pass = p; Draw(dc); }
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
