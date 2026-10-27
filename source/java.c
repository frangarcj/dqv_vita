/*
 * java.c -- FalsoJNI implementation for Dragon Quest V (Unity 4.7.2f1 + Mono 2.6.5,
 *                 com.square_enix.android_googleplay.dq5 v1.0.3)
 *
 * Analysis, addresses and
 * rationale: re/REPORT_JNI_DATA.md.  Everything here is derived from
 *   - libunity.so  (RegisterNatives tables + the Java classes/methods/fields its jni:: proxies look up)
 *   - UnityPlayer.java / OverrideUnityPlayerNativeActivity.java (jadx)
 *   - the C# code (Assembly-CSharp*, AndroidJavaClass/Object users)
 *
 * WHAT THIS FILE PROVIDES
 *   1. FalsoJNI method/field tables (name-keyed!  FalsoJNI ignores the class and the receiver object)
 *   2. dqv_java_init()          -- call once after jni_init(), before any libunity code runs
 *   3. dqv_unity_player_boot()  -- reproduces UnityPlayer.java's startup call sequence
 *      dqv_unity_player_frame() -- one iteration of the "UnityMain" thread loop (nativeRender)
 *      dqv_unity_player_pause()/quit()
 *   4. dqv_fmod_*              -- optional emulation of org.fmod.FMODAudioDevice (AudioTrack pull model)
 *
 * NAME-ONLY KEYING: methods that exist on several Java classes with the same name share one
 * implementation, so each implementation below is written to be correct for every use that was found
 * (comments say which).  Receiver-dependent answers are done with tiny global state (see getPath()).
 *
 * OBJECT REFERENCES: DeleteGlobalRef() free()s anything but 0x42424242/0x69696969, and Unity's jni::
 * proxies Delete* refs freely, so every non-string "object" returned here is FAKE_OBJ.  Strings
 * returned by methods are fresh NewStringUTF()s; the static String fields are protected from
 * DeleteGlobalRef by the wrapper installed in dqv_java_init().
 */

#include <falso_jni/FalsoJNI.h>
#include <falso_jni/FalsoJNI_Impl.h>
#include <falso_jni/FalsoJNI_Logger.h>

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>

#include "config.h"
#include "loader.h"
#include "java.h"
#include "utils/logger.h"

#define FAKE_OBJ ((jobject)0x69696969)

/* ---- hooks the rest of the port may override (weak defaults below) ---- */
void dqv_on_set_screen_size(int w, int h, int fullscreen);      /* UnityPlayer.setScreenSize */
void dqv_on_trigger_resize(void);                               /* UnityPlayer.triggerResizeCall */
void dqv_on_kill(void);                                         /* UnityPlayer.kill (Application.Quit) */
void dqv_on_restart_fmod(void);                                 /* UnityPlayer.restartFMODAudioDevice */
void dqv_on_fmod_audio_track_initialized(void);                 /* FMODAudioDevice.audioTrackInitialized */
/* UnityAndroidDialog.ShowDialog: return 1 = OK/yes (RESULT_OK), 2 = cancel/no (RESULT_CANCEL).
 * Default: log + 2 (so the "quit?" dialog never quits by accident).  Must not return 0. */
int  dqv_show_dialog(const char *title, const char *msg, const char *yes, const char *no);

__attribute__((weak)) void dqv_on_set_screen_size(int w, int h, int fs) { (void)w; (void)h; (void)fs; }
__attribute__((weak)) void dqv_on_trigger_resize(void) {}
__attribute__((weak)) void dqv_on_kill(void) { exit(0); }
__attribute__((weak)) void dqv_on_restart_fmod(void) {}
__attribute__((weak)) void dqv_on_fmod_audio_track_initialized(void) {}
__attribute__((weak)) int  dqv_show_dialog(const char *t, const char *m, const char *y, const char *n) {
    fjni_logv_info("[dqv] ShowDialog(\"%s\", \"%s\", \"%s\", \"%s\") -> auto-answer CANCEL", t ? t : "", m ? m : "", y ? y : "", n ? n : "");
    return 2;
}

/* ================================================================================================
 *  helpers
 * ============================================================================================== */

static jstring jstr(const char *s) { return jni->NewStringUTF(&jni, s ? s : ""); }

/* copy a jstring argument into buf (buf is valid until next call from the same slot) */
static const char *argstr(jstring s, char *buf, size_t n) {
    buf[0] = 0;
    if (!s) return NULL;
    const char *u = jni->GetStringUTFChars(&jni, s, NULL);
    if (u) { snprintf(buf, n, "%s", u); jni->ReleaseStringUTFChars(&jni, s, (char *)u); }
    return buf;
}

/* ================================================================================================
 *  1. UnityPlayer (instance) methods called BY libunity   (receiver = the UnityPlayer global ref)
 *     table in libunity .rodata ~0xa2a8f8: name/sig pairs bound with GetMethodID(UnityPlayer, ...)
 * ============================================================================================== */

/* Location_* : no GPS */
static jboolean Location_IsServiceEnabledByUser(jmethodID id, va_list a) { return JNI_FALSE; }
static void Location_SetDesiredAccuracy(jmethodID id, va_list a) {}          /* (F)V */
static void Location_SetDistanceFilter(jmethodID id, va_list a) {}           /* (F)V */
static void Location_StartUpdatingLocation(jmethodID id, va_list a) {}
static void Location_StopUpdatingLocation(jmethodID id, va_list a) {}

/* (IIZ)V  Screen.SetResolution / Screen.fullScreen.  (-1,-1) = "don't change, just toggle fullscreen" */
static void setScreenSize(jmethodID id, va_list a) {
    int w = va_arg(a, int), h = va_arg(a, int), fs = va_arg(a, int);
    fjni_logv_info("[dqv] UnityPlayer.setScreenSize(%d,%d,%d)", w, h, fs);
    dqv_on_set_screen_size(w, h, fs);
}
static void setHideInputField(jmethodID id, va_list a) {}                    /* (Z)V */
static jobject initCamera(jmethodID id, va_list a) { return NULL; }          /* (IIII)[I  no camera */
static void closeCamera(jmethodID id, va_list a) {}
static jint getNumCameras(jmethodID id, va_list a) { return 0; }
static jboolean isCameraFrontFacing(jmethodID id, va_list a) { return JNI_FALSE; }
static jint getCameraOrientation(jmethodID id, va_list a) { return 0; }
static jint getScreenTimeout(jmethodID id, va_list a) { return 600; }        /* seconds */

/* (Ljava/lang/String;)Z  UnityPlayer.loadLibrary -> System.loadLibrary.  Libs are preloaded by the
 * loader (and their JNI_OnLoad already called); just say yes. */
static jboolean loadLibrary(jmethodID id, va_list a) {
    char b[128]; argstr(va_arg(a, jstring), b, sizeof b);
    fjni_logv_info("[dqv] UnityPlayer.loadLibrary(\"%s\")", b);
    return JNI_TRUE;
}
static void disableLogger(jmethodID id, va_list a) {}
static void triggerResizeCall(jmethodID id, va_list a) { dqv_on_trigger_resize(); }
static jint getSplashMode(jmethodID id, va_list a) { return 1; }             /* settings.xml splash_mode=1 */
static void executeGLThreadJobs(jmethodID id, va_list a) {}                  /* Java job queue: nothing posted */
static void kill_(jmethodID id, va_list a) { dqv_on_kill(); }
static void startActivityIndicator(jmethodID id, va_list a) {}
static void stopActivityIndicator(jmethodID id, va_list a) {}
static void restartFMODAudioDevice(jmethodID id, va_list a) { dqv_on_restart_fmod(); }
static jint getInternetReachability(jmethodID id, va_list a) { return 0; }   /* NotReachable: makes NetConnection (cloud/SQMK) fail fast */
static void showVideoPlayer(jmethodID id, va_list a) {}                      /* (String IIIZII)V  unused by DQ5 */
static void setSoftInputStr(jmethodID id, va_list a) {}
static void hideSoftInput(jmethodID id, va_list a) {}
static void showSoftInput(jmethodID id, va_list a) {}                        /* (String IZZZZ String)V  unused by DQ5 */

/* ================================================================================================
 *  2. android.* / java.* used by libunity's jni:: proxies (lazy; implemented generously)
 * ============================================================================================== */

/* ---- android.content.Context / Activity ---- */
static jobject getIntent(jmethodID id, va_list a)          { return FAKE_OBJ; }
static jobject getExtras(jmethodID id, va_list a)          { return NULL; }   /* Intent.getExtras: no extras */
static void setRequestedOrientation(jmethodID id, va_list a) {}
static jint getRequestedOrientation(jmethodID id, va_list a) { return 1; }    /* SCREEN_ORIENTATION_PORTRAIT */
static jobject getContentResolver(jmethodID id, va_list a) { return FAKE_OBJ; }
static jobject getSharedPreferences(jmethodID id, va_list a) { return FAKE_OBJ; }
static void startActivity(jmethodID id, va_list a) {}                          /* Application.OpenURL: ignored */
static jobject getSystemService(jmethodID id, va_list a)   { return FAKE_OBJ; } /* PowerManager/WindowManager/Vibrator/Telephony/DisplayManager */
static jint checkCallingOrSelfPermission(jmethodID id, va_list a) { return 0; } /* PERMISSION_GRANTED */
static jobject getPackageName(jmethodID id, va_list a)     { return jstr(ANDROID_PACKAGE); }
static jobject getPackageManager(jmethodID id, va_list a)  { return FAKE_OBJ; }
static jobject getApplicationInfo(jmethodID id, va_list a) { return FAKE_OBJ; } /* PackageManager.getApplicationInfo: .metaData=NULL */
static jobject getInstallerPackageName(jmethodID id, va_list a) { return NULL; }
static jobject getInstalledApplications(jmethodID id, va_list a) { return FAKE_OBJ; } /* GetLangages.IsCanOpenScheme (portal button) */
static jint size(jmethodID id, va_list a)                  { return 0; }       /* List.size */

