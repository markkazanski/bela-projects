#include "BarLeds.h"
#include "BassCvOut.h"
#include "BassLine.h"
#include "BassVoice.h"
#include "DensityMacro.h"
#include "FillRamp.h"
#include "GridsEngine.h"
#include "Patterns.h"
#include "Stutter.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static EngineInputs fullDensity() {
	EngineInputs in;
	in.mapX = 0;
	in.mapY = 0;
	in.chaos = 0;
	for (int p = 0; p < kEngineVoices; ++p)
		in.density[p] = 255;
	return in;
}

static void test_patterns_meta() {
	assert(Patterns::kGridSize == 5);
	assert(Patterns::kSteps == 32);
	assert(Patterns::kNodeBytes == 96);
	const uint8_t* n = Patterns::nodeData(0);
	assert(n[0] == 255);
}

static void test_density_zero_silent() {
	GridsEngine e;
	e.seed(1);
	EngineInputs in = fullDensity();
	in.density[0] = 0;
	for (int s = 0; s < 32; ++s) {
		StepResult r = e.tick(s, in);
		assert(!r.trig[0]);
	}
}

static void test_corner_node_bd() {
	GridsEngine e;
	e.seed(1);
	EngineInputs in;
	in.mapX = 192;
	in.mapY = 192;
	in.chaos = 0;
	in.density[0] = 255;
	in.density[1] = 0;
	in.density[2] = 0;
	const int nodeId = Patterns::kDrumMap[3][3];
	const uint8_t expect = Patterns::nodeData(nodeId)[0];
	StepResult r = e.tick(0, in);
	assert(std::abs((int)r.level[0] - (int)expect) <= 1);
	assert(r.trig[0]);
}

static void test_deterministic() {
	GridsEngine a, b;
	a.seed(99);
	b.seed(99);
	EngineInputs in = fullDensity();
	in.chaos = 40;
	for (int s = 0; s < 64; ++s) {
		StepResult ra = a.tick(s % 32, in);
		StepResult rb = b.tick(s % 32, in);
		assert(ra.trig[0] == rb.trig[0]);
		assert(ra.trig[1] == rb.trig[1]);
		assert(ra.trig[2] == rb.trig[2]);
		assert(ra.trig[3] == rb.trig[3]);
	}
}

static void test_node_reproduction() {
	const int coords[] = {0, 64, 128, 192};
	GridsEngine e;
	e.seed(1);
	EngineInputs in = fullDensity();
	for (int xi : coords) {
		for (int yi : coords) {
			const uint8_t nodeId =
				Patterns::kDrumMap[xi >> 6][yi >> 6];
			in.mapX = (uint8_t)xi;
			in.mapY = (uint8_t)yi;
			for (int p = 0; p < 3; ++p) {
				for (int s = 0; s < 32; ++s) {
					const uint8_t expect =
						Patterns::nodeData(nodeId)[p * 32 + s];
					StepResult r = e.tick(s, in);
					assert(std::abs((int)r.level[p] - (int)expect) <= 1);
				}
			}
		}
	}
}

static void test_jungle_scope1_exact() {
	struct Pt {
		uint8_t x;
		uint8_t y;
		uint8_t node;
	} const pts[] = {
		{192, 192, (uint8_t)Patterns::kDrumMap[3][3]},
		{192, 128, (uint8_t)Patterns::kDrumMap[3][2]},
		{128, 192, (uint8_t)Patterns::kDrumMap[2][3]},
	};
	GridsEngine e;
	e.seed(1);
	EngineInputs in = fullDensity();
	in.chaos = 0;
	for (const Pt& pt : pts) {
		in.mapX = pt.x;
		in.mapY = pt.y;
		const uint8_t* node = Patterns::nodeData(pt.node);
		for (int p = 0; p < 3; ++p) {
			for (int s = 0; s < 32; ++s) {
				const uint8_t expect = node[p * 32 + s];
				StepResult r = e.tick(s, in);
				if (expect == 0)
					assert(r.level[p] == 0);
				else
					assert(r.level[p] == expect);
			}
		}
	}
}

static void test_chaos_zero_skips_perturbation() {
	GridsEngine e;
	e.seed(42);
	EngineInputs in = fullDensity();
	in.mapX = 192;
	in.mapY = 192;
	in.chaos = 255;
	e.tick(0, in);
	in.chaos = 0;
	const uint8_t expect = Patterns::nodeData(Patterns::kDrumMap[3][3])[32 + 7];
	StepResult r = e.tick(7, in);
	assert(r.level[1] == expect);
}

