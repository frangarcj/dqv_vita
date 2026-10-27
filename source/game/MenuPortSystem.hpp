// game/MenuPortSystem.hpp -- OWNER: WP4a.  Port of MenuPortSystem.cs: the MenuPort mailbox (02 §D) and its per-frame processing.
// SystemInit / ResetNativePacket / Send / Receive buffers are the C# verbatim; LateUpdate currently only does the first thing
// internalUpdate() does: UnityRenderEvent(1) (text-canvas upload). The port message dispatch (CreateMenuPort, NoticeReceive...) is WP4a work.
#pragma once
#include <vector>
#include "miniunity.hpp"
using namespace miniunity;

class MenuPortSystem : public Component {
public:
  static short s_unityBuffer[128];        // host -> native
  static short s_nativeBuffer[2048];      // native -> host
  static void SystemInit();               // NativeCall.MenuPortInit(32, unity, 128, native, 2048) + spawns the component
  static void ResetNativePacket();
  static void Send(short port, const std::vector<short>& prms);        // verbatim MenuPortSystem.Send
  void LateUpdate() override;             // internalUpdate(): UnityRenderEvent(1); if ((Global.Flag & 0x30000) != 0) return; ...dispatch (TODO WP4a)
  static int s_framesRendered;
};