/* java.io.File.getPath: receiver unknown -> return the path of the File most recently produced by
 * getFilesDir()/getCacheDir()/getExternalStorageDirectory() (libunity always calls getX() then
 * getPath() back to back, and memoises the result). */
static const char *g_last_file = ANDROID_FILES_DIR;
static jobject getFilesDir(jmethodID id, va_list a)  { g_last_file = ANDROID_FILES_DIR; return FAKE_OBJ; }
static jobject getCacheDir(jmethodID id, va_list a)  { g_last_file = ANDROID_CACHE_DIR; return FAKE_OBJ; }
static jobject getExternalStorageDirectory(jmethodID id, va_list a) { g_last_file = ANDROID_EXT_DIR; return FAKE_OBJ; }
static jobject getPath(jmethodID id, va_list a)      { return jstr(g_last_file); }
/* Environment.getExternalStorageState: anything != MEDIA_MOUNTED makes libunity fall back to
 * getFilesDir()/getCacheDir() for persistentDataPath/temporaryCachePath (instead of
 * <ext>/Android/data/<pkg>/files).  String.equals() is receiver-less here => always false. */
static jobject getExternalStorageState(jmethodID id, va_list a) { return jstr("removed"); }
static jboolean equals_(jmethodID id, va_list a)     { return JNI_FALSE; }
static jobject getClass_(jmethodID id, va_list a)    { return FAKE_OBJ; }
static jobject getClassLoader(jmethodID id, va_list a) { return FAKE_OBJ; }
static jobject findLibrary(jmethodID id, va_list a)  { return NULL; }          /* native render plugins: none */

/* ---- SharedPreferences / Editor (PlayerPrefs; the game barely uses it, no persistence) ---- */
static jboolean contains(jmethodID id, va_list a)    { return JNI_FALSE; }
static jint getInt(jmethodID id, va_list a)          { (void)va_arg(a, jstring); return va_arg(a, int); }  /* return default */
static jfloat getFloat(jmethodID id, va_list a)      { return 0.0f; }
/* SharedPreferences.getString(key, def) -> def ;  Settings.Secure.getString(resolver, "android_id") -> the name
 * (Unity hashes whatever it gets into SystemInfo.deviceUniqueIdentifier) */
static jobject getString(jmethodID id, va_list a)    { (void)va_arg(a, jobject); jstring d = va_arg(a, jstring); return d ? d : jstr("dqv0vita00000000"); }
static jobject edit(jmethodID id, va_list a)         { return FAKE_OBJ; }
static jobject putInt(jmethodID id, va_list a)       { return FAKE_OBJ; }
static jobject putFloat(jmethodID id, va_list a)     { return FAKE_OBJ; }
static jobject putString(jmethodID id, va_list a)    { return FAKE_OBJ; }
static jobject remove_(jmethodID id, va_list a)      { return FAKE_OBJ; }
static void apply(jmethodID id, va_list a)           {}
static jboolean containsKey(jmethodID id, va_list a) { return JNI_FALSE; }     /* android.os.Bundle */

/* ---- android.net.Uri / webkit.MimeTypeMap ---- */
static jobject parse(jmethodID id, va_list a)        { return FAKE_OBJ; }
static jboolean isRelative(jmethodID id, va_list a)  { return JNI_FALSE; }
static jobject fromFile(jmethodID id, va_list a)     { return FAKE_OBJ; }
static jobject setDataAndType(jmethodID id, va_list a) { return FAKE_OBJ; }
static jobject setData(jmethodID id, va_list a)      { return FAKE_OBJ; }
static jobject getSingleton(jmethodID id, va_list a) { return FAKE_OBJ; }
static jobject getFileExtensionFromUrl(jmethodID id, va_list a) { return jstr(""); }
static jobject getMimeTypeFromExtension(jmethodID id, va_list a) { return NULL; }

/* ---- power / vibration / telephony ---- */
static jobject newWakeLock(jmethodID id, va_list a)  { return FAKE_OBJ; }
static void acquire(jmethodID id, va_list a)         {}
static void release(jmethodID id, va_list a)         {}
static jboolean isHeld(jmethodID id, va_list a)      { return JNI_FALSE; }
static jboolean hasVibrator(jmethodID id, va_list a) { return JNI_FALSE; }
static void cancel(jmethodID id, va_list a)          {}
static void vibrate(jmethodID id, va_list a)         {}
static jobject getDeviceId(jmethodID id, va_list a)  { return NULL; }          /* TelephonyManager */

/* ---- display ---- */
static jobject getDefaultDisplay(jmethodID id, va_list a) { return FAKE_OBJ; }
static jobject getDisplay(jmethodID id, va_list a)   { return FAKE_OBJ; }
static jint getDisplayId(jmethodID id, va_list a)    { return 0; }
static void getRealMetrics(jmethodID id, va_list a)  {}   /* DisplayMetrics fields (widthPixels...) are constants below */
static void getMetrics(jmethodID id, va_list a)      {}
static jint getWidth(jmethodID id, va_list a)        { return DQV_SCREEN_W; }
static jint getHeight(jmethodID id, va_list a)       { return DQV_SCREEN_H; }
static jint getRawWidth(jmethodID id, va_list a)     { return DQV_SCREEN_W; }
static jint getRawHeight(jmethodID id, va_list a)    { return DQV_SCREEN_H; }
static jint getRotation(jmethodID id, va_list a)     { return 0; }             /* Surface.ROTATION_0 */

/* ---- input devices / events (only reached through nativeInjectEvent; native input queue is used) ---- */
static jobject getDeviceIds(jmethodID id, va_list a) { return (jobject)jda_alloc(0, FIELD_TYPE_INT); }  /* no gamepads via Java */
static jobject getDevice(jmethodID id, va_list a)    { return NULL; }
static jobject getName(jmethodID id, va_list a)      { return jstr("PS Vita"); }
static jobject getDescriptor(jmethodID id, va_list a){ return jstr("vita0"); }
static jint getSources(jmethodID id, va_list a)      { return 0; }
static jobject getMotionRange(jmethodID id, va_list a) { return NULL; }
static jobject getMotionRanges(jmethodID id, va_list a) { return FAKE_OBJ; }   /* empty List: iterator()/hasNext() below */
static jobject iterator(jmethodID id, va_list a)     { return FAKE_OBJ; }
static jboolean hasNext(jmethodID id, va_list a)     { return JNI_FALSE; }
static jobject next(jmethodID id, va_list a)         { return NULL; }
static jint getAxis(jmethodID id, va_list a)         { return 0; }
static jfloat getRange(jmethodID id, va_list a)      { return 0.0f; }
static jint getSource(jmethodID id, va_list a)       { return 0; }
static jint getMetaState(jmethodID id, va_list a)    { return 0; }
static jint getAction(jmethodID id, va_list a)       { return 0; }
static jint getKeyCode(jmethodID id, va_list a)      { return 0; }
static jobject getCharacters(jmethodID id, va_list a){ return NULL; }
static jint getRepeatCount(jmethodID id, va_list a)  { return 0; }
static jfloat getAxisValue(jmethodID id, va_list a)  { return 0.0f; }
static jint getPointerCount(jmethodID id, va_list a) { return 0; }
static jint getPointerId(jmethodID id, va_list a)    { return 0; }
static jint getToolType(jmethodID id, va_list a)     { return 1; }             /* TOOL_TYPE_FINGER */
static jint getButtonState(jmethodID id, va_list a)  { return 0; }
static jint getHistorySize(jmethodID id, va_list a)  { return 0; }
static jlong getHistoricalEventTime(jmethodID id, va_list a) { return 0; }
static jfloat getHistoricalX(jmethodID id, va_list a){ return 0.0f; }
static jfloat getHistoricalY(jmethodID id, va_list a){ return 0.0f; }
static jlong getEventTime(jmethodID id, va_list a)   { return 0; }
static jfloat getX(jmethodID id, va_list a)          { return 0.0f; }
static jfloat getY(jmethodID id, va_list a)          { return 0.0f; }
static jobject axisToString(jmethodID id, va_list a) { return jstr("AXIS"); }

/* ---- java.util.Locale (libunity SystemInfo language + C# GetLangages) ---- */
static jobject getDefault(jmethodID id, va_list a)   { return FAKE_OBJ; }      /* Locale.getDefault() */
static jobject getISO3Language(jmethodID id, va_list a) {
    const char *l = DQV_LOCALE;
    if (!strncmp(l, "ko", 2)) return jstr("kor");
    if (!strncmp(l, "zh", 2)) return jstr("zho");
    if (!strncmp(l, "ja", 2)) return jstr("jpn");
    return jstr("eng");
}
/* Locale.toString() -> "en_US"  (C#: Call<string>("toString")).  Also used by libunity for exception text. */
static jobject toString(jmethodID id, va_list a)     { return jstr(DQV_LOCALE); }

/* ---- android.media.AudioSystem (FMOD OpenSL output probes these; harmless otherwise) ---- */
static jint getPrimaryOutputSamplingRate(jmethodID id, va_list a) { return 48000; }
static jint getPrimaryOutputFrameCount(jmethodID id, va_list a)   { return 1024; }

/* ================================================================================================
 *  3. org.fmod.FMODAudioDevice -- Java methods that FMOD (inside libunity) calls back
 * ============================================================================================== */
static jint startAudioRecord(jmethodID id, va_list a) { return 0; }            /* (III)I microphone: never used */
static void stopAudioRecord(jmethodID id, va_list a)  {}
static void audioTrackInitialized(jmethodID id, va_list a) { dqv_on_fmod_audio_track_initialized(); }

