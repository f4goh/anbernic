/*
 * Couche plateforme Linux/SDL2 : timing, boucle UI modale et memoire snapshots
 */

#ifndef BOARD_HW_H
#define BOARD_HW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct timespec absolute_time_t;

absolute_time_t get_absolute_time(void);
absolute_time_t delayed_by_us(absolute_time_t t, int64_t us);
int64_t         to_us_since_boot(absolute_time_t t);
bool            time_reached(absolute_time_t t);
void            busy_wait_until(absolute_time_t t);
uint32_t        time_us_32(void);
void            sleep_ms(uint32_t ms);

/* Pompe SDL2 + manette + rafraichissement ecran pendant les menus/boucles modales */
void            platform_ui_tick(void);
bool            platform_should_quit(void);
void            platform_request_quit(void);

/* Memoire snapshots (remplace la PSRAM RP2350 par un buffer RAM 4 Mo) */
uint8_t        *board_psram_base(void);
#define BOARD_PSRAM_BASE ((uintptr_t)board_psram_base())
uint32_t        board_psram_size(void);
bool            board_psram_quick_test(void);
void            board_psram_read(uint32_t offset, uint8_t *dst, size_t len);
void            board_psram_write(uint32_t offset, const uint8_t *src, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* BOARD_HW_H */
