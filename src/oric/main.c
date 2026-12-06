/*
 * Point d'entree Oric Atmos Emulator (PC Linux & Anbernic RG40XX H ARM64)
 * Usage :
 *   ./oric-pc              (demarrage normal)
 *   ./oric-pc fichier.tap  (mode Atmos + CLOAD automatique)
 *   ./oric-pc fichier.dsk  (mode Microdisc + boot disquette)
 */

#include "bus.h"

int main(int argc, char **argv)
{
    busInit();
    if (argc > 1) {
        busLoadStartupFile(argv[1]);
    }
    busMainLoop();
    busShutdown();
    return 0;
}
