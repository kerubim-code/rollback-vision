#include "core/util.h"
#include "overlay/overlay_strings.h"

namespace dc::overlay {
namespace {

std::wstring Tr(const char *key)
{
	return Utf8ToWide(Text(key));
}

}

OverlayStrings LoadOverlayStrings()
{
	OverlayStrings s;
	s.noSource = Tr("Overlay.NoSource");
	s.noTarget = Tr("Overlay.NoTarget");
	s.noMonitor = Tr("Overlay.NoMonitor");
	s.wgcUnavailable = Tr("Overlay.WgcUnavailable");
	s.captureFailed = Tr("Overlay.CaptureFailed");
	s.capturing = Tr("Overlay.Capturing");
	s.waitingFmt = Tr("Overlay.WaitingFmt");

	s.menuSize = Tr("Menu.Size");
	s.menuSizeSmall = Tr("Menu.SizeSmall");
	s.menuSizeMedium = Tr("Menu.SizeMedium");
	s.menuSizeLarge = Tr("Menu.SizeLarge");
	s.menuGrow = Tr("Menu.Grow");
	s.menuShrink = Tr("Menu.Shrink");
	s.menuPosition = Tr("Menu.Position");
	s.menuTopLeft = Tr("Menu.TopLeft");
	s.menuTopRight = Tr("Menu.TopRight");
	s.menuBottomRight = Tr("Menu.BottomRight");
	s.menuBottomLeft = Tr("Menu.BottomLeft");
	s.menuNextCorner = Tr("Menu.NextCorner");
	s.menuReset = Tr("Menu.Reset");
	s.menuOpacity = Tr("Menu.Opacity");
	s.menuDefaultDelay = Tr("Menu.DefaultDelay");
	s.menuDefaultDelayCurrent = Tr("Menu.DefaultDelayCurrent");
	s.menuAlwaysOnTop = Tr("Menu.AlwaysOnTop");
	s.menuClickThrough = Tr("Menu.ClickThrough");
	s.menuEditMode = Tr("Menu.EditMode");
	s.menuHide = Tr("Menu.Hide");
	return s;
}

}
