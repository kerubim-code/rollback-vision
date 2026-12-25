#include "core/common.h"
#include "overlay/overlay_window.h"

namespace dc::overlay {

void OverlayWindow::SetRectAndApply(const RECT &rect, bool save)
{
	settings_.rect = rect;
	const HWND hwnd = hwnd_.load();
	if (hwnd) {
		SetWindowPos(hwnd, nullptr, settings_.rect.left, settings_.rect.top,
			     settings_.rect.right - settings_.rect.left, settings_.rect.bottom - settings_.rect.top,
			     SWP_NOZORDER | SWP_NOACTIVATE);
	}
	if (save)
		SaveSettings();
	if (hwnd)
		InvalidateRect(hwnd, nullptr, FALSE);
}

void OverlayWindow::CancelDrag()
{
	dragging_ = false;
	resizing_ = false;
	if (GetCapture() == hwnd_.load())
		ReleaseCapture();
}

void OverlayWindow::ToggleClickThrough()
{
	settings_.clickThrough = !settings_.clickThrough;
	if (settings_.clickThrough) {
		editMode_ = false;
		CancelDrag();
	}
	ApplyWindowStyle();
	SaveSettings();
	if (const HWND hwnd = hwnd_.load())
		InvalidateRect(hwnd, nullptr, FALSE);
}

void OverlayWindow::ToggleEditMode()
{
	editMode_ = !editMode_;
	if (editMode_)
		userHidden_ = false;
	else
		CancelDrag();

	ApplyWindowStyle();
	RefreshActiveSource();
	if (const HWND hwnd = hwnd_.load())
		InvalidateRect(hwnd, nullptr, FALSE);
}

void OverlayWindow::ToggleVisible()
{
	userHidden_ = !userHidden_;
	if (!userHidden_)
		RefreshActiveSource();
	else
		UpdateVisibility();
}

void OverlayWindow::ToggleTopmost()
{
	settings_.topmost = !settings_.topmost;
	ApplyWindowStyle();
	SaveSettings();
}

void OverlayWindow::SetOpacityPercent(int percent)
{
	settings_.opacityPercent = std::clamp(percent, 20, 100);
	settings_.opacityAlpha = (settings_.opacityPercent * 255 + 50) / 100;
	ApplyLayeredOpacity();
	SaveSettings();
}

void OverlayWindow::MoveToCorner(Corner corner)
{
	const RECT work = WorkAreaFor(hwnd_.load());
	const int w = settings_.rect.right - settings_.rect.left;
	const int h = settings_.rect.bottom - settings_.rect.top;
	SetRectAndApply(RectAtCorner(corner, w, h, work), true);
}

void OverlayWindow::NextCorner()
{
	const RECT work = WorkAreaFor(hwnd_.load());
	const bool right = IsRightAnchored(settings_.rect, work);
	const bool bottom = IsBottomAnchored(settings_.rect, work);

	Corner current;
	if (!right && !bottom)
		current = Corner::TopLeft;
	else if (right && !bottom)
		current = Corner::TopRight;
	else if (right && bottom)
		current = Corner::BottomRight;
	else
		current = Corner::BottomLeft;

	MoveToCorner(static_cast<Corner>((static_cast<int>(current) + 1) % 4));
}

void OverlayWindow::ResizeToWidth(int newWidth)
{
	const RECT work = WorkAreaFor(hwnd_.load());
	const int workL = work.left;
	const int workT = work.top;
	const int workR = work.right;
	const int workB = work.bottom;
	const int workW = workR - workL;
	const int workH = workB - workT;
	const double aspect = activeSource_ ? activeSource_->AspectRatio() : (16.0 / 9.0);

	const bool anchorRight = IsRightAnchored(settings_.rect, work);
	const bool anchorBottom = IsBottomAnchored(settings_.rect, work);

	int maxW = std::max(kOverlayMinWidth, workW);
	if (aspect > 0.0) {
		const int maxWByHeight = static_cast<int>(std::lround(workH * aspect));
		maxW = std::min(maxW, std::max(kOverlayMinWidth, maxWByHeight));
	}

	newWidth = std::clamp(newWidth, kOverlayMinWidth, maxW);
	int newHeight = static_cast<int>(std::lround(newWidth / aspect));
	newHeight = std::max(kOverlayMinHeight, newHeight);
	newHeight = std::min(newHeight, std::max(kOverlayMinHeight, workH));

	int left = anchorRight ? settings_.rect.right - newWidth : settings_.rect.left;
	int top = anchorBottom ? settings_.rect.bottom - newHeight : settings_.rect.top;
	left = std::clamp(left, workL, std::max(workL, workR - newWidth));
	top = std::clamp(top, workT, std::max(workT, workB - newHeight));

	SetRectAndApply({left, top, left + newWidth, top + newHeight}, true);
}

void OverlayWindow::ResizeRelative(double factor)
{
	const int w = settings_.rect.right - settings_.rect.left;
	ResizeToWidth(static_cast<int>(std::lround(w * factor)));
}

void OverlayWindow::ResetPosition()
{
	CancelDrag();
	SetRectAndApply(DefaultOverlayRect(), true);
}

void OverlayWindow::HandleAction(Action action)
{
	switch (action) {
	case Action::ToggleClickThrough:
		ToggleClickThrough();
		break;
	case Action::SizeMinus:
		ResizeRelative(1.0 / 1.1);
		break;
	case Action::ToggleVisible:
		ToggleVisible();
		break;
	case Action::ToggleEditMode:
		ToggleEditMode();
		break;
	case Action::NextCorner:
		NextCorner();
		break;
	case Action::SizePlus:
		ResizeRelative(1.1);
		break;
	case Action::ResetPosition:
		ResetPosition();
		break;
	}
}

}
