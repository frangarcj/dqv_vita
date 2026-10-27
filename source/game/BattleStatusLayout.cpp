// game/BattleStatusLayout.cpp -- see BattleStatusLayout.hpp.
#include "game/BattleStatusLayout.hpp"

#include <algorithm>
#include <cmath>
#include "game/Layout.hpp"
#include "game/UiCameras.hpp"
#include "platform/cfg.hpp"
#include "utils/logger.h"

namespace {
constexpr int kLayer = UiCameras::kStatusLayer;
constexpr float kPpu = 544.f / 600.f;            // surface pixels per UI unit (the 408x544 tablet canvas: 450 x 600 units)
constexpr float kFrameW = 111.f;                 // Sub_BattleUpStatus: frame pitch in UI units

class StatusPlacer : public Component {
public:
  Transform* root = nullptr; int frames = 4; float scale = 1.5f, faceScale = 1.7f; Vector3 origin; bool init = false;
  void Update() override {
    if (!root) return;
    if (!init) {                                   // first frame: the parts are built and anchored (eIndent) -> remember the anchor, move everything to the status layer
      init = true;
      origin = root->localPosition;
      UiCameras::Retag(root, kLayer);
      for (int i = 0; i < frames && i < root->childCount(); i++) {
        Transform* f = root->GetChild(i);
        for (Transform* c : f->children())        // the face icon = the child built at z = -15.5 (Sub_BattleUpStatus: menuParts2->Build(4, 0, 57 + num, 0, -15.5)), no TextMesh
          if (!faceDone[i] && std::fabs(c->localPosition.z + 15.5f) < 0.2f && !c->gameObject->GetComponent<TextMesh>()) {
            faceDone[i] = true;                  // enlarge about its own centre; faces grow upwards (28.8 units high icon)
            c->localScale = Vector3(c->localScale.x * faceScale, c->localScale.y, c->localScale.z * faceScale);
            c->localPosition = Vector3(c->localPosition.x, c->localPosition.y, c->localPosition.z + 14.4f * (faceScale - 1.f));
          }
      }
      UiCameras::Status();
    }
    int n = 0;
    for (int i = 0; i < frames && i < root->childCount(); i++) if (root->GetChild(i)->gameObject->activeSelf) n = i + 1;
    n = std::max(n, 1);
    float W = n * kFrameW * scale;
    float visW = (float)(Layout::SurfaceW() - Layout::UiW());                       // world area beside the panel
    float visibleCentrePx = Layout::PanelLeft() ? Layout::UiW() + visW * 0.5f : visW * 0.5f;
    // frames hang at local x0 + 111 i (x0 = -225: the root is anchored at the screen centre); centre the visible n frames over the world area
    float x0 = root->GetChild(0)->localPosition.x, centreLocal = x0 + n * kFrameW * 0.5f;
    float xLeft = (visibleCentrePx - Layout::SurfaceW() * 0.5f) / kPpu - scale * centreLocal;
    root->localScale = Vector3(scale, 1.f, scale);
    root->localPosition = Vector3(xLeft, origin.y, origin.z - 8.f);
    if (dbg++ < 3) { Vector3 p = root->position(); Transform* f0 = root->GetChild(0); Transform* f1 = root->childCount() > 1 ? root->GetChild(1) : f0;
      l_info("BattleStatus: n=%d W=%d xLeft=%d origin=(%d,%d,%d) world=(%d,%d,%d) f0x=%d f1x=%d f0z=%d", n, (int)W, (int)xLeft, (int)origin.x, (int)origin.y, (int)origin.z, (int)p.x, (int)p.y, (int)p.z, (int)f0->position().x, (int)f1->position().x, (int)f0->position().z); }
  }
  bool faceDone[4] = {}; int dbg = 0;
};
}  // namespace

namespace BattleStatusLayout {
bool Enabled() { return Layout::Wide() && Layout::GetBattleLayout() != Layout::BattleLayout::Band; }
void Attach(Transform* root, int memberFrames) {
  StatusPlacer* p = root->gameObject->AddComponent<StatusPlacer>();
  p->root = root; p->frames = memberFrames;
  p->scale = std::min(250, std::max(100, Cfg::GetInt("battle_status_scale", 150))) / 100.f;
  p->faceScale = std::min(300, std::max(100, Cfg::GetInt("battle_face_scale", 170))) / 100.f;
}
}  // namespace BattleStatusLayout
