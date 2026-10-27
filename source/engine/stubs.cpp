// engine/stubs.cpp -- declared-but-not-yet-implemented engine pieces. Each body logs once and returns a neutral value so that header-first
// consumers (game/*) link and run. Owners replace them file by file:  colliders/animation/skinning -> WP1;  TextMesh/Font -> WP2.
#include "miniunity.hpp"
#include "utils/logger.h"

namespace miniunity {

#define TODO_ONCE(what) do { static bool once; if (!once) { once = true; l_warn("engine stub called: %s", what); } } while (0)

bool BoxCollider::Raycast(const Ray&, RaycastHit*, float) const { TODO_ONCE("BoxCollider::Raycast (WP1)"); return false; }
bool SphereCollider::Raycast(const Ray&, RaycastHit*, float) const { TODO_ONCE("SphereCollider::Raycast (WP1)"); return false; }
bool MeshCollider::Raycast(const Ray&, RaycastHit*, float) const { TODO_ONCE("MeshCollider::Raycast (WP1)"); return false; }

bool Animation::isPlaying() const { TODO_ONCE("Animation::isPlaying (WP1)"); return false; }
bool Animation::Play(const std::string&) { TODO_ONCE("Animation::Play (WP1)"); return false; }
void Animation::CrossFade(const std::string&, float) { TODO_ONCE("Animation::CrossFade (WP1)"); }
void Animation::PlayQueued(const std::string&) { TODO_ONCE("Animation::PlayQueued (WP1)"); }
AnimationState& Animation::operator[](const std::string& n) { return states[n]; }

bool Font::GetCharacterInfo(uint16_t ch, CharInfo& out) const {
  for (const CharInfo& c : chars) if (c.index == ch) { out = c; return true; }
  return false;
}

GameObject* GameObject::CreatePrimitive(int primitiveType) {
  // PrimitiveType::Quad only (Boot logo): 1x1 quad in the XY plane facing -Z, uv (0,0)-(1,1)
  (void)primitiveType;
  GameObject* g = new GameObject("Quad");
  MeshFilter* mf = g->AddComponent<MeshFilter>();
  Mesh* m = new Mesh();
  m->vertices = { Vector3(-0.5f, -0.5f, 0), Vector3(0.5f, -0.5f, 0), Vector3(0.5f, 0.5f, 0), Vector3(-0.5f, 0.5f, 0) };
  m->uv = { Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 1) };
  m->SetTriangles(std::vector<int>{ 0, 2, 1, 0, 3, 2 });   // clockwise seen from the camera (Unity front face)
  mf->setMesh(m);
  g->AddComponent<MeshRenderer>();
  return g;
}

}  // namespace miniunity
