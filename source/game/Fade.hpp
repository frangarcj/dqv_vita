// game/Fade.hpp -- OWNER: WP5a.  [WP3 wrote the first full port because FLAG_FADE (Global.Flag bit 0) gates the whole pad/touch input: hand over to WP5a as is]
// C# source of truth: re/cs_out/Assembly-CSharp/Fade.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class Fade : public Component {
public:
  static void SystemInit();
  static void SetLayer(int layer);
  static void SetFadeOutColor(int frames, Color c);
  static void SetFadeOutWhite(int frames);
  static void SetFadeOutBlack(int frames);
  static void SetFadeIn(int frames);
  static bool IsEnd();
  static void SetFadeInBlack(int frames);
  static void SetFadeInWhite(int frames);
  void Awake() override;
  void Update() override;
  static void SetFadePriority(int layer, int priority);   // [WP4a] used by MenuMessage.SetCanvasMesh (weak stub in game/ui_weak_stubs.cpp; WP5a overrides)
};