/* ================================================================================================
 *  4. Game Java plugin classes called from C#  (com.cattlecall.*)
 * ============================================================================================== */

/* OverrideUnityPlayerNativeActivity.loadFilelistFromAssets()V   [Boot.cs, once, before LoadLevel]
 *   Java: LoadFileList(currentActivity.getAssets())   (native, exported by libdq5core / libdq5core_n)
 *   -> call the lib's export with a fake AssetManager; the lib then does
 *      AAssetManager_fromJava/open("filelist.bin")/getLength/read/close  => needs ASSETS_PATH/filelist.bin
 *   Both builds are called (idempotent) because we cannot know which one Mono will bind. */
extern uintptr_t loader_symbol(const char *module_name, const char *sym);
static void loadFilelistFromAssets(jmethodID id, va_list a) {
    static const char *mods[] = { "dq5core", "dq5core_n" };
    for (int i = 0; i < 2; i++) {
        uintptr_t f = loader_symbol(mods[i], "Java_com_cattlecall_unityandroidaccessor_OverrideUnityPlayerNativeActivity_LoadFileList");
        if (!f) continue;
        fjni_logv_info("[dqv] loadFilelistFromAssets -> %s LoadFileList", mods[i]);
        ((void (*)(JNIEnv *, jclass, jobject))f)(&jni, (jclass)"com/cattlecall/unityandroidaccessor/OverrideUnityPlayerNativeActivity", FAKE_OBJ);
    }
}
static void postWakeupTimeMillis(jmethodID id, va_list a) {}
static void requestPermissionCheck(jmethodID id, va_list a) {}

/* UnityAndroidDialog.ShowDialog(String title, String msg, String yes, String no)V ; static int m_result
 *   result: 0 none (dialog still open), 1 OK, 2 cancel.  C# polls GetStatic<int>("m_result"). */
static int *g_m_result;   /* points into fieldsInt, set in dqv_java_init */
static void ShowDialog(jmethodID id, va_list a) {
    char t[256], m[512], y[64], n[64];
    jstring jt = va_arg(a, jstring), jm = va_arg(a, jstring), jy = va_arg(a, jstring), jn = va_arg(a, jstring);
    argstr(jt, t, sizeof t); argstr(jm, m, sizeof m); argstr(jy, y, sizeof y); argstr(jn, n, sizeof n);
    int r = dqv_show_dialog(t, m, y, n);
    if (g_m_result) *g_m_result = (r == 1 || r == 2) ? r : 2;
}

/* com.cattlecall.licensing / googledriveplugin / obbdownloadplugin / a.a (SQMK): all unreachable on the
 * normal path (data path ends in ".obb"; NetConnection short-circuits because reachability == 0).
 * Stubbed to "failed / not signed in" so that nothing blocks or crashes if the user opens the menu. */
static void v_noop(jmethodID id, va_list a) {}
static jobject o_null(jmethodID id, va_list a)  { return NULL; }
static jboolean z_true(jmethodID id, va_list a) { return JNI_TRUE; }
static jboolean z_false(jmethodID id, va_list a){ return JNI_FALSE; }
static jlong j_zero(jmethodID id, va_list a)    { return 0; }
static jobject getExpansionFilePath(jmethodID id, va_list a) { return jstr(ANDROID_OBB_PATH); }
static jobject new_fake(jmethodID id, va_list a) { return FAKE_OBJ; }          /* com/cattlecall/a/b/<init> (SQMK operation) */

/* com.unity3d.player.WWW: nativeInitWWW() does GetMethodID(WWW,"<init>"), GetMethodID(Thread,"join"),
 * GetMethodID(Thread,"isAlive") and calls FatalError("AndroidWWW::initJava / GetMethodID failed") if any is
 * NULL (=> FalsoJNI abort()).  The game never uses WWW, but the ids must exist. */
static jboolean isAlive(jmethodID id, va_list a) { return JNI_FALSE; }

/* ---- reflection: UnityEngine.AndroidJavaObject resolves ids through Java reflection (java.lang.Class.forName,
 * ReflectionHelper.getConstructorID/getMethodID/getFieldID) and then AndroidJNI.FromReflectedMethod/Field.
 * FalsoJNI ids are name-keyed, so the "reflected" objects are just jstrings carrying the name (constructors:
 * "<init>\x01<class>"); FromReflectedMethod/Field (dqv_java_init) turn them back into FalsoJNI ids. ---- */
static int is_class_name_ptr(const void *p) {
    uintptr_t v = (uintptr_t)p;
    return v > 0x10000 && v != 0x42424242 && v != 0x69696969;
}
static jobject forName_(jmethodID id, va_list a)             { return FAKE_OBJ; }              /* Class.forName(name[, init, loader]) */
static jobject newProxyInstance_(jmethodID id, va_list a)    { return FAKE_OBJ; }
static jobject getConstructorID_(jmethodID id, va_list a) {   /* (Class, String sig) */
    jclass c = va_arg(a, jclass);
    char b[512];
    snprintf(b, sizeof b, "<init>\x01%s", is_class_name_ptr(c) ? (const char *)c : "unknown");
    return jstr(b);
}
static jobject getMethodID_(jmethodID id, va_list a) {         /* (Class, String name, String sig, boolean static) */
    char b[256];
    jclass c = va_arg(a, jclass);
    jstring n = va_arg(a, jstring);
    argstr(n, b, sizeof b);
    jobject r = jstr(b);
    fjni_logv_info("[dqv] ReflectionHelper.getMethodID(cls=%p \"%s\", name=%p \"%s\") -> %p", c, is_class_name_ptr(c) ? (const char *)c : "?", n, b, r);
    return r;
}
static jobject getFieldID_(jmethodID id, va_list a) { return getMethodID_(id, a); }

static jmethodID dqv_FromReflectedMethod(JNIEnv *env, jobject m) {
    char b[512];
    fjni_logv_info("[dqv] FromReflectedMethod(%p)", m);
    if (!m || (uintptr_t)m < 0x80000000u) return NULL;
    argstr((jstring)m, b, sizeof b);
    char *sep = strchr(b, '\x01');
    jmethodID r;
    if (sep) { *sep = 0; r = jni->GetMethodID(env, (jclass)(sep + 1), b, ""); }
    else     r = jni->GetMethodID(env, (jclass)"java/lang/Object", b, "");
    fjni_logv_info("[dqv] FromReflectedMethod(\"%s\") -> %d", b, (int)r);
    return r;
}
static jfieldID dqv_FromReflectedField(JNIEnv *env, jobject f) {
    char b[256];
    argstr((jstring)f, b, sizeof b);
    return jni->GetFieldID(env, (jclass)"java/lang/Object", b, "");
}

/* ================================================================================================
 *  Method tables
 * ============================================================================================== */
enum {
    /* void */
    M_Location_SetDesiredAccuracy = 1, M_Location_SetDistanceFilter, M_Location_StartUpdatingLocation, M_Location_StopUpdatingLocation,
    M_setScreenSize, M_setHideInputField, M_closeCamera, M_disableLogger, M_triggerResizeCall, M_executeGLThreadJobs, M_kill,
    M_startActivityIndicator, M_stopActivityIndicator, M_restartFMODAudioDevice, M_showVideoPlayer, M_setSoftInputStr,
    M_hideSoftInput, M_showSoftInput, M_setRequestedOrientation, M_startActivity, M_apply, M_acquire, M_release, M_cancel,
    M_vibrate, M_getRealMetrics, M_getMetrics, M_stopAudioRecord, M_audioTrackInitialized, M_loadFilelistFromAssets,
    M_postWakeupTimeMillis, M_requestPermissionCheck, M_ShowDialog,
    M_requestDownload, M_auth, M_invalidateAuthToken, M_clearSelectedAccountName, M_sqmk_a, M_sqmk_b, M_sqmk_c, M_sqmk_d,
    /* boolean */
    M_Location_IsServiceEnabledByUser = 100, M_isCameraFrontFacing, M_loadLibrary, M_equals, M_contains, M_containsKey, M_isRelative,
    M_isHeld, M_hasVibrator, M_hasNext,
    M_deleteExpansionFile, M_checkSDCardCapacity, M_checkSDCardMount, M_expansionFilesDelivered, M_isServiceRunning, M_restartActivity,
    /* int */
    M_getNumCameras = 200, M_getCameraOrientation, M_getScreenTimeout, M_getSplashMode, M_getInternetReachability,
    M_getRequestedOrientation, M_checkCallingOrSelfPermission, M_size, M_getInt, M_getDisplayId, M_getWidth, M_getHeight,
    M_getRawWidth, M_getRawHeight, M_getRotation, M_getSources, M_getAxis, M_getSource, M_getMetaState, M_getAction, M_getKeyCode,
    M_getRepeatCount, M_getPointerCount, M_getPointerId, M_getToolType, M_getButtonState, M_getHistorySize,
    M_getPrimaryOutputSamplingRate, M_getPrimaryOutputFrameCount, M_startAudioRecord,
    /* float */
    M_getFloat = 300, M_getRange, M_getAxisValue, M_getHistoricalX, M_getHistoricalY, M_getX, M_getY,
    /* long */
    M_getHistoricalEventTime = 350, M_getEventTime, M_getExpansionFileSize,
    /* object */
    M_initCamera = 400, M_getIntent, M_getExtras, M_getContentResolver, M_getSharedPreferences, M_getSystemService, M_getPackageName,
    M_getPackageManager, M_getApplicationInfo, M_getInstallerPackageName, M_getInstalledApplications, M_getFilesDir, M_getCacheDir,
    M_getExternalStorageDirectory, M_getPath, M_getExternalStorageState, M_getClass, M_getClassLoader, M_findLibrary, M_getString,
    M_edit, M_putInt, M_putFloat, M_putString, M_remove, M_parse, M_fromFile, M_setDataAndType, M_setData, M_getSingleton,
    M_getFileExtensionFromUrl, M_getMimeTypeFromExtension, M_newWakeLock, M_getDeviceId, M_getDefaultDisplay, M_getDisplay,
    M_getDeviceIds, M_getDevice, M_getName, M_getDescriptor, M_getMotionRange, M_getMotionRanges, M_iterator, M_next,
    M_getCharacters, M_axisToString, M_getDefault, M_getISO3Language, M_toString,
    M_getExpansionFilePath, M_getSelectedAccountName, M_getAuthToken, M_sqmk_init_obj, M_WWW_init,
    M_join = 480, M_isAlive,
    M_forName = 490, M_getConstructorID, M_getMethodID_refl, M_getFieldID_refl, M_newProxyInstance
};

