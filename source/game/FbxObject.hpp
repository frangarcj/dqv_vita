// game/FbxObject.hpp -- OWNER: WP5b  [HEADER-FIRST STUB: declarations are the contract, bodies in FbxObject.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/FbxObject.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class FbxObject {
public:
  explicit FbxObject(int no);
  void Release();
  void SetRotation(Vector3 r);
  void SetVisible(bool v);
  void SetScale(Vector3 s);
  void SetColor(Color c);
  void SetPosition(Vector3 p);
  void PlayAnimation(int seq);
  bool IsEndAnimation();
};
