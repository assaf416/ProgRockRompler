/* Based on setBfree b_synth/lv2.c (GPL-2.0-or-later). */
#include <stdlib.h>
#include <string.h>

#include "cfgParser.h"
#include "global_inst.h"
#include "main.h"
#include "midi.h"
#include "pgmParser.h"
#include "program.h"
#include "state.h"
#include "vibrato.h"

#include "sb_glue.h"

/* Symbols the setBfree core expects the host program to provide. */
double SampleRateD = 48000.0;

const ConfigDoc* mainDoc () { return NULL; }
int mainConfig (ConfigContext* cfg) { (void)cfg; return 0; }

struct sb_synth {
	struct b_instance* inst;
	int   boffset;
	float bufA[BUFFER_SIZE_SAMPLES];
	float bufB[BUFFER_SIZE_SAMPLES];
	float bufC[BUFFER_SIZE_SAMPLES];
	float bufD[2][BUFFER_SIZE_SAMPLES];
	float bufL[2][BUFFER_SIZE_SAMPLES];
};

sb_synth* sb_create (double rate)
{
	sb_synth* s = (sb_synth*)calloc (1, sizeof (sb_synth));
	if (!s) return NULL;

	SampleRateD = rate;
	s->boffset  = BUFFER_SIZE_SAMPLES;
	s->inst     = (struct b_instance*)calloc (1, sizeof (struct b_instance));
	struct b_instance* inst = s->inst;

	/* allocSynth() */
	inst->state   = allocRunningConfig ();
	inst->progs   = allocProgs ();
	inst->reverb  = allocReverb ();
	inst->whirl   = allocWhirl ();
	inst->midicfg = allocMidiCfg (inst->state);
	inst->synth   = allocTonegen ();
	inst->preamp  = allocPreamp ();
	initControllerTable (inst->midicfg);
	midiPrimeControllerMapping (inst->midicfg);

	/* initSynth() */
	unsigned int defaultPreset[9] = { 8, 8, 6, 0, 0, 0, 0, 0, 0 };
	initToneGenerator (inst->synth, inst->midicfg);
	initVibrato (inst->synth, inst->midicfg);
	initPreamp (inst->preamp, inst->midicfg);
	initReverb (inst->reverb, inst->midicfg, rate);
	initWhirl (inst->whirl, inst->midicfg, rate);
	initRunningConfig (inst->state, inst->midicfg);
	initMidiTables (inst->midicfg);
	setDrawBars (inst, 0, defaultPreset);
	return s;
}

void sb_destroy (sb_synth* s)
{
	if (!s) return;
	struct b_instance* inst = s->inst;
	freeReverb (inst->reverb);
	freeWhirl (inst->whirl);
	freeToneGenerator (inst->synth);
	freeMidiCfg (inst->midicfg);
	freePreamp (inst->preamp);
	freeProgs (inst->progs);
	freeRunningConfig (inst->state);
	free (inst);
	free (s);
}

void sb_midi (sb_synth* s, unsigned char* bytes, unsigned long size)
{
	parse_raw_midi_data (s->inst, bytes, size);
}

void sb_control (sb_synth* s, const char* name, unsigned char value)
{
	callMIDIControlFunction (s->inst->midicfg, name, value);
}

void sb_panic (sb_synth* s)
{
	midi_panic (s->inst);
}

void sb_render (sb_synth* s, float* left, float* right, unsigned int n)
{
	unsigned int written = 0;
	while (written < n) {
		if (s->boffset >= BUFFER_SIZE_SAMPLES) {
			s->boffset = 0;
			oscGenerateFragment (s->inst->synth, s->bufA, BUFFER_SIZE_SAMPLES);
			preamp (s->inst->preamp, s->bufA, s->bufB, BUFFER_SIZE_SAMPLES);
			reverb (s->inst->reverb, s->bufB, s->bufC, BUFFER_SIZE_SAMPLES);
			whirlProc3 (s->inst->whirl, s->bufC, s->bufL[0], s->bufL[1], s->bufD[0], s->bufD[1], BUFFER_SIZE_SAMPLES);
		}
		unsigned int remain = n - written;
		unsigned int avail  = (unsigned int)(BUFFER_SIZE_SAMPLES - s->boffset);
		unsigned int nread  = remain < avail ? remain : avail;
		memcpy (left + written,  &s->bufL[0][s->boffset], nread * sizeof (float));
		memcpy (right + written, &s->bufL[1][s->boffset], nread * sizeof (float));
		written += nread;
		s->boffset += (int)nread;
	}
}