static void test_blend_in_range() {
	GridsEngine e;
	e.seed(1);
	EngineInputs in = fullDensity();
	in.mapX = 96;
	in.mapY = 96;
	const int i = in.mapX >> 6;
	const int j = in.mapY >> 6;
	const int ni0 = Patterns::kDrumMap[i][j];
	const int ni1 = Patterns::kDrumMap[i + 1][j];
	const int ni2 = Patterns::kDrumMap[i][j + 1];
	const int ni3 = Patterns::kDrumMap[i + 1][j + 1];
	for (int p = 0; p < 3; ++p) {
		for (int s = 0; s < 32; ++s) {
			const int off = p * 32 + s;
			const uint8_t v0 = Patterns::nodeData(ni0)[off];
			const uint8_t v1 = Patterns::nodeData(ni1)[off];
			const uint8_t v2 = Patterns::nodeData(ni2)[off];
			const uint8_t v3 = Patterns::nodeData(ni3)[off];
			const uint8_t lo =
				std::min({v0, v1, v2, v3});
			const uint8_t hi =
				std::max({v0, v1, v2, v3});
			StepResult r = e.tick(s, in);
			assert(r.level[p] >= lo && r.level[p] <= hi);
		}
	}
}

static void test_density_monotonic() {
	GridsEngine e;
	e.seed(1);
	EngineInputs in = fullDensity();
	in.mapX = 128;
	in.mapY = 128;
	const int densities[] = {64, 128, 192, 255};
	for (int p = 0; p < 3; ++p) {
		int prev = -1;
		for (int d : densities) {
			in.density[p] = (uint8_t)d;
			int count = 0;
			for (int s = 0; s < 32; ++s) {
				StepResult r = e.tick(s, in);
				if (r.trig[p])
					count++;
			}
			assert(count >= prev);
			prev = count;
		}
		in.density[p] = 255;
		for (int s = 0; s < 32; ++s) {
			StepResult r = e.tick(s, in);
			if (r.level[p] > 0)
				assert(r.trig[p]);
		}
	}
}

static uint8_t expectedLevel(GridsEngine& e, int step, int part, const EngineInputs& in) {
	uint8_t raw = GridsEngine::levelAt((uint8_t)step, (uint8_t)part, in.mapX, in.mapY);
	const uint8_t pert = e.perturbation(part);
	if (raw == 0)
		return 0;
	if (raw < 255 - pert)
		return (uint8_t)(raw + pert);
	return 255;
}

static void test_level_at_matches_tick() {
	const int coords[] = {0, 64, 128, 192};
	GridsEngine e;
	e.seed(1);
	EngineInputs in = fullDensity();
	in.chaos = 0;
	for (int xi : coords) {
		for (int yi : coords) {
			in.mapX = (uint8_t)xi;
			in.mapY = (uint8_t)yi;
			for (int s = 0; s < 32; ++s) {
				StepResult r = e.tick(s, in);
				for (int p = 0; p < 3; ++p) {
					const uint8_t want = expectedLevel(e, s, p, in);
					assert(r.level[p] == want);
				}
			}
		}
	}
}

static void test_fm_density_zero_silent() {
	GridsEngine e;
	e.seed(2);
	EngineInputs in = fullDensity();
	in.density[3] = 0;
	for (int s = 0; s < 32; ++s) {
		StepResult r = e.tick(s, in);
		assert(!r.trig[3]);
	}
}

static void test_fm_mirrored_level() {
	GridsEngine e;
	e.seed(3);
	EngineInputs in = fullDensity();
	in.mapX = 80;
	in.mapY = 160;
	in.chaos = 0;
	in.density[3] = 255;
	for (int s = 0; s < 32; ++s) {
		StepResult r = e.tick(s, in);
		const uint8_t raw = GridsEngine::fmLevelAt((uint8_t)s, in.mapX, in.mapY);
		const uint8_t pert = e.perturbation(3);
		uint8_t want = raw;
		if (raw > 0) {
			if (raw < 255 - pert)
				want = (uint8_t)(raw + pert);
			else
				want = 255;
		}
		assert(r.level[3] == want);
	}
}

