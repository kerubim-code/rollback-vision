#pragma once

#include "overlay/overlay_feed.h"

#include <cstdint>
#include <memory>

namespace dc::overlay {

enum class Action : int {
	ToggleClickThrough = 1,
	SizeMinus,
	ToggleVisible,
	ToggleEditMode,
	NextCorner,
	SizePlus,
	ResetPosition,
};

void Start();
void Stop();
void SetSourceEnabled(const std::shared_ptr<OverlayFeed> &source, bool enabled);
void UnregisterSource(uint64_t id);
void Perform(Action action);

}
