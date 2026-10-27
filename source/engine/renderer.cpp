// engine/renderer.cpp -- Camera, Renderer, MeshFilter, Material instancing and the render loop (WP2).
// Rendering model: docs 03 §2.3/2.4/4. Per camera (ascending depth): viewport/scissor from `rect`, clear per clearFlags, gather the
// active renderers whose layer is in cullingMask, sort by render queue (opaque: front-to-back, transparent: back-to-front), draw.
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
  if (!sharedMesh) return nullptr;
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

// ------------------------------------------------------------------------------------------------ Camera
static Camera* g_main;
float Camera::aspect() const {
  float w = (targetTexture ? targetTexture->width : Screen::width) * rect.width, h = (targetTexture ? targetTexture->height : Screen::height) * rect.height;
  return h > 0 ? w / h : 1.f;
}
void Camera::setProjectionMatrix(const Matrix4x4& m) { customProjection = m; hasCustomProjection = true; }
Matrix4x4 Camera::projectionMatrix() {
  if (hasCustomProjection) return customProjection;
  float a = aspect();
  if (orthographic) { float h = orthographicSize, w = h * a; return Matrix4x4::Ortho(-w, w, -h, h, nearClipPlane, farClipPlane); }
  return Matrix4x4::Perspective(fieldOfView, a, nearClipPlane, farClipPlane);
}
Rect Camera::pixelRect() const {
  float tw = targetTexture ? (float)targetTexture->width : (float)Screen::width, th = targetTexture ? (float)targetTexture->height : (float)Screen::height;
  return Rect(rect.x * tw, rect.y * th, rect.width * tw, rect.height * th);
}
void Camera::setPixelRect(Rect r) {
  float tw = targetTexture ? (float)targetTexture->width : (float)Screen::width, th = targetTexture ? (float)targetTexture->height : (float)Screen::height;
  rect = Rect(r.x / tw, r.y / th, r.width / tw, r.height / th);
}
Camera* Camera::main() {
  if (g_main && engine::IsLive(g_main) && g_main->enabled && g_main->gameObject->activeInHierarchy()) return g_main;
  for (GameObject* g : engine::g_gameObjects)
    if (g->tag == "MainCamera" && g->activeInHierarchy())
      if (Camera* c = g->camera()) if (c->enabled) return g_main = c;
  return nullptr;
}
// View matrix as the GL backend wants it: Unity's camera looks along +Z, GL's along -Z => flip Z after world->camera (03 §2.3).
static Matrix4x4 ViewMatrix(const Camera* c) {
  Transform* t = c->transform();
  Matrix4x4 w2c = Matrix4x4::TRS(Vector3() - (Quaternion::Inverse(t->rotation()) * t->position()), Quaternion::Inverse(t->rotation()), Vector3::one);
  Matrix4x4 flip = Matrix4x4::identity(); flip.m[10] = -1.f;
  return flip * w2c;
}
Ray Camera::ScreenPointToRay(Vector3 p) const {
  Camera* self = const_cast<Camera*>(this);
  Rect pr = pixelRect();
  float nx = (p.x - pr.x) / pr.width * 2.f - 1.f, ny = (p.y - pr.y) / pr.height * 2.f - 1.f;
  Matrix4x4 vp = self->projectionMatrix() * ViewMatrix(this);
  // invert by solving with two points through the (affine/perspective) matrix: use the transpose trick only for the supported cases
  Transform* t = transform();
  Ray r;
  if (orthographic) {
    float h = orthographicSize, w = h * aspect();
    r.origin = t->position() + t->rotation() * Vector3(nx * w, ny * h, nearClipPlane);
    r.direction = t->rotation() * Vector3::forward;
  } else {
    float th = std::tan(fieldOfView * Mathf::Deg2Rad * 0.5f);
    Vector3 d = t->rotation() * Vector3(nx * th * aspect(), ny * th, 1.f);
    r.origin = t->position(); r.direction = d.normalized();
  }
  (void)vp;
  return r;
}
Vector3 Camera::WorldToScreenPoint(Vector3 w) const {
  Camera* self = const_cast<Camera*>(this);
  Matrix4x4 vp = self->projectionMatrix() * ViewMatrix(this);
  Vector3 n = vp.MultiplyPoint(w);
  Rect pr = pixelRect();
  return Vector3(pr.x + (n.x * 0.5f + 0.5f) * pr.width, pr.y + (n.y * 0.5f + 0.5f) * pr.height, n.z);
}
Vector3 Camera::WorldToViewportPoint(Vector3 w) const { Vector3 s = WorldToScreenPoint(w); Rect pr = pixelRect(); return Vector3((s.x - pr.x) / pr.width, (s.y - pr.y) / pr.height, s.z); }
Vector3 Camera::ScreenToWorldPoint(Vector3 p) const { Ray r = ScreenPointToRay(p); return r.origin + r.direction * (orthographic ? p.z - nearClipPlane : p.z); }  // TODO(WP2): perspective z semantics
void Camera::Render() { /* TODO(WP2): immediate render of this camera into targetTexture (Capture) */ engine::RenderAllCameras(); }

