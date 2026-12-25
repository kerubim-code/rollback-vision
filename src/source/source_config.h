#pragma once

#include "capture/capture.h"

#include <string>

struct obs_data;

namespace dc {

struct SourceConfig {
	CaptureConfig capture;
	double delaySec = 3.0;
	int fps = 30;
	bool overlayEnabled = true;
};

int64_t DelayNsFromSec(double seconds);
SourceConfig ParseSourceConfig(obs_data *settings, const std::string &name);
void ApplySourceDefaults(obs_data *settings);

}
