// game/ui_weak_stubs.cpp -- OWNER: WP4a.  WEAK default definitions of the few cross-WP entry points the UI framework calls, so WP4a builds and runs before
// those packages land.  The owners provide the strong definitions in their own files (a strong symbol silently overrides these):
//   TouchPad::GetPressRay (WP3), ApplicationQuit::Create (WP3), Fade::SetFadePriority (WP5a),
//   dqv_CreateEndrollPort / dqv_CreateSlimeTouchPort (WP6: `return new EndrollPort(port, type);`), dqv_CreateNetConnection (WP6).
#include "game/ApplicationQuit.hpp"
#include "game/Fade.hpp"
#include "game/MenuPort.hpp"
#include "game/TouchPad.hpp"
#include "utils/logger.h"

#define WEAK __attribute__((weak))

// ray from the MenuCamera through the first touch (Unity: TouchPad.m_pressRay)
WEAK bool TouchPad::GetPressRay(Ray& ray) {
  if (Input::touchCount <= 0) return false;
  static Camera* cam; static GameObject* go;
  if (!go || !cam) { go = GameObject::Find("MenuCamera"); cam = go ? go->camera() : nullptr; }
  if (!cam) return false;
  ray = cam->ScreenPointToRay(Vector3(Input::touches[0].position.x, Input::touches[0].position.y, 0.f));
  return true;
}

WEAK void ApplicationQuit::Create() { l_warn("STUB ApplicationQuit::Create() (MenuPort cmd 999 / ESC)"); }
WEAK void Fade::SetFadePriority(int, int) {}

WEAK MenuPort* dqv_CreateEndrollPort(short port, short type) { l_warn("STUB EndrollPort(port %d, type %d) (WP6)", (int)port, (int)type); return nullptr; }
WEAK MenuPort* dqv_CreateNetConnection(short port) { l_warn("STUB NetConnection(port %d) (WP6)", (int)port); return nullptr; }
WEAK MenuPort* dqv_CreateSlimeTouchPort(short port, short type) { l_warn("STUB SlimeTouchPort(port %d, type %d) (WP6)", (int)port, (int)type); return nullptr; }
