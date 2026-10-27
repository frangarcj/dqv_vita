// game/BattleStatusLayout.cpp -- see BattleStatusLayout.hpp.
#include "game/BattleStatusLayout.hpp"

#include <algorithm>
#include <cmath>
#include "game/Layout.hpp"
#include "game/UiCameras.hpp"
#include "platform/cfg.hpp"
#include "utils/logger.h"

namespace {
class StatusPlacer : public Component {
public:
  // The status boxes / labels stay exactly where and how big they are in the portrait layout (top of the panel). Only the face icons can be enlarged
  // (cfg battle_face_scale, default 100 = off): they grow upwards from the top of their own box, centred on it. There is NO room above them (the icon already
  // starts at the top edge of the screen), so any value > 100 is clipped by the screen top - see 07_LANDSCAPE.md §11.
  Transform* root = nullptr; int frames = 4; float faceScale = 1.f; bool init = false; bool faceDone[4] = {};
  void Update() override {
    if (!root || init) return;
    init = true;
    for (int i = 0; i < frames && i < root->childCount(); i++) {
      Transform* f = root->GetChild(i);
      for (Transform* c : f->children())        // the face icon = the child built at z = -15.5 (Sub_BattleUpStatus: menuParts2->Build(4, 0, 57 + num, 0, -15.5)), no TextMesh
        if (!faceDone[i] && std::fabs(c->localPosition.z + 15.5f) < 0.2f && !c->gameObject->GetComponent<TextMesh>()) {
          faceDone[i] = true;                    // about its own centre in x, keeping its bottom edge (28.8 units high icon)
          c->localScale = Vector3(c->localScale.x * faceScale, c->localScale.y, c->localScale.z * faceScale);
          c->localPosition = Vector3(c->localPosition.x, c->localPosition.y, c->localPosition.z + 14.4f * (faceScale - 1.f));
        }
    }
  }
};
}  // namespace

namespace BattleStatusLayout {
bool Enabled() { return Layout::Wide() && Layout::GetBattleLayout() != Layout::BattleLayout::Band; }
void Attach(Transform* root, int memberFrames) {
  float fs = std::min(300, std::max(100, Cfg::GetInt("battle_face_scale", 100))) / 100.f;
  if (fs <= 1.001f) return;                                    // default: nothing to do
  StatusPlacer* p = root->gameObject->AddComponent<StatusPlacer>();
  p->root = root; p->frames = memberFrames; p->faceScale = fs;
}
}  // namespace BattleStatusLayout
