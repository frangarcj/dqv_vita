/*
 * java.h -- Java/JNI side of the port: FalsoJNI tables (java.c) + the UnityPlayer.java boot sequence.
 */
#ifndef DQV_JAVA_H
#define DQV_JAVA_H

#ifdef __cplusplus
extern "C" {
#endif

/* After jni_init(): fill the static String fields, protect them from DeleteGlobalRef. */
void dqv_java_init(void);

/* Reproduce UnityPlayer.java: nativeFile(apk), nativeFile(obb), ... nativeResume. 0 = ok. */
int  dqv_unity_player_boot(void);
/* One iteration of the UnityMain loop (nativeRender). 0 = Unity asked to quit. */
int  dqv_unity_player_frame(void);
void dqv_unity_player_pause(void);
void dqv_unity_player_resize(void);   /* repeat nativeResize once the engine runs */
void dqv_unity_player_resume(void);
void dqv_unity_player_quit(void);

#ifdef __cplusplus
}
#endif
#endif
