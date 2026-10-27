// game/Riseup.hpp -- OWNER: WP5a  [HEADER-FIRST STUB: declarations are the contract, bodies in Riseup.cpp are stubs]
// C# source of truth: re/cs_out/Assembly-CSharp/Riseup.cs   (translate line by line, keep names; see README "Conventions")
#pragma once
#include <string>
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class Riseup {
public:
  bool m_billboard_request = false; Material* m_material = nullptr;
  explicit Riseup(int no);
  void Release();
  void SetPosition(Vector3 p);
  void SetBillboard();
  static void SystemInit();
};
