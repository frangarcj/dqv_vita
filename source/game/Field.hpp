// game/Field.hpp -- OWNER: WP5c  [HEADER-FIRST STUB: declarations are the contract, bodies in Field.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/Field.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class Field {
public:
  static Quaternion m_objRot;                  // C# Field.m_objRot (Field.Init sets eulerAngles (90,0,0)); defined here so Chara/MeshChara can use it before WP5c
  static void Init();
  static void Release();
  static void SetPosition(float x, float y);
  static void SetIndexList(int startX, int startY, int width, const std::vector<int>& tiles);
  static void SetSymbol(int id, int pic, float x, float y, float alpha);
  static void SetSymbolVisible(int id, bool show);
  static void SetSymbolScale(int id, float s);
  static void SetSymbolPrio(int id, float prio);
  static void SetFloatingObject(GameObject* o);
  static void SetScale(float s);
  static void SetColor(Color c);
};
