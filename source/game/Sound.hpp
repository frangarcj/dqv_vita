// game/Sound.hpp -- OWNER: WP3  [HEADER-FIRST STUB: declarations are the contract, bodies in Sound.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/Sound.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class Sound {
public:
  static int s_bgmState;
  static void SystemInit();
  static void SystemUpdate();
  static void SystemPause(bool pause);
  static void SystemQuit();
  static void PlaySE(int no);
  static void StopSE(int no);
  static void PlayBGM(int v);
  static void StopBGM(int v);
  static void SetVolumeSE(float v);
  static void SetVolumeBGM(float v);
};
