#pragma once

#include "BassConfig.h"

// Bass gate / 1V-Oct pitch / accent CV state, clocked at the analog rate.
// Bela-free so it builds in host tests; render.cpp writes the outputs.
class BassCvOut {
public:
	void setup(const BassCvCalib& c, int gapFrames);
	void setStepPeriodFrames(float f) { mStepPeriod = f; }

	// tieNext: hold the gate into the next note (legato, no re-trigger).
	void schedule(int delayFrames, int semis, bool accent, bool tieNext);
	void release();
	void process(int analogFrames);

	bool gate() const { return mGate; }
	bool accent() const { return mAccent; }
	float gateOut() const { return mGate ? mC.gateHigh : 0.f; }
	float accentOut() const { return mAccent ? mC.gateHigh : 0.f; }
	float pitchOut() const { return mPitch; }

	float pitchFor(int semis) const;

private:
	BassCvCalib mC;
	int mGap = 22;
	float mStepPeriod = 1000.f;

	bool mPending = false;
	int mDelay = 0;
	int mNextSemis = 0;
	bool mNextAccent = false;
	bool mNextTie = false;

	bool mGate = false;
	bool mAccent = false;
	bool mTied = false;
	int mGateLeft = 0;
	int mGapLeft = 0;
	float mPitch = 0.f;

	void begin();
	void open();
	int lengthFor(bool tie) const;
};
