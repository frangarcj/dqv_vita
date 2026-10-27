// game/FldObject.hpp -- OWNER: WP5b  [HEADER-FIRST STUB: declarations are the contract, bodies in FldObject.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/FldObject.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class FldObject {
public:
  struct MapEtc { Color bg_color; }; struct MapObj { Transform* model = nullptr; }; MapObj m_map_objs[64];
  void Load(const std::string& mapName);
  void Term();
  void Update();
  void SetDispScale(float x, float y, float z);
  MapEtc GetMapEtc();
  void SetCommonAnimation(int id, int mode);
  int IsCommonAnimationEnd(int id);
  void SetEventAnimation(int id);
  int GetEventAnimationNum();
  void SetCameraNo(int no, int opt);
  void SetMapObjAlpha(int id, int alpha, int keepPriority);
  void SetMapObjPos(int id, Vector3 p);
  void SetMapObjRot(int id, Vector3 r);
  void SetMapObjOnOff(int id, int onOff);
  void calculateExecSepia();
  void FixProblems(int id);
  void SetMaterialColor(Color c);
};
