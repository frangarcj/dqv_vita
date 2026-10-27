// game/TouchPad.hpp -- OWNER: WP3.  Port of TouchPad.cs, reduced to what the Vita needs (06 §3): the pad word that reaches GameUpdate(press, toggle).
// The C# virtual pad (ring, rotate bar, 4 on-screen buttons) is NOT drawn when physical buttons are used; Set*/Adjust* calls are accepted.
// TODO(WP3/WP4): pointer cursor (Select), full ePadState touch machine for MenuPort buttons (needs Camera.ScreenPointToRay + colliders), ray API for MenuPortSystem.
#pragma once
#include "miniunity.hpp"
using namespace miniunity;

class TouchPad : public Component {
public:
  static int m_press, m_toggle, m_externalToggle;   // GameUpdate(m_press, m_toggle)
  static bool m_bToggleESC;
  static void SetPadBlink(bool on);
  static void AdjustCameraOrtho();                   // MenuCamera.orthographicSize = 225 / aspect
  static void SetPosPadSize(int pos, int size);
  static void SetInputMode(int mode);
  static bool GetPressRay(Ray& ray);                 // [WP4a] true while a touch is down: ray from MenuCamera through it (weak default in game/ui_weak_stubs.cpp; WP3 overrides)
  void Update() override;                            // factUpdate()
private:
  static int s_prevPress;
};