static void test_density_macro() {
	assert(applyDensityMacro(128, 0.f) == 128);
	assert(applyDensityMacro(0, 1.f) == 0);
	assert(applyDensityMacro(0, -1.f) == 0);
	assert(applyDensityMacro(200, 1.f) == 255);
	assert(applyDensityMacro(200, -1.f) == 0);
	const uint8_t d = 100;
	uint8_t prev = applyDensityMacro(d, -1.f);
	for (int i = -100; i <= 100; ++i) {
		const float e = (float)i / 100.f;
		const uint8_t got = applyDensityMacro(d, e);
		assert(got >= prev);
		prev = got;
	}
}

static void test_bar_pos_to_led() {
	assert(barPosToLed(0.f) == 0);
	assert(barPosToLed(1.f) == 9);
	assert(barPosToLed(0.55f) == 5);
	assert(barPosToLed(-0.5f) == 0);
	assert(barPosToLed(1.5f) == 9);
}

static void test_square_pos_to_quad_led() {
	assert(squarePosToQuadLed(0.f, 0.f) == 4);
	assert(squarePosToQuadLed(1.f, 0.f) == 5);
	assert(squarePosToQuadLed(0.f, 1.f) == 6);
	assert(squarePosToQuadLed(1.f, 1.f) == 7);
	assert(squarePosToQuadLed(0.25f, 0.25f) == 4);
	assert(squarePosToQuadLed(0.75f, 0.75f) == 7);
}

static void test_freeze_lengths() {
	GridsEngine e;
	assert(e.freezeLength() == 4);
	assert(e.playStep(13) == 13);
	const int lens[] = {1, 2, 4, 8};
	const int starts[] = {0, 5, 30, 31};
	for (int start : starts) {
		for (int len : lens) {
			e.setFreeze(true, start);
			e.setFreezeLength(len);
			assert(e.freezeLength() == len);
			for (int k = 0; k < 64; ++k) {
				const int clk = (start + k) % Patterns::kSteps;
				assert(e.playStep(clk) == (start + k % len) % Patterns::kSteps);
			}
		}
	}
	e.setFreeze(true, 3);
	assert(e.freezeLength() == 4);
	e.setFreezeLength(8);
	e.setFreeze(false, 0);
	assert(e.freezeLength() == 4);
	assert(e.playStep(9) == 9);
}

static void test_freeze_length_clamp() {
	GridsEngine e;
	e.setFreezeLength(0);
	assert(e.freezeLength() == 1);
	e.setFreezeLength(-3);
	assert(e.freezeLength() == 1);
	e.setFreezeLength(3);
	assert(e.freezeLength() == 2);
	e.setFreezeLength(7);
	assert(e.freezeLength() == 4);
	e.setFreezeLength(100);
	assert(e.freezeLength() == 8);
}

static void test_stutter_zones() {
	assert(stutterLenFromBarPos(0.f, 4) == 8);
	assert(stutterLenFromBarPos(0.1f, 4) == 8);
	assert(stutterLenFromBarPos(0.3f, 8) == 4);
	assert(stutterLenFromBarPos(0.6f, 4) == 2);
	assert(stutterLenFromBarPos(0.9f, 4) == 1);
	assert(stutterLenFromBarPos(1.f, 4) == 1);
	assert(stutterLenFromBarPos(-1.f, 4) == 8);
	assert(stutterLenFromBarPos(2.f, 4) == 1);
	// Hysteresis: hold the current zone just past its edge.
	assert(stutterLenFromBarPos(0.26f, 8) == 8);
	assert(stutterLenFromBarPos(0.29f, 8) == 4);
	assert(stutterLenFromBarPos(0.24f, 4) == 4);
	assert(stutterLenFromBarPos(0.21f, 4) == 8);
	assert(stutterLenFromBarPos(0.52f, 4) == 4);
	assert(stutterLenFromBarPos(0.74f, 1) == 1);
	// Unknown previous length falls back to plain zones.
	assert(stutterLenFromBarPos(0.26f, 3) == 4);
}

static void test_fill_ramp() {
	assert(fillRamp01(0.f) == 0.f);
	assert(fillRamp01(kFillRampSteps) == 1.f);
	assert(fillRamp01(kFillRampSteps * 2.f) == 1.f);
	float prev = fillRamp01(0.f);
	for (int i = 1; i <= 20; ++i) {
		const float r = fillRamp01((float)i);
		assert(r >= prev);
		prev = r;
	}
}

