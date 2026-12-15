#pragma once

#include <cstdint>

// Bela-free so BassLine/BassVoice build in host tests; PepperPins.h includes this.

// Semitones above BassParams::rootMidi. Index 0 = root, 1 = octave (accented odd
// beats), the rest are passing notes picked by descending Grids level.
constexpr int8_t kBassDegrees[] = {0, 12, 7, 10, 3, 5};
constexpr int kNumBassDegrees = (int)(sizeof(kBassDegrees) / sizeof(kBassDegrees[0]));

// Added to the knob 3 bass density so the bass also plays near-threshold
// "ghost kick" steps of the BD lane.
constexpr int kBassDensityBias = 40;

// Grids level above which a step counts as accented (matches GridsEngine).
constexpr int kBassAccentLevel = 192;

enum class BassWave : uint8_t { kSaw = 0, kSquare = 1 };

struct BassParams {
	int rootMidi = 33;           // A1
	BassWave wave = BassWave::kSaw;
	float cutoffHz = 180.f;      // filter floor
	float resonance = 0.6f;      // 0..0.95
	float envAmountOct = 3.5f;   // filter env depth in octaves
	float accentBoost = 1.6f;    // filter env + level multiplier on accents
	float decayMs = 220.f;       // amp decay, time to ~-60 dB (x3 when tied)
	float filterDecayMs = 120.f; // filter env, time to ~-60 dB
	float glideMs = 45.f;
	float level = 0.4f;          // keep <= 0.5 (~±2.5 V, DC-coupled jack)
};

// Bass CV outputs (CV 5 gate, CV 6 pitch, CV 7 accent), in DAC units 0..1.
struct BassCvCalib {
	float gateHigh = 0.85f;        // gate / accent high level (match trigHigh)
	float pitchPerOct = 0.2f;      // DAC units per octave (0..1 = 0..5 V -> 1 V/oct)
	float pitchOffset = 0.f;       // DAC value for rootMidi
	float gateFrac = 0.5f;         // untied gate length as a fraction of one step
};
