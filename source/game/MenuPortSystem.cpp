// game/MenuPortSystem.cpp -- OWNER: WP4a. See MenuPortSystem.hpp. C# source: MenuPortSystem.cs
#include "game/MenuPortSystem.hpp"
#include "game/Global.hpp"
#include "native/native_bridge.hpp"
#include "utils/logger.h"

short MenuPortSystem::s_unityBuffer[128];
short MenuPortSystem::s_nativeBuffer[2048];
int MenuPortSystem::s_framesRendered = 0;

short* dqv_menu_unity_buffer() { return MenuPortSystem::s_unityBuffer; }
short* dqv_menu_native_buffer() { return MenuPortSystem::s_nativeBuffer; }

void MenuPortSystem::SystemInit() {
  NativeCall::MenuPortInit(32, s_unityBuffer, 128, s_nativeBuffer, 2048);
  GameObject* go = new GameObject("MenuPortSystem");
  go->AddComponent<MenuPortSystem>();
  // MenuPort.s_frameCounter = 0;
}
void MenuPortSystem::ResetNativePacket() { NativeCall::MenuPortResetNativePacket(s_unityBuffer, s_nativeBuffer); }

void MenuPortSystem::Send(short port, const std::vector<short>& prms) {
  short num = s_unityBuffer[64];
  short num2 = s_unityBuffer[32 + port];
  s_unityBuffer[(s_unityBuffer[port] != 0 && num2 != 0) ? num2 : port] = num;
  s_unityBuffer[num++] = (short)prms.size();
  for (size_t i = 0; i < prms.size(); i++) s_unityBuffer[num++] = prms[i];
  s_unityBuffer[32 + port] = num;
  s_unityBuffer[num] = 0;
  s_unityBuffer[64] = (short)(num + 1);
}

void MenuPortSystem::LateUpdate() {
  // MenuPortSystem.internalUpdate(): "ALWAYS calls UnityRenderEvent(1) first (even when paused)" (01 §1)
  NativeCall::UnityRenderEvent(1);
  s_framesRendered++;
  if ((Global::Flag & 0x30000) != 0) return;
  // TODO(WP4a): process native->unity messages: port 0 system commands (02 §D table), then ports 1..31 (NoticeReceive + Update(pushState, ray)).
}