static void test_hh_gap_matches_ticks() {
	EngineInputs in = fullDensity();
	in.chaos = 0;
	in.mapX = 128;
	in.mapY = 128;
	bool hits[32] = {};
	GridsEngine ref;
	ref.seed(4);
	for (int s = 0; s < 32; ++s)
		hits[s] = ref.tick(s, in).trig[2];

	GridsEngine e;
	e.seed(4);
	for (int s = 0; s < 32; ++s) {
		int want = 5;
		for (int off = 1; off <= 4; ++off) {
			const int idx = (s + off) % 32;
			if (hits[idx]) {
				want = off;
				break;
			}
		}
		const int got = e.hhGapSteps(s, in);
		StepResult r = e.tick(s, in);
		if (r.trig[2])
			assert(got == want);
	}

	GridsEngine a, b;
	a.seed(5);
	b.seed(5);
	for (int s = 0; s < 5; ++s) {
		a.tick(s, in);
		b.tick(s, in);
	}
	a.hhGapSteps(5, in);
	a.hhGapSteps(5, in);
	const StepResult ra = a.tick(5, in);
	const StepResult rb = b.tick(5, in);
	for (int p = 0; p < kEngineVoices; ++p) {
		assert(ra.trig[p] == rb.trig[p]);
		assert(ra.level[p] == rb.level[p]);
	}
}

static void test_hh_open_step() {
	EngineInputs in = fullDensity();
	in.chaos = 0;
	in.mapX = 128;
	in.mapY = 128;

	GridsEngine mute;
	mute.seed(1);
	in.density[2] = 0;
	mute.tick(0, in);
	assert(mute.hhOpenStep(0, in) == -1);
	in.density[2] = 255;

	GridsEngine e;
	e.seed(7);
	e.tick(0, in);
	const int open = e.hhOpenStep(0, in);
	if (open >= 0) {
		assert(open >= 0 && open < 16);
		assert(e.hhGapSteps(open, in) >= 2);
		GridsEngine e2;
		e2.seed(7);
		StepResult atOpen = {};
		for (int s = 0; s <= open; ++s)
			atOpen = e2.tick(s, in);
		assert(atOpen.trig[2]);
	}

	GridsEngine a, b;
	a.seed(8);
	b.seed(8);
	for (int s = 0; s < 3; ++s) {
		a.tick(s, in);
		b.tick(s, in);
	}
	a.hhOpenStep(0, in);
	a.hhOpenStep(16, in);
	const StepResult ra = a.tick(3, in);
	const StepResult rb = b.tick(3, in);
	for (int p = 0; p < kEngineVoices; ++p) {
		assert(ra.trig[p] == rb.trig[p]);
		assert(ra.level[p] == rb.level[p]);
	}
}

static void test_y_affects_bd() {
	GridsEngine e;
	e.seed(1);
	EngineInputs in = fullDensity();
	in.mapX = 0;
	in.mapY = 0;
	uint8_t levelsY0[32];
	for (int s = 0; s < 32; ++s) {
		StepResult r = e.tick(s, in);
		levelsY0[s] = r.level[0];
	}
	in.mapY = 192;
	bool changed = false;
	for (int s = 0; s < 32; ++s) {
		StepResult r = e.tick(s, in);
		if (std::abs((int)r.level[0] - (int)levelsY0[s]) > 1)
			changed = true;
	}
	assert(changed);
}

static void test_bass_density_zero_silent() {
	EngineInputs in = fullDensity();
	for (int s = 0; s < 32; ++s)
		assert(!BassLine::tick(s, (s + 1) % 32, in, 0, 0).trig);
}

static void test_bass_density_independent_of_kick() {
	EngineInputs in = fullDensity();
	in.density[0] = 0;
	bool any = false;
	for (int s = 0; s < 32; ++s)
		any = any || BassLine::tick(s, (s + 1) % 32, in, 0, 255).trig;
	assert(any);
}

