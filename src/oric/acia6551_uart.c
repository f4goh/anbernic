/*
 * Backend UART POSIX (PC uniquement : /dev/ttyUSB0, /dev/ttyACM0) pour ACIA 6551
 * Desactive sur Anbernic ARM64 (pas de driver ttyUSB dans le noyau muOS)
 */

#include "acia6551.h"

#include <stdio.h>
#include <string.h>

#ifdef PLATFORM_PC

#include <errno.h>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#define COM_FIFO_SIZE 512U
#define COM_FIFO_MASK (COM_FIFO_SIZE - 1U)

static uint8_t  s_fifoBuf[COM_FIFO_SIZE];
static uint16_t s_fifoHead  = 0;
static uint16_t s_fifoTail  = 0;
static int      s_uartFd    = -1;
static char     s_uartDev[64] = "/dev/ttyUSB0";

static uint32_t s_curBaud     = 0;
static int      s_curBits     = 0;
static char     s_curParity   = 0;
static int      s_curStopbits = 0;

void acia_uart_set_device(const char *dev_path)
{
    if (dev_path && dev_path[0]) {
        snprintf(s_uartDev, sizeof(s_uartDev), "%s", dev_path);
    }
}

const char *acia_uart_get_device(void)
{
    return s_uartDev;
}

bool acia_uart_is_open(void)
{
    return s_uartFd >= 0;
}

static speed_t baud_to_speed(uint32_t baud)
{
    switch (baud) {
        case 50:     return B50;
        case 75:     return B75;
        case 110:    return B110;
        case 134:    return B134;
        case 150:    return B150;
        case 300:    return B300;
        case 600:    return B600;
        case 1200:   return B1200;
        case 1800:   return B1800;
        case 2400:   return B2400;
        case 4800:   return B4800;
        case 9600:   return B9600;
        case 19200:  return B19200;
        case 38400:  return B38400;
        case 57600:  return B57600;
        case 115200: return B115200;
        default:     return B9600;
    }
}

static void com_poll_rx(void)
{
    if (s_uartFd < 0) {
        return;
    }
    uint8_t buf[64];
    ssize_t n = read(s_uartFd, buf, sizeof(buf));
    if (n > 0) {
        for (ssize_t i = 0; i < n; i++) {
            uint16_t next = (uint16_t)((s_fifoHead + 1u) & COM_FIFO_MASK);
            if (next != s_fifoTail) {
                s_fifoBuf[s_fifoHead] = buf[i];
                s_fifoHead = next;
            }
        }
    }
}

static uint8_t com_stat(uint8_t stat)
{
    return (uint8_t)(stat | ASTF_CARRIER | ASTF_DSR);
}

static bool com_has_byte(uint8_t *data)
{
    if (s_fifoHead == s_fifoTail) {
        return false;
    }
    *data = s_fifoBuf[s_fifoTail];
    return true;
}

static bool com_get_byte(uint8_t *data)
{
    if (s_fifoHead == s_fifoTail) {
        return false;
    }
    *data = s_fifoBuf[s_fifoTail];
    s_fifoTail = (uint16_t)((s_fifoTail + 1u) & COM_FIFO_MASK);
    return true;
}

static bool com_put_byte(uint8_t data)
{
    if (s_uartFd < 0) {
        return false;
    }
    ssize_t w = write(s_uartFd, &data, 1);
    return w == 1;
}

static bool com_set_config(uint32_t baud, int bits, char parity, int stopbits)
{
    if (baud == 0) {
        return false;
    }
    if (s_uartFd < 0) {
        s_uartFd = open(s_uartDev, O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (s_uartFd < 0) {
            return false;
        }
    } else if (baud == s_curBaud && bits == s_curBits &&
               parity == s_curParity && stopbits == s_curStopbits) {
        return true;
    }

    struct termios tty;
    if (tcgetattr(s_uartFd, &tty) != 0) {
        return false;
    }

    cfmakeraw(&tty);
    speed_t spd = baud_to_speed(baud);
    cfsetispeed(&tty, spd);
    cfsetospeed(&tty, spd);

    tty.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS);
    switch (bits) {
        case 5: tty.c_cflag |= CS5; break;
        case 6: tty.c_cflag |= CS6; break;
        case 7: tty.c_cflag |= CS7; break;
        default: tty.c_cflag |= CS8; break;
    }
    if (parity == 'E' || parity == 'e') {
        tty.c_cflag |= PARENB;
    } else if (parity == 'O' || parity == 'o') {
        tty.c_cflag |= (PARENB | PARODD);
    }
    if (stopbits == 2) {
        tty.c_cflag |= CSTOPB;
    }
    tty.c_cflag |= (CLOCAL | CREAD);
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 0;

    if (tcsetattr(s_uartFd, TCSANOW, &tty) != 0) {
        return false;
    }

    s_curBaud     = baud;
    s_curBits     = bits;
    s_curParity   = parity;
    s_curStopbits = stopbits;
    return true;
}

static void com_done(struct acia *acia)
{
    if (s_uartFd >= 0) {
        close(s_uartFd);
        s_uartFd = -1;
    }
    s_curBaud = 0;
    s_fifoHead = s_fifoTail = 0;
    acia_init_none(acia);
}

bool acia_init_com(struct acia *acia)
{
    s_fifoHead = s_fifoTail = 0;
    if (s_uartFd >= 0) {
        close(s_uartFd);
        s_uartFd = -1;
    }
    acia->done       = com_done;
    acia->stat       = com_stat;
    acia->has_byte   = com_has_byte;
    acia->get_byte   = com_get_byte;
    acia->put_byte   = com_put_byte;
    acia->set_config = com_set_config;
    acia->poll_rx    = com_poll_rx;

    if (!com_set_config(115200, 8, 'N', 1)) {
        acia_init_none(acia);
        return false;
    }
    return true;
}

#else /* PLATFORM_ANBERNIC */

void        acia_uart_set_device(const char *dev_path) { (void)dev_path; }
const char *acia_uart_get_device(void) { return "N/A (Anbernic)"; }
bool        acia_uart_is_open(void) { return false; }

bool acia_init_com(struct acia *acia)
{
    acia_init_none(acia);
    return false;
}

#endif
