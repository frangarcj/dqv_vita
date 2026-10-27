#include <cstdlib>
#include <cstring>
#include <cstdio>
#include "ANativeWindow.h"

/* The port may override the surface size (strong definitions in the loader). */
extern "C" {
    int ANativeWindow_fake_width __attribute__((weak)) = 960;
    int ANativeWindow_fake_height __attribute__((weak)) = 544;
}

typedef struct nativeWindow {
    int dummy;
} nativeWindow;

ANativeWindow * ANativeWindow_create() {
    nativeWindow win;

    auto ret = (ANativeWindow *) malloc(sizeof(nativeWindow));
    memcpy(ret, &win, sizeof(nativeWindow));

    return ret;
}

int32_t ANativeWindow_getWidth(ANativeWindow* window) {
    return ANativeWindow_fake_width;
}

int32_t ANativeWindow_getHeight(ANativeWindow* window) {
    return ANativeWindow_fake_height;
}

int32_t ANativeWindow_getFormat(ANativeWindow* window) {
    return 1; // AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM
}

int32_t ANativeWindow_setBuffersGeometry(ANativeWindow* window,
                                         int32_t width, int32_t height, int32_t format) {
    return 0;
}
