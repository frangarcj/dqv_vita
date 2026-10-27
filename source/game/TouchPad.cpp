// game/TouchPad.cpp -- OWNER: WP3. See TouchPad.hpp.
#include "game/TouchPad.hpp"
#include "game/Global.hpp"
#include "platform/vita_input.hpp"
#include "utils/logger.h"

int TouchPad::m_press = 0, TouchPad::m_toggle = 0, TouchPad::m_externalToggle = 0, TouchPad::s_prevPress = 0;
bool TouchPad::m_bToggleESC = false;

void TouchPad::SetPadBlink(bool) {}
void TouchPad::SetPosPadSize(int, int) {}
void TouchPad::SetInputMode(int) {}
void TouchPad::AdjustCameraOrtho() {
  GameObject* g = GameObject::Find("MenuCamera");
  Camera* c = g ? g->camera() : nullptr;
  if (c) c->orthographicSize = 225.f * (1.f / c->aspect());
}

void TouchPad::Update() {
  // factUpdate(): press = held bits | tap; toggle = rising edge | external; gated by FLAG_FADE|SCREEN_EFFECT|PAUSE|CLEANER (06 §3)
  const vita_input::State& s = vita_input::GetState();
  int press = s.held;
  int toggle = ((s_prevPress ^ press) & press) | s.tapToggle | m_externalToggle;
  m_externalToggle = 0;
  if ((Global::Flag & 0x30003) != 0) { press = 0; toggle = 0; }
  s_prevPress = press;
  m_press = press; m_toggle = toggle;
  m_bToggleESC = s.escapeDown;
}
