/*
 *  Colditz Escape - Rewritten Engine for "Escape From Colditz"
 *  Embedded/iOS port layer, derived from work copyright (C) 2008-2025 Aperture Software
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3 of the License, or
 *  (at your option) any later version. See docs/licenses/GPL/LICENSE.txt.
 *  It comes with ABSOLUTELY NO WARRANTY.
 *
 *  softgl.h: access to the software framebuffer
 */
#pragma once
#include <stdint.h>

#define SOFTGL_WIDTH  480
#define SOFTGL_HEIGHT 272

const uint32_t* softgl_frame(void);
