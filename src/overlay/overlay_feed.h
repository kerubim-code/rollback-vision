#pragma once

#include "core/delay_buffer.h"

#include <cstdint>
#include <string>

namespace dc {

struct OverlaySnapshot {
	FramePtr frame;
	bool hasSource = false;
	bool filling = false;
	double readyInSec = 0.0;
	bool hasStatus = false;
	std::string status;
};

class OverlayFeed {
public:
	virtual ~OverlayFeed() = default;
	virtual uint64_t Id() const = 0;
	virtual double AspectRatio() const = 0;
	virtual OverlaySnapshot PollForOverlay(int64_t nowNs) = 0;
};

}
