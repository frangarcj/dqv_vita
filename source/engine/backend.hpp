// engine/backend.hpp -- vitaGL backend interface (WP2, private to engine/).
#pragma once
#include "miniunity.hpp"

namespace miniunity { namespace backend {

// Fixed-function description of a shader (docs 03 §3 / 04 §2). Table: engine/shaders.cpp.
enum Op { OP_MUL, OP_FLAT, OP_A8, /* more ops (SEPIA, GRAY, INVERT, LIT, ...) need CG programs: TODO(WP2) */ OP_COUNT };
struct ShaderDesc {
  const char* name; int queue;
  uint8_t cull;        // 0 off, 1 back
  uint8_t zwrite;      // 0/1
  uint8_t ztest;       // 0 always, 1 lequal, 2 less
  uint8_t blend;       // 0 none, 1 alpha, 2 add-alpha
  uint8_t atest;       // 0 none, 1 >0, 2 ==1
  uint8_t op;          // Op
  uint8_t useVertexColor, useTint, useST, noMVP;
};

struct DrawCall {
  const ShaderDesc* sd;
  unsigned texture;                    // GL name or 0
  Color tint;                          // _Color
  Vector2 stScale, stOffset;           // _MainTex_ST
  const Vector3* positions; const Vector2* uvs; const Color32* colors; int vertexCount;
  const int* indices; int indexCount;  // triangles
  Matrix4x4 model;                     // object -> world
};

bool Init(int viewW, int viewH, int viewX0, int viewY0, bool rotated90);
void Shutdown();

// logical surface / render targets
void BindTarget(RenderTexture* rt);                     // null: the logical surface FBO
void BeginCamera(int x, int y, int w, int h, bool clearColor, bool clearDepth, Color bg, const Matrix4x4& view, const Matrix4x4& proj);
void Draw(const DrawCall& dc);
void EndFrameAndPresent();                              // blit logical surface to the display, vglSwapBuffers

// textures (Texture2D / RenderTexture glue)
unsigned CreateTexture(int w, int h, int packFormat, const void* pixels);       // DQV_TF_* formats; pixels may be null
void UpdateTexture(unsigned id, int w, int h, int packFormat, const void* pixels);
void DeleteTexture(unsigned id);
void SetTextureSampler(unsigned id, int filter /*0 point 1 bilinear*/, int wrap /*0 repeat 1 clamp*/);
bool CreateRenderTexture(int w, int h, unsigned* fbo, unsigned* colorTex, unsigned* depthRb);
void DestroyRenderTexture(unsigned fbo, unsigned colorTex, unsigned depthRb);

const ShaderDesc* FindShader(const char* name);         // engine/shaders.cpp; never null (falls back to the default MUL desc)
int ShaderId(const ShaderDesc*);

}}  // namespace miniunity::backend
