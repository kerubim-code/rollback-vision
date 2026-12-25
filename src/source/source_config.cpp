#include "core/common.h"
#include "core/defaults.h"
#include "source/source_config.h"

namespace dc {

int64_t DelayNsFromSec(double seconds)
{
	if (!std::isfinite(seconds) || seconds < kMinDelaySeconds)
		seconds = kMinDelaySeconds;
	if (seconds > kMaxDelaySeconds)
		seconds = kMaxDelaySeconds;
	return static_cast<int64_t>(std::llround(seconds * 1e9));
}

SourceConfig ParseSourceConfig(obs_data *settings, const std::string &name)
{
	SourceConfig cfg;

	cfg.capture.monitor = obs_data_get_int(settings, "capture_type") == 1;
	const char *window = obs_data_get_string(settings, "window");
	cfg.capture.windowSpec = window ? window : "";
	cfg.capture.monitorIndex = static_cast<int>(obs_data_get_int(settings, "monitor"));
	if (cfg.capture.monitorIndex < 0)
		cfg.capture.monitorIndex = 0;
	cfg.capture.method = static_cast<int>(std::clamp<long long>(obs_data_get_int(settings, "method"), 0, 2));
	cfg.capture.cursor = obs_data_get_bool(settings, "cursor");

	int fps = static_cast<int>(obs_data_get_int(settings, "fps"));
	if (fps <= 0)
		fps = 30;
	cfg.fps = std::clamp(fps, 1, 120);
	cfg.capture.fps = cfg.fps;

	long long resolution = obs_data_get_int(settings, "resolution");
	if (resolution != 0 && resolution != 480 && resolution != 720 && resolution != 1080)
		resolution = 480;
	cfg.capture.resolution = static_cast<int>(resolution);

	double delay = obs_data_get_double(settings, "delay");
	if (!std::isfinite(delay))
		delay = GetDefaultDelaySeconds();
	cfg.delaySec = std::clamp(NormalizeDelaySeconds(delay), kMinDelaySeconds, kMaxDelaySeconds);

	cfg.overlayEnabled = obs_data_get_bool(settings, "overlay_enabled");
	cfg.capture.debugName = name;
	return cfg;
}

void ApplySourceDefaults(obs_data *settings)
{
	obs_data_set_default_int(settings, "capture_type", 0);
	obs_data_set_default_string(settings, "window", "");
	obs_data_set_default_int(settings, "monitor", 0);
	obs_data_set_default_int(settings, "method", 0);
	obs_data_set_default_bool(settings, "cursor", true);
	obs_data_set_default_double(settings, "delay", GetDefaultDelaySeconds());
	obs_data_set_default_int(settings, "fps", 30);
	obs_data_set_default_int(settings, "resolution", 480);
	obs_data_set_default_bool(settings, "overlay_enabled", true);
}

}