// ------------------------------------------------------------------------------------------------ render loop
namespace engine {

struct Item { MeshRenderer* r; Mesh* mesh; int sub; Material* mat; const backend::ShaderDesc* sd; int queue; float dist; };

static void RenderCamera(Camera* cam) {
  RenderTexture* rt = cam->targetTexture;
  backend::BindTarget(rt);
  Rect pr = cam->pixelRect();
  int x = (int)pr.x, y = (int)pr.y, w = (int)pr.width, h = (int)pr.height;
  bool clearColor = cam->clearFlags == CameraClearFlags::Skybox || cam->clearFlags == CameraClearFlags::Color;
  bool clearDepth = cam->clearFlags != CameraClearFlags::Nothing;
  Matrix4x4 view = ViewMatrix(cam), proj = cam->projectionMatrix();
  backend::BeginCamera(x, y, w, h, clearColor, clearDepth, cam->backgroundColor, view, proj);

  Vector3 cpos = cam->transform()->position();
  std::vector<Item> items;
  for (GameObject* g : g_gameObjects) {
    if (!g->activeInHierarchy() || !((cam->cullingMask >> g->layer) & 1)) continue;
    MeshRenderer* r = g->GetComponent<MeshRenderer>();
    if (!r || !r->enabled) continue;
    MeshFilter* mf = g->GetComponent<MeshFilter>();
    if (!mf || !mf->sharedMesh) continue;
    Mesh* m = mf->sharedMesh;
    for (int sub = 0; sub < m->subMeshCount(); sub++) {
      Material* mat = sub < (int)r->mats.size() ? r->mats[sub] : nullptr;     // extra submeshes without a material are not rendered
      if (!mat || !mat->shader) continue;
      const backend::ShaderDesc* sd = backend::FindShader(mat->shader->name.c_str());
      int q = mat->renderQueue >= 0 ? mat->renderQueue : sd->queue;
      Vector3 d = g->transform->position() - cpos;
      items.push_back(Item{r, m, sub, mat, sd, q, d.x * d.x + d.y * d.y + d.z * d.z});
    }
  }
  std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
    if (a.queue != b.queue) return a.queue < b.queue;
    return a.queue < 2500 ? a.dist < b.dist : a.dist > b.dist;
  });
  for (const Item& it : items) {
    backend::DrawCall dc;
    dc.sd = it.sd;
    dc.texture = it.mat->mainTexture ? it.mat->mainTexture->GetNativeTextureID() : 0;
    dc.tint = it.mat->color;
    dc.stScale = it.mat->mainTextureScale; dc.stOffset = it.mat->mainTextureOffset;
    dc.positions = it.mesh->vertices.data(); dc.vertexCount = (int)it.mesh->vertices.size();
    dc.uvs = it.mesh->uv.size() == it.mesh->vertices.size() ? it.mesh->uv.data() : nullptr;
    dc.colors = it.mesh->colors32.size() == it.mesh->vertices.size() ? it.mesh->colors32.data() : nullptr;
    dc.indices = it.mesh->subTriangles[it.sub].data(); dc.indexCount = (int)it.mesh->subTriangles[it.sub].size();
    dc.model = it.r->transform()->localToWorldMatrix();
    backend::Draw(dc);
  }
}

void RenderAllCameras() {
  std::vector<Camera*> cams;
  for (GameObject* g : g_gameObjects) {
    if (!g->activeInHierarchy()) continue;
    for (Component* c : g->components) if (Camera* cam = dynamic_cast<Camera*>(c)) if (cam->enabled) cams.push_back(cam);
  }
  std::stable_sort(cams.begin(), cams.end(), [](Camera* a, Camera* b) { return a->depth < b->depth; });
  for (Camera* c : cams) RenderCamera(c);
}

}  // namespace engine

namespace Engine {

bool Init(int viewW, int viewH, int viewX0, int viewY0, bool rotated90) {
  Screen::width = viewW; Screen::height = viewH;
  return backend::Init(viewW, viewH, viewX0, viewY0, rotated90);
}
void Render() { engine::RenderAllCameras(); }
void Present() { backend::EndFrameAndPresent(); }
void Shutdown() { backend::Shutdown(); }

}  // namespace Engine
}  // namespace miniunity
