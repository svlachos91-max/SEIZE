/* SPDX-License-Identifier: GPL-3.0-only
 * SEIZE's side of fm1-base's contract. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "SEIZE"
#define APP_SPLASH_RGB RGB(255, 176, 64)
#define APP_BLOCK 128u                 /* 2.9 ms */
#define APP_CANVAS_PX (240u * 120u)
#define APP_BIG_FONT FONT_M              /* (no 31-dot face: 9 KB of flash) */
#define APP_TOUCH
#define APP_SYSEX
#define APP_USB_ROUTE                  /* the computer's sound is the vocoder's live voice (plat_usb_audio_in) */
int app_sysex(const uint8_t *p, uint32_t n);

/* flash: four songs of 64 KiB from 0x97000, then the store's objects */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}
#define SLOT_AT(i) (0x97000u + (uint32_t)(i) * 65536u)
#define SLOT_BYTES 65536u
#define NSLOT 4u
/* two voices of 42 KiB that found no room behind their song (plat.h PLAT_XDATA1: each sector's last 256 bytes are not ours) */
#define BANK_AT(i) (0xE5000u + (uint32_t)(i) * 45056u)
#define BANK_BYTES 45056u
#define NBANK 2u

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);

#ifdef PLAT_RFM1
/* RemoteFM1's live audio input ("ain1"), from host/rfm1.c. */
#define APP_RFM1_AUDIO_IN
void app_audio_in(const int16_t *lr, uint32_t n);
void app_audio_in_info(uint32_t state, uint32_t latency);
#endif
