// game/Layout.hpp -- landscape prototype (re/arch/07_LANDSCAPE.md).  Compile with -DDQVN_LANDSCAPE=ON (CMake option) -> 960x544 logical surface.
// Everything the portrait build derives from "Camera.aspect" is split in two:
//   * UI (MenuCamera, eIndent, MenuMessage tablet flag, InputName): a 408x544 panel (aspect 0.75 = the game's own "tablet" layout), rect-clipped, placed at the right
//     of the surface (cfg land_ui=right|left);
//   * world (MainCamera, FieldCamera, DSSA ortho camera): `Aspect()` keeps the VERTICAL extent of the 0.75 tablet layout (341 world units tall) and widens the
//     horizontal one; the world rect is the whole surface (cfg land_world=full, UI panel overlays it) or the part left of the panel (land_world=split).
// With cfg land_naive=1 the old formulas (real camera aspect) are used everywhere, to show what breaks.
// Portrait build: every function is the identity / full rect, behaviour unchanged.
#pragma once
#include "config.h"
#include "miniunity.hpp"
#include "platform/cfg.hpp"

namespace Layout {
#ifdef DQVN_LANDSCAPE
constexpr bool kLandscape = true;
constexpr float kPanelW = 408.f, kPanelH = 544.f, kDesignAspect = kPanelW / kPanelH;   // 0.75
inline bool Naive() { static int v = Cfg::GetInt("land_naive", 0); return v != 0; }
inline bool PanelLeft() { static int v = Cfg::Get("land_ui", "right") == "left"; return v != 0; }
inline bool SplitWorld() { static int v = Cfg::Get("land_world", "full") == "split"; return v != 0; }
// normalised (0..1, origin bottom-left) rect of the UI panel and of the world view
inline miniunity::Rect UiRect() {
  if (Naive()) return miniunity::Rect(0.f, 0.f, 1.f, 1.f);
  float w = kPanelW / DQV_LOGICAL_W; return miniunity::Rect(PanelLeft() ? 0.f : 1.f - w, 0.f, w, 1.f);
}
inline miniunity::Rect WorldRect() {
  if (Naive() || !SplitWorld()) return miniunity::Rect(0.f, 0.f, 1.f, 1.f);
  float w = kPanelW / DQV_LOGICAL_W; return miniunity::Rect(PanelLeft() ? w : 0.f, 0.f, 1.f - w, 1.f);
}
// aspect used for the VERTICAL extent of world/UI layouts (what the C# reads from Camera.aspect)
inline float Aspect(float cameraAspect) { return Naive() ? cameraAspect : kDesignAspect; }
#else
constexpr bool kLandscape = false;
constexpr bool Naive() { return false; }
constexpr float kDesignAspect = 0.75f;
inline miniunity::Rect UiRect() { return miniunity::Rect(0.f, 0.f, 1.f, 1.f); }
inline miniunity::Rect WorldRect() { return miniunity::Rect(0.f, 0.f, 1.f, 1.f); }
inline float Aspect(float cameraAspect) { return cameraAspect; }
#endif
}  // namespace Layout
