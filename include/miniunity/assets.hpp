// miniunity/assets.hpp -- Texture / Material / Mesh / Shader / Font / Resources / TextAsset / AnimationClip.
// OWNER: WP1 (data classes, Resources + pack glue)   WP2 (Shader table, RenderTexture, Font/TextMesh glyph data, GL upload)
#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include "miniunity/object.hpp"

namespace miniunity {

enum class TextureFormat { Alpha8=1, ARGB4444=2, RGB24=3, RGBA32=4, ARGB32=5, RGB565=7, RGBA4444=13, ETC_RGB4=34 };   // Unity enum values
enum class FilterMode { Point=0, Bilinear=1, Trilinear=2 }; enum class TextureWrapMode { Repeat=0, Clamp=1 };
class Texture : public Object { public: int width=0,height=0; FilterMode filterMode=FilterMode::Bilinear; TextureWrapMode wrapMode=TextureWrapMode::Repeat; virtual unsigned GetNativeTextureID() const{return 0;} };
class Texture2D : public Texture { public:
  // Used for: 512x512 Alpha8 message canvas (native writes via glTexSubImage2D!), 256x256 ARGB32 + 1024x1024 RGB24 map images (SetPixels32+Apply)
  Texture2D(int w,int h,TextureFormat f,bool mipmap=false);
  ~Texture2D();
  Texture2D() : format(TextureFormat::RGBA32) {}        // for FromPack
  TextureFormat format; void SetPixels32(const Color32*,int n); void Apply(bool mipmaps=false);
  unsigned GetNativeTextureID() const override { return glId; }      // the REAL GL texture name
  // pack-backed textures (Resources.Load): pixels straight from the DQTX blob. fmt = DQV_TF_* (1 A8, 2 RGB565, 3 RGBA4444, 4 RGBA8888)
  static Texture2D* FromPack(const char* name, int w, int h, int packFormat, int wrap, int filter, int origFormat, const void* pixels);
  unsigned glId = 0; int packFormat = 0; int origFormat = 0;                    // origFormat: Unity TextureFormat of the source asset (RGBA32 vs RGB24 decides fld_atest/fld_normal)
  void ApplySampler();                                                          // pushes filterMode/wrapMode to GL (WP2)
};
class RenderTexture : public Texture { public: RenderTexture(int w,int h,int depthBits); ~RenderTexture(); /* FBO: color texture + depth */
  unsigned GetNativeTextureID() const override { return colorTex; }
  unsigned fbo = 0, colorTex = 0, depthRb = 0; };
class Shader : public Object { public: static Shader* Find(const std::string& name);   // "Custom/Chara", "BackColor", "Custom/Capture"... maps to a ShaderDesc in the table (04_SHADERS.md)
  int id = -1; /* index into the 51-entry table (engine/shaders.cpp) */ };
class Material : public Object { public:
  Material(Shader*); Material(const Material& cloneOf);            // `new Material(other)`
  Shader* shader; Color color = Color::white; Texture* mainTexture = nullptr; int renderQueue = -1;   // -1 = shader default; setters: `m->renderQueue = 3000+prio`
  void SetTextureOffset(const char* prop, Vector2); void SetTextureScale(const char* prop, Vector2); void SetColor(const char* prop, Color);   // props: _MainTex, _Color, _OrgColor, _Brightness(float), _LDir/_LColor/_Ambient/_Emission (ImdShadeChara) -> SetFloat/SetVector for those
  void SetFloat(const char*,float); void SetVector(const char*,float,float,float,float);
  Vector2 mainTextureOffset, mainTextureScale = Vector2(1,1); };
class Mesh : public Object { public:
  std::vector<Vector3> vertices; std::vector<Vector2> uv; std::vector<Color> colors; std::vector<Color32> colors32; std::vector<Vector3> normals;
  std::vector<std::vector<int>> subTriangles; int subMeshCount() const { return (int)subTriangles.size(); }  void SetSubMeshCount(int n){ subTriangles.resize(n); }   // C# `mesh.subMeshCount = n`
  void SetTriangles(const std::vector<int>& t, int sub=0){ if (sub >= (int)subTriangles.size()) subTriangles.resize(sub+1); subTriangles[sub] = t; }
  void SetTriangles(const int* t,int n,int sub=0){ SetTriangles(std::vector<int>(t,t+n), sub); }
  std::vector<int> triangles() const { return subTriangles.empty() ? std::vector<int>() : subTriangles[0]; }
  void Clear(){ vertices.clear(); uv.clear(); colors.clear(); colors32.clear(); normals.clear(); subTriangles.clear(); }
  void Optimize(){} void MarkDynamic(){} void RecalculateBounds(); Bounds bounds;
  /* skinned: boneWeights/bindposes live in SkinnedMesh (WP1/WP5b), only for the 49 fbx prefabs */ };
class Font : public Object { public:   // static bitmap fonts (Unity "Font" with m_CharacterRects): SE-GARRIR (EN, 218 glyphs, 256x256 A8), GMaruGoPro-M(JA 9911), FOTK-YDHopeL(KO), FZHTK_TL(TC), FZHTK_SL(SC)
  struct CharInfo { int index; Rect uv; Rect vert; float width; bool flipped; };   // verbatim from CharacterRects
  std::vector<CharInfo> chars; Material* material = nullptr; Texture2D* texture = nullptr; float lineSpacing = 0, ascent = 0, fontSize = 0, pixelScale = 0.1f;
  bool GetCharacterInfo(uint16_t ch, CharInfo& out) const; };
struct TextAsset : Object { std::vector<uint8_t> bytes; std::string text() const { return std::string(bytes.begin(), bytes.end()); } };

struct Resources {
  static Object* Load(const std::string& path);                // case-insensitive, path without extension except ".fld/.map/.bin/.tim/.tm2" assets (see re/arch/resources_paths.txt)
  template<class T> static T* Load(const std::string& path) { return dynamic_cast<T*>(Load(path)); }    // T in {Texture2D, Texture, TextAsset, Transform(prefab root), GameObject(prefab), Font}
  static void UnloadAsset(Object*); static void UnloadUnusedAssets();
  static bool Init(const char* packDir);                        // opens the pack (engine/pack_glue.cpp)
};

enum class WrapMode { Once=1, Loop=2, PingPong=4, Default=0, ClampForever=8, Clamp=1 };
struct AnimationClip : Object { float length = 0; WrapMode wrapMode = WrapMode::Default; /* curves: per bone path -> position/rotation/scale keys; converter-provided */ };
struct AnimationState { WrapMode wrapMode = WrapMode::Default; float time = 0, speed = 1, weight = 1; };

}  // namespace miniunity
