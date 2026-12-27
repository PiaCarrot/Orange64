#pragma once
#include <stdint.h>

// The row numbers agree with tools/word_archive.py. Each info row ends
// with a copy of the original index's category byte after the record.
enum { WORD_NOTES, WORD_STORY, WORD_INFO, WORD_BANKS };

// The return value includes embedded and terminating zeroes. A missing,
// malformed or oversized row returns zero and the caller ignores the buffer.
unsigned word_record(unsigned bank,unsigned expected,unsigned row,void *dest,unsigned capacity);