static void test_bass_follows_kick() {
	const int coords[] = {0, 64, 128, 192, 255};
	const int densities[] = {32, 96, 160, 255};
	for (int xi : coords) {
		for (int yi : coords) {
			for (int d : densities) {
				GridsEngine e;
				e.seed(11);
				EngineInputs in = fullDensity();
				in.mapX = (uint8_t)xi;
				in.mapY = (uint8_t)yi;
				in.chaos = 60;
				in.density[0] = (uint8_t)d;
				for (int s = 0; s < 32; ++s) {
					const StepResult r = e.tick(s, in);
					const BassStep b = BassLine::tick(s, (s + 1) % 32, in, e.perturbation(0),
						(uint8_t)d);
					if (r.trig[0])
						assert(b.trig);
					assert(b.level == r.level[0]);
				}
			}
		}
	}
}

static void test_bass_ignores_kick_drop() {
	EngineInputs in = fullDensity();
	in.muteBd = true;
	bool any = false;
	for (int s = 0; s < 32; ++s)
		any = any || BassLine::tick(s, (s + 1) % 32, in, 0, 255).trig;
	assert(any);
}

static void test_bass_pitch() {
	const int coords[] = {0, 64, 128, 192, 255};
	for (int xi : coords) {
		for (int yi : coords) {
			EngineInputs in = fullDensity();
			in.mapX = (uint8_t)xi;
			in.mapY = (uint8_t)yi;
			for (int s = 0; s < 32; ++s) {
				const BassStep b = BassLine::tick(s, (s + 1) % 32, in, 0, 255);
				if (!b.trig)
					continue;
				assert(b.semis >= 0 && b.semis <= 12);
				assert(std::find(kBassDegrees, kBassDegrees + kNumBassDegrees, b.semis)
					!= kBassDegrees + kNumBassDegrees);
				if (s % 16 == 0)
					assert(b.semis == 0);
				if (b.accent)
					assert(b.semis == 0 || b.semis == 12);
				const bool nextTrig = BassLine::tick((s + 1) % 32, (s + 2) % 32, in, 0,
					255).trig;
				assert(b.glide == nextTrig);
			}
		}
	}
	assert(BassLine::semisFor(1, 192) == kBassDegrees[2]);
	assert(BassLine::semisFor(1, 1) == kBassDegrees[kNumBassDegrees - 1]);
	assert(BassLine::semisFor(4, 255) == 12);
	assert(BassLine::semisFor(8, 255) == 0);
}

static void test_bass_deterministic() {
	GridsEngine a, b;
	a.seed(21);
	b.seed(21);
	EngineInputs in = fullDensity();
	in.mapX = 100;
	in.mapY = 40;
	in.chaos = 200;
	in.density[0] = 120;
	for (int s = 0; s < 96; ++s) {
		const int st = s % 32;
		a.tick(st, in);
		b.tick(st, in);
		const BassStep ba = BassLine::tick(st, (st + 1) % 32, in, a.perturbation(0), 120);
		const BassStep bb = BassLine::tick(st, (st + 1) % 32, in, b.perturbation(0), 120);
		assert(ba.trig == bb.trig && ba.semis == bb.semis && ba.glide == bb.glide);
	}
}

static void test_bass_voice() {
	const float sr = 44100.f;
	BassParams p;
	for (int w = 0; w < 2; ++w) {
		p.wave = w == 0 ? BassWave::kSaw : BassWave::kSquare;
		BassVoice v;
		v.setParams(p);
		v.setup(sr);
		for (int i = 0; i < 1000; ++i)
			assert(v.process() == 0.f);

		v.schedule(100, 33.f, true, true);
		for (int i = 0; i < 100; ++i)
			assert(v.process() == 0.f);
		float peak = 0.f;
		for (int i = 0; i < 4000; ++i) {
			const float y = v.process();
			assert(std::isfinite(y));
			assert(std::fabs(y) <= p.level + 1e-6f);
			peak = std::max(peak, std::fabs(y));
		}
		assert(peak > 0.05f);

		v.schedule(0, 40.f, false, false);
		for (int i = 0; i < (int)sr * 3; ++i) {
			const float y = v.process();
			assert(std::isfinite(y));
			assert(std::fabs(y) <= p.level + 1e-6f);
		}
		assert(v.process() == 0.f);

		v.schedule(0, 45.f, true, false);
		for (int i = 0; i < 2000; ++i)
			v.process();
		v.release();
		for (int i = 0; i < (int)(sr * 0.2f); ++i)
			v.process();
		assert(std::fabs(v.process()) < 1e-4f);
	}
}

