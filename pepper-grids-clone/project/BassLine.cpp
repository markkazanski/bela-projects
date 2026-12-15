#include "BassLine.h"
#include "BassConfig.h"
#include <algorithm>

uint8_t BassLine::levelAt(int playStep, const EngineInputs& in, uint8_t bdPerturbation) {
	const uint8_t raw = GridsEngine::levelAt((uint8_t)playStep, 0, in.mapX, in.mapY);
	if (raw == 0)
		return 0;
	if (raw < 255 - bdPerturbation)
		return (uint8_t)(raw + bdPerturbation);
	return 255;
}

bool BassLine::wouldTrigger(uint8_t level, uint8_t density) {
	if (density == 0 || level == 0)
		return false;
	const int biased = std::min(255, (int)density + kBassDensityBias);
	const uint8_t threshold = (uint8_t)~(uint8_t)biased;
	return level > threshold;
}

int8_t BassLine::semisFor(int playStep, uint8_t level) {
	if (playStep % 16 == 0)
		return kBassDegrees[0];
	if (level > kBassAccentLevel) {
		const bool oddBeat = (playStep / 4) % 2 == 1;
		return kBassDegrees[oddBeat ? 1 : 0];
	}
	const int passing = kNumBassDegrees - 2;
	const int idx = 2 + (kBassAccentLevel - (int)level) * passing / (kBassAccentLevel + 1);
	return kBassDegrees[std::min(std::max(idx, 2), kNumBassDegrees - 1)];
}

BassStep BassLine::tick(int playStep, int nextPlayStep, const EngineInputs& in,
	uint8_t bdPerturbation, uint8_t density) {
	BassStep out;
	const uint8_t level = levelAt(playStep, in, bdPerturbation);
	out.level = level;
	if (!wouldTrigger(level, density))
		return out;
	out.trig = true;
	out.accent = level > kBassAccentLevel;
	out.semis = semisFor(playStep, level);
	out.glide = wouldTrigger(levelAt(nextPlayStep, in, bdPerturbation), density);
	return out;
}