NameToMethodID nameToMethodId[] = {
    /* ---- UnityPlayer (libunity -> Java) ---- */
    { M_Location_IsServiceEnabledByUser, "Location_IsServiceEnabledByUser", METHOD_TYPE_BOOLEAN },
    { M_Location_SetDesiredAccuracy,     "Location_SetDesiredAccuracy",     METHOD_TYPE_VOID },
    { M_Location_SetDistanceFilter,      "Location_SetDistanceFilter",      METHOD_TYPE_VOID },
    { M_Location_StartUpdatingLocation,  "Location_StartUpdatingLocation",  METHOD_TYPE_VOID },
    { M_Location_StopUpdatingLocation,   "Location_StopUpdatingLocation",   METHOD_TYPE_VOID },
    { M_setScreenSize,        "setScreenSize",        METHOD_TYPE_VOID },
    { M_setHideInputField,    "setHideInputField",    METHOD_TYPE_VOID },
    { M_initCamera,           "initCamera",           METHOD_TYPE_OBJECT },
    { M_closeCamera,          "closeCamera",          METHOD_TYPE_VOID },
    { M_getNumCameras,        "getNumCameras",        METHOD_TYPE_INT },
    { M_getScreenTimeout,     "getScreenTimeout",     METHOD_TYPE_INT },
    { M_isCameraFrontFacing,  "isCameraFrontFacing",  METHOD_TYPE_BOOLEAN },
    { M_getCameraOrientation, "getCameraOrientation", METHOD_TYPE_INT },
    { M_loadLibrary,          "loadLibrary",          METHOD_TYPE_BOOLEAN },
    { M_disableLogger,        "disableLogger",        METHOD_TYPE_VOID },
    { M_triggerResizeCall,    "triggerResizeCall",    METHOD_TYPE_VOID },
    { M_getSplashMode,        "getSplashMode",        METHOD_TYPE_INT },
    { M_executeGLThreadJobs,  "executeGLThreadJobs",  METHOD_TYPE_VOID },
    { M_kill,                 "kill",                 METHOD_TYPE_VOID },
    { M_startActivityIndicator, "startActivityIndicator", METHOD_TYPE_VOID },
    { M_stopActivityIndicator,  "stopActivityIndicator",  METHOD_TYPE_VOID },
    { M_restartFMODAudioDevice, "restartFMODAudioDevice", METHOD_TYPE_VOID },
    { M_getInternetReachability, "getInternetReachability", METHOD_TYPE_INT },
    { M_showVideoPlayer,      "showVideoPlayer",      METHOD_TYPE_VOID },
    { M_setSoftInputStr,      "setSoftInputStr",      METHOD_TYPE_VOID },
    { M_hideSoftInput,        "hideSoftInput",        METHOD_TYPE_VOID },
    { M_showSoftInput,        "showSoftInput",        METHOD_TYPE_VOID },

    /* ---- android.* / java.* ---- */
    { M_getIntent,            "getIntent",            METHOD_TYPE_OBJECT },
    { M_getExtras,            "getExtras",            METHOD_TYPE_OBJECT },
    { M_setRequestedOrientation, "setRequestedOrientation", METHOD_TYPE_VOID },
    { M_getRequestedOrientation, "getRequestedOrientation", METHOD_TYPE_INT },
    { M_getContentResolver,   "getContentResolver",   METHOD_TYPE_OBJECT },
    { M_getSharedPreferences, "getSharedPreferences", METHOD_TYPE_OBJECT },
    { M_startActivity,        "startActivity",        METHOD_TYPE_VOID },
    { M_getSystemService,     "getSystemService",     METHOD_TYPE_OBJECT },
    { M_checkCallingOrSelfPermission, "checkCallingOrSelfPermission", METHOD_TYPE_INT },
    { M_getPackageName,       "getPackageName",       METHOD_TYPE_OBJECT },
    { M_getPackageManager,    "getPackageManager",    METHOD_TYPE_OBJECT },
    { M_getApplicationInfo,   "getApplicationInfo",   METHOD_TYPE_OBJECT },
    { M_getInstallerPackageName, "getInstallerPackageName", METHOD_TYPE_OBJECT },
    { M_getInstalledApplications, "getInstalledApplications", METHOD_TYPE_OBJECT },
    { M_size,                 "size",                 METHOD_TYPE_INT },
    { M_getFilesDir,          "getFilesDir",          METHOD_TYPE_OBJECT },
    { M_getCacheDir,          "getCacheDir",          METHOD_TYPE_OBJECT },
    { M_getExternalStorageDirectory, "getExternalStorageDirectory", METHOD_TYPE_OBJECT },
    { M_getPath,              "getPath",              METHOD_TYPE_OBJECT },
    { M_getExternalStorageState, "getExternalStorageState", METHOD_TYPE_OBJECT },
    { M_equals,               "equals",               METHOD_TYPE_BOOLEAN },
    { M_getClass,             "getClass",             METHOD_TYPE_OBJECT },
    { M_getClassLoader,       "getClassLoader",       METHOD_TYPE_OBJECT },
    { M_findLibrary,          "findLibrary",          METHOD_TYPE_OBJECT },
    { M_contains,             "contains",             METHOD_TYPE_BOOLEAN },
    { M_getInt,               "getInt",               METHOD_TYPE_INT },
    { M_getFloat,             "getFloat",             METHOD_TYPE_FLOAT },
    { M_getString,            "getString",            METHOD_TYPE_OBJECT },
    { M_edit,                 "edit",                 METHOD_TYPE_OBJECT },
    { M_putInt,               "putInt",               METHOD_TYPE_OBJECT },
    { M_putFloat,             "putFloat",             METHOD_TYPE_OBJECT },
    { M_putString,            "putString",            METHOD_TYPE_OBJECT },
    { M_remove,               "remove",               METHOD_TYPE_OBJECT },
    { M_apply,                "apply",                METHOD_TYPE_VOID },
    { M_containsKey,          "containsKey",          METHOD_TYPE_BOOLEAN },
    { M_parse,                "parse",                METHOD_TYPE_OBJECT },
    { M_isRelative,           "isRelative",           METHOD_TYPE_BOOLEAN },
    { M_fromFile,             "fromFile",             METHOD_TYPE_OBJECT },
    { M_setDataAndType,       "setDataAndType",       METHOD_TYPE_OBJECT },
    { M_setData,              "setData",              METHOD_TYPE_OBJECT },
    { M_getSingleton,         "getSingleton",         METHOD_TYPE_OBJECT },
    { M_getFileExtensionFromUrl, "getFileExtensionFromUrl", METHOD_TYPE_OBJECT },
    { M_getMimeTypeFromExtension, "getMimeTypeFromExtension", METHOD_TYPE_OBJECT },
    { M_newWakeLock,          "newWakeLock",          METHOD_TYPE_OBJECT },
    { M_acquire,              "acquire",              METHOD_TYPE_VOID },
    { M_release,              "release",              METHOD_TYPE_VOID },
    { M_isHeld,               "isHeld",               METHOD_TYPE_BOOLEAN },
    { M_hasVibrator,          "hasVibrator",          METHOD_TYPE_BOOLEAN },
    { M_cancel,               "cancel",               METHOD_TYPE_VOID },
    { M_vibrate,              "vibrate",              METHOD_TYPE_VOID },
    { M_getDeviceId,          "getDeviceId",          METHOD_TYPE_OBJECT },
    { M_getDefaultDisplay,    "getDefaultDisplay",    METHOD_TYPE_OBJECT },
    { M_getDisplay,           "getDisplay",           METHOD_TYPE_OBJECT },
    { M_getDisplayId,         "getDisplayId",         METHOD_TYPE_INT },
    { M_getRealMetrics,       "getRealMetrics",       METHOD_TYPE_VOID },
    { M_getMetrics,           "getMetrics",           METHOD_TYPE_VOID },
    { M_getWidth,             "getWidth",             METHOD_TYPE_INT },
    { M_getHeight,            "getHeight",            METHOD_TYPE_INT },
    { M_getRawWidth,          "getRawWidth",          METHOD_TYPE_INT },
    { M_getRawHeight,         "getRawHeight",         METHOD_TYPE_INT },
    { M_getRotation,          "getRotation",          METHOD_TYPE_INT },
    { M_getDeviceIds,         "getDeviceIds",         METHOD_TYPE_OBJECT },
    { M_getDevice,            "getDevice",            METHOD_TYPE_OBJECT },
    { M_getName,              "getName",              METHOD_TYPE_OBJECT },
    { M_getDescriptor,        "getDescriptor",        METHOD_TYPE_OBJECT },
    { M_getSources,           "getSources",           METHOD_TYPE_INT },
    { M_getMotionRange,       "getMotionRange",       METHOD_TYPE_OBJECT },
    { M_getMotionRanges,      "getMotionRanges",      METHOD_TYPE_OBJECT },
    { M_iterator,             "iterator",             METHOD_TYPE_OBJECT },
    { M_hasNext,              "hasNext",              METHOD_TYPE_BOOLEAN },
    { M_next,                 "next",                 METHOD_TYPE_OBJECT },
    { M_getAxis,              "getAxis",              METHOD_TYPE_INT },
    { M_getRange,             "getRange",             METHOD_TYPE_FLOAT },
    { M_getSource,            "getSource",            METHOD_TYPE_INT },
    { M_getMetaState,         "getMetaState",         METHOD_TYPE_INT },
    { M_getAction,            "getAction",            METHOD_TYPE_INT },
    { M_getKeyCode,           "getKeyCode",           METHOD_TYPE_INT },
    { M_getCharacters,        "getCharacters",        METHOD_TYPE_OBJECT },
    { M_getRepeatCount,       "getRepeatCount",       METHOD_TYPE_INT },
    { M_getAxisValue,         "getAxisValue",         METHOD_TYPE_FLOAT },
    { M_getPointerCount,      "getPointerCount",      METHOD_TYPE_INT },
    { M_getPointerId,         "getPointerId",         METHOD_TYPE_INT },
    { M_getToolType,          "getToolType",          METHOD_TYPE_INT },
    { M_getButtonState,       "getButtonState",       METHOD_TYPE_INT },
    { M_getHistorySize,       "getHistorySize",       METHOD_TYPE_INT },
    { M_getHistoricalEventTime, "getHistoricalEventTime", METHOD_TYPE_LONG },
    { M_getHistoricalX,       "getHistoricalX",       METHOD_TYPE_FLOAT },
    { M_getHistoricalY,       "getHistoricalY",       METHOD_TYPE_FLOAT },
    { M_getEventTime,         "getEventTime",         METHOD_TYPE_LONG },
    { M_getX,                 "getX",                 METHOD_TYPE_FLOAT },
    { M_getY,                 "getY",                 METHOD_TYPE_FLOAT },
    { M_axisToString,         "axisToString",         METHOD_TYPE_OBJECT },
    { M_getDefault,           "getDefault",           METHOD_TYPE_OBJECT },
    { M_getISO3Language,      "getISO3Language",      METHOD_TYPE_OBJECT },
    { M_toString,             "toString",             METHOD_TYPE_OBJECT },
    { M_getPrimaryOutputSamplingRate, "getPrimaryOutputSamplingRate", METHOD_TYPE_INT },
    { M_getPrimaryOutputFrameCount,   "getPrimaryOutputFrameCount",   METHOD_TYPE_INT },

    /* ---- org.fmod.FMODAudioDevice (callbacks from FMOD) ---- */
    { M_startAudioRecord,     "startAudioRecord",     METHOD_TYPE_INT },
    { M_stopAudioRecord,      "stopAudioRecord",      METHOD_TYPE_VOID },
    { M_audioTrackInitialized,"audioTrackInitialized",METHOD_TYPE_VOID },

    /* ---- com.cattlecall.unityandroidaccessor.* (C#: Boot.cs, ApplicationQuit.cs, NetConnection.cs) ---- */
    { M_loadFilelistFromAssets, "loadFilelistFromAssets", METHOD_TYPE_VOID },
    { M_postWakeupTimeMillis,   "postWakeupTimeMillis",   METHOD_TYPE_VOID },
    { M_requestPermissionCheck, "requestPermissionCheck", METHOD_TYPE_VOID },
    { M_ShowDialog,             "ShowDialog",             METHOD_TYPE_VOID },

    /* ---- com.cattlecall.obbdownloadplugin.DownloadPlugin (ExpansionDownloader.cs; only if dataPath !~ .obb) ---- */
    { M_requestDownload,        "requestDownload",        METHOD_TYPE_VOID },
    { M_getExpansionFilePath,   "getExpansionFilePath",   METHOD_TYPE_OBJECT },
    { M_getExpansionFileSize,   "getExpansionFileSize",   METHOD_TYPE_LONG },
    { M_deleteExpansionFile,    "deleteExpansionFile",    METHOD_TYPE_BOOLEAN },
    { M_checkSDCardCapacity,    "checkSDCardCapacity",    METHOD_TYPE_BOOLEAN },
    { M_checkSDCardMount,       "checkSDCardMount",       METHOD_TYPE_BOOLEAN },
    { M_expansionFilesDelivered,"expansionFilesDelivered",METHOD_TYPE_BOOLEAN },
    { M_isServiceRunning,       "isServiceRunning",       METHOD_TYPE_BOOLEAN },
    { M_restartActivity,        "restartActivity",        METHOD_TYPE_BOOLEAN },

    /* ---- com.cattlecall.googledriveplugin.GoogleDrivePlugin (GoogleDrive.cs; menu only) ---- */
    { M_getSelectedAccountName, "getSelectedAccountName", METHOD_TYPE_OBJECT },
    { M_auth,                   "auth",                   METHOD_TYPE_VOID },
    { M_getAuthToken,           "getAuthToken",           METHOD_TYPE_OBJECT },
    { M_invalidateAuthToken,    "invalidateAuthToken",    METHOD_TYPE_VOID },
    { M_clearSelectedAccountName, "clearSelectedAccountName", METHOD_TYPE_VOID },

    /* ---- com.cattlecall.a.a (SQMK plugin, AndroidSQMK.cs): methods named "a".."d"; com.cattlecall.a.b = operation ---- */
    { M_sqmk_a,                 "a",                      METHOD_TYPE_VOID },
    { M_sqmk_b,                 "b",                      METHOD_TYPE_VOID },
    { M_sqmk_c,                 "c",                      METHOD_TYPE_VOID },
    { M_sqmk_d,                 "d",                      METHOD_TYPE_VOID },
    { M_sqmk_init_obj,          "com/cattlecall/a/b/<init>", METHOD_TYPE_OBJECT },

    /* ---- com.unity3d.player.WWW (nativeInitWWW) ---- */
    { M_WWW_init,               "com/unity3d/player/WWW/<init>", METHOD_TYPE_OBJECT },
    { M_join,                   "join",                   METHOD_TYPE_VOID },
    { M_isAlive,                "isAlive",                METHOD_TYPE_BOOLEAN },

    /* ---- java.lang.Class / com.unity3d.player.ReflectionHelper (C# AndroidJavaObject/AndroidJavaClass machinery) ---- */
    { M_forName,                "forName",                METHOD_TYPE_OBJECT },
    { M_getConstructorID,       "getConstructorID",       METHOD_TYPE_OBJECT },
    { M_getMethodID_refl,       "getMethodID",            METHOD_TYPE_OBJECT },
    { M_getFieldID_refl,        "getFieldID",             METHOD_TYPE_OBJECT },
    { M_newProxyInstance,       "newProxyInstance",       METHOD_TYPE_OBJECT },
};

