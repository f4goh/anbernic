/*
 * Gestion manette Anbernic RG40XX H (/dev/input/event1) + SDL2 Joystick/GameController (PC)
 */

#ifndef ORIC_INPUT_H
#define ORIC_INPUT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    INPUT_A = 0,
    INPUT_B,
    INPUT_X,
    INPUT_Y,
    INPUT_L1,
    INPUT_R1,
    INPUT_L2,
    INPUT_R2,
    INPUT_SELECT,
    INPUT_START,
    INPUT_MENU,
    INPUT_MAX
} InputButton;

/* Masque de bits pour les 14 entrees mappables + MENU */
#define PAD_BIT_UP     (1u << 0)
#define PAD_BIT_DOWN   (1u << 1)
#define PAD_BIT_LEFT   (1u << 2)
#define PAD_BIT_RIGHT  (1u << 3)
#define PAD_BIT_A      (1u << 4)
#define PAD_BIT_B      (1u << 5)
#define PAD_BIT_X      (1u << 6)
#define PAD_BIT_Y      (1u << 7)
#define PAD_BIT_L1     (1u << 8)
#define PAD_BIT_R1     (1u << 9)
#define PAD_BIT_L2     (1u << 10)
#define PAD_BIT_R2     (1u << 11)
#define PAD_BIT_SELECT (1u << 12)
#define PAD_BIT_START  (1u << 13)
#define PAD_BIT_MENU   (1u << 14)

bool     input_init(void);
void     input_close(void);
void     input_update(void);
bool     input_is_ready(void);

bool     input_down(InputButton b);
int      input_dpad_x(void);
int      input_dpad_y(void);
int      input_left_x(void);
int      input_left_y(void);
int      input_right_x(void);
int      input_right_y(void);

uint32_t input_pad_state_mask(void);

#endif /* ORIC_INPUT_H */
