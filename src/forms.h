#pragma once
#include <stdint.h>

// Long English names for the model viewer, dex and transformation reveals.
// The cartridge nickname and species records keep the original short name.
enum { FORM_LABEL_SIZE=40 };
const char *form_label(uint16_t id,char out[FORM_LABEL_SIZE]);
