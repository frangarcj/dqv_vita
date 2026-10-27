#include "platform/vita_input.hpp"

#include <cmath>
#include <psp2/ctrl.h>
#include <psp2/touch.h>

#include "config.h"
#include "miniunity.hpp"
#include "utils/logger.h"

using namespace miniunity;

namespace vita_input {

static State g_state;
static unsigned g_prevButtons;
// touch state machine (06 §2)
static bool g_active;            // a finger is "down" from the game's point of view
static bool g_pendingEnd;        // tap shorter than a frame: Ended is emitted next frame
static Vector2 g_pos, g_prevPos, g_beganPos;
static float g_moved;

void Init() {
  sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
  sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
  sceTouchEnableTouchForce(SCE_TOUCH_PORT_FRONT);
}

bool TouchToLogical(int rawX, int rawY, float* lx, float* ly) {
  float sx = (float)(rawX / 2), sy = (float)(rawY / 2);           // display pixels (integer division: raw 1087 -> 543), origin top-left
  float x = (sx - DQV_VIEW_X0);
  float y = (float)(DQV_LOGICAL_H - 1) - (sy - DQV_VIEW_Y0);      // Unity origin bottom-left
  if (lx) *lx = x;
  if (ly) *ly = y;
  return x >= 0 && x < DQV_LOGICAL_W && y >= 0 && y < DQV_LOGICAL_H;
}

// 8-way direction from a stick vector (deadzone 56/128, 22.5 degree sectors like c_padDirTable)
static int StickDirs(int dx, int dy /* dy: +down as on the hardware */) {
  if (dx * dx + dy * dy < 56 * 56) return 0;
  float a = std::atan2((float)-dy, (float)dx) * 57.29578f;      // 0 = right, 90 = up
  if (a < 0) a += 360.f;
  int sector = (int)((a + 22.5f) / 45.f) & 7;                    // 0 R, 1 UR, 2 U, 3 UL, 4 L, 5 DL, 6 D, 7 DR
  static const int table[8] = { PAD_R, PAD_U | PAD_R, PAD_U, PAD_U | PAD_L, PAD_L, PAD_D | PAD_L, PAD_D, PAD_D | PAD_R };
  return table[sector];
}

static void PollPad() {
  SceCtrlData pad;
  if (sceCtrlPeekBufferPositive(0, &pad, 1) <= 0) { g_state.held = 0; return; }
  unsigned b = pad.buttons;
  int held = 0;
  if (b & SCE_CTRL_UP) held |= PAD_U;
  if (b & SCE_CTRL_DOWN) held |= PAD_D;
  if (b & SCE_CTRL_LEFT) held |= PAD_L;
  if (b & SCE_CTRL_RIGHT) held |= PAD_R;
  held |= StickDirs((int)pad.lx - 128, (int)pad.ly - 128);
  if (b & SCE_CTRL_LTRIGGER) held |= PAD_ROT_L;
  if (b & SCE_CTRL_RTRIGGER) held |= PAD_ROT_R;
  if ((b & SCE_CTRL_LTRIGGER) && (b & SCE_CTRL_RTRIGGER)) held |= PAD_ROT_RESET;
  if (b & SCE_CTRL_R3) held |= PAD_ROT_RESET;                     // reset camera to north
  int rx = (int)pad.rx - 128;
  if (rx > 56) held |= PAD_ROT_R; else if (rx < -56) held |= PAD_ROT_L;
  if (b & SCE_CTRL_CROSS) held |= PAD_A;                          // confirm (swap with Circle: TODO config `confirm=circle`)
  if (b & SCE_CTRL_CIRCLE) held |= PAD_B;                         // cancel / talk
  if (b & SCE_CTRL_TRIANGLE) held |= PAD_X;                       // command menu
  if (b & SCE_CTRL_SQUARE) held |= PAD_Y;                         // area map
  g_state.held = held;
  g_state.escapeDown = (b & SCE_CTRL_START) && !(g_prevButtons & SCE_CTRL_START);
  g_state.pointerToggle = (b & SCE_CTRL_SELECT) && !(g_prevButtons & SCE_CTRL_SELECT);
  g_prevButtons = b;
}

static void PollTouch() {
  // sceTouchRead returns every sample since the last call (up to N): a down+up between two frames is not lost
  SceTouchData td[8];
  int n = sceTouchRead(SCE_TOUCH_PORT_FRONT, td, 8);
  bool sawDown = false, downNow = false;
  Vector2 firstDown, last = g_pos;
  for (int s = 0; s < n; s++) {
    bool d = td[s].reportNum > 0;
    float lx, ly;
    if (d) {
      bool inside = TouchToLogical(td[s].report[0].x, td[s].report[0].y, &lx, &ly);
      if (inside || g_active) {
        if (!sawDown && !g_active) firstDown = Vector2(lx, ly);
        sawDown = true; last = Vector2(lx, ly);
      } else d = false;                    // a touch that Began in the pillars never starts a game touch
    }
    downNow = d;
  }
  g_state.tapToggle = 0;
  Input::touchCount = 0;
  Touch& t = Input::touches[0];
  float dt = Time::deltaTime;
  if (g_pendingEnd) {                      // second half of a sub-frame tap
    g_pendingEnd = false; g_active = false;
    t.phase = TouchPhase::Ended; t.position = g_pos; t.deltaPosition = Vector2(); t.deltaTime = dt; t.tapCount = 1; Input::touchCount = 1;
    if (g_moved < 8.f) g_state.tapToggle = PAD_ANY;
    return;
  }
  if (!g_active) {
    if (!sawDown) return;
    g_active = true; g_pos = firstDown; g_prevPos = firstDown; g_beganPos = firstDown; g_moved = 0;
    t.phase = TouchPhase::Began; t.position = g_pos; t.deltaPosition = Vector2(); t.deltaTime = dt; t.tapCount = 1; Input::touchCount = 1;
    if (!downNow) { g_pendingEnd = true; if (last.x != g_pos.x || last.y != g_pos.y) g_pos = last; }
    return;
  }
  // finger was down at the previous frame
  g_prevPos = g_pos;
  if (downNow) g_pos = last;
  Vector2 delta = g_pos - g_prevPos;
  g_moved = std::fmax(g_moved, (g_pos - g_beganPos).magnitude());
  t.position = g_pos; t.deltaPosition = delta; t.deltaTime = dt; t.tapCount = 1; Input::touchCount = 1;
  if (downNow) {
    t.phase = (delta.x != 0.f || delta.y != 0.f) ? TouchPhase::Moved : TouchPhase::Stationary;
  } else {
    t.phase = TouchPhase::Ended; g_active = false;
    if (g_moved < 8.f) g_state.tapToggle = PAD_ANY;      // released without moving => native maps toggle 0x100 to A
  }
}

void Poll() {
  PollPad();
  PollTouch();
  Input::escapeDown = g_state.escapeDown;
}

const State& GetState() { return g_state; }

}  // namespace vita_input
