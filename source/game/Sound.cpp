// game/Sound.cpp -- OWNER: WP3  [STUB]. See Sound.hpp.
#include "game/Sound.hpp"
#include "game/stub.hpp"
#include "config.h"
#include "native/asset_manager.h"
#include "native/native_bridge.hpp"
#include "native/sdlib_bridge.hpp"

int Sound::s_bgmState = 0;

void Sound::SystemInit() {
  // Sound.InitializePlugin(): SdSoundSystem_Create(""), then both timers (16 ms, priority -1). The mixer runs in sdlib's own update thread +
  // the OpenSL ES callback (vitasdk libOpenSLES, 32 kHz, compat/bionic.c). TODO(WP3): the rest of Sound.SystemInit (SoundControl lists, banks).
  if (!SdLib::Bind()) return;
  int r = SdLib::Create("");
  l_info("SdSoundSystem_Create -> %d", r);
  if (r < 0) return;
  SdLib::StartTimerMSEC(16, -1);
  SdLib::StartTimerVSYNC(16, -1);
  // self-test of the AAssetManager shim with the exact call libsdlib makes for BGM streaming: NULL manager, "<obb>/sound/<name>.akb"
  if (AAsset* a = AAssetManager_open(nullptr, OBB_PATH "/sound/BGM01.akb", 1)) {
    unsigned char hdr[4] = {};
    AAsset_read(a, hdr, 4);
    l_info("AAssetManager_open(NULL, \"%s/sound/BGM01.akb\") -> length %ld, magic %02x%02x%02x%02x", OBB_PATH, (long)AAsset_getLength(a), hdr[0], hdr[1], hdr[2], hdr[3]);
    AAsset_close(a);
  } else l_error("AAssetManager_open on the OBB failed");
  // snd_vol.dat: 1179 floats read through libdq5core's FileReadAllBytes (tests the OBB path of the data layer)
  void* vol = NativeCall::FileReadAllBytes("sound/snd_vol.dat");
  l_info("FileReadAllBytes(sound/snd_vol.dat) -> %p%s", vol, vol ? "" : " (NULL!)");
  if (vol) { const float* f = (const float*)vol; l_info("snd_vol[0..2] = %.3f %.3f %.3f", f[0], f[1], f[2]); NativeCall::FreeFileMemory(vol); }
}
void Sound::SystemUpdate() { DQV_STUB();  }
void Sound::SystemPause(bool pause) { DQV_STUB();  }
void Sound::SystemQuit() { DQV_STUB();  }
void Sound::PlaySE(int no) { DQV_STUB();  }
void Sound::StopSE(int no) { DQV_STUB();  }
void Sound::PlayBGM(int v) { DQV_STUB();  }
void Sound::StopBGM(int v) { DQV_STUB();  }
void Sound::SetVolumeSE(float v) { DQV_STUB();  }
void Sound::SetVolumeBGM(float v) { DQV_STUB();  }
