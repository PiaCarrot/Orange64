#pragma once

#include <stdint.h>

// Pass the absolute pickup_mesh index (0..124), plus the original 0xRRGGBB
// vertex color before scene lighting. Ordinary and unknown Balls pass through.
uint32_t ball_color(uint16_t ball_id,int vertex_index,uint32_t rgb);
