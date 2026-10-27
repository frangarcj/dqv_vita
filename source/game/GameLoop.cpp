// game/GameLoop.cpp -- OWNER: WP3. Engine bring-up and the 30 Hz frame loop (docs 01 §1, 05 §0):
//   input poll -> Update (TouchPad, MainLoop: GameUpdate) -> coroutines -> LateUpdate (MenuPortSystem: UnityRenderEvent) -> render -> present (swap interval 2).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <psp2/kernel/clib.h>
#include "config.h"
#include "game/DemoOverlay.hpp"
#include "game/Levels.hpp"
#include "miniunity.hpp"
#include "native/packet_recorder.hpp"
#include "platform/vita_input.hpp"
#include "utils/logger.h"

using namespace miniunity;

// ux0:data/dqv/dqvn<slot>.cfg  (written by tools/run_vita3k.sh)   shot_frames=300,600,900  -> ask Vita3K for a screenshot of those frames
static std::vector<unsigned> g_shotFrames;
static void LoadCfg() {
  FILE* f = fopen(RUN_CFG_PATH, "r");
  if (!f) return;
  char line[256];
  while (fgets(line, sizeof(line), f)) {
    if (strncmp(line, "shot_frames=", 12) == 0)
      for (char* p = line + 12; *p;) { g_shotFrames.push_back((unsigned)strtoul(p, &p, 10)); while (*p == ',' || *p == ' ') p++; if (*p == '\n' || *p == '\r') break; }
  }
  fclose(f);
}

int dqv_game_run() {
  if (!Engine::Init(DQV_LOGICAL_W, DQV_LOGICAL_H, DQV_VIEW_X0, DQV_VIEW_Y0, false)) return -1;
  l_success("Engine::Init: logical surface %dx%d at (%d,%d)", DQV_LOGICAL_W, DQV_LOGICAL_H, DQV_VIEW_X0, DQV_VIEW_Y0);
  Resources::Init(PACK_PATH);
  vita_input::Init();
  PacketRecorder::Init();
  LoadCfg();

  Engine::SetLevelBuilder(Levels::Build);
  DemoOverlay::Create();
  Levels::Build("mainData");                         // scene 0: Main Camera + Boot

  unsigned frame = 0;
  while (!Application::quitRequested) {
    vita_input::Poll();
    Engine::BeginFrame();
    Engine::RunUpdate();
    Engine::RunLateUpdate();
    Engine::Render();
    Engine::Present();
    Engine::EndFrame();
    ++frame;
    for (unsigned sf : g_shotFrames)
      if (sf == frame) { char msg[64]; snprintf(msg, sizeof(msg), "VITA3K_SCREENSHOT dqvn" DQVN_SLOT_STR "_f%05u", frame); sceClibPrintf("%s\n", msg); l_info("screenshot requested at frame %u", frame); }
    if ((frame % 300) == 0) l_info("frame %u (%.1f s)", frame, Time::time);
  }
  Engine::Shutdown();
  return 0;
}
