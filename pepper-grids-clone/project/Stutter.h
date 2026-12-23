#pragma once

#include <algorithm>
#include <cmath>

// Bar quarters, left to right: 8, 4, 2, 1 step loops.
constexpr int kStutterLens[4] = {8, 4, 2, 1};
constexpr float kStutterHyst = 0.03f;

inline int stutterZoneFromLen(int len) {
	for (int z = 0; z < 4; ++z) {
		if (kStutterLens[z] == len)
			return z;
	}
	return -1;
}

// pos is 0..1 left to right as seen on the panel. prevLen keeps the current
// zone until the finger moves kStutterHyst past its edge.
inline int stutterLenFromBarPos(float pos, int prevLen) {
	pos = std::max(0.f, std::min(1.f, pos));
	const int prev = stutterZoneFromLen(prevLen);
	if (prev >= 0) {
		const float lo = prev * 0.25f - kStutterHyst;
		const float hi = (prev + 1) * 0.25f + kStutterHyst;
		if (pos >= lo && pos < hi)
			return kStutterLens[prev];
	}
	const int z = std::max(0, std::min(3, (int)std::floor(pos * 4.f)));
	return kStutterLens[z];
}
