// game/MenuPortHost.cpp -- OWNER: WP3. See MenuPortHost.hpp.
#include "game/MenuPortHost.hpp"

#include "game/ApplicationQuit.hpp"
#include "game/Global.hpp"
#include "game/MenuPortSystem.hpp"
#include "game/Sound.hpp"
#include "game/TouchPad.hpp"
#include "utils/logger.h"

namespace MenuPortHost {

bool s_pump = true;
static Stats s_stats;
const Stats& GetStats() { return s_stats; }

bool Receive(int port, Message& out) {
  short* b = MenuPortSystem::s_nativeBuffer;
  if (port < 0 || port >= 32 || b[port] == 0) return false;
  int o = b[port];
  int len = b[o];
  if (o < 65 || len < 0 || o + 1 + len > 2047) { b[port] = 0; l_error("MenuPortHost: corrupt native->host message (port %d offset %d len %d): list dropped", port, o, len); return false; }
  out.port = port; out.len = len; out.payload = &b[o + 1];
  b[port] = b[o + 1 + len];       // head = next
  return true;
}

bool HandleSystemCommand(const short* p, int len) {
  if (len < 2) return false;
  switch (p[1]) {
    case 4: if (len > 2) Sound::SetVolumeSE(p[2] / 25 - 1); return true;
    case 5: if (len > 2) Sound::SetVolumeBGM(p[2] / 25 - 1); return true;
    case 8: if (len > 3) TouchPad::SetPosPadSize(p[2], p[3]); return true;
    case 9: if (len > 2) TouchPad::SetInputMode(p[2]); return true;
    case 999: ApplicationQuit::Create(); return true;
  }
  return false;
}

static void Trace(const Message& m) {
  static unsigned seen[96]; static int nseen;
  unsigned h = (unsigned)m.port * 2654435761u;
  for (int i = 0; i < m.len && i < 4; i++) h = h * 31 + (unsigned short)m.payload[i];
  for (int i = 0; i < nseen; i++) if (seen[i] == h) return;
  if (nseen >= 96) return;
  seen[nseen++] = h;
  const short* p = m.payload; int n = m.len;
  l_info("MenuPort native->host: port %d len %d [%d %d %d %d %d %d]", m.port, n, n > 0 ? p[0] : 0, n > 1 ? p[1] : 0, n > 2 ? p[2] : 0, n > 3 ? p[3] : 0, n > 4 ? p[4] : 0, n > 5 ? p[5] : 0);
}

void Pump() {
  if (!s_pump) return;
  if ((Global::Flag & 0x30000) != 0) return;           // like internalUpdate: nothing is consumed while paused / cleaning
  Message m;
  while (Receive(0, m)) {
    s_stats.messages++; s_stats.perPort[0]++;
    Trace(m);
    if (m.len >= 2) {
      int port = m.payload[0], cmd = m.payload[1];
      if (cmd == 1 && m.len >= 4) { s_stats.opened++; l_info("MenuPort: open port %d category %d type %d", port, m.payload[2], m.payload[3]); }
      else if (cmd == 2) { s_stats.closed++; l_info("MenuPort: close port %d", port); }
      else if (!HandleSystemCommand(m.payload, m.len) && cmd != 3) l_warn("MenuPort: port-0 command %d not handled", cmd);
    }
  }
  for (int port = 1; port < 32; port++)
    while (Receive(port, m)) { s_stats.messages++; s_stats.perPort[port]++; Trace(m); }
}

}  // namespace MenuPortHost
