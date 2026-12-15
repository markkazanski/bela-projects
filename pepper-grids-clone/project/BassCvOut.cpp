#include "BassCvOut.h"
#include <algorithm>

void BassCvOut::setup(const BassCvCalib& c, int gapFrames) {
	mC = c;
	mGap = std::max(1, gapFrames);
	mPitch = pitchFor(0);
}

float BassCvOut::pitchFor(int semis) const {
	const float v = mC.pitchOffset + (float)semis / 12.f * mC.pitchPerOct;
	return std::min(1.f, std::max(0.f, v));
}

int BassCvOut::lengthFor(bool tie) const {
	// A tied gate waits for the next note; the cap only stops it sticking if
	// that note never arrives (stop, density drop).
	const float len = tie ? mStepPeriod * 2.f : mStepPeriod * mC.gateFrac;
	return std::max(1, (int)len);
}

void BassCvOut::schedule(int delayFrames, int semis, bool accent, bool tieNext) {
	mPending = true;
	mDelay = std::max(1, delayFrames);
	mNextSemis = semis;
	mNextAccent = accent;
	mNextTie = tieNext;
}

void BassCvOut::release() {
	mPending = false;
	mGate = false;
	mAccent = false;
	mTied = false;
	mGateLeft = 0;
	mGapLeft = 0;
}

void BassCvOut::open() {
	mGapLeft = 0;
	mGate = true;
	mAccent = mNextAccent;
	mTied = mNextTie;
	mGateLeft = lengthFor(mNextTie);
}

void BassCvOut::begin() {
	mPitch = pitchFor(mNextSemis);
	if (mGate && mTied) {
		mAccent = mNextAccent;
		mTied = mNextTie;
		mGateLeft = lengthFor(mNextTie);
		return;
	}
	if (mGate) {
		mGate = false;
		mAccent = false;
		mGapLeft = mGap;
		return;
	}
	open();
}

void BassCvOut::process(int analogFrames) {
	for (int n = 0; n < analogFrames; ++n) {
		if (mGate && mGateLeft > 0 && --mGateLeft == 0) {
			mGate = false;
			mAccent = false;
			mTied = false;
		}
		if (mGapLeft > 0 && --mGapLeft == 0)
			open();
		if (mPending && --mDelay <= 0) {
			mPending = false;
			begin();
		}
	}
}
