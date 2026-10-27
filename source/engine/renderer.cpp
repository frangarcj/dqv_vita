// engine/renderer.cpp -- Material / Renderer / MeshFilter instancing glue (WP2 skeleton; WP1 moves these to engine/material.cpp + components.cpp).
// Camera, render loop, sorting and Present live in engine/camera.cpp; TextMesh in engine/textmesh.cpp.
#include "miniunity.hpp"
#include "engine/backend.hpp"
#include "engine/engine_internal.hpp"
#include "config.h"
#include "utils/logger.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace miniunity {

// ------------------------------------------------------------------------------------------------ Material
Material::Material(Shader* s) : shader(s) { name = s ? s->name : ""; }
Material::Material(const Material& o) : Object(o), shader(o.shader), color(o.color), mainTexture(o.mainTexture), renderQueue(o.renderQueue),
  mainTextureOffset(o.mainTextureOffset), mainTextureScale(o.mainTextureScale) {}
void Material::SetTextureOffset(const char*, Vector2 v) { mainTextureOffset = v; }
void Material::SetTextureScale(const char*, Vector2 v) { mainTextureScale = v; }
void Material::SetColor(const char* prop, Color c) { if (!prop || !std::strcmp(prop, "_Color")) color = c; /* _OrgColor, _LColor, ...: TODO(WP2) per-property store */ }
void Material::SetFloat(const char*, float) { /* TODO(WP2) _Brightness ... */ }
void Material::SetVector(const char*, float, float, float, float) { /* TODO(WP2) _LDir ... */ }

// ------------------------------------------------------------------------------------------------ Renderer / MeshFilter
Material* Renderer::material() {
  if (!sharedMaterial) return nullptr;
  if (!materialIsInstance) {                              // Unity: first access clones the shared material
    Material* m = new Material(*sharedMaterial);
    sharedMaterial = m;
    if (!mats.empty()) mats[0] = m; else mats.push_back(m);
    materialIsInstance = true;
  }
  return sharedMaterial;
}
void Renderer::setMaterial(Material* m) { sharedMaterial = m; materialIsInstance = false; if (mats.empty()) mats.push_back(m); else mats[0] = m; }
void Renderer::setSharedMaterial(Material* m) { setMaterial(m); }
std::vector<Material*> Renderer::materials() { return mats; }
void Renderer::setMaterials(const std::vector<Material*>& v) { mats = v; sharedMaterial = v.empty() ? nullptr : v[0]; materialIsInstance = false; }
Mesh* MeshFilter::mesh() {
  if (!sharedMesh) { sharedMesh = new Mesh(); meshIsInstance = true; return sharedMesh; }     // Unity: `.mesh` of an empty filter creates an empty mesh
  if (!meshIsInstance) { Mesh* m = new Mesh(*sharedMesh); sharedMesh = m; meshIsInstance = true; }
  return sharedMesh;
}
void MeshFilter::setMesh(Mesh* m) { sharedMesh = m; meshIsInstance = false; }
void Mesh::RecalculateBounds() {
  if (vertices.empty()) { bounds = Bounds(); return; }
  Vector3 mn = vertices[0], mx = vertices[0];
  for (const Vector3& v : vertices) { mn.x = std::min(mn.x, v.x); mn.y = std::min(mn.y, v.y); mn.z = std::min(mn.z, v.z); mx.x = std::max(mx.x, v.x); mx.y = std::max(mx.y, v.y); mx.z = std::max(mx.z, v.z); }
  bounds.center = (mn + mx) * 0.5f; bounds.extents = (mx - mn) * 0.5f;
}


}  // namespace miniunity