MethodsBoolean methodsBoolean[] = {
    { M_Location_IsServiceEnabledByUser, Location_IsServiceEnabledByUser },
    { M_isCameraFrontFacing, isCameraFrontFacing },
    { M_loadLibrary, loadLibrary },
    { M_equals, equals_ },
    { M_contains, contains },
    { M_containsKey, containsKey },
    { M_isRelative, isRelative },
    { M_isHeld, isHeld },
    { M_hasVibrator, hasVibrator },
    { M_hasNext, hasNext },
    { M_deleteExpansionFile, z_false },
    { M_checkSDCardCapacity, z_true },
    { M_checkSDCardMount, z_true },
    { M_expansionFilesDelivered, z_true },
    { M_isServiceRunning, z_false },
    { M_restartActivity, z_false },
    { M_isAlive, isAlive },
};
MethodsByte methodsByte[] = {};
MethodsChar methodsChar[] = {};
MethodsDouble methodsDouble[] = {};
MethodsFloat methodsFloat[] = {
    { M_getFloat, getFloat }, { M_getRange, getRange }, { M_getAxisValue, getAxisValue },
    { M_getHistoricalX, getHistoricalX }, { M_getHistoricalY, getHistoricalY }, { M_getX, getX }, { M_getY, getY },
};
MethodsInt methodsInt[] = {
    { M_getNumCameras, getNumCameras }, { M_getCameraOrientation, getCameraOrientation },
    { M_getScreenTimeout, getScreenTimeout }, { M_getSplashMode, getSplashMode },
    { M_getInternetReachability, getInternetReachability },
    { M_getRequestedOrientation, getRequestedOrientation },
    { M_checkCallingOrSelfPermission, checkCallingOrSelfPermission },
    { M_size, size }, { M_getInt, getInt }, { M_getDisplayId, getDisplayId },
    { M_getWidth, getWidth }, { M_getHeight, getHeight }, { M_getRawWidth, getRawWidth }, { M_getRawHeight, getRawHeight },
    { M_getRotation, getRotation }, { M_getSources, getSources }, { M_getAxis, getAxis }, { M_getSource, getSource },
    { M_getMetaState, getMetaState }, { M_getAction, getAction }, { M_getKeyCode, getKeyCode },
    { M_getRepeatCount, getRepeatCount }, { M_getPointerCount, getPointerCount }, { M_getPointerId, getPointerId },
    { M_getToolType, getToolType }, { M_getButtonState, getButtonState }, { M_getHistorySize, getHistorySize },
    { M_getPrimaryOutputSamplingRate, getPrimaryOutputSamplingRate },
    { M_getPrimaryOutputFrameCount, getPrimaryOutputFrameCount },
    { M_startAudioRecord, startAudioRecord },
};
MethodsLong methodsLong[] = {
    { M_getHistoricalEventTime, getHistoricalEventTime }, { M_getEventTime, getEventTime },
    { M_getExpansionFileSize, j_zero },
};
MethodsObject methodsObject[] = {
    { M_forName, forName_ }, { M_getConstructorID, getConstructorID_ }, { M_getMethodID_refl, getMethodID_ },
    { M_getFieldID_refl, getFieldID_ }, { M_newProxyInstance, newProxyInstance_ },
    { M_initCamera, initCamera }, { M_getIntent, getIntent }, { M_getExtras, getExtras },
    { M_getContentResolver, getContentResolver }, { M_getSharedPreferences, getSharedPreferences },
    { M_getSystemService, getSystemService }, { M_getPackageName, getPackageName },
    { M_getPackageManager, getPackageManager }, { M_getApplicationInfo, getApplicationInfo },
    { M_getInstallerPackageName, getInstallerPackageName }, { M_getInstalledApplications, getInstalledApplications },
    { M_getFilesDir, getFilesDir }, { M_getCacheDir, getCacheDir },
    { M_getExternalStorageDirectory, getExternalStorageDirectory }, { M_getPath, getPath },
    { M_getExternalStorageState, getExternalStorageState }, { M_getClass, getClass_ },
    { M_getClassLoader, getClassLoader }, { M_findLibrary, findLibrary }, { M_getString, getString },
    { M_edit, edit }, { M_putInt, putInt }, { M_putFloat, putFloat }, { M_putString, putString }, { M_remove, remove_ },
    { M_parse, parse }, { M_fromFile, fromFile }, { M_setDataAndType, setDataAndType }, { M_setData, setData },
    { M_getSingleton, getSingleton }, { M_getFileExtensionFromUrl, getFileExtensionFromUrl },
    { M_getMimeTypeFromExtension, getMimeTypeFromExtension }, { M_newWakeLock, newWakeLock },
    { M_getDeviceId, getDeviceId }, { M_getDefaultDisplay, getDefaultDisplay }, { M_getDisplay, getDisplay },
    { M_getDeviceIds, getDeviceIds }, { M_getDevice, getDevice }, { M_getName, getName },
    { M_getDescriptor, getDescriptor }, { M_getMotionRange, getMotionRange }, { M_getMotionRanges, getMotionRanges },
    { M_iterator, iterator }, { M_next, next }, { M_getCharacters, getCharacters }, { M_axisToString, axisToString },
    { M_getDefault, getDefault }, { M_getISO3Language, getISO3Language }, { M_toString, toString },
    { M_getExpansionFilePath, getExpansionFilePath }, { M_getSelectedAccountName, o_null },
    { M_getAuthToken, o_null }, { M_sqmk_init_obj, new_fake }, { M_WWW_init, new_fake },
};
MethodsShort methodsShort[] = {};
MethodsVoid methodsVoid[] = {
    { M_Location_SetDesiredAccuracy, Location_SetDesiredAccuracy }, { M_Location_SetDistanceFilter, Location_SetDistanceFilter },
    { M_Location_StartUpdatingLocation, Location_StartUpdatingLocation },
    { M_Location_StopUpdatingLocation, Location_StopUpdatingLocation },
    { M_setScreenSize, setScreenSize }, { M_setHideInputField, setHideInputField }, { M_closeCamera, closeCamera },
    { M_disableLogger, disableLogger }, { M_triggerResizeCall, triggerResizeCall },
    { M_executeGLThreadJobs, executeGLThreadJobs }, { M_kill, kill_ },
    { M_startActivityIndicator, startActivityIndicator }, { M_stopActivityIndicator, stopActivityIndicator },
    { M_restartFMODAudioDevice, restartFMODAudioDevice }, { M_showVideoPlayer, showVideoPlayer },
    { M_setSoftInputStr, setSoftInputStr }, { M_hideSoftInput, hideSoftInput }, { M_showSoftInput, showSoftInput },
    { M_setRequestedOrientation, setRequestedOrientation }, { M_startActivity, startActivity }, { M_apply, apply },
    { M_acquire, acquire }, { M_release, release }, { M_cancel, cancel }, { M_vibrate, vibrate },
    { M_getRealMetrics, getRealMetrics }, { M_getMetrics, getMetrics },
    { M_stopAudioRecord, stopAudioRecord }, { M_audioTrackInitialized, audioTrackInitialized },
    { M_loadFilelistFromAssets, loadFilelistFromAssets }, { M_postWakeupTimeMillis, postWakeupTimeMillis },
    { M_requestPermissionCheck, requestPermissionCheck }, { M_ShowDialog, ShowDialog },
    { M_requestDownload, v_noop }, { M_auth, v_noop }, { M_invalidateAuthToken, v_noop }, { M_clearSelectedAccountName, v_noop },
    { M_sqmk_a, v_noop }, { M_sqmk_b, v_noop }, { M_sqmk_c, v_noop }, { M_sqmk_d, v_noop },
    { M_join, v_noop },
};

