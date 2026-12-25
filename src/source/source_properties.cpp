#include "core/common.h"
#include "core/defaults.h"
#include "source/source_handle.h"
#include "source/source_properties.h"

#include <cstdio>

namespace {

using dc::CoreFromHandle;
using dc::SourceCore;

void FillWindowList(obs_property_t *list, const char *current)
{
	obs_property_list_clear(list);
	ms_fill_window_list(list, EXCLUDE_MINIMIZED, nullptr);

	if (!current || !*current)
		return;

	const size_t count = obs_property_list_item_count(list);
	for (size_t i = 0; i < count; ++i) {
		const char *value = obs_property_list_item_string(list, i);
		if (value && strcmp(value, current) == 0)
			return;
	}

	char *windowClass = nullptr;
	char *title = nullptr;
	char *exe = nullptr;
	ms_build_window_strings(current, &windowClass, &title, &exe);

	std::string label = "[";
	label += exe ? exe : "?";
	label += "] : ";
	label += title ? title : "?";
	label += " ";
	label += dc::Text("Source.WindowMissing");

	const size_t idx = obs_property_list_add_string(list, label.c_str(), current);
	obs_property_list_item_disable(list, idx, true);

	bfree(windowClass);
	bfree(title);
	bfree(exe);
}

bool OnCaptureTypeModified(obs_properties_t *props, obs_property_t *, obs_data_t *settings)
{
	const bool monitor = obs_data_get_int(settings, "capture_type") == 1;
	obs_property_set_visible(obs_properties_get(props, "window"), !monitor);
	obs_property_set_visible(obs_properties_get(props, "refresh_windows"), !monitor);
	obs_property_set_visible(obs_properties_get(props, "monitor"), monitor);
	return true;
}

bool OnRefreshWindows(obs_properties_t *props, obs_property_t *, void *data)
{
	obs_property_t *list = obs_properties_get(props, "window");
	if (!list)
		return false;

	SourceCore *core = CoreFromHandle(data);
	obs_data_t *settings = core ? obs_source_get_settings(core->Source()) : nullptr;
	const char *current = settings ? obs_data_get_string(settings, "window") : "";
	FillWindowList(list, current);
	if (settings)
		obs_data_release(settings);
	return true;
}

bool OnSetDefaultDelay(obs_properties_t *, obs_property_t *, void *data)
{
	SourceCore *core = CoreFromHandle(data);
	obs_data_t *settings = core ? obs_source_get_settings(core->Source()) : nullptr;
	if (!settings)
		return false;

	const double delay = obs_data_get_double(settings, "delay");
	obs_data_release(settings);
	dc::SetDefaultDelaySeconds(delay);
	return true;
}

struct MonitorListContext {
	obs_property_t *list;
	int index;
};

BOOL CALLBACK EnumMonitorsForList(HMONITOR monitor, HDC, LPRECT, LPARAM lParam)
{
	auto *ctx = reinterpret_cast<MonitorListContext *>(lParam);

	MONITORINFOEXW mi{};
	mi.cbSize = sizeof(mi);
	if (GetMonitorInfoW(monitor, &mi)) {
		const int w = mi.rcMonitor.right - mi.rcMonitor.left;
		const int h = mi.rcMonitor.bottom - mi.rcMonitor.top;
		wchar_t label[256];
		swprintf(label, std::size(label), L"%ls — %d×%d%ls", mi.szDevice, w, h,
			 (mi.dwFlags & MONITORINFOF_PRIMARY) ? L" ★" : L"");
		obs_property_list_add_int(ctx->list, dc::WideToUtf8(label).c_str(), ctx->index);
	}

	ctx->index++;
	return TRUE;
}

}

namespace dc {

obs_properties_t *CreateSourceProperties(void *data)
{
	obs_properties_t *props = obs_properties_create();
	SourceCore *core = CoreFromHandle(data);
	obs_data_t *settings = core ? obs_source_get_settings(core->Source()) : nullptr;

	obs_property_t *p = obs_properties_add_list(props, "capture_type", Text("Source.CaptureType"),
						   OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, Text("Source.CaptureType.Window"), 0);
	obs_property_list_add_int(p, Text("Source.CaptureType.Monitor"), 1);
	obs_property_set_modified_callback(p, OnCaptureTypeModified);

	const char *currentWindow = settings ? obs_data_get_string(settings, "window") : "";
	p = obs_properties_add_list(props, "window", Text("Source.Window"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_STRING);
	FillWindowList(p, currentWindow);
	obs_properties_add_button2(props, "refresh_windows", Text("Source.RefreshWindows"), OnRefreshWindows, data);

	p = obs_properties_add_list(props, "monitor", Text("Source.Monitor"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_INT);
	MonitorListContext ctx{p, 0};
	EnumDisplayMonitors(nullptr, nullptr, EnumMonitorsForList, reinterpret_cast<LPARAM>(&ctx));
	if (obs_property_list_item_count(p) == 0)
		obs_property_list_add_int(p, Text("Source.MonitorNone"), 0);

	if (settings) {
		OnCaptureTypeModified(props, nullptr, settings);
	} else {
		obs_property_set_visible(obs_properties_get(props, "monitor"), false);
	}

	p = obs_properties_add_list(props, "method", Text("Source.Method"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, Text("Source.Method.Auto"), 0);
	obs_property_list_add_int(p, Text("Source.Method.Wgc"), 1);
	obs_property_list_add_int(p, Text("Source.Method.Gdi"), 2);

	obs_properties_add_bool(props, "cursor", Text("Source.Cursor"));

	obs_properties_add_float_slider(props, "delay", Text("Source.Delay"), dc::kMinDelaySeconds,
					dc::kMaxDelaySeconds, 0.1);
	obs_properties_add_button2(props, "set_default_delay", Text("Source.SetDefaultDelay"),
				   OnSetDefaultDelay, data);

	p = obs_properties_add_list(props, "fps", Text("Source.Fps"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, "15 i/s", 15);
	obs_property_list_add_int(p, "30 i/s", 30);
	obs_property_list_add_int(p, "60 i/s", 60);

	p = obs_properties_add_list(props, "resolution", Text("Source.Resolution"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, Text("Source.Resolution.480"), 480);
	obs_property_list_add_int(p, Text("Source.Resolution.720"), 720);
	obs_property_list_add_int(p, Text("Source.Resolution.1080"), 1080);
	obs_property_list_add_int(p, Text("Source.Resolution.Original"), 0);

	obs_properties_add_bool(props, "overlay_enabled", Text("Source.OverlayEnabled"));

	char delayText[32]{};
	std::snprintf(delayText, sizeof(delayText), "%.1f", dc::GetDefaultDelaySeconds());
	std::string infoText = Text("Source.Info");
	infoText += "\n";
	std::string defaultDelayLine = Text("Source.InfoDefaultDelay");
	const size_t placeholder = defaultDelayLine.find("%s");
	if (placeholder != std::string::npos)
		defaultDelayLine.replace(placeholder, 2, delayText);
	infoText += defaultDelayLine;
	obs_properties_add_text(props, "info", infoText.c_str(), OBS_TEXT_INFO);

	if (settings)
		obs_data_release(settings);

	return props;
}

}
