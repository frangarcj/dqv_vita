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

// Debug aid (phase A): log native->host messages the first time a (port, first payload shorts) combination shows up. The messages are NOT
// consumed (WP4a implements Receive + the port classes): after a few hundred frames the 2048-short buffer fills up if native keeps sending.
static void DebugDumpNativeMessages() {
  static unsigned seen[64]; static int nseen;
  const short* b = MenuPortSystem::s_nativeBuffer;
  for (int p = 0; p < 32; p++) {
    for (int o = b[p], guard = 0; o != 0 && guard < 64; guard++) {
      int len = b[o];
      if (len < 0 || o + 1 + len > 2047) break;
      unsigned h = (unsigned)p * 2654435761u;
      for (int i = 0; i < len && i < 6; i++) h = h * 31 + (unsigned short)b[o + 1 + i];
      bool known = false;
      for (int i = 0; i < nseen; i++) if (seen[i] == h) known = true;
      if (!known && nseen < 64) {
        seen[nseen++] = h;
        l_info("MenuPort native->host: port %d len %d payload [%d %d %d %d %d %d] (frame %d)", p, len, len > 0 ? b[o + 1] : 0, len > 1 ? b[o + 2] : 0, len > 2 ? b[o + 3] : 0,
               len > 3 ? b[o + 4] : 0, len > 4 ? b[o + 5] : 0, len > 5 ? b[o + 6] : 0, Time::frameCount);
      }
      o = b[o + 1 + len];
    }
  }
}

void MenuPortSystem::LateUpdate() {
  // MenuPortSystem.internalUpdate(): "ALWAYS calls UnityRenderEvent(1) first (even when paused)" (01 §1)
  NativeCall::UnityRenderEvent(1);
  s_framesRendered++;
  if ((Global::Flag & 0x30000) != 0) return;
  DebugDumpNativeMessages();
  // TODO(WP4a): process native->unity messages: port 0 system commands (02 §D table), then ports 1..31 (NoticeReceive + Update(pushState, ray)).
}
