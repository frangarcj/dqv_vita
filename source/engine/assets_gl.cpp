// engine/assets_gl.cpp -- Texture2D / RenderTexture GL-side glue (WP1 data + WP2 upload).
#include "miniunity.hpp"
#include "engine/backend.hpp"
#include "pack/dqv_pack.h"
#include "utils/logger.h"

namespace miniunity {

static int PackFormatOf(TextureFormat f) {
  switch (f) {
    case TextureFormat::Alpha8: return DQV_TF_A8;
    case TextureFormat::RGB565: return DQV_TF_RGB565;
    case TextureFormat::RGBA4444: return DQV_TF_RGBA4444;
    default: return DQV_TF_RGBA8888;     // RGB24 would be expanded to RGBA32 by SetPixels32 users
  }
}

Texture2D::Texture2D(int w, int h, TextureFormat f, bool /*mipmap*/) : format(f) {
  width = w; height = h;
  packFormat = PackFormatOf(f);
  origFormat = (int)f;
  glId = backend::CreateTexture(w, h, packFormat, nullptr);        // storage allocated (the native text canvas glTexSubImage2D()s into it)
  ApplySampler();
}
Texture2D::~Texture2D() { if (glId) backend::DeleteTexture(glId); }
void Texture2D::SetPixels32(const Color32*, int) { /* TODO(WP1/WP2): CPU copy kept until Apply() (minimaps, 256x256 / 1024x1024) */ }
void Texture2D::Apply(bool) { /* TODO(WP1/WP2): UpdateTexture from the CPU copy */ }
void Texture2D::ApplySampler() {
  bool npot = (width & (width - 1)) || (height & (height - 1));
  backend::SetTextureSampler(glId, filterMode == FilterMode::Point ? 0 : 1, (npot || wrapMode == TextureWrapMode::Clamp) ? 1 : 0);   // GXM linear textures: clamp only
}
Texture2D* Texture2D::FromPack(const char* name, int w, int h, int pf, int wrap, int filter, int origFmt, const void* pixels) {
  Texture2D* t = new Texture2D();
  t->name = name; t->width = w; t->height = h; t->packFormat = pf; t->origFormat = origFmt;
  t->format = pf == DQV_TF_A8 ? TextureFormat::Alpha8 : pf == DQV_TF_RGB565 ? TextureFormat::RGB565 : pf == DQV_TF_RGBA4444 ? TextureFormat::RGBA4444 : TextureFormat::RGBA32;
  t->wrapMode = wrap ? TextureWrapMode::Clamp : TextureWrapMode::Repeat;
  t->filterMode = filter == 0 ? FilterMode::Point : filter == 1 ? FilterMode::Bilinear : FilterMode::Trilinear;
  t->glId = backend::CreateTexture(w, h, pf, pixels);
  t->ApplySampler();
  return t;
}

RenderTexture::RenderTexture(int w, int h, int /*depthBits*/) {
  width = w; height = h;
  backend::CreateRenderTexture(w, h, &fbo, &colorTex, &depthRb);
}
RenderTexture::~RenderTexture() { backend::DestroyRenderTexture(fbo, colorTex, depthRb); }

}  // namespace miniunity
