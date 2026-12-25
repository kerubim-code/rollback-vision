#include "core/common.h"
#include "app/hotkeys.h"
#include "overlay/overlay.h"

#include <api/obs-frontend-api.h>
#include <util/config-file.h>

#include <cstdint>

namespace dc {
namespace {

using overlay::Action;

struct HotkeyDef {
	const char *name;
	const char *textKey;
	obs_key_t key;
	Action action;
	obs_hotkey_id id = OBS_INVALID_HOTKEY_ID;
};

HotkeyDef g_hotkeys[] = {
	{"RollbackVision.ClickThrough", "Hotkey.ClickThrough", OBS_KEY_F7, Action::ToggleClickThrough},
	{"RollbackVision.SizeMinus", "Hotkey.SizeMinus", OBS_KEY_F8, Action::SizeMinus},
	{"RollbackVision.ToggleVisible", "Hotkey.ToggleVisible", OBS_KEY_F9, Action::ToggleVisible},
	{"RollbackVision.EditMode", "Hotkey.EditMode", OBS_KEY_F10, Action::ToggleEditMode},
	{"RollbackVision.NextCorner", "Hotkey.NextCorner", OBS_KEY_F11, Action::NextCorner},
	{"RollbackVision.SizePlus", "Hotkey.SizePlus", OBS_KEY_F12, Action::SizePlus},
};

void HotkeyCallback(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (!pressed || !data)
		return;
	const auto *def = static_cast<const HotkeyDef *>(data);
	overlay::Perform(def->action);
}

bool LoadBindingsFromProfile(config_t *profileConfig, const HotkeyDef &def)
{
	if (!profileConfig)
		return false;

	const char *info = config_get_string(profileConfig, "Hotkeys", def.name);
	if (!info)
		return false;

	obs_data_t *data = obs_data_create_from_json(info);
	if (!data)
		return false;

	obs_data_array_t *bindings = obs_data_get_array(data, "bindings");
	if (!bindings) {
		obs_data_release(data);
		return false;
	}

	obs_hotkey_load(def.id, bindings);
	obs_data_array_release(bindings);
	obs_data_release(data);
	return true;
}

void RegisterDefaultBindings(const HotkeyDef &def)
{
	obs_key_combination_t combo{};
	combo.modifiers = INTERACT_CONTROL_KEY | INTERACT_ALT_KEY;
	combo.key = def.key;
	obs_hotkey_load_bindings(def.id, &combo, 1);
}

}

void RegisterHotkeys()
{
	config_t *profileConfig = obs_frontend_get_profile_config();

	for (auto &def : g_hotkeys) {
		def.id = obs_hotkey_register_frontend(def.name, Text(def.textKey), HotkeyCallback, &def);
		if (def.id == OBS_INVALID_HOTKEY_ID)
			continue;

		if (!LoadBindingsFromProfile(profileConfig, def))
			RegisterDefaultBindings(def);
	}
}

void UnregisterHotkeys()
{
	for (auto &def : g_hotkeys) {
		if (def.id != OBS_INVALID_HOTKEY_ID) {
			obs_hotkey_unregister(def.id);
			def.id = OBS_INVALID_HOTKEY_ID;
		}
	}
}

}
