#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include "host.h"
#include "win32hle.h"

extern int wa1_register_shims(void);

static uint32_t g_fb[640 * 480];

static void save_frame(const char *path) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        static const char header[] = "P6\n640 480\n255\n";
        (void)!write(fd, header, sizeof header - 1);
        uint8_t row[640 * 3];
        for (int y = 0; y < 480; y++) {
            for (int x = 0; x < 640; x++) {
                uint32_t c = g_fb[y * 640 + x];
                row[x * 3 + 0] = (uint8_t)((c >> 16) & 0xFF);
                row[x * 3 + 1] = (uint8_t)((c >> 8) & 0xFF);
                row[x * 3 + 2] = (uint8_t)(c & 0xFF);
            }
            (void)!write(fd, row, sizeof row);
        }
        close(fd);
    }
}

static void dump_frame(int sig) {
    (void)sig;
    save_frame("/root/workspace/wa1-1998/frame.ppm");
    _exit(0);
}

static void snap_frame(int sig) {
    (void)sig;
    save_frame("/root/workspace/wa1-1998/snap.ppm");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <game.exe>\n", argv[0]);
        return 64;
    }
    recomp_host_init();
    fprintf(stderr, "[wa1] registered %d extra Win32 shims\n", wa1_register_shims());
    signal(SIGTERM, dump_frame);
    signal(SIGINT, dump_frame);
    signal(SIGUSR1, snap_frame);
    memset(g_fb, 0, sizeof g_fb);
    hle_gdi_set_target(g_fb, 640, 480);
    hle_gdi_window_surface((uint8_t *)g_fb, 640, 480, 640 * 4, 32);
    if (hle_screen_open("White Album 1 (1998)", 0, 0) != 0)
        fprintf(stderr, "[wa1] SDL screen unavailable; continuing with the framebuffer only\n");
    if (recomp_host_boot(argv[1])) return 2;
    return (int)recomp_host_run();
}
