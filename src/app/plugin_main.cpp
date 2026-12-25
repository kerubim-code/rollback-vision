#include "core/common.h"

#include "app/hotkeys.h"
#include "app/tools_menu.h"
#include "overlay/overlay.h"
#include "source/source_registration.h"

#include <api/obs-frontend-api.h>

#include <cstdint>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("rollback-vision", "en-US")

namespace dc {

const char *Text(const char *key)
{
	return obs_module_text(key);
}

}

namespace {

void OnFrontendEvent(obs_frontend_event event, void *)
{
	if (event == OBS_FRONTEND_EVENT_EXIT)
		dc::overlay::Stop();
}

}

bool obs_module_load(void)
{
	blog(LOG_INFO, "[rollback-vision] chargement du module (version %s)", PLUGIN_VERSION);

	dc::overlay::Start();
	dc::RegisterRollbackVisionSource();
	dc::RegisterHotkeys();
	dc::RegisterToolsMenu();
	obs_frontend_add_event_callback(OnFrontendEvent, nullptr);

	return true;
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(OnFrontendEvent, nullptr);
	dc::UnregisterHotkeys();
	dc::overlay::Stop();
	blog(LOG_INFO, "[rollback-vision] module déchargé");
}
