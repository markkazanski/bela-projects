#pragma once

#include "BassConfig.h"

// Mono audio-rate bass: PolyBLEP saw/square -> TPT state-variable lowpass ->
// exponential amp/filter envelopes, with glide between tied notes.
class BassVoice {
public:
	void setup(float sampleRate);
	void setParams(const BassParams& p);

	// tieNext: this note slides into the next scheduled one (no fresh filter pluck).
	void schedule(int delayFrames, float midiNote, bool accent, bool tieNext);
	void release();
	float process();

private:
	BassParams mP;
	float mSr = 44100.f;

	bool mPending = false;
	int mPendingDelay = 0;
	float mPendingNote = 0.f;
	bool mPendingAccent = false;
	bool mPendingTie = false;

	float mPitch = 33.f;
	float mTargetPitch = 33.f;
	bool mGliding = false;
	float mGlideCoef = 0.f;
	float mDt = 0.f;
	float mPhase = 0.f;

	float mAmp = 0.f;
	float mAmpPeak = 0.f;
	float mAttackStep = 0.f;
	bool mAttacking = false;
	float mAmpDecay = 0.f;
	float mAmpDecayTied = 0.f;
	float mReleaseCoef = 0.f;
	bool mReleasing = false;
	bool mTied = false;

	float mFenv = 0.f;
	float mFenvDecay = 0.f;
	float mAccentMul = 1.f;

	float mIc1 = 0.f;
	float mIc2 = 0.f;

	void start(float midiNote, bool accent, bool tieNext);
	void updateDt();
	float coefForMs(float ms) const;
	float osc();
};
