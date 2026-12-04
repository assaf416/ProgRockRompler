#pragma once
/* Thin C API over the setBfree synth core (tonegen + preamp + reverb + Leslie),
   modelled on setBfree's own b_synth/lv2.c. Only built with ROMPLER_WITH_SETBFREE. */
#ifdef __cplusplus
extern "C" {
#endif

typedef struct sb_synth sb_synth;

sb_synth* sb_create (double sampleRate);
void      sb_destroy (sb_synth*);

/* Raw MIDI bytes (status + data). Channel 1 (status low nibble 0) is the upper manual. */
void sb_midi (sb_synth*, unsigned char* bytes, unsigned long size);

/* setBfree control function by name, value 0..127, e.g. "upper.drawbar8", "rotary.speed-preset". */
void sb_control (sb_synth*, const char* name, unsigned char value);

void sb_panic (sb_synth*);

/* Renders n frames into left/right, overwriting them. */
void sb_render (sb_synth*, float* left, float* right, unsigned int n);

#ifdef __cplusplus
}
#endif
