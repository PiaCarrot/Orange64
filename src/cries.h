#pragma once
#include <stdint.h>

// Trigger once per event. A new request fades out the previous cry first.
void cry_start(uint16_t species);

// Text / Ball effects stream independently of the species cry and music.
void sfx_start(unsigned id);
const int16_t *sfx_block(short *music,int frames);

// Call on the cached mixer_poll output before reverb and AI submission.
// frames counts stereo pairs at 22050 Hz. No MIDI channel is consumed.
void cry_mix(short *music, int frames);
