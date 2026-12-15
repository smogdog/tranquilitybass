/* Tranquility Bass: sound bites, 8 kHz 4-bit IMA ADPCM (tools/make_clips.py writes clips_data.c) */
#ifndef TQB_CLIPS_H
#define TQB_CLIPS_H
#include <stdint.h>
#define CLIP_SR 8000.f
typedef struct { const char *name; const uint8_t *data; uint32_t n; } tqb_clip_t;
extern const tqb_clip_t TQB_CLIPS[];
extern const int TQB_NCLIPS;
#endif