/* ================================================================================================
 *  Fields (static and instance; FalsoJNI keys by name only)
 * ============================================================================================== */
enum {
    F_currentActivity = 1, F_MEDIA_MOUNTED, F_POWER_SERVICE, F_WINDOW_SERVICE, F_VIBRATOR_SERVICE, F_TELEPHONY_SERVICE,
    F_DISPLAY_SERVICE, F_ANDROID_ID, F_RELEASE, F_INCREMENTAL, F_DEVICE, F_MANUFACTURER, F_MODEL, F_VIBRATE, F_ACTION_VIEW,
    F_metaData, F_activityInfo, F_packageName, F_m_internalUserDataPath, F_sqmk_message,
    F_MODE_PRIVATE = 50, F_SDK_INT, F_SO_UNSPECIFIED, F_SO_LANDSCAPE, F_SO_PORTRAIT, F_SO_SENSOR, F_SO_SENSOR_LANDSCAPE,
    F_SO_SENSOR_PORTRAIT, F_SO_REVERSE_LANDSCAPE, F_SO_REVERSE_PORTRAIT, F_SO_FULL_SENSOR, F_GET_META_DATA, F_PERMISSION_GRANTED,
    F_FULL_WAKE_LOCK, F_widthPixels, F_heightPixels, F_densityDpi, F_m_result, F_responseCode, F_progress, F_sqmk_responseCode,
    F_xdpi = 90, F_ydpi,
    F_authIsBusy = 100, F_authIsSuccessed, F_authIsRequireGooglePlay, F_authIsNotActiveGooglePlay, F_isDone, F_success,
    F_sqmk_isDone, F_sqmk_success
};

NameToFieldID nameToFieldId[] = {
    { F_currentActivity,   "currentActivity",   FIELD_TYPE_OBJECT },   /* UnityPlayer.currentActivity (static Activity) */
    { F_MEDIA_MOUNTED,     "MEDIA_MOUNTED",     FIELD_TYPE_OBJECT },
    { F_POWER_SERVICE,     "POWER_SERVICE",     FIELD_TYPE_OBJECT },
    { F_WINDOW_SERVICE,    "WINDOW_SERVICE",    FIELD_TYPE_OBJECT },
    { F_VIBRATOR_SERVICE,  "VIBRATOR_SERVICE",  FIELD_TYPE_OBJECT },
    { F_TELEPHONY_SERVICE, "TELEPHONY_SERVICE", FIELD_TYPE_OBJECT },
    { F_DISPLAY_SERVICE,   "DISPLAY_SERVICE",   FIELD_TYPE_OBJECT },
    { F_ANDROID_ID,        "ANDROID_ID",        FIELD_TYPE_OBJECT },
    { F_RELEASE,           "RELEASE",           FIELD_TYPE_OBJECT },
    { F_INCREMENTAL,       "INCREMENTAL",       FIELD_TYPE_OBJECT },
    { F_DEVICE,            "DEVICE",            FIELD_TYPE_OBJECT },
    { F_MANUFACTURER,      "MANUFACTURER",      FIELD_TYPE_OBJECT },
    { F_MODEL,             "MODEL",             FIELD_TYPE_OBJECT },
    { F_VIBRATE,           "VIBRATE",           FIELD_TYPE_OBJECT },
    { F_ACTION_VIEW,       "ACTION_VIEW",       FIELD_TYPE_OBJECT },
    { F_metaData,          "metaData",          FIELD_TYPE_OBJECT },   /* PackageItemInfo.metaData (Bundle) = NULL */
    { F_activityInfo,      "activityInfo",      FIELD_TYPE_OBJECT },   /* ResolveInfo.activityInfo */
    { F_packageName,       "packageName",       FIELD_TYPE_OBJECT },
    { F_m_internalUserDataPath, "m_internalUserDataPath", FIELD_TYPE_OBJECT },
    { F_sqmk_message,      "d",                 FIELD_TYPE_OBJECT },   /* com.cattlecall.a.b.d  resultMessage */

    { F_MODE_PRIVATE,      "MODE_PRIVATE",      FIELD_TYPE_INT },
    { F_SDK_INT,           "SDK_INT",           FIELD_TYPE_INT },
    { F_SO_UNSPECIFIED,    "SCREEN_ORIENTATION_UNSPECIFIED",       FIELD_TYPE_INT },
    { F_SO_LANDSCAPE,      "SCREEN_ORIENTATION_LANDSCAPE",         FIELD_TYPE_INT },
    { F_SO_PORTRAIT,       "SCREEN_ORIENTATION_PORTRAIT",          FIELD_TYPE_INT },
    { F_SO_SENSOR,         "SCREEN_ORIENTATION_SENSOR",            FIELD_TYPE_INT },
    { F_SO_SENSOR_LANDSCAPE, "SCREEN_ORIENTATION_SENSOR_LANDSCAPE",FIELD_TYPE_INT },
    { F_SO_SENSOR_PORTRAIT,  "SCREEN_ORIENTATION_SENSOR_PORTRAIT", FIELD_TYPE_INT },
    { F_SO_REVERSE_LANDSCAPE,"SCREEN_ORIENTATION_REVERSE_LANDSCAPE", FIELD_TYPE_INT },
    { F_SO_REVERSE_PORTRAIT, "SCREEN_ORIENTATION_REVERSE_PORTRAIT",  FIELD_TYPE_INT },
    { F_SO_FULL_SENSOR,    "SCREEN_ORIENTATION_FULL_SENSOR",       FIELD_TYPE_INT },
    { F_GET_META_DATA,     "GET_META_DATA",     FIELD_TYPE_INT },
    { F_PERMISSION_GRANTED,"PERMISSION_GRANTED",FIELD_TYPE_INT },
    { F_FULL_WAKE_LOCK,    "FULL_WAKE_LOCK",    FIELD_TYPE_INT },
    { F_widthPixels,       "widthPixels",       FIELD_TYPE_INT },
    { F_heightPixels,      "heightPixels",      FIELD_TYPE_INT },
    { F_densityDpi,        "densityDpi",        FIELD_TYPE_INT },
    { F_m_result,          "m_result",          FIELD_TYPE_INT },      /* UnityAndroidDialog.m_result (0 none/1 ok/2 cancel) */
    { F_responseCode,      "responseCode",      FIELD_TYPE_INT },      /* DownloadPlugin.responseCode */
    { F_progress,          "progress",          FIELD_TYPE_INT },      /* DownloadPlugin.progress */
    { F_sqmk_responseCode, "c",                 FIELD_TYPE_INT },      /* com.cattlecall.a.b.c  responseCode */

    { F_xdpi,              "xdpi",              FIELD_TYPE_FLOAT },
    { F_ydpi,              "ydpi",              FIELD_TYPE_FLOAT },

    { F_authIsBusy,        "authIsBusy",        FIELD_TYPE_BOOLEAN },
    { F_authIsSuccessed,   "authIsSuccessed",   FIELD_TYPE_BOOLEAN },
    { F_authIsRequireGooglePlay,   "authIsRequireGooglePlay",   FIELD_TYPE_BOOLEAN },
    { F_authIsNotActiveGooglePlay, "authIsNotActiveGooglePlay", FIELD_TYPE_BOOLEAN },
    { F_isDone,            "isDone",            FIELD_TYPE_BOOLEAN },  /* DownloadPlugin.isDone */
    { F_success,           "success",           FIELD_TYPE_BOOLEAN },  /* DownloadPlugin.success */
    { F_sqmk_isDone,       "a",                 FIELD_TYPE_BOOLEAN },  /* com.cattlecall.a.b.a  isDone  (true => C# stops waiting) */
    { F_sqmk_success,      "b",                 FIELD_TYPE_BOOLEAN },  /* com.cattlecall.a.b.b  success (false) */
};

