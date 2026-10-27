// game/Spotlight.hpp -- OWNER: WP6  [HEADER-FIRST STUB: declarations are the contract, bodies in Spotlight.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/Spotlight.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class Spotlight {
public:
  static void Create(bool torch, float x, float y, float z);
  static void SetSideColor(float r, float g, float b, float a);
  static void SetLightColor(float r, float g, float b, float a);
  static void SetSize(int radius);
  static void SetVisible(bool v);
  static void Release();
};
