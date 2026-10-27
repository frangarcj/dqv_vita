// miniunity/object.hpp -- Object / Component / Transform / GameObject.     OWNER: WP1 (engine core)
//
// Translation conventions (C# -> C++), all porters follow them:
//   null                    -> nullptr                       `X x = go.GetComponent<X>()` -> `X* x = go->GetComponent<X>()`
//   obj.transform.parent=p  -> obj->transform->SetParent(p)  (keepWorld=true like Unity 4's setter: world TRS preserved)
//   properties              -> public fields where trivially stored (localPosition, localScale, localRotation, color, enabled, layer, name, ...)
//                              and get/set method pairs only where Unity computes (position(), setPosition(), rotation(), eulerAngles(), ...)
//   string                  -> std::string ; arrays -> std::vector<T> ; List<T> -> std::vector<T> ; Dictionary -> std::unordered_map
//   delegates               -> std::function ; IEnumerator -> miniunity::Coroutine (C++20, co_yield 0 / co_yield WaitForSeconds(x))
//   Object.Destroy(o)       -> Object::Destroy(o) deferred to end of frame; DestroyImmediate immediate.
//   Debug.Log               -> Debug::Log(fmt,...)
#pragma once
#include <string>
#include <vector>
#include <typeinfo>
#include "miniunity/math.hpp"
#include "miniunity/coroutine.hpp"

namespace miniunity {

class GameObject; class Transform; class Renderer; class MeshRenderer; class MeshFilter; class Camera; class Collider; class Animation; class TextMesh;
class Material; class Mesh; class Texture; class Texture2D; class Shader; class Font;

struct Object { std::string name; virtual ~Object(){}
  static void Destroy(Object*, float t=0); static void DestroyImmediate(Object*); static void DontDestroyOnLoad(Object*);
  static Object* Instantiate(Object* original);                                   // deep clone of GameObject/Transform hierarchies; Materials/Meshes of renderers are cloned lazily like Unity (renderer.material instance)
  uint32_t instanceId=0; bool destroyed=false; bool dontDestroyOnLoad=false; };

class Component : public Object { public: GameObject* gameObject=nullptr; Transform* transform() const; GameObject* go() const{return gameObject;}
  Renderer* renderer() const; Camera* camera() const; Collider* collider() const; Animation* animation() const;  // legacy shortcuts used by the C# (`.renderer`, `.camera` ...)
  virtual void Awake(){} virtual void Start(){} virtual void Update(){} virtual void LateUpdate(){} virtual void OnDestroy(){}
  virtual void OnRenderImage(Texture* /*src*/, Texture* /*dst*/){}
  virtual void OnApplicationPause(bool){} virtual void OnApplicationQuit(){}
  // C# `IEnumerator Start()`: override StartCo() (and HasCoStart() -> true); the engine runs it like Unity does (first MoveNext where Start would run)
  virtual bool HasCoStart() const { return false; }
  virtual Coroutine StartCo() { co_return; }
  void StartCoroutine(Coroutine c);               // C# `StartCoroutine(Foo())`: bound to this component (stops when it is destroyed / its GameObject is inactive)
  bool enabled = true;
  bool startCalled = false; };

class Transform : public Component { public:
  Vector3 localPosition; Quaternion localRotation; Vector3 localScale = Vector3::one;     // plain fields (55+25+11 uses in the C#)
  Transform* parent() const { return parent_; } void SetParent(Transform* p, bool keepWorld=true);   // C# `t.parent = p`
  int childCount() const { return (int)children_.size(); } Transform* GetChild(int i) const { return children_[i]; }
  /* range-for support: for (Transform* c : t->children()) */ const std::vector<Transform*>& children() const { return children_; }
  Vector3 position() const; void setPosition(Vector3); Quaternion rotation() const; void setRotation(Quaternion);
  Vector3 lossyScale() const;
  Vector3 eulerAngles() const; void setEulerAngles(Vector3); Vector3 localEulerAngles() const; void setLocalEulerAngles(Vector3);
  void Translate(float x,float y,float z);       // relative to self (Space.Self)
  void Translate(Vector3 v);
  void Rotate(float x,float y,float z);          // Space.Self, applies Quaternion.Euler(x,y,z) on the right
  void LookAt(Vector3 target, Vector3 up = Vector3::up);
  Matrix4x4 localToWorldMatrix() const;           // computed on demand (WP1 may add dirty-flag caching)
  Matrix4x4 worldToLocalMatrix() const;
  int GetChildCount() const{return childCount();}
 private: Transform* parent_ = nullptr; std::vector<Transform*> children_; };

class GameObject : public Object { public:
  int layer = 0; std::string tag; bool activeSelf = true; Transform* transform = nullptr;
  GameObject(); explicit GameObject(const std::string& name); ~GameObject();
  bool activeInHierarchy() const;
  bool active() const{return activeInHierarchy();}  void setActive(bool b);        // C# `go.active = b` == SetActive(b)  (Unity 4 obsolete alias)
  void SetActive(bool b);                                                           // sets activeSelf only; children inherit
  void SetActiveRecursively(bool b);                                                // sets activeSelf of self AND all descendants (Unity 4 behaviour)
  template<class T> T* AddComponent() { T* c = new T(); AttachComponent(c); return c; }      // runs Awake() immediately
  template<class T> T* GetComponent() { for (Component* c : components) if (T* t = dynamic_cast<T*>(c)) return t; return nullptr; }
  // **Unity 4 default skips inactive GameObjects (and their subtrees)** - FldObject relies on it
  template<class T> void GetComponentsInChildren(std::vector<T*>& out, bool includeInactive=false) {
    if (!includeInactive && !activeSelf) return;
    for (Component* c : components) if (T* t = dynamic_cast<T*>(c)) out.push_back(t);
    for (Transform* ch : transform->children()) ch->gameObject->GetComponentsInChildren<T>(out, includeInactive); }
  Renderer* renderer(); Camera* camera(); Collider* collider(); Animation* animation();
  static GameObject* CreatePrimitive(int primitiveType /*PrimitiveType::Quad only*/);
  static GameObject* Find(const std::string&);
  std::vector<Component*> components;               // engine-owned, creation order (Transform first)
  void AttachComponent(Component* c); };
enum PrimitiveType { Quad = 5 };

}  // namespace miniunity