FieldsBoolean fieldsBoolean[] = {
    { F_authIsBusy, JNI_FALSE }, { F_authIsSuccessed, JNI_FALSE },
    { F_authIsRequireGooglePlay, JNI_FALSE }, { F_authIsNotActiveGooglePlay, JNI_FALSE },
    { F_isDone, JNI_TRUE }, { F_success, JNI_TRUE },
    { F_sqmk_isDone, JNI_TRUE }, { F_sqmk_success, JNI_FALSE },
};
FieldsByte fieldsByte[] = {};
FieldsChar fieldsChar[] = {};
FieldsDouble fieldsDouble[] = {};
FieldsFloat fieldsFloat[] = {
    { F_xdpi, (float)DQV_DENSITY_DPI }, { F_ydpi, (float)DQV_DENSITY_DPI },
};
FieldsInt fieldsInt[] = {
    { F_MODE_PRIVATE, 0 },
    { F_SDK_INT, 19 },                       /* Android 4.4 */
    { F_SO_UNSPECIFIED, -1 }, { F_SO_LANDSCAPE, 0 }, { F_SO_PORTRAIT, 1 }, { F_SO_SENSOR, 4 },
    { F_SO_SENSOR_LANDSCAPE, 6 }, { F_SO_SENSOR_PORTRAIT, 7 }, { F_SO_REVERSE_LANDSCAPE, 8 },
    { F_SO_REVERSE_PORTRAIT, 9 }, { F_SO_FULL_SENSOR, 10 },
    { F_GET_META_DATA, 128 }, { F_PERMISSION_GRANTED, 0 }, { F_FULL_WAKE_LOCK, 26 },
    { F_widthPixels, DQV_SCREEN_W }, { F_heightPixels, DQV_SCREEN_H }, { F_densityDpi, DQV_DENSITY_DPI },
    { F_m_result, 0 },
    { F_responseCode, 0 }, { F_progress, 100 }, { F_sqmk_responseCode, 0 },
};
/* string / object values are filled in dqv_java_init() (strings must be real FalsoJNI jstrings) */
FieldsObject fieldsObject[] = {
    { F_currentActivity, FAKE_OBJ }, { F_MEDIA_MOUNTED, NULL }, { F_POWER_SERVICE, NULL }, { F_WINDOW_SERVICE, NULL },
    { F_VIBRATOR_SERVICE, NULL }, { F_TELEPHONY_SERVICE, NULL }, { F_DISPLAY_SERVICE, NULL }, { F_ANDROID_ID, NULL },
    { F_RELEASE, NULL }, { F_INCREMENTAL, NULL }, { F_DEVICE, NULL }, { F_MANUFACTURER, NULL }, { F_MODEL, NULL },
    { F_VIBRATE, NULL }, { F_ACTION_VIEW, NULL }, { F_metaData, NULL }, { F_activityInfo, FAKE_OBJ },
    { F_packageName, NULL }, { F_m_internalUserDataPath, NULL }, { F_sqmk_message, NULL },
};
FieldsLong fieldsLong[] = {};
FieldsShort fieldsShort[] = {};

__FALSOJNI_IMPL_CONTAINER_SIZES

/* ================================================================================================
 *  dqv_java_init(): fill string fields + protect them from DeleteGlobalRef
 * ============================================================================================== */
extern struct JNINativeInterface *_jni;      /* FalsoJNI.c */
static void (*orig_DeleteGlobalRef)(JNIEnv *, jobject);
static void *g_protected[64];
static int g_nprotected;

static void dqv_DeleteGlobalRef(JNIEnv *env, jobject obj) {
    for (int i = 0; i < g_nprotected; i++)
        if (g_protected[i] == (void *)obj) return;          /* static string field: never free */
    orig_DeleteGlobalRef(env, obj);
}

static void set_obj_field(int id, const char *s) {
    for (size_t i = 0; i < sizeof(fieldsObject) / sizeof(fieldsObject[0]); i++)
        if (fieldsObject[i].id == id) {
            jstring js = jstr(s);
            fieldsObject[i].value = js;
            if (g_nprotected < 64) g_protected[g_nprotected++] = js;
            return;
        }
}

void dqv_java_init(void) {
    set_obj_field(F_MEDIA_MOUNTED, "mounted");
    set_obj_field(F_POWER_SERVICE, "power");
    set_obj_field(F_WINDOW_SERVICE, "window");
    set_obj_field(F_VIBRATOR_SERVICE, "vibrator");
    set_obj_field(F_TELEPHONY_SERVICE, "phone");
    set_obj_field(F_DISPLAY_SERVICE, "display");
    set_obj_field(F_ANDROID_ID, "android_id");
    set_obj_field(F_RELEASE, "4.4.2");
    set_obj_field(F_INCREMENTAL, "dqv1");
    set_obj_field(F_DEVICE, "vita");
    set_obj_field(F_MANUFACTURER, "Sony");
    set_obj_field(F_MODEL, "PSVita");
    set_obj_field(F_VIBRATE, "android.permission.VIBRATE");
    set_obj_field(F_ACTION_VIEW, "android.intent.action.VIEW");
    set_obj_field(F_packageName, ANDROID_PACKAGE);
    set_obj_field(F_m_internalUserDataPath, ANDROID_FILES_DIR);
    for (size_t i = 0; i < sizeof(fieldsInt) / sizeof(fieldsInt[0]); i++)
        if (fieldsInt[i].id == F_m_result) g_m_result = &fieldsInt[i].value;
    _jni->FromReflectedMethod = dqv_FromReflectedMethod;
    _jni->FromReflectedField = dqv_FromReflectedField;
    orig_DeleteGlobalRef = _jni->DeleteGlobalRef;
    _jni->DeleteGlobalRef = dqv_DeleteGlobalRef;
}

/* ================================================================================================
 *  3. UnityPlayer.java startup sequence (what the Java side does; see REPORT section 1.3)
 *
 *  Prerequisites (done by the loader / main.c):
 *    - libmono.so, libmain.so, libunity.so loaded + linked; every module's JNI_OnLoad(&jvm) called
 *      (libunity's JNI_OnLoad RegisterNatives the 25 UnityPlayer + 6 FMOD + 2 ReflectionHelper natives
 *       -> fjni_find_native("nativeRender") etc.; libdq5core's JNI_OnLoad sets IsLoadNativeCode()=1)
 *    - jni_init(); dqv_java_init();
 *    - io path mapper active (APK/OBB/files paths above), ASSETS_PATH/filelist.bin present
 *
 *  Threading: everything after nativeInitWWW must happen on ONE thread (== Java's "UnityMain"
 *  GL thread: EGL context is created inside the first nativeRender()).  Use a big stack (Mono).
 * ============================================================================================== */

typedef void     (*jn_void0)(JNIEnv *, jobject);
typedef void     (*jn_void_str)(JNIEnv *, jobject, jstring);
typedef void     (*jn_void_obj)(JNIEnv *, jobject, jobject);
typedef void     (*jn_void_int)(JNIEnv *, jobject, jint);
typedef void     (*jn_void_bool)(JNIEnv *, jobject, jboolean);
typedef void     (*jn_resize)(JNIEnv *, jobject, jint, jint, jint, jint);
typedef jboolean (*jn_bool0)(JNIEnv *, jobject);

