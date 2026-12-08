#include "BassVoice.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kAttackMs = 2.f;
constexpr float kReleaseMs = 8.f;
constexpr float kTiedDecayMul = 3.f;
constexpr float kSilent = 1e-5f;
constexpr float kDrive = 1.5f;

float polyBlep(float t, float dt) {
	if (t < dt) {
		t /= dt;
		return t + t - t * t - 1.f;
	}
	if (t > 1.f - dt) {
		t = (t - 1.f) / dt;
		return t * t + t + t + 1.f;
	}
	return 0.f;
}
} // namespace

void BassVoice::setup(float sampleRate) {
	mSr = sampleRate > 0.f ? sampleRate : 44100.f;
	setParams(mP);
	mPitch = mTargetPitch = (float)mP.rootMidi;
	updateDt();
}

float BassVoice::coefForMs(float ms) const {
	const float frames = std::max(1.f, ms * 0.001f * mSr);
	return std::exp(-6.9f / frames);
}

void BassVoice::setParams(const BassParams& p) {
	mP = p;
	mP.resonance = std::min(std::max(mP.resonance, 0.f), 0.95f);
	mAmpDecay = coefForMs(mP.decayMs);
	mAmpDecayTied = coefForMs(mP.decayMs * kTiedDecayMul);
	mFenvDecay = coefForMs(mP.filterDecayMs);
	mReleaseCoef = coefForMs(kReleaseMs);
	mGlideCoef = coefForMs(mP.glideMs);
}

void BassVoice::updateDt() {
	const float hz = 440.f * std::exp2((mPitch - 69.f) / 12.f);
	mDt = std::min(hz / mSr, 0.25f);
}

void BassVoice::schedule(int delayFrames, float midiNote, bool accent, bool tieNext) {
	if (mPending)
		start(mPendingNote, mPendingAccent, mPendingTie);
	mPending = true;
	mPendingDelay = std::max(0, delayFrames);
	mPendingNote = midiNote;
	mPendingAccent = accent;
	mPendingTie = tieNext;
}

void BassVoice::release() {
	mPending = false;
	mAttacking = false;
	mTied = false;
	mReleasing = true;
}

void BassVoice::start(float midiNote, bool accent, bool tieNext) {
	const bool slide = mTied && !mReleasing && mAmp > kSilent;
	mTargetPitch = midiNote;
	if (slide) {
		mGliding = true;
	} else {
		mPitch = midiNote;
		mGliding = false;
		updateDt();
		mFenv = 1.f;
	}
	mAccentMul = accent ? mP.accentBoost : 1.f;
	mAmpPeak = accent ? 1.f : 0.7f;
	const float attackFrames = std::max(1.f, kAttackMs * 0.001f * mSr);
	mAttackStep = (mAmpPeak - mAmp) / attackFrames;
	mAttacking = true;
	mReleasing = false;
	mTied = tieNext;
}

float BassVoice::osc() {
	float y;
	if (mP.wave == BassWave::kSquare) {
		y = mPhase < 0.5f ? 1.f : -1.f;
		y += polyBlep(mPhase, mDt);
		float t = mPhase + 0.5f;
		if (t >= 1.f)
			t -= 1.f;
		y -= polyBlep(t, mDt);
	} else {
		y = 2.f * mPhase - 1.f - polyBlep(mPhase, mDt);
	}
	mPhase += mDt;
	if (mPhase >= 1.f)
		mPhase -= 1.f;
	return y;
}

float BassVoice::process() {
	if (mPending) {
		if (mPendingDelay <= 0) {
			mPending = false;
			start(mPendingNote, mPendingAccent, mPendingTie);
		} else {
			mPendingDelay--;
		}
	}

	if (!mAttacking && mAmp < kSilent) {
		mAmp = 0.f;
		mIc1 = mIc2 = 0.f;
		return 0.f;
	}

	if (mGliding) {
		mPitch = mTargetPitch + (mPitch - mTargetPitch) * mGlideCoef;
		if (std::fabs(mPitch - mTargetPitch) < 0.001f) {
			mPitch = mTargetPitch;
			mGliding = false;
		}
		updateDt();
	}

	const float x = osc();

	float fc = mP.cutoffHz * std::exp2(mP.envAmountOct * mFenv * mAccentMul);
	fc = std::min(fc, 0.4f * mSr);
	const float g = std::tan(kPi * fc / mSr);
	const float k = 2.f - 2.f * mP.resonance;
	const float a1 = 1.f / (1.f + g * (g + k));
	const float a2 = g * a1;
	const float a3 = g * a2;
	const float v3 = x - mIc2;
	const float v1 = a1 * mIc1 + a2 * v3;
	const float v2 = mIc2 + a2 * mIc1 + a3 * v3;
	mIc1 = 2.f * v1 - mIc1;
	mIc2 = 2.f * v2 - mIc2;

	if (mAttacking) {
		mAmp += mAttackStep;
		if ((mAttackStep >= 0.f && mAmp >= mAmpPeak) || (mAttackStep < 0.f && mAmp <= mAmpPeak)) {
			mAmp = mAmpPeak;
			mAttacking = false;
		}
	} else if (mReleasing) {
		mAmp *= mReleaseCoef;
	} else {
		mAmp *= mTied ? mAmpDecayTied : mAmpDecay;
	}
	mFenv *= mFenvDecay;

	return std::tanh(v2 * mAmp * kDrive) * mP.level;
}
