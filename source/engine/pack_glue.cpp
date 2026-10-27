// engine/pack_glue.cpp -- Resources.Load over the converted asset pack (WP1). Pack format: tools/convert/FORMAT.md, loader: source/pack/dqv_pack.c.
//
// Implemented so far: Texture (DQTX -> Texture2D + GL upload), TextAsset (raw bytes). Everything else (Material, Mesh, Prefab -> GameObject
// tree, Font, AnimClip) logs "not implemented" and returns nullptr: WP1 fills them in (see 05_PORTING_MAP §3, WP1 first milestone:
// `Resources.Load("boot/sqex")` -> Texture2D; `Instantiate(scene/level0)` builds the 10 level0 objects).
#include "miniunity.hpp"
#include "pack/dqv_pack.h"
#include "utils/logger.h"

#include <strings.h>
#include <unordered_map>

namespace miniunity {

static DqvPack* g_pack;
static std::unordered_map<std::string, Object*> g_cache;     // lower-case path -> object

bool Resources::Init(const char* packDir) {
  if (g_pack) return true;
  g_pack = dqv_open(packDir);
  if (!g_pack) { l_error("Resources: cannot open the asset pack at %s", packDir); return false; }
  l_success("Resources: pack %s: %u objects, %u resource entries", packDir, dqv_object_count(g_pack) - 1, dqv_res_count(g_pack));
  return true;
}

static std::string Lower(const std::string& s) { std::string r = s; for (char& c : r) c = (char)tolower((unsigned char)c); return r; }

static Object* LoadTexture(uint32_t id, const char* path) {
  uint32_t size = 0;
  void* blob = dqv_load(g_pack, id, &size);
  if (!blob) return nullptr;
  const DqvTexture* t = dqv_as_texture(blob, size);
  Texture2D* tex = nullptr;
  if (t && t->data_size) {
    const DqvObject* o = dqv_object(g_pack, id);
    tex = Texture2D::FromPack(dqv_str(g_pack, o->name_off), t->width, t->height, (int)t->format, t->wrap_mode, t->filter_mode, t->orig_format,
                              (const uint8_t*)blob + t->data_off);
    l_info("Resources.Load(%s): Texture '%s' %dx%d fmt=%u origFmt=%u gl=%u", path, tex->name.c_str(), t->width, t->height, t->format, t->orig_format, tex->glId);
  }
  dqv_free(blob);
  return tex;
}

static Object* LoadText(uint32_t id) {
  uint32_t size = 0;
  void* blob = dqv_load(g_pack, id, &size);
  if (!blob) return nullptr;
  const DqvText* t = dqv_as_text(blob, size);
  TextAsset* ta = nullptr;
  if (t) { ta = new TextAsset(); const uint8_t* p = (const uint8_t*)blob + 16; ta->bytes.assign(p, p + t->data_size); ta->name = dqv_str(g_pack, dqv_object(g_pack, id)->name_off); }
  dqv_free(blob);
  return ta;
}

Object* Resources::Load(const std::string& path) {
  if (!g_pack) return nullptr;
  std::string key = Lower(path);
  auto it = g_cache.find(key);
  if (it != g_cache.end()) return it->second;
  uint32_t cnt = 0, first = dqv_find_range(g_pack, key.c_str(), &cnt);
  Object* result = nullptr;
  bool known = false;
  for (uint32_t i = 0; i < cnt && !result; i++) {
    const DqvResEntry* e = dqv_res_entry(g_pack, first + i);
    switch (e->kind) {
      case DQV_K_TEXTURE: known = true; result = LoadTexture(e->obj_id, path.c_str()); break;
      case DQV_K_TEXT:    known = true; result = LoadText(e->obj_id); break;
      default: break;     // TODO(WP1): DQV_K_PREFAB / MATERIAL / MESH / FONT / ANIM
    }
  }
  if (!result) l_warn("Resources.Load(%s): %s", path.c_str(), cnt ? (known ? "load failed" : "kind not implemented yet (WP1)") : "not found");
  g_cache[key] = result;
  return result;
}

void Resources::UnloadAsset(Object* o) {
  for (auto it = g_cache.begin(); it != g_cache.end(); ++it) if (it->second == o) { g_cache.erase(it); break; }
  // WP3 (found while driving the title with the input script): Materials keep raw Texture* pointers, so deleting here crashes RenderCamera (use after free) as soon as
  // TapToStart closes (its OnDestroy unloads the textures). Leak until UnloadUnusedAssets does a real sweep (WP1).
  (void)o;
}
void Resources::UnloadUnusedAssets() { /* TODO(WP1): mark & sweep over live Materials/Meshes/Textures (refcount sweep) */ }

}  // namespace miniunity
