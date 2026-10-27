// game/MenuPortHost.hpp -- OWNER: WP3.  The platform side of the MenuPort mailbox (02 §D): a verbatim reader of the native->host buffer and the handlers of the
// port-0 system commands that belong to WP3 classes (4/5 sound volume, 8/9 TouchPad, 999 quit dialog).
//
// WP4 contract:  MenuPortSystem's own port-0 dispatcher (internalUpdate) should call  MenuPortHost::HandleSystemCommand(param, len)  for cmds it does not own
// (it returns true when handled: 4, 5, 8, 9, 999) and set  MenuPortHost::s_pump = false  as soon as it consumes the buffer itself.  Until then Pump() (called by
// MainLoop.Update right after GameUpdate) drains every port so the 2048-short buffer can never fill up, and logs the traffic (first sight of each message shape).
#pragma once
#include <cstdint>

namespace MenuPortHost {

extern bool s_pump;                                 // true: Pump() consumes the native->host buffer (default); WP4 sets false when MenuPortSystem takes over
struct Message { int port = 0; int len = 0; const short* payload = nullptr; };   // payload = buf[o+1 .. o+len]
bool Receive(int port, Message& out);               // MenuPortSystem.Receive(port): pops the head message of that port; false if none
bool HandleSystemCommand(const short* param, int len);   // param = [port, cmd, ...] of a port-0 message
void Pump();
struct Stats { unsigned messages = 0, perPort[32] = {}; unsigned opened = 0, closed = 0; };
const Stats& GetStats();

}  // namespace MenuPortHost
