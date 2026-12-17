#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <stdint.h>
#include <jni.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_main.h>
#include "host.h"
#include "win32hle.h"

extern int wa1_register_shims(void);

static uint32_t g_fb[640 * 480];

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    const char *base = SDL_AndroidGetInternalStoragePath();
    if (!base || !*base) {
        fprintf(stderr, "[wa1] no Android internal storage path\n");
        return 1;
    }

    char game_dir[PATH_MAX];
    if (snprintf(game_dir, sizeof game_dir, "%s/game", base) >= (int)sizeof game_dir) {
        fprintf(stderr, "[wa1] internal path too long\n");
        return 1;
    }
    if (chdir(game_dir) != 0 || access("WhiteAlbum-ZH.exe", R_OK) != 0) {
        fprintf(stderr, "[wa1] game files missing in %s\n", game_dir);
        return 1;
    }

    recomp_host_init();
    fprintf(stderr, "[wa1] registered %d extra Win32 shims\n", wa1_register_shims());
    hle_set_command_line("\"./WhiteAlbum-ZH.exe\"");

    memset(g_fb, 0, sizeof g_fb);
    hle_gdi_set_target(g_fb, 640, 480);
    hle_gdi_window_surface((uint8_t *)g_fb, 640, 480, 640 * 4, 32);
    if (hle_screen_open("White Album 1 (1998)", 0, 0) != 0)
        fprintf(stderr, "[wa1] SDL screen unavailable; continuing with the framebuffer only\n");
    if (recomp_host_boot("./WhiteAlbum-ZH.exe")) return 2;
    return (int)recomp_host_run();
}

static void push_virtual_event(int code, intptr_t a, intptr_t b) {
    if (!hle_screen_sdl_window()) return;
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = SDL_USEREVENT;
    e.user.code = code;
    e.user.data1 = (void *)a;
    e.user.data2 = (void *)b;
    SDL_PushEvent(&e);
}

JNIEXPORT void JNICALL Java_com_dsh_wa1_GameActivity_nativeVirtualMove(JNIEnv *env, jclass cls, jint dx, jint dy) {
    (void)env;
    (void)cls;
    push_virtual_event(HLE_VIRT_MOVE, dx, dy);
}

JNIEXPORT void JNICALL Java_com_dsh_wa1_GameActivity_nativeVirtualClick(JNIEnv *env, jclass cls, jint button) {
    (void)env;
    (void)cls;
    push_virtual_event(HLE_VIRT_CLICK, button, 0);
}

JNIEXPORT void JNICALL Java_com_dsh_wa1_GameActivity_nativeVirtualClickCenter(JNIEnv *env, jclass cls, jint button) {
    (void)env;
    (void)cls;
    push_virtual_event(HLE_VIRT_CENTER, 0, 0);
    push_virtual_event(HLE_VIRT_CLICK, button, 0);
}

JNIEXPORT void JNICALL Java_com_dsh_wa1_GameActivity_nativeVirtualCenter(JNIEnv *env, jclass cls) {
    (void)env;
    (void)cls;
    push_virtual_event(HLE_VIRT_CENTER, 0, 0);
}
