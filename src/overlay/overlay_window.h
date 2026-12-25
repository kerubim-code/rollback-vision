#pragma once

#include "core/common.h"
#include "overlay/overlay.h"
#include "overlay/overlay_geometry.h"
#include "overlay/overlay_settings.h"
#include "overlay/overlay_strings.h"

#include <functional>
#include <memory>

namespace dc::overlay {

class OverlayWindow {
public:
	OverlayWindow(std::function<std::shared_ptr<OverlayFeed>()> getActive, const OverlayStrings &strings);

	void ThreadMain(std::function<void()> onReady);
	void RequestClose();
	HWND Hwnd() const { return hwnd_.load(); }

private:
	static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
	LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

	void LoadSettings();
	void SaveSettings();

	void InitGraphics();
	void ReleaseGraphics();
	void ReleaseBackBuffer();
	void EnsureBackBuffer(int width, int height);
	void ApplyWindowStyle();
	void ApplyLayeredOpacity();

	void RefreshActiveSource();
	void UpdateVisibility();
	bool UpdateDisplay();
	std::wstring StatusText(const std::string &status) const;
	void OnTimer();
	void Paint();
	void DrawFrame(int cw, int ch);
	void DrawPlaceholder(int cw, int ch);
	void DrawEditOverlay(int cw, int ch);

	void HandleAction(Action action);
	void SetRectAndApply(const RECT &rect, bool save);
	void ToggleClickThrough();
	void ToggleEditMode();
	void ToggleVisible();
	void ToggleTopmost();
	void SetOpacityPercent(int percent);
	void MoveToCorner(Corner corner);
	void NextCorner();
	void ResizeToWidth(int newWidth);
	void ResizeRelative(double factor);
	void ResetPosition();
	void CancelDrag();
	void OnLButtonDown(POINT pt);
	void OnMouseMove();
	void OnLButtonUp();
	bool IsOnGrip(POINT clientPt) const;
	void ShowContextMenu(POINT screenPt);
	void HandleMenuCommand(UINT cmd);

	std::function<std::shared_ptr<OverlayFeed>()> getActive_;
	const OverlayStrings &strings_;

	std::atomic<HWND> hwnd_{nullptr};
	std::wstring iniPath_;
	OverlaySettings settings_;

	bool editMode_ = false;
	bool userHidden_ = false;

	std::shared_ptr<OverlayFeed> activeSource_;
	FramePtr currentFrame_;
	std::wstring placeholderText_;
	bool showingPlaceholder_ = true;

	HDC memDC_ = nullptr;
	HBITMAP memBitmap_ = nullptr;
	HGDIOBJ memOldBitmap_ = nullptr;
	uint8_t *dibBits_ = nullptr;
	int memW_ = 0;
	int memH_ = 0;
	HFONT font_ = nullptr;
	bool fontOwned_ = false;
	HBRUSH bgBrush_ = nullptr;
	HBRUSH accentBrush_ = nullptr;
	HPEN gripPen_ = nullptr;
	HPEN editPen_ = nullptr;

	bool dragging_ = false;
	bool resizing_ = false;
	POINT dragStartCursor_{};
	RECT dragStartRect_{};
	int topmostReassertTicks_ = 0;
};

}