static struct {
    jn_void_str  nativeFile;
    jn_void_bool nativeForwardEventsToDalvik, nativeFocusChanged;
    jn_void_obj  initJni, nativeInitWWW, nativeRecreateGfxState;
    jn_void_int  nativeSetDefaultDisplay;
    jn_resize    nativeResize;
    jn_void0     nativeResume, nativeDone;
    jn_bool0     nativePause, nativeRender;
} N;

#define NEED(fn) do { N.fn = (void *)fjni_find_native(#fn); if (!N.fn) { fjni_logv_err("[dqv] native %s not registered", #fn); return -1; } } while (0)

/* ctx/thiz/surface are all FAKE_OBJ.  Returns 0 on success. */
int dqv_unity_player_boot(void) {
    NEED(nativeFile); NEED(nativeForwardEventsToDalvik); NEED(initJni); NEED(nativeInitWWW);
    NEED(nativeSetDefaultDisplay); NEED(nativeRecreateGfxState); NEED(nativeResize);
    NEED(nativeFocusChanged); NEED(nativeResume); NEED(nativePause); NEED(nativeRender); NEED(nativeDone);

    JNIEnv *env = &jni;
    jobject thiz = FAKE_OBJ;                 /* the UnityPlayer instance (libunity NewGlobalRef()s it) */
    jobject ctx  = FAKE_OBJ;                 /* the Activity */

    /* --- UnityPlayer constructor ----------------------------------------------------------------
     * NativeLoader.load(nativeLibraryDir) == dlopen(libmono) + dlopen(libunity) + libunity JNI_OnLoad:
     * already done by the loader.                                                                  */
    N.nativeFile(env, thiz, jstr(ANDROID_APK_PATH));  /* getPackageCodePath(): APK is opened as a zip (stat()==S_IFREG required,
                                                         else FatalError "Unable to open/read APK file!") */
    N.nativeFile(env, thiz, jstr(ANDROID_OBB_PATH));  /* OBB (settings.xml useObb=True + md5 key) ; LAST call defines Application.dataPath
                                                         (Boot.cs requires it to end with ".obb") */
#ifdef DQV_FORWARD_EVENTS
    N.nativeForwardEventsToDalvik(env, thiz, JNI_TRUE); /* manifest meta-data unityplayer.ForwardNativeEventsToDalvik=true */
#else
    /* NOT called: with the flag set libunity hands native motion events to libmain's
     * ANativeActivity_forwardMotionEventToDalvik (a no-op here) instead of injecting them itself => no touch. */
#endif
    N.initJni(env, thiz, ctx);                          /* GetJavaVM, NewGlobalRef(thiz), caches Java ids; Context.getIntent()/getExtras() */
    N.nativeInitWWW(env, thiz, (jobject)"com/unity3d/player/WWW"); /* registers 5 WWW natives; offline game, harmless */
    N.nativeSetDefaultDisplay(env, thiz, 0);            /* Display.getDisplayId() */

    /* --- Activity lifecycle: surfaceCreated / surfaceChanged / focus / resume ------------------
     * On Android these arrive on the UI thread / queued to UnityMain in this order:
     *   surfaceCreated -> nativeRecreateGfxState(surface)             [UI thread, immediate]
     *   surfaceChanged -> job: nativeResize(w,h,viewW,viewH)          [UnityMain]  (ignored before engine init)
     *   focus gained   -> job: nativeFocusChanged(true)
     *   resume         -> job: nativeResume()
     * ANativeWindow_fromSurface() (FalsoNDK) must turn FAKE_OBJ into the fake ANativeWindow whose
     * eglCreateWindowSurface() gives the DQV_SCREEN_W x DQV_SCREEN_H rendering target.            */
    N.nativeRecreateGfxState(env, thiz, FAKE_OBJ);
    N.nativeResize(env, thiz, DQV_SCREEN_W, DQV_SCREEN_H, DQV_SCREEN_W, DQV_SCREEN_H);
    N.nativeFocusChanged(env, thiz, JNI_TRUE);
    N.nativeResume(env, thiz);
    return 0;
}

/* One iteration of UnityMain's loop.  Returns 0 when Unity asked to quit (nativeRender()==false =>
 * Java calls Activity.finish()).  The first 2 calls do the real startup (Mono + engine + first level)
 * and take many seconds; later calls render one frame (vsync/limit done by Unity: targetFrameRate). */
int dqv_unity_player_frame(void) {
    return (N.nativeRender(&jni, FAKE_OBJ) & 0xff) ? 1 : 0;
}

/* surfaceChanged: on Android the Java side queues nativeResize() to the UnityMain thread, where it is processed
 * AFTER the engine finished initialising; a nativeResize before the first nativeRender is ignored (Screen.width/
 * height stay 128x128 and everything renders into a 128x128 corner). Call this again after the first frames. */
void dqv_unity_player_resize(void) {
    if (N.nativeResize) N.nativeResize(&jni, FAKE_OBJ, DQV_SCREEN_W, DQV_SCREEN_H, DQV_SCREEN_W, DQV_SCREEN_H);
}

/* Activity.onPause(): nativePause() returns true => Unity wants to shut down -> then nativeDone(). */
void dqv_unity_player_pause(void) { if (N.nativePause) N.nativePause(&jni, FAKE_OBJ); }
void dqv_unity_player_resume(void) {
    if (N.nativeFocusChanged) N.nativeFocusChanged(&jni, FAKE_OBJ, JNI_TRUE);
    if (N.nativeResume) N.nativeResume(&jni, FAKE_OBJ);
}
void dqv_unity_player_quit(void) { if (N.nativeDone) N.nativeDone(&jni, FAKE_OBJ); }

/* ================================================================================================
 *  4. OPTIONAL: org.fmod.FMODAudioDevice emulation (AudioTrack "pull" output of FMOD inside libunity)
 *
 *  libunity includes FMOD Ex; at startup FMOD picks an output plug-in: "OpenSL ES" if dlopen("libOpenSLES.so")
 *  + slCreateEngine work, otherwise "AudioTrack".  DQ5 itself plays everything through libsdlib_android
 *  (OpenSL ES), Unity AudioSource is not used.  If FMOD ends up on the AudioTrack output, Java's
 *  FMODAudioDevice.start() must be emulated (below); the PCM can simply be discarded.
 *  Java original (jadx org/fmod/FMODAudioDevice.java):
 *      fmodInitJni();                          // native, exported: Java_org_fmod_FMODAudioDevice_fmodInitJni
 *      thread: while(run){ if (fmodGetInfo(0) > 0 [sample rate; FMOD initialised]) {
 *                  rate = fmodGetInfo(0); bufLen = fmodGetInfo(1)  [samples]; nBufs = fmodGetInfo(2);
 *                  AudioTrack(STREAM_MUSIC, rate, STEREO, PCM16, max(minBuf, bufLen*nBufs*4));
 *                  if (fmodGetInfo(3) == 1 [running]) { fmodProcess(byteBuffer(bufLen*2*2)); track.write(...) } } }
 *  fmodProcess(ByteBuffer) uses GetDirectBufferAddress(): FalsoJNIs default returns NULL -> override it:
 *      _jni->GetDirectBufferAddress = dqv_GetDirectBufferAddress;  (returns the buffer passed in)
 * ============================================================================================== */
#ifdef DQV_FMOD_EMU
#include <pthread.h>
#include <unistd.h>

typedef jint (*fmod_getinfo_t)(JNIEnv *, jobject, jint);
typedef jint (*fmod_process_t)(JNIEnv *, jobject, jobject);
typedef jint (*fmod_init_t)(JNIEnv *, jobject);

static void *g_fmod_pcm;
static void *dqv_GetDirectBufferAddress(JNIEnv *env, jobject buf) { return (buf == (jobject)&g_fmod_pcm) ? g_fmod_pcm : NULL; }

/* Optional PCM consumer: weak, override to feed sceAudioOut. */
__attribute__((weak)) void dqv_fmod_pcm_out(const int16_t *pcm, int frames, int rate) { (void)pcm; (void)frames; (void)rate; }

static void *fmod_thread(void *arg) {
    fmod_getinfo_t getinfo = (void *)loader_symbol("unity", "Java_org_fmod_FMODAudioDevice_fmodGetInfo");
    fmod_process_t process = (void *)loader_symbol("unity", "Java_org_fmod_FMODAudioDevice_fmodProcess");
    for (;;) {
        if (getinfo(&jni, FAKE_OBJ, 0) <= 0) { usleep(10000); continue; }                       /* not initialised yet */
        int rate = getinfo(&jni, FAKE_OBJ, 0), frames = getinfo(&jni, FAKE_OBJ, 1);
        static int16_t *pcm; static int cap;
        if (cap < frames) { free(pcm); pcm = malloc(frames * 4); cap = frames; }
        g_fmod_pcm = pcm;
        while (getinfo(&jni, FAKE_OBJ, 3) == 1) {                                               /* running */
            process(&jni, FAKE_OBJ, (jobject)&g_fmod_pcm);
            dqv_fmod_pcm_out(pcm, frames, rate);
            usleep((useconds_t)(1000000ull * frames / rate));                                   /* pace like AudioTrack.write */
        }
        usleep(10000);
    }
    return NULL;
}

/* Call right after dqv_unity_player_boot(): emulates FMODAudioDevice.start() */
void dqv_fmod_start(void) {
    fmod_init_t init = (void *)loader_symbol("unity", "Java_org_fmod_FMODAudioDevice_fmodInitJni");
    _jni->GetDirectBufferAddress = dqv_GetDirectBufferAddress;
    if (init) init(&jni, FAKE_OBJ);
    pthread_t t; pthread_create(&t, NULL, fmod_thread, NULL);
}
#endif /* DQV_FMOD_EMU */
