/*
 * asset_manager.c -- NDK AAssetManager over the extracted APK assets (ASSETS_PATH, see config.h).
 * Only what the game libs import: AAssetManager_fromJava/open, AAsset_read/seek/getLength/close.
 * TODO(data): Unity 4 normally reads the APK as a zip itself (see io_map_path *.apk) and only uses
 * AAssetManager for a few files; the data agent may replace this with an APK/OBB-backed VFS.
 */
#include <falso_ndk/AAssetManager.h>

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <psp2/io/fcntl.h>

#include "config.h"
#include "utils/logger.h"

typedef struct { SceUID fd; off_t size; } fake_asset;

static char g_fake_mgr;

AAssetManager *AAssetManager_fromJava(void *env, void *assetManager) {
    (void)env; (void)assetManager;
    return (AAssetManager *)&g_fake_mgr;
}

AAsset *AAssetManager_open(AAssetManager *mgr, const char *filename, int mode) {
    (void)mgr; (void)mode;
    char path[512];
    snprintf(path, sizeof(path), ASSETS_PATH "%s", filename);
    SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (fd < 0) {
        l_debug("AAssetManager_open(%s): not found", path);
        return NULL;
    }
    fake_asset *a = malloc(sizeof(*a));
    a->fd = fd;
    a->size = sceIoLseek32(fd, 0, SCE_SEEK_END);
    sceIoLseek32(fd, 0, SCE_SEEK_SET);
    l_debug("AAssetManager_open(%s): %p size=%ld", path, a, (long)a->size);
    return (AAsset *)a;
}

int AAsset_read(AAsset *asset, void *buf, size_t count) {
    fake_asset *a = (fake_asset *)asset;
    return sceIoRead(a->fd, buf, count);
}

off_t AAsset_seek(AAsset *asset, off_t offset, int whence) {
    fake_asset *a = (fake_asset *)asset;
    return sceIoLseek32(a->fd, offset, whence);
}

off_t AAsset_getLength(AAsset *asset) {
    return ((fake_asset *)asset)->size;
}

void AAsset_close(AAsset *asset) {
    fake_asset *a = (fake_asset *)asset;
    if (!a) return;
    sceIoClose(a->fd);
    free(a);
}