static BassCvOut makeBassCv() {
	BassCvOut cv;
	cv.setup(BassCvCalib{}, 5);
	cv.setStepPeriodFrames(100.f);
	return cv;
}

static void test_bass_cv_gate_timing() {
	BassCvOut cv = makeBassCv();
	assert(!cv.gate() && cv.gateOut() == 0.f);
	cv.schedule(10, 0, false, false);
	cv.process(9);
	assert(!cv.gate());
	cv.process(1);
	assert(cv.gate() && cv.gateOut() == BassCvCalib{}.gateHigh);
	cv.process(49);
	assert(cv.gate());
	cv.process(1);
	assert(!cv.gate());
}

static void test_bass_cv_pitch() {
	BassCvOut cv = makeBassCv();
	const float eps = 1e-5f;
	assert(std::fabs(cv.pitchFor(0) - 0.f) < eps);
	assert(std::fabs(cv.pitchFor(12) - 0.2f) < eps);
	assert(std::fabs(cv.pitchFor(7) - 0.2f * 7.f / 12.f) < eps);
	assert(cv.pitchFor(120) == 1.f);
	cv.schedule(1, 7, false, false);
	cv.process(1);
	assert(std::fabs(cv.pitchOut() - cv.pitchFor(7)) < eps);
	cv.process(200);
	assert(!cv.gate());
	assert(std::fabs(cv.pitchOut() - cv.pitchFor(7)) < eps);
}

static void test_bass_cv_tie_holds_gate() {
	BassCvOut cv = makeBassCv();
	cv.schedule(1, 0, true, true);
	cv.process(1);
	assert(cv.gate() && cv.accent());
	for (int i = 0; i < 99; ++i) {
		cv.process(1);
		assert(cv.gate());
	}
	cv.schedule(1, 12, false, false);
	cv.process(1);
	assert(cv.gate() && !cv.accent());
	assert(std::fabs(cv.pitchOut() - cv.pitchFor(12)) < 1e-5f);
}

static void test_bass_cv_retrigger_gap() {
	BassCvOut cv = makeBassCv();
	cv.schedule(1, 0, false, false);
	cv.process(20);
	assert(cv.gate());
	cv.schedule(1, 3, true, false);
	cv.process(1);
	assert(!cv.gate() && !cv.accent());
	assert(std::fabs(cv.pitchOut() - cv.pitchFor(3)) < 1e-5f);
	cv.process(4);
	assert(!cv.gate());
	cv.process(1);
	assert(cv.gate() && cv.accent());
}

static void test_bass_cv_accent_and_release() {
	BassCvOut cv = makeBassCv();
	cv.schedule(1, 0, false, false);
	cv.process(1);
	assert(cv.gate() && !cv.accent() && cv.accentOut() == 0.f);
	cv.process(100);
	cv.schedule(1, 0, true, true);
	cv.process(1);
	assert(cv.accent() && cv.accentOut() > 0.f);
	cv.release();
	assert(!cv.gate() && !cv.accent());
	cv.process(500);
	assert(!cv.gate());
	cv.schedule(3, 0, false, false);
	cv.release();
	cv.process(10);
	assert(!cv.gate());
}

int main() {
	test_patterns_meta();
	test_density_zero_silent();
	test_corner_node_bd();
	test_deterministic();
	test_node_reproduction();
	test_jungle_scope1_exact();
	test_chaos_zero_skips_perturbation();
	test_blend_in_range();
	test_density_monotonic();
	test_y_affects_bd();
	test_fm_density_zero_silent();
	test_fm_mirrored_level();
	test_density_macro();
	test_bar_pos_to_led();
	test_square_pos_to_quad_led();
	test_fill_ramp();
	test_freeze_lengths();
	test_freeze_length_clamp();
	test_stutter_zones();
	test_hh_gap_matches_ticks();
	test_hh_open_step();
	test_level_at_matches_tick();
	test_bass_density_zero_silent();
	test_bass_density_independent_of_kick();
	test_bass_follows_kick();
	test_bass_ignores_kick_drop();
	test_bass_pitch();
	test_bass_deterministic();
	test_bass_voice();
	test_bass_cv_gate_timing();
	test_bass_cv_pitch();
	test_bass_cv_tie_holds_gate();
	test_bass_cv_retrigger_gap();
	test_bass_cv_accent_and_release();
	std::printf("All tests passed.\n");
	return 0;
}
