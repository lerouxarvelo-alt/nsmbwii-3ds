#pragma once
#include "setup.h"
/* BGR8, bottom to top in each column as used by the 3DS framebuffers. */
void draw_sky(uint8_t *pixels, int width, int height);
void draw_menu(uint8_t *pixels, const Screen *s);
