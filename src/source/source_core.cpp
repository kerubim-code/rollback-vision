#include "core/common.h"
#include "overlay/overlay.h"
#include "source/source_core.h"

namespace dc {

SourceCore::SourceCore(obs_source_t *source, std::string name, uint64_t id)
	: source_(source), name_(std::move(name)), id_(id)
{
}

SourceCore::~SourceCore()
{
	Shutdown();
}

double SourceCore::AspectRatio() const
{
	const uint32_t w = width_.load(std::memory_order_relaxed);
	const uint32_t h = height_.load(std::memory_order_relaxed);
	if (w > 0 && h > 0)
		return static_cast<double>(w) / static_cast<double>(h);
	return 16.0 / 9.0;
}

void SourceCore::Start(obs_data_t *settings)
{
	const SourceConfig cfg = ParseSourceConfig(settings, name_);
	{
		std::lock_guard<std::mutex> lock(cfgMutex_);
		cfg_ = cfg;
	}
	buffer_.SetDelayNs(DelayNsFromSec(cfg.delaySec));

	outputStop_.store(false);
	outputThread_ = std::thread([this] { OutputLoop(); });

	std::lock_guard<std::mutex> lock(controlMutex_);
	if (shutdown_)
		return;

	if (cfg.overlayEnabled) {
		overlayRegistered_ = true;
		overlay::SetSourceEnabled(shared_from_this(), true);
	}
	RestartCaptureLocked();
}

void SourceCore::Update(obs_data_t *settings)
{
	const SourceConfig newCfg = ParseSourceConfig(settings, name_);

	bool captureChanged = false;
	{
		std::lock_guard<std::mutex> lock(cfgMutex_);
		captureChanged = !CaptureKeyEquals(cfg_.capture, newCfg.capture);
		cfg_ = newCfg;
		buffer_.SetDelayNs(DelayNsFromSec(newCfg.delaySec));
	}

	std::lock_guard<std::mutex> lock(controlMutex_);
	if (shutdown_)
		return;

	if (captureChanged)
		RestartCaptureLocked();

	if (newCfg.overlayEnabled && !overlayRegistered_) {
		overlayRegistered_ = true;
		overlay::SetSourceEnabled(shared_from_this(), true);
	} else if (!newCfg.overlayEnabled && overlayRegistered_) {
		overlayRegistered_ = false;
		overlay::UnregisterSource(id_);
	}
}

void SourceCore::Shutdown()
{
	std::lock_guard<std::mutex> lock(controlMutex_);
	if (shutdown_)
		return;
	shutdown_ = true;

	if (overlayRegistered_) {
		overlayRegistered_ = false;
		overlay::UnregisterSource(id_);
	}

	outputStop_.store(true);
	outputCv_.notify_all();
	if (outputThread_.joinable())
		outputThread_.join();

	if (engine_) {
		engine_->Stop();
		engine_.reset();
	}

	buffer_.Reset();
}

void SourceCore::RestartCaptureLocked()
{
	if (engine_) {
		engine_->Stop();
		engine_.reset();
	}

	{
		std::lock_guard<std::mutex> lock(statusMutex_);
		status_.clear();
	}

	CaptureConfig cc;
	{
		std::lock_guard<std::mutex> lock(cfgMutex_);
		cc = cfg_.capture;
	}

	width_.store(0, std::memory_order_relaxed);
	height_.store(0, std::memory_order_relaxed);
	buffer_.Reset();

	engine_ = CreateCaptureEngine(cc);

	std::weak_ptr<SourceCore> weak = shared_from_this();
	engine_->Start(
		cc,
		[weak](FramePtr frame) {
			if (auto self = weak.lock())
				self->OnCapturedFrame(std::move(frame));
		},
		[weak](const std::string &status) {
			if (auto self = weak.lock())
				self->OnCaptureStatus(status);
		});

	Log(LOG_INFO, "Capture démarrée (%s) : %s, méthode=%s, %d i/s, résolution=%s", name_.c_str(),
	    cc.monitor ? "écran" : cc.windowSpec.c_str(), engine_->Name(), cc.fps,
	    cc.resolution == 0 ? "originale" : std::to_string(cc.resolution).c_str());
}

void SourceCore::OnCapturedFrame(FramePtr frame)
{
	if (!frame)
		return;
	width_.store(frame->width, std::memory_order_relaxed);
	height_.store(frame->height, std::memory_order_relaxed);
	buffer_.Push(std::move(frame));
}

void SourceCore::OnCaptureStatus(const std::string &status)
{
	std::lock_guard<std::mutex> lock(statusMutex_);
	status_ = status;
}

void SourceCore::OutputLoop()
{
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

	auto nextTick = std::chrono::steady_clock::now();

	while (!outputStop_.load(std::memory_order_acquire)) {
		int fps = 30;
		{
			std::lock_guard<std::mutex> lock(cfgMutex_);
			fps = std::clamp(cfg_.fps, 1, 120);
		}

		const int64_t nowNs = NowNs();
		DelayResult delayed = buffer_.Query(nowNs);
		if (delayed.frame && !delayed.frame->data.empty()) {
			obs_source_frame out{};
			out.width = delayed.frame->width;
			out.height = delayed.frame->height;
			out.format = VIDEO_FORMAT_BGRA;
			out.data[0] = const_cast<uint8_t *>(delayed.frame->data.data());
			out.linesize[0] = delayed.frame->width * 4;
			out.timestamp = static_cast<uint64_t>(nowNs);
			obs_source_output_video(source_, &out);
		}

		nextTick += std::chrono::microseconds(1000000 / fps);
		auto now = std::chrono::steady_clock::now();
		if (nextTick < now - std::chrono::milliseconds(100))
			nextTick = now;

		std::unique_lock<std::mutex> lock(outputMutex_);
		outputCv_.wait_until(lock, nextTick, [this] { return outputStop_.load(std::memory_order_acquire); });
	}
}

OverlaySnapshot SourceCore::PollForOverlay(int64_t nowNs)
{
	OverlaySnapshot snap;
	{
		std::lock_guard<std::mutex> lock(statusMutex_);
		snap.status = status_;
		snap.hasStatus = !status_.empty();
	}

	DelayResult delayed = buffer_.Query(nowNs);
	snap.frame = std::move(delayed.frame);
	snap.hasSource = delayed.hasSource;
	snap.filling = delayed.filling;
	snap.readyInSec = delayed.readyInSec;
	return snap;
}

}
