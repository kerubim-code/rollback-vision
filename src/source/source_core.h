#pragma once

#include "core/common.h"

#include "capture/capture.h"
#include "core/delay_buffer.h"
#include "overlay/overlay_feed.h"
#include "source/source_config.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace dc {

class SourceCore : public OverlayFeed, public std::enable_shared_from_this<SourceCore> {
public:
	SourceCore(obs_source_t *source, std::string name, uint64_t id);
	~SourceCore() override;

	void Start(obs_data_t *settings);
	void Update(obs_data_t *settings);
	void Shutdown();

	uint32_t Width() const { return width_.load(std::memory_order_relaxed); }
	uint32_t Height() const { return height_.load(std::memory_order_relaxed); }
	double AspectRatio() const override;
	uint64_t Id() const override { return id_; }
	obs_source_t *Source() const { return source_; }

	OverlaySnapshot PollForOverlay(int64_t nowNs) override;

private:
	void RestartCaptureLocked();
	void OutputLoop();
	void OnCapturedFrame(FramePtr frame);
	void OnCaptureStatus(const std::string &status);

	obs_source_t *source_ = nullptr;
	std::string name_;
	uint64_t id_ = 0;

	std::mutex cfgMutex_;
	SourceConfig cfg_;

	std::mutex controlMutex_;
	std::unique_ptr<CaptureEngine> engine_;
	bool overlayRegistered_ = false;
	bool shutdown_ = false;

	DelayBuffer buffer_;

	std::thread outputThread_;
	std::atomic<bool> outputStop_{false};
	std::mutex outputMutex_;
	std::condition_variable outputCv_;

	std::mutex statusMutex_;
	std::string status_;

	std::atomic<uint32_t> width_{0};
	std::atomic<uint32_t> height_{0};
};

}
