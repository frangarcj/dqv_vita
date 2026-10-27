/*
 * java.c -- FalsoJNI implementation for Dragon Quest V (Unity 4.7.2, com.square_enix.android_googleplay.dq5)
 *
 * MINIMAL STUB: nothing is implemented yet. The JNI/Java agent owns this file; what is here is
 * enough for JNI_OnLoad of the Unity/Mono/game libs to run and be logged.
 *
 * Debugging aids already in place (lib/falso_jni):
 *   - every FalsoJNI log line also goes to dqv.log
 *   - RegisterNatives records the native method table (fjni_natives[], fjni_find_native(name)) so the
 *     Unity boot code can call UnityPlayer's natives (nativeInit, nativeRender, ...) later.
 * TODO(jni): classes/methods/fields used by libunity (UnityPlayer, Activity, AssetManager, Surface,
 * FMODAudioDevice, ...), libmain (OverrideUnityPlayerNativeActivity), dq5core (LoadFileList),
 * sdlib and sqmkex (Ugh.*).
 */

#include <falso_jni/FalsoJNI.h>
#include <falso_jni/FalsoJNI_Impl.h>
#include <falso_jni/FalsoJNI_Logger.h>

/*
 * JNI Methods
*/

NameToMethodID nameToMethodId[] = {};

MethodsBoolean methodsBoolean[] = {};
MethodsByte methodsByte[] = {};
MethodsChar methodsChar[] = {};
MethodsDouble methodsDouble[] = {};
MethodsFloat methodsFloat[] = {};
MethodsInt methodsInt[] = {};
MethodsLong methodsLong[] = {};
MethodsObject methodsObject[] = {};
MethodsShort methodsShort[] = {};
MethodsVoid methodsVoid[] = {};

/*
 * JNI Fields
*/

// System-wide constant that applications sometimes request
// https://developer.android.com/reference/android/content/Context.html#WINDOW_SERVICE
char WINDOW_SERVICE[] = "window";

// System-wide constant that's often used to determine Android version
// https://developer.android.com/reference/android/os/Build.VERSION.html#SDK_INT
const int SDK_INT = 19; // Android 4.4 / KitKat

NameToFieldID nameToFieldId[] = {
		{ 0, "WINDOW_SERVICE", FIELD_TYPE_OBJECT }, 
		{ 1, "SDK_INT", FIELD_TYPE_INT },
};

FieldsBoolean fieldsBoolean[] = {};
FieldsByte fieldsByte[] = {};
FieldsChar fieldsChar[] = {};
FieldsDouble fieldsDouble[] = {};
FieldsFloat fieldsFloat[] = {};
FieldsInt fieldsInt[] = {
		{ 1, SDK_INT },
};
FieldsObject fieldsObject[] = {
		{ 0, WINDOW_SERVICE },
};
FieldsLong fieldsLong[] = {};
FieldsShort fieldsShort[] = {};

__FALSOJNI_IMPL_CONTAINER_SIZES
