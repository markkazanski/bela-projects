#include <Bela.h>

// Pepper audio out L/R (Cape J9, DC-coupled).
// audioWrite() * 5 = volts at the jack tip vs sleeve.
//   +1.0 -> +5 V,  +0.5 -> +2.5 V,  0 -> 0 V,  -1.0 -> -5 V
// Channel 0 = audio L, channel 1 = audio R.

struct Step {
	float l;
	float r;
	const char* expect;
};

static const Step kSteps[] = {
	{1.f, 0.f, "L +5.0 V    R  0.0 V"},
	{0.f, 1.f, "L  0.0 V    R +5.0 V"},
	{-1.f, 0.f, "L -5.0 V    R  0.0 V"},
	{0.f, -1.f, "L  0.0 V    R -5.0 V"},
	{0.5f, 0.5f, "L +2.5 V    R +2.5 V"},
	{0.f, 0.f, "L  0.0 V    R  0.0 V"},
};
static constexpr int kNumSteps = 6;
static constexpr float kHoldSec = 5.f;

// Pepper bar LEDs, left to right. Lit LED = current step.
static constexpr unsigned kLedPins[10] = {6, 7, 10, 2, 3, 0, 1, 4, 5, 8};

static int gHoldFrames = 1;
static int gFrame = 0;
static int gLastStep = -1;

bool setup(BelaContext* ctx, void*) {
	gHoldFrames = (int)(ctx->audioSampleRate * kHoldSec);
	if (gHoldFrames < 1)
		gHoldFrames = 1;
	for (unsigned p : kLedPins)
		pinMode(ctx, 0, p, OUTPUT);
	rt_printf("pepper-audio-voltage: meter jack tip to sleeve. 5 s per step.\n");
	rt_printf("pass: reading within about 0.3 V of the printed value.\n");
	return true;
}

void render(BelaContext* ctx, void*) {
	const int step = (gFrame / gHoldFrames) % kNumSteps;
	const float outL = kSteps[step].l;
	const float outR = kSteps[step].r;

	for (unsigned n = 0; n < ctx->audioFrames; ++n) {
		audioWrite(ctx, (int)n, 0, outL);
		audioWrite(ctx, (int)n, 1, outR);
		++gFrame;
	}

	if (step == gLastStep)
		return;
	gLastStep = step;

	const unsigned dFrame = ctx->digitalFrames > 0 ? ctx->digitalFrames - 1 : 0;
	for (int i = 0; i < 10; ++i)
		digitalWrite(ctx, dFrame, kLedPins[i], 0);
	if (step >= 0 && step < 10)
		digitalWrite(ctx, dFrame, kLedPins[step], 1);

	rt_printf("step %d (LED %d)  %s\n", step, step, kSteps[step].expect);
}

void cleanup(BelaContext*, void*) {}
