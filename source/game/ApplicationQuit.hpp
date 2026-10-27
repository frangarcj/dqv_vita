// game/ApplicationQuit.hpp -- OWNER: WP3  [HEADER-FIRST STUB: declarations are the contract, bodies in ApplicationQuit.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/ApplicationQuit.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class ApplicationQuit {
public:
  static void SystemInit(const std::string& quitmsg);
  static void OpenQuitDialog();
  static int GetQuitDialogResult();
  static void ForceQuit();
  static void Create();                              // [WP4a] ApplicationQuit.Create(): quit dialog from MenuPort cmd 999 / ESC (weak stub in game/ui_weak_stubs.cpp; WP3 overrides)
};
