// game/Fade.hpp -- OWNER: WP5a  [HEADER-FIRST STUB: declarations are the contract, bodies in Fade.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/Fade.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class Fade {
public:
  static void SystemInit();
  static void SetLayer(int layer);
  static void SetFadeOutColor(int frames, Color c);
  static void SetFadeOutWhite(int frames);
  static void SetFadeOutBlack(int frames);
  static void SetFadeIn(int frames);
  static bool IsEnd();
};
