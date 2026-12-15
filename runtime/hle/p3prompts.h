// Pikmin 3 Deluxe's button prompts (p3prompts.c): its picture fonts' sheets redrawn for the controller in use, at 3x.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "../nvn/vulkan/texmods.h"

// Could a texture this size be one of the sheets (then p3prompts_sheet decides): worth looking at as it's uploaded
bool p3prompts_candidate(uint32_t w, uint32_t h);
// Which sheet the level's bytes as uploaded are (-1: none)
int p3prompts_sheet(const uint8_t *level0, uint64_t size, uint32_t w, uint32_t h, uint32_t format, uint32_t wb, uint32_t hb,
                    uint32_t bhl, uint32_t bdl);
// Its replacement, made now (state 1: ready): the level as stored (block linear BC3, wb x hb blocks)
ModImage *p3prompts_make(int sheet, uint64_t key, const uint8_t *level0, uint32_t wb, uint32_t hb, uint32_t bhl, uint32_t bdl);
