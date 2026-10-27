// engine/object.cpp -- Object / Component / Transform / GameObject (WP1).
//
// Ownership: GameObjects are heap objects owned by the engine registry; components are owned by their GameObject.
// Destroy() is deferred to Engine::EndFrame (FlushDestroy); DestroyImmediate() deletes at once.
#include "miniunity.hpp"
#include "engine/engine_internal.hpp"

#include <algorithm>
#include <unordered_set>

namespace miniunity {

namespace engine {
std::vector<GameObject*> g_gameObjects;              // creation order
std::vector<Component*> g_startQueue;                // components awaiting Start()
static std::vector<Object*> g_pendingDestroy;
static std::unordered_set<Object*> g_live;           // every object that has not been deleted (guards double destroy)
static uint32_t g_nextId = 1;

static void Register(Object* o) { o->instanceId = g_nextId++; g_live.insert(o); }
bool IsLive(Object* o) { return o && g_live.count(o); }

static void MarkDestroyed(GameObject* g) {
  if (g->destroyed) return;
  g->destroyed = true;
  for (Component* c : g->components) c->destroyed = true;
  for (Transform* t : g->transform->children()) MarkDestroyed(t->gameObject);
}

static void DeleteGameObject(GameObject* g) {
  if (!IsLive(g)) return;
  // children first (copy: deleting a child unparents it)
  std::vector<Transform*> kids = g->transform->children();
  for (Transform* t : kids) DeleteGameObject(t->gameObject);
  for (Component* c : g->components) c->destroyed = true;
  for (Component* c : g->components) c->OnDestroy();
  g->transform->SetParent(nullptr, false);
  auto it = std::find(g_gameObjects.begin(), g_gameObjects.end(), g);
  if (it != g_gameObjects.end()) g_gameObjects.erase(it);
  std::vector<Component*> comps;
  comps.swap(g->components);
  for (Component* c : comps) { g_live.erase(c); g_startQueue.erase(std::remove(g_startQueue.begin(), g_startQueue.end(), c), g_startQueue.end()); delete c; }
  g_live.erase(g);
  g->transform = nullptr;
  delete g;
}

static void DeleteComponent(Component* c) {
  if (!IsLive(c) || !c->gameObject) return;
  GameObject* g = c->gameObject;
  if (c == g->transform) return;                       // Unity: cannot destroy a Transform alone
  c->OnDestroy();
  g->components.erase(std::remove(g->components.begin(), g->components.end(), c), g->components.end());
  g_startQueue.erase(std::remove(g_startQueue.begin(), g_startQueue.end(), c), g_startQueue.end());
  g_live.erase(c);
  delete c;
}

void FlushDestroy() {
  // Destroy() while flushing (OnDestroy handlers) is queued for the next frame
  std::vector<Object*> list;
  list.swap(g_pendingDestroy);
  for (Object* o : list) {
    if (!IsLive(o)) continue;
    if (auto* g = dynamic_cast<GameObject*>(o)) DeleteGameObject(g);
    else if (auto* c = dynamic_cast<Component*>(o)) DeleteComponent(c);
    else { g_live.erase(o); delete o; }
  }
}

void DestroyAllExceptDontDestroy() {
  std::vector<GameObject*> roots;
  for (GameObject* g : g_gameObjects) if (!g->transform->parent() && !g->dontDestroyOnLoad) roots.push_back(g);
  for (GameObject* g : roots) DeleteGameObject(g);
}
}  // namespace engine

using namespace engine;

// ------------------------------------------------------------------------------------------------ Object
void Object::Destroy(Object* o, float t) {
  (void)t;                                              // delayed destroy is not used by the game
  if (!IsLive(o) || o->destroyed) return;
  if (auto* g = dynamic_cast<GameObject*>(o)) MarkDestroyed(g); else o->destroyed = true;
  g_pendingDestroy.push_back(o);
}
void Object::DestroyImmediate(Object* o) {
  if (!IsLive(o)) return;
  if (auto* g = dynamic_cast<GameObject*>(o)) DeleteGameObject(g);
  else if (auto* c = dynamic_cast<Component*>(o)) DeleteComponent(c);
  else { g_live.erase(o); delete o; }
}
void Object::DontDestroyOnLoad(Object* o) {
  if (auto* g = dynamic_cast<GameObject*>(o)) g->dontDestroyOnLoad = true;
  else if (auto* c = dynamic_cast<Component*>(o)) { if (c->gameObject) c->gameObject->dontDestroyOnLoad = true; }
  else if (o) o->dontDestroyOnLoad = true;
}
Object* Object::Instantiate(Object* original) {
  // TODO(WP1): deep clone of GameObject/Transform hierarchies (components need a Clone() hook; prefab nodes from the pack
  // are instantiated through engine/pack_glue.cpp instead). Materials/meshes stay shared until accessed through .material/.mesh.
  Debug::LogError("Object::Instantiate: not implemented (WP1)");
  (void)original;
  return nullptr;
}

// ------------------------------------------------------------------------------------------------ Component
Transform* Component::transform() const { return gameObject ? gameObject->transform : nullptr; }
Renderer* Component::renderer() const { return gameObject ? gameObject->renderer() : nullptr; }
Camera* Component::camera() const { return gameObject ? gameObject->camera() : nullptr; }
Collider* Component::collider() const { return gameObject ? gameObject->collider() : nullptr; }
Animation* Component::animation() const { return gameObject ? gameObject->animation() : nullptr; }
void Component::StartCoroutine(Coroutine c) { engine::StartCoroutineOwned(std::move(c), this); }

// ------------------------------------------------------------------------------------------------ GameObject
GameObject::GameObject() : GameObject("GameObject") {}
GameObject::GameObject(const std::string& n) {
  name = n;
  Register(this);
  g_gameObjects.push_back(this);
  transform = new Transform();
  Register(transform);
  transform->gameObject = this;
  transform->name = n;
  components.push_back(transform);
}
GameObject::~GameObject() {}

void GameObject::AttachComponent(Component* c) {
  Register(c);
  c->gameObject = this;
  c->name = name;
  components.push_back(c);
  g_startQueue.push_back(c);
  c->Awake();
}
bool GameObject::activeInHierarchy() const {
  for (const Transform* t = transform; t; t = t->parent()) if (!t->gameObject->activeSelf) return false;
  return true;
}
void GameObject::SetActive(bool b) { activeSelf = b; }
void GameObject::setActive(bool b) { SetActive(b); }
void GameObject::SetActiveRecursively(bool b) {
  activeSelf = b;
  for (Transform* t : transform->children()) t->gameObject->SetActiveRecursively(b);
}
template <class T> static T* FindComp(GameObject* g) { for (Component* c : g->components) if (T* t = dynamic_cast<T*>(c)) return t; return nullptr; }
Renderer* GameObject::renderer() { return FindComp<Renderer>(this); }
Camera* GameObject::camera() { return FindComp<Camera>(this); }
Collider* GameObject::collider() { return FindComp<Collider>(this); }
Animation* GameObject::animation() { return FindComp<Animation>(this); }
GameObject* GameObject::Find(const std::string& n) {
  for (GameObject* g : g_gameObjects) if (g->activeInHierarchy() && g->name == n) return g;
  return nullptr;
}

// ------------------------------------------------------------------------------------------------ Transform
static Vector3 Inv(Vector3 s) { return Vector3(s.x != 0 ? 1.f / s.x : 0, s.y != 0 ? 1.f / s.y : 0, s.z != 0 ? 1.f / s.z : 0); }

Vector3 Transform::position() const {
  Vector3 p = localPosition;
  for (const Transform* t = parent_; t; t = t->parent_) p = t->localPosition + t->localRotation * Vector3::Scale(p, t->localScale);
  return p;
}
Quaternion Transform::rotation() const {
  Quaternion q = localRotation;
  for (const Transform* t = parent_; t; t = t->parent_) q = t->localRotation * q;
  return q;
}
Vector3 Transform::lossyScale() const {
  Vector3 s = localScale;
  for (const Transform* t = parent_; t; t = t->parent_) s = Vector3::Scale(s, t->localScale);
  return s;
}
static Vector3 InverseTransformPoint(const Transform* t, Vector3 p) {
  if (t->parent()) p = InverseTransformPoint(t->parent(), p);
  return Vector3::Scale(Quaternion::Inverse(t->localRotation) * (p - t->localPosition), Inv(t->localScale));
}
void Transform::setPosition(Vector3 p) { localPosition = parent_ ? InverseTransformPoint(parent_, p) : p; }
void Transform::setRotation(Quaternion q) { localRotation = parent_ ? Quaternion::Inverse(parent_->rotation()) * q : q; }
Vector3 Transform::eulerAngles() const { return rotation().eulerAngles(); }
void Transform::setEulerAngles(Vector3 d) { setRotation(Quaternion::Euler(d)); }
Vector3 Transform::localEulerAngles() const { return localRotation.eulerAngles(); }
void Transform::setLocalEulerAngles(Vector3 d) { localRotation = Quaternion::Euler(d); }
void Transform::Translate(float x, float y, float z) { Translate(Vector3(x, y, z)); }
void Transform::Translate(Vector3 v) { localPosition = localPosition + localRotation * v; }
void Transform::Rotate(float x, float y, float z) { localRotation = localRotation * Quaternion::Euler(x, y, z); }
void Transform::LookAt(Vector3 target, Vector3 up) { setRotation(Quaternion::LookRotation(target - position(), up)); }
Matrix4x4 Transform::localToWorldMatrix() const {
  Matrix4x4 m = Matrix4x4::TRS(localPosition, localRotation, localScale);
  for (const Transform* t = parent_; t; t = t->parent_) m = Matrix4x4::TRS(t->localPosition, t->localRotation, t->localScale) * m;
  return m;
}
Matrix4x4 Transform::worldToLocalMatrix() const {
  // inverse of a TRS chain: S^-1 R^-1 T^-1, innermost first
  Matrix4x4 m = Matrix4x4::identity();
  for (const Transform* t = this; t; t = t->parent_) {
    Matrix4x4 inv = Matrix4x4::TRS(Vector3(), Quaternion::Inverse(t->localRotation), Inv(t->localScale)) *
                    Matrix4x4::TRS(Vector3() - t->localPosition, Quaternion::identity, Vector3::one);
    m = m * inv;
  }
  return m;
}
void Transform::SetParent(Transform* p, bool keepWorld) {
  if (p == parent_) return;
  Vector3 wp = position(), ws = lossyScale(); Quaternion wr = rotation();
  if (parent_) parent_->children_.erase(std::remove(parent_->children_.begin(), parent_->children_.end(), this), parent_->children_.end());
  parent_ = p;
  if (p) p->children_.push_back(this);
  if (keepWorld) {
    localPosition = p ? InverseTransformPoint(p, wp) : wp;
    localRotation = p ? Quaternion::Inverse(p->rotation()) * wr : wr;
    Vector3 ps = p ? p->lossyScale() : Vector3::one;
    localScale = Vector3::Scale(ws, Inv(ps));
  }
}

}  // namespace miniunity
