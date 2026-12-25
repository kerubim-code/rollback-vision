#include "core/common.h"
#include "core/defaults.h"
#include "overlay/overlay_window.h"

#include <cwchar>
#include <utility>

namespace dc::overlay {
namespace {

enum MenuCommand : UINT {
	kCmdSizeSmall = 1001,
	kCmdSizeMedium,
	kCmdSizeLarge,
	kCmdSizeGrow,
	kCmdSizeShrink,
	kCmdPosTopLeft,
	kCmdPosTopRight,
	kCmdPosBottomRight,
	kCmdPosBottomLeft,
	kCmdNextCorner,
	kCmdReset,
	kCmdOpacity30 = 1101,
	kCmdOpacity50,
	kCmdOpacity70,
	kCmdOpacity85,
	kCmdOpacity100,
	kCmdDefaultDelay1 = 1201,
	kCmdDefaultDelay2,
	kCmdDefaultDelay3,
	kCmdDefaultDelay5,
	kCmdDefaultDelay10,
	kCmdDefaultDelay15,
	kCmdDefaultDelay30,
	kCmdDefaultDelay60,
	kCmdTopmost = 1301,
	kCmdClickThrough,
	kCmdEditMode,
	kCmdHide,
};

std::wstring FormatDelayLabel(double seconds)
{
	wchar_t label[32]{};
	swprintf(label, std::size(label), L"%g s", seconds);
	return label;
}

}

bool OverlayWindow::IsOnGrip(POINT clientPt) const
{
	const HWND hwnd = hwnd_.load();
	if (!hwnd)
		return false;
	RECT cr{};
	GetClientRect(hwnd, &cr);
	const int gs = std::min(kOverlayGripSize, std::min<int>(cr.right, cr.bottom) / 3);
	return gs > 0 && clientPt.x >= cr.right - gs && clientPt.y >= cr.bottom - gs;
}

void OverlayWindow::OnLButtonDown(POINT pt)
{
	if (!editMode_)
		return;

	GetCursorPos(&dragStartCursor_);
	GetWindowRect(hwnd_.load(), &dragStartRect_);

	resizing_ = IsOnGrip(pt);
	dragging_ = !resizing_;
	SetCapture(hwnd_.load());
}

void OverlayWindow::OnMouseMove()
{
	if (!dragging_ && !resizing_)
		return;
	const HWND hwnd = hwnd_.load();
	if (!hwnd)
		return;

	POINT cur{};
	GetCursorPos(&cur);
	const int dx = cur.x - dragStartCursor_.x;
	const int dy = cur.y - dragStartCursor_.y;
	const int startW = dragStartRect_.right - dragStartRect_.left;
	const int startH = dragStartRect_.bottom - dragStartRect_.top;

	if (dragging_) {
		const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
		const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
		const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
		const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
		const int keepVisible = 60;

		int left = dragStartRect_.left + dx;
		int top = dragStartRect_.top + dy;
		left = std::clamp(left, vx - startW + keepVisible,
				  std::max(vx - startW + keepVisible, vx + vw - keepVisible));
		top = std::clamp(top, vy, std::max(vy, vy + vh - keepVisible));

		settings_.rect = {left, top, left + startW, top + startH};
		SetWindowPos(hwnd, nullptr, left, top, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
		return;
	}

	const RECT work = WorkAreaFor(hwnd);
	const int maxH = std::max(kOverlayMinHeight, static_cast<int>(work.bottom - work.top));
	const double aspect = activeSource_ ? activeSource_->AspectRatio() : (16.0 / 9.0);

	int newW = std::max(kOverlayMinWidth, startW + dx);
	int newH = static_cast<int>(std::lround(newW / aspect));
	if (newH < kOverlayMinHeight) {
		newH = kOverlayMinHeight;
		newW = static_cast<int>(std::lround(newH * aspect));
	}
	if (newH > maxH) {
		newH = maxH;
		newW = static_cast<int>(std::lround(newH * aspect));
	}
	newW = std::max(kOverlayMinWidth, newW);

	settings_.rect = {dragStartRect_.left, dragStartRect_.top, dragStartRect_.left + newW,
			  dragStartRect_.top + newH};
	SetWindowPos(hwnd, nullptr, settings_.rect.left, settings_.rect.top, newW, newH,
		     SWP_NOZORDER | SWP_NOACTIVATE);
}

void OverlayWindow::OnLButtonUp()
{
	if (!dragging_ && !resizing_)
		return;

	dragging_ = false;
	resizing_ = false;
	const HWND hwnd = hwnd_.load();
	if (GetCapture() == hwnd)
		ReleaseCapture();

	if (hwnd) {
		GetWindowRect(hwnd, &settings_.rect);
		SaveSettings();
		InvalidateRect(hwnd, nullptr, FALSE);
	}
}

void OverlayWindow::ShowContextMenu(POINT screenPt)
{
	const HWND hwnd = hwnd_.load();

	HMENU sizeMenu = CreatePopupMenu();
	AppendMenuW(sizeMenu, MF_STRING, kCmdSizeSmall, strings_.menuSizeSmall.c_str());
	AppendMenuW(sizeMenu, MF_STRING, kCmdSizeMedium, strings_.menuSizeMedium.c_str());
	AppendMenuW(sizeMenu, MF_STRING, kCmdSizeLarge, strings_.menuSizeLarge.c_str());
	AppendMenuW(sizeMenu, MF_SEPARATOR, 0, nullptr);
	AppendMenuW(sizeMenu, MF_STRING, kCmdSizeGrow, strings_.menuGrow.c_str());
	AppendMenuW(sizeMenu, MF_STRING, kCmdSizeShrink, strings_.menuShrink.c_str());

	HMENU posMenu = CreatePopupMenu();
	AppendMenuW(posMenu, MF_STRING, kCmdPosTopLeft, strings_.menuTopLeft.c_str());
	AppendMenuW(posMenu, MF_STRING, kCmdPosTopRight, strings_.menuTopRight.c_str());
	AppendMenuW(posMenu, MF_STRING, kCmdPosBottomRight, strings_.menuBottomRight.c_str());
	AppendMenuW(posMenu, MF_STRING, kCmdPosBottomLeft, strings_.menuBottomLeft.c_str());
	AppendMenuW(posMenu, MF_SEPARATOR, 0, nullptr);
	AppendMenuW(posMenu, MF_STRING, kCmdNextCorner, strings_.menuNextCorner.c_str());
	AppendMenuW(posMenu, MF_STRING, kCmdReset, strings_.menuReset.c_str());

	HMENU opacityMenu = CreatePopupMenu();
	const std::pair<int, UINT> opacityItems[] = {
		{30, kCmdOpacity30}, {50, kCmdOpacity50}, {70, kCmdOpacity70}, {85, kCmdOpacity85}, {100, kCmdOpacity100},
	};
	for (const auto &[percent, cmd] : opacityItems) {
		wchar_t label[32];
		swprintf(label, std::size(label), L"%d %%", percent);
		AppendMenuW(opacityMenu, MF_STRING | (settings_.opacityPercent == percent ? MF_CHECKED : 0U), cmd,
			    label);
	}

	HMENU delayMenu = CreatePopupMenu();
	const double currentDefaultDelay = GetDefaultDelaySeconds();
	const std::wstring currentDelayLabel =
		strings_.menuDefaultDelayCurrent + L" " + FormatDelayLabel(currentDefaultDelay);
	AppendMenuW(delayMenu, MF_STRING | MF_DISABLED, 0, currentDelayLabel.c_str());
	AppendMenuW(delayMenu, MF_SEPARATOR, 0, nullptr);
	const std::pair<double, UINT> delayItems[] = {
		{1.0, kCmdDefaultDelay1},  {2.0, kCmdDefaultDelay2},   {3.0, kCmdDefaultDelay3},
		{5.0, kCmdDefaultDelay5},  {10.0, kCmdDefaultDelay10}, {15.0, kCmdDefaultDelay15},
		{30.0, kCmdDefaultDelay30}, {60.0, kCmdDefaultDelay60},
	};
	for (const auto &[seconds, cmd] : delayItems) {
		const std::wstring label = FormatDelayLabel(seconds);
		const bool checked = std::fabs(currentDefaultDelay - seconds) < 0.049;
		AppendMenuW(delayMenu, MF_STRING | (checked ? MF_CHECKED : 0U), cmd, label.c_str());
	}

	HMENU root = CreatePopupMenu();
	AppendMenuW(root, MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(sizeMenu), strings_.menuSize.c_str());
	AppendMenuW(root, MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(posMenu), strings_.menuPosition.c_str());
	AppendMenuW(root, MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(opacityMenu), strings_.menuOpacity.c_str());
	AppendMenuW(root, MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(delayMenu),
		    strings_.menuDefaultDelay.c_str());
	AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
	AppendMenuW(root, MF_STRING | (settings_.topmost ? MF_CHECKED : 0U), kCmdTopmost,
		    strings_.menuAlwaysOnTop.c_str());
	AppendMenuW(root, MF_STRING | (settings_.clickThrough ? MF_CHECKED : 0U), kCmdClickThrough,
		    strings_.menuClickThrough.c_str());
	AppendMenuW(root, MF_STRING | (editMode_ ? MF_CHECKED : 0U), kCmdEditMode, strings_.menuEditMode.c_str());
	AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
	AppendMenuW(root, MF_STRING, kCmdHide, strings_.menuHide.c_str());

	SetForegroundWindow(hwnd);
	const UINT cmd = static_cast<UINT>(TrackPopupMenu(root, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
							  screenPt.x, screenPt.y, 0, hwnd, nullptr));
	PostMessageW(hwnd, WM_NULL, 0, 0);
	DestroyMenu(root);

	HandleMenuCommand(cmd);
}

void OverlayWindow::HandleMenuCommand(UINT cmd)
{
	const RECT work = WorkAreaFor(hwnd_.load());
	const int workW = work.right - work.left;

	switch (cmd) {
	case kCmdSizeSmall:
		ResizeToWidth(static_cast<int>(std::lround(workW * 0.25)));
		break;
	case kCmdSizeMedium:
		ResizeToWidth(static_cast<int>(std::lround(workW * 0.34)));
		break;
	case kCmdSizeLarge:
		ResizeToWidth(static_cast<int>(std::lround(workW * 0.50)));
		break;
	case kCmdSizeGrow:
		ResizeRelative(1.1);
		break;
	case kCmdSizeShrink:
		ResizeRelative(1.0 / 1.1);
		break;
	case kCmdPosTopLeft:
		MoveToCorner(Corner::TopLeft);
		break;
	case kCmdPosTopRight:
		MoveToCorner(Corner::TopRight);
		break;
	case kCmdPosBottomRight:
		MoveToCorner(Corner::BottomRight);
		break;
	case kCmdPosBottomLeft:
		MoveToCorner(Corner::BottomLeft);
		break;
	case kCmdNextCorner:
		NextCorner();
		break;
	case kCmdReset:
		ResetPosition();
		break;
	case kCmdOpacity30:
		SetOpacityPercent(30);
		break;
	case kCmdOpacity50:
		SetOpacityPercent(50);
		break;
	case kCmdOpacity70:
		SetOpacityPercent(70);
		break;
	case kCmdOpacity85:
		SetOpacityPercent(85);
		break;
	case kCmdOpacity100:
		SetOpacityPercent(100);
		break;
	case kCmdDefaultDelay1:
		dc::SetDefaultDelaySeconds(1.0);
		break;
	case kCmdDefaultDelay2:
		dc::SetDefaultDelaySeconds(2.0);
		break;
	case kCmdDefaultDelay3:
		dc::SetDefaultDelaySeconds(3.0);
		break;
	case kCmdDefaultDelay5:
		dc::SetDefaultDelaySeconds(5.0);
		break;
	case kCmdDefaultDelay10:
		dc::SetDefaultDelaySeconds(10.0);
		break;
	case kCmdDefaultDelay15:
		dc::SetDefaultDelaySeconds(15.0);
		break;
	case kCmdDefaultDelay30:
		dc::SetDefaultDelaySeconds(30.0);
		break;
	case kCmdDefaultDelay60:
		dc::SetDefaultDelaySeconds(60.0);
		break;
	case kCmdTopmost:
		ToggleTopmost();
		break;
	case kCmdClickThrough:
		ToggleClickThrough();
		break;
	case kCmdEditMode:
		ToggleEditMode();
		break;
	case kCmdHide:
		userHidden_ = true;
		UpdateVisibility();
		break;
	default:
		break;
	}
}

}
