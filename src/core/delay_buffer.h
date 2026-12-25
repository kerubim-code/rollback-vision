#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

namespace dc {

struct Frame {
	uint32_t width = 0;
	uint32_t height = 0;
	int64_t captureTimeNs = 0;
	uint64_t id = 0;
	std::vector<uint8_t> data;
};

using FramePtr = std::shared_ptr<const Frame>;

struct DelayResult {
	FramePtr frame;
	bool hasSource = false;
	bool filling = false;
	bool degraded = false;
	double readyInSec = 0.0;
	int64_t lastFrameAgeMs = -1;
};

class DelayBuffer {
public:
	static constexpr size_t kMaxBytes = size_t(2) * 1024 * 1024 * 1024;

	void SetDelayNs(int64_t delayNs);
	void Reset();
	void Push(FramePtr frame);
	DelayResult Query(int64_t nowNs);

private:
	mutable std::mutex mutex_;
	std::deque<FramePtr> frames_;
	int64_t delayNs_ = 3'000'000'000LL;
	size_t bytes_ = 0;
	int64_t lastCapWarningNs_ = 0;
	bool capped_ = false;
};

}
