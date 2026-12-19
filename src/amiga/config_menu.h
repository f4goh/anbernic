#ifndef CONFIG_MENU_H
#define CONFIG_MENU_H

#include <stdbool.h>

/* Run the OSD menu. runtime=false at startup, runtime=true when paused mid-emulation.
 * Returns true to start/resume emulation, false if user chose Quit. */
bool config_menu_run(bool runtime);

#endif /* CONFIG_MENU_H */
