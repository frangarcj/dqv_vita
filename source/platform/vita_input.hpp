/*
 * vita_input.hpp -- physical input -> the game's input model (WP3, docs 06).
 *
 *  - SceCtrl (buttons, sticks) -> the native pad word (bits of GameUpdate(press, toggle), 01 §2)
 *  - front touch (1920x1088 raw) -> logical-surface coordinates (bottom-left origin) -> Input.touches[0] with Unity phases
 *  - Start -> Input.GetKeyDown(Escape) (quit dialog flow); Select -> pointer-cursor toggle (TODO)
 *
 * Poll() runs once per rendered frame (30 Hz) before the Update() pass; TouchPad.Update() (game/TouchPad.cpp) turns the
 * result into TouchPad.m_press / m_toggle exactly where the C# factUpdate() did.
 */
#pragma once
#include <cstdint>

namespace vita_input {

// native pad bits (GameUpdate)
enum PadBits : int {
  PAD_U = 0x1, PAD_D = 0x2, PAD_L = 0x4, PAD_R = 0x8,
  PAD_ROT_L = 0x10, PAD_ROT_R = 0x20, PAD_ROT_RESET = 0x30,
  PAD_ANY = 0x100,            // tap anywhere (native converts a lone 0x100 toggle to A)
  PAD_A = 0x200, PAD_B = 0x400, PAD_X = 0x800, PAD_Y = 0x1000,
};

struct State {
  int held = 0;               // pad word of this frame (buttons + sticks)
  int tapToggle = 0;          // PAD_ANY on the frame a finger is released without having moved
  bool escapeDown = false;    // Start pressed this frame
  bool pointerToggle = false; // Select pressed this frame (pointer cursor, TODO)
};

void Init();
void Poll();                  // fills Input.touches / touchCount / escapeDown and State()
const State& GetState();

// 06 §2: raw front-panel coordinates (0..1919, 0..1087) -> logical surface pixels, origin bottom-left. False if outside the surface.
bool TouchToLogical(int rawX, int rawY, float* lx, float* ly);

}  // namespace vita_input
