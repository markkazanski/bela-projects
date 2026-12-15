#pragma once

#include "GridsEngine.h"
#include <cstdint>

struct BassStep {
	bool trig = false;
	bool accent = false;
	bool glide = false; // next bass step also fires: tie and slide into it
	uint8_t level = 0;
	int8_t semis = 0;   // offset from BassParams::rootMidi
};

// Bass rhythm follows the Grids BD lane, gated by its own density (knob 3 +
// kBassDensityBias); pitch is the step's level quantized to kBassDegrees. Ignores
// EngineInputs::muteBd so the bass keeps playing through a Bar kick drop.
class BassLine {
public:
	static BassStep tick(int playStep, int nextPlayStep, const EngineInputs& in,
		uint8_t bdPerturbation, uint8_t density);
	static uint8_t levelAt(int playStep, const EngineInputs& in, uint8_t bdPerturbation);
	static bool wouldTrigger(uint8_t level, uint8_t density);
	static int8_t semisFor(int playStep, uint8_t level);
};
