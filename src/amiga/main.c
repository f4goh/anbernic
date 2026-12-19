/*
 * Point d'entree Amiga Emulator (PC Linux & Anbernic RG40XX H ARM64)
 * Aucun parametre argc/argv requis : configuration interactive via le menu SDL2.
 */

#include "amiga_config.h"

#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern void real_main(int argc, char **argv);

static const char *s_last_stage = "init";

void amiga_boot_log(const char *stage)
{
    s_last_stage = stage;
    FILE *f = fopen("amiga_boot.log", "a");
    if (f) {
        fprintf(f, "[BOOT] %s\n", stage);
        fclose(f);
    }
}

static void crash_handler(int sig)
{
    FILE *f = fopen("amiga_boot.log", "a");
    if (f) {
        fprintf(f, "[CRASH] signal=%d stage=%s\n", sig, s_last_stage);
        fclose(f);
    }
    fprintf(stderr, "[CRASH] signal=%d stage=%s\n", sig, s_last_stage);
    _exit(128 + sig);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    FILE *f = fopen("amiga_boot.log", "w");
    if (f) {
        fprintf(f, "[BOOT] main start\n");
        fclose(f);
    }

    signal(SIGSEGV, crash_handler);
    signal(SIGABRT, crash_handler);
    signal(SIGBUS,  crash_handler);
    signal(SIGILL,  crash_handler);

    amiga_config_load(&g_amiga_cfg, "amiga.cfg");

    char *fake_argv[] = { "amiga", NULL };
    real_main(1, fake_argv);
    return 0;
}
