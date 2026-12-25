#include "capture/capture_worker.h"

namespace dc {

CaptureWorker::CaptureWorker(const char *name) : name_(name)
{
}

CaptureWorker::~CaptureWorker()
{
	Stop();
}

void CaptureWorker::Start(const CaptureConfig &cfg, FrameCallback onFrame, StatusCallback onStatus)
{
	cfg_ = cfg;
	onFrame_ = std::move(onFrame);
	onStatus_ = std::move(onStatus);
	lastStatus_.clear();
	stop_.store(false);
	thread_ = std::thread([this] { Run(); });
}

void CaptureWorker::Stop()
{
	{
		std::lock_guard<std::mutex> lock(waitMutex_);
		stop_.store(true);
	}
	waitCv_.notify_all();
	if (thread_.joinable())
		thread_.join();
}

const char *CaptureWorker::Name() const
{
	return name_;
}

bool CaptureWorker::WaitFor(int ms)
{
	std::unique_lock<std::mutex> lock(waitMutex_);
	return waitCv_.wait_for(lock, std::chrono::milliseconds(ms),
				[this] { return stop_.load(std::memory_order_acquire); });
}

void CaptureWorker::ReportStatus(const char *status)
{
	if (lastStatus_ != status) {
		lastStatus_ = status;
		if (onStatus_)
			onStatus_(lastStatus_);
	}
}

}
