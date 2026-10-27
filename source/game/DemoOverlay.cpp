#include "game/DemoOverlay.hpp"
#include "miniunity.hpp"
#include "utils/logger.h"

using namespace miniunity;

namespace DemoOverlay {

void Create() {
  GameObject* camGo = new GameObject("DemoCamera");
  Camera* cam = camGo->AddComponent<Camera>();
  cam->orthographic = true; cam->orthographicSize = Screen::height * 0.5f; cam->nearClipPlane = 0.3f; cam->farClipPlane = 1000.f;
  cam->clearFlags = CameraClearFlags::Color; cam->backgroundColor = Color(0.07f, 0.10f, 0.24f, 1.f);   // dark blue: shows the 408x544 surface against the black pillars
  cam->depth = -100.f; cam->cullingMask = 1 << 12;
  Object::DontDestroyOnLoad(camGo);

  Texture* tex = Resources::Load<Texture>("boot/retro5_copyright");
  GameObject* q = GameObject::CreatePrimitive(PrimitiveType::Quad);
  q->name = "DemoCopyright";
  q->layer = 12;
  float w = (float)Screen::width;                                       // fit the logical width
  float h = tex && tex->width ? w * (float)tex->height / (float)tex->width : 36.f;
  q->transform->localPosition = Vector3(0.f, 0.f, 10.f);
  q->transform->localScale = Vector3(w, h, 1.f);
  Material* m = new Material(Shader::Find("Custom/Picture"));
  m->mainTexture = tex;
  m->color = Color::white;
  q->renderer()->setMaterial(m);
  Object::DontDestroyOnLoad(q);
  l_info("DemoOverlay: copyright quad %.0fx%.0f (texture %s)", w, h, tex ? "loaded" : "MISSING");
}

}  // namespace DemoOverlay
