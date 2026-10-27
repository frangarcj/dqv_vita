// game/BlinkMapSymbol.hpp -- OWNER: WP5c (written by WP4 because the ShopMap screen needs it).  Port of BlinkMapSymbol.cs: blinking red squares on the mini town map.
#pragma once
#include "game/MenuPort.hpp"
#include "game/MeshMaker.hpp"
#include "miniunity.hpp"
using namespace miniunity;

class BlinkMapSymbol : public Component {
public:
  void SetParameter(MenuPort::Param prm);
  void OnDestroy() override { m_uol.Destroy(); }
  void Update() override;
private:
  UnityOBJList m_uol;
  float m_blinkRate = 0.5f;
  Material* m_mat = nullptr;
};
