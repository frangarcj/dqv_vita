// game/BackColor.hpp -- OWNER: WP5a  [HEADER-FIRST STUB: declarations are the contract, bodies in BackColor.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/BackColor.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class BackColor {
public:
  static void SystemInit();
  static void SetColor(Color up, Color down);
  static void SetColor(Color c);
};
