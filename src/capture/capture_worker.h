#pragma once

#include "capture/capture.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace dc {

class CaptureWorker : public CaptureEngine {
public:
	explicit CaptureWorker(const char *name);
	~CaptureWorker() override;

	void Start(const CaptureConfig &cfg, FrameCallback onFrame, StatusCallback onStatus) final;
	void Stop() final;
	const char *Name() const final;

protected:
	virtual void Run() = 0;
	bool WaitFor(int ms);
	void ReportStatus(const char *status);

	CaptureConfig cfg_;
	FrameCallback onFrame_;
	StatusCallback onStatus_;
	std::atomic<bool> stop_{false};

private:
	const char *name_;
	std::string lastStatus_;
	std::thread thread_;
	std::mutex waitMutex_;
	std::condition_variable waitCv_;
};

}
