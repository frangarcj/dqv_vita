// game/Chara.hpp -- OWNER: WP5a  [HEADER-FIRST STUB: declarations are the contract, bodies in Chara.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/Chara.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class Chara {
public:
  GameObject* m_chara = nullptr; bool m_billboard_request = false; Material* m_material = nullptr;
  explicit Chara(int no);
  void Release();
  void SetPosition(Vector3 p);
  void SetColor(Color c);
  void SetScale(float s);
  void SetPattern(int x, int y);
  void SetTexture(int pose);
  void SetVisible(bool v);
  void SetFieldPosition(Vector3 p);
  void SetFieldMode();
  void SetShadowVisible(bool v);
  void SetSeparateShadow(bool v);
  void SetShadowPosition(Vector3 p);
  void SetShadowAlpha(float a);
  void SetFieldShadowPosition(Vector3 p);
  void SetSleepPose(bool v);
  void SetSleepDir(int dir);
  void SetBillboard();
  static void SystemInit();
  static void SetSleepNear(int defNear, int offset);
  static void SetPriorityShader();
  static void SetPriorityShader(int prio);
  static void UpdateBillboardShadows();
};
