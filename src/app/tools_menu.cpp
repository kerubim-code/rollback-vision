#include "core/common.h"
#include "app/tools_menu.h"
#include "overlay/overlay.h"

#include <api/obs-frontend-api.h>

#include <cstdint>

namespace dc {
namespace {

using overlay::Action;

struct MenuItem {
	const char *textKey;
	Action action;
};

const MenuItem kMenuItems[] = {
	{"Tools.ToggleVisible", Action::ToggleVisible},
	{"Tools.ToggleEditMode", Action::ToggleEditMode},
	{"Tools.NextCorner", Action::NextCorner},
	{"Tools.SizePlus", Action::SizePlus},
	{"Tools.SizeMinus", Action::SizeMinus},
	{"Tools.ResetPosition", Action::ResetPosition},
};

void ToolsMenuCallback(void *data)
{
	const auto action = static_cast<Action>(reinterpret_cast<intptr_t>(data));
	overlay::Perform(action);
}

}

void RegisterToolsMenu()
{
	for (const auto &item : kMenuItems) {
		obs_frontend_add_tools_menu_item(Text(item.textKey), ToolsMenuCallback,
						 reinterpret_cast<void *>(static_cast<intptr_t>(item.action)));
	}
}

}
