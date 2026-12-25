#include "core/common.h"
#include "core/delay_buffer.h"

namespace dc {

void DelayBuffer::SetDelayNs(int64_t delayNs)
{
	if (delayNs < 0)
		delayNs = 0;

	std::lock_guard<std::mutex> lock(mutex_);
	delayNs_ = delayNs;
}

void DelayBuffer::Reset()
{
	std::lock_guard<std::mutex> lock(mutex_);
	frames_.clear();
	bytes_ = 0;
	capped_ = false;
}

void DelayBuffer::Push(FramePtr frame)
{
	if (!frame || frame->data.empty())
		return;

	std::lock_guard<std::mutex> lock(mutex_);

	if (!frames_.empty() &&
	    (frames_.back()->width != frame->width || frames_.back()->height != frame->height)) {
		frames_.clear();
		bytes_ = 0;
	}

	const size_t frameBytes = frame->data.size();
	const int64_t now = frame->captureTimeNs;

	bool dropped = false;
	while (!frames_.empty() && bytes_ + frameBytes > kMaxBytes) {
		bytes_ -= frames_.front()->data.size();
		frames_.pop_front();
		dropped = true;
	}
	if (dropped) {
		capped_ = true;
		if (now - lastCapWarningNs_ > 5'000'000'000LL) {
			lastCapWarningNs_ = now;
			Log(LOG_WARNING,
			    "Tampon de retard plein (%zu Mo) : images les plus anciennes abandonnées, "
			    "le délai réel sera réduit (baissez la résolution, la cadence ou le délai)",
			    kMaxBytes / (1024 * 1024));
		}
	}

	const int64_t tooOld = now - delayNs_ - 2'000'000'000LL;
	while (frames_.size() > 1 && frames_.front()->captureTimeNs < tooOld) {
		bytes_ -= frames_.front()->data.size();
		frames_.pop_front();
	}

	bytes_ += frameBytes;
	frames_.push_back(std::move(frame));
}

DelayResult DelayBuffer::Query(int64_t nowNs)
{
	DelayResult result;

	std::lock_guard<std::mutex> lock(mutex_);
	if (frames_.empty())
		return result;

	result.hasSource = true;
	result.lastFrameAgeMs = (nowNs - frames_.back()->captureTimeNs) / 1'000'000;

	const int64_t cutoff = nowNs - delayNs_;

	if (frames_.front()->captureTimeNs > cutoff) {
		if (capped_) {
			result.frame = frames_.front();
			result.degraded = true;
			return result;
		}
		result.filling = true;
		result.readyInSec = static_cast<double>(frames_.front()->captureTimeNs - cutoff) / 1e9;
		return result;
	}
	capped_ = false;

	size_t chosen = 0;
	for (size_t i = frames_.size(); i-- > 0;) {
		if (frames_[i]->captureTimeNs <= cutoff) {
			chosen = i;
			break;
		}
	}

	result.frame = frames_[chosen];

	while (chosen > 0) {
		bytes_ -= frames_.front()->data.size();
		frames_.pop_front();
		--chosen;
	}

	return result;
}

}
