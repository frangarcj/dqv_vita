// miniunity/components.hpp -- built-in components.
// OWNER: WP1: MeshFilter, colliders, Animation.   WP2: Renderer, MeshRenderer, TextMesh, Camera (and the render loop that consumes them).
#pragma once
#include "miniunity/assets.hpp"

namespace miniunity {

class Renderer : public Component { public: bool castShadows=false, receiveShadows=false;      // `enabled` comes from Component
  Material* material();                       // returns instance (clones shared material on first access, like Unity)
  void setMaterial(Material*); std::vector<Material*> materials(); void setMaterials(const std::vector<Material*>&);
  Material* sharedMaterial = nullptr; void setSharedMaterial(Material*);
  std::vector<Material*> mats;                // all materials (index = submesh); mats[0] == sharedMaterial / the instance
  bool materialIsInstance = false; };
class MeshFilter : public Component { public: Mesh* mesh(); /* instance copy on first access */ void setMesh(Mesh*); Mesh* sharedMesh = nullptr; bool meshIsInstance = false; };
class MeshRenderer : public Renderer {};
class TextMesh : public Component { public:   // see 03_MINI_UNITY.md "TextMesh"
  std::string text; Font* font = nullptr; float characterSize=1; float lineSpacing=1; int fontSize=0; int anchor/*TextAnchor*/=0; int alignment/*TextAlignment*/=0; bool richText=true; int fontStyle=0; Color color=Color::white; float offsetZ=0; float tabSize=4;
  void Awake() override;                       // WP2: like Unity's RequireComponent, adds the MeshRenderer (engine/textmesh.cpp)
  ~TextMesh();                                 // WP2: generated glyph mesh + the parameters it was built from (copies start with an empty cache)
  struct Cache { void* p = nullptr; Cache() {} Cache(const Cache&) {} Cache& operator=(const Cache&) { return *this; } } cache;
};
enum class CameraClearFlags { Skybox=1, Color=2, Depth=3, Nothing=4 };
class Camera : public Component { public:
  bool orthographic=false; float orthographicSize=100, fieldOfView=60, nearClipPlane=0.3f, farClipPlane=1000; float depth=0; int cullingMask=-1;
  CameraClearFlags clearFlags=CameraClearFlags::Skybox; Color backgroundColor; Rect rect=Rect(0,0,1,1); RenderTexture* targetTexture=nullptr;
  float aspect() const;                       // = (pixelWidth/pixelHeight) of the camera rect unless overridden (UNVERIFIED rect-aware; see doc)
  void setProjectionMatrix(const Matrix4x4&); Matrix4x4 projectionMatrix();       // custom projection set by SceneCamera.Update
  void ResetProjectionMatrix() { hasCustomProjection = false; }
  Rect pixelRect() const; void setPixelRect(Rect);
  Ray ScreenPointToRay(Vector3 screenPos) const;      // origin = point on near plane (ortho: z irrelevant, origin.z taken from screenPos.z in RawPads), direction = forward
  Vector3 WorldToScreenPoint(Vector3) const; Vector3 WorldToViewportPoint(Vector3) const; Vector3 ScreenToWorldPoint(Vector3) const;
  void Render();                                // immediate render of this camera's layers into targetTexture (or screen) - used by Capture
  static Camera* main(); static Camera* mainCamera(){return main();}       // first enabled camera tagged "MainCamera"
  Matrix4x4 customProjection{}; bool hasCustomProjection = false; };
class Collider : public Component { public: virtual bool Raycast(const Ray&, RaycastHit* hit, float maxDist) const = 0; };
class BoxCollider : public Collider { public: Vector3 center, size; bool isTrigger=false; bool Raycast(const Ray&, RaycastHit*, float) const override; };
class SphereCollider : public Collider { public: Vector3 center; float radius=0.5f; bool Raycast(const Ray&, RaycastHit*, float) const override; };
class MeshCollider : public Collider { public: Mesh* sharedMesh=nullptr; /* triangle raycast; UI frames are axis-aligned quads so a bounds test is acceptable */ bool Raycast(const Ray&, RaycastHit*, float) const override; };
class Animation : public Component { public: AnimationClip* clip = nullptr; bool isPlaying() const; bool Play(const std::string& name); void CrossFade(const std::string&, float t); void PlayQueued(const std::string&); AnimationState& operator[](const std::string&);
  std::unordered_map<std::string, AnimationState> states; };
// WP2: Graphics.Blit for OnRenderImage (Sepia): draws the full-screen quad of `mat`'s shader over the current camera target (Blit(src,dst,mat) with
// dst == the camera target). `src` is the engine's screen-copy RenderTexture handed to OnRenderImage; it is filled from the target on demand.
struct Graphics { static void Blit(Texture* src, Texture* dst, Material* mat); };
// MonoBehaviour-like game scripts derive from Component and are created with AddComponent<T>()

}  // namespace miniunity
