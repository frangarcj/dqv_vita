/*
 * unity_boot.c -- Unity 4.7.2 (libunity.so) boot.                  *** STUB, owned by the Unity agent ***
 *
 * What the Java side (UnityPlayer / UnityPlayerNativeActivity, class com.unity3d.player) does on
 * Android and that has to be reproduced here, in order:
 *   System.loadLibrary("main") -> ANativeActivity_onCreate (libmain.so) / JNI_OnLoad
 *   System.loadLibrary("unity") -> JNI_OnLoad (libunity.so, already called by main.c)
 *   UnityPlayer.nativeInit(...) / nativeSetExtras / nativeSetSurface / nativeRender ... (JNI natives
 *   registered by libunity's JNI_OnLoad via RegisterNatives -- see java.c to capture them)
 * TODO(unity): EGL/GLES2 surface via reimpl/egl.c + vitaGL, audio via OpenSLES (sdlib) and FMOD
 * (libunity's FMODAudioDevice JNI), input (FalsoNDK AInput/ASensor), data (OBB/assets).
 */
#include "utils/logger.h"
#include "loader.h"

int unity_boot(void) {
    l_info("unity_boot: stub (nothing called after JNI_OnLoad yet)");
    return 0;
}
