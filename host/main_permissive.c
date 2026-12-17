#include "host.h"
#include <stdio.h>
int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <game.exe>\n", argv[0]);
        return 64;
    }
    recomp_host_init();
    if (recomp_host_boot_permissive(argv[1])) return 2;
    return (int)recomp_host_run();
}
