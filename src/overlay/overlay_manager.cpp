#include "core/common.h"
#include "overlay/overlay.h"
#include "overlay/overlay_window.h"

#include <future>
#include <map>
#include <utility>

namespace dc::overlay {
namespace {

class OverlayManager {
public:
	static OverlayManager &Instance()
	{
		static OverlayManager instance;
		return instance;
	}

	void Start()
	{
		std::lock_guard<std::mutex> lock(lifecycleMutex_);
		if (running_)
			return;

		strings_ = LoadOverlayStrings();
		window_ = std::make_unique<OverlayWindow>([this]() { return GetActiveSource(); }, strings_);

		auto ready = std::make_shared<std::promise<void>>();
		auto future = ready->get_future();
		thread_ = std::thread([this, ready]() {
			window_->ThreadMain([ready]() { ready->set_value(); });
		});
		future.wait();
		hwnd_.store(window_->Hwnd());
		running_ = true;
	}

	void Stop()
	{
		std::unique_ptr<OverlayWindow> window;
		std::thread thread;
		{
			std::lock_guard<std::mutex> lock(lifecycleMutex_);
			if (!running_ && !thread_.joinable() && !window_)
				return;
			running_ = false;
			window = std::move(window_);
			thread = std::move(thread_);
		}

		if (window)
			window->RequestClose();
		if (thread.joinable())
			thread.join();
		window.reset();
		hwnd_.store(nullptr);

		std::map<uint64_t, std::shared_ptr<OverlayFeed>> oldSources;
		{
			std::lock_guard<std::mutex> lock(registryMutex_);
			oldSources.swap(sources_);
			order_.clear();
		}
		oldSources.clear();
	}

	void SetSourceEnabled(const std::shared_ptr<OverlayFeed> &source, bool enabled)
	{
		if (!source)
			return;
		const uint64_t id = source->Id();
		bool changed = false;
		{
			std::lock_guard<std::mutex> lock(registryMutex_);
			if (enabled) {
				if (sources_.find(id) == sources_.end()) {
					sources_.emplace(id, source);
					order_.push_back(id);
					changed = true;
				}
			} else {
				changed = RemoveLocked(id);
			}
		}
		if (changed)
			NotifySourcesChanged();
	}

	void UnregisterSource(uint64_t id)
	{
		bool changed = false;
		{
			std::lock_guard<std::mutex> lock(registryMutex_);
			changed = RemoveLocked(id);
		}
		if (changed)
			NotifySourcesChanged();
	}

	void Perform(Action action)
	{
		const HWND hwnd = hwnd_.load();
		if (hwnd)
			PostMessageW(hwnd, WM_APP + 2, static_cast<WPARAM>(action), 0);
	}

private:
	std::shared_ptr<OverlayFeed> GetActiveSource()
	{
		std::lock_guard<std::mutex> lock(registryMutex_);
		while (!order_.empty()) {
			auto it = sources_.find(order_.back());
			if (it != sources_.end())
				return it->second;
			order_.pop_back();
		}
		return nullptr;
	}

	bool RemoveLocked(uint64_t id)
	{
		const bool existed = sources_.erase(id) > 0;
		const auto it = std::remove(order_.begin(), order_.end(), id);
		const bool inOrder = it != order_.end();
		order_.erase(it, order_.end());
		return existed || inOrder;
	}

	void NotifySourcesChanged()
	{
		const HWND hwnd = hwnd_.load();
		if (hwnd)
			PostMessageW(hwnd, WM_APP + 1, 0, 0);
	}

	std::mutex lifecycleMutex_;
	bool running_ = false;
	std::unique_ptr<OverlayWindow> window_;
	std::thread thread_;
	OverlayStrings strings_;

	std::mutex registryMutex_;
	std::map<uint64_t, std::shared_ptr<OverlayFeed>> sources_;
	std::vector<uint64_t> order_;

	std::atomic<HWND> hwnd_{nullptr};
};

}

void Start()
{
	OverlayManager::Instance().Start();
}

void Stop()
{
	OverlayManager::Instance().Stop();
}

void SetSourceEnabled(const std::shared_ptr<OverlayFeed> &source, bool enabled)
{
	OverlayManager::Instance().SetSourceEnabled(source, enabled);
}

void UnregisterSource(uint64_t id)
{
	OverlayManager::Instance().UnregisterSource(id);
}

void Perform(Action action)
{
	OverlayManager::Instance().Perform(action);
}

}
