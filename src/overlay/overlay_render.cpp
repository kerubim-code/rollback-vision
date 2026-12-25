#include "core/common.h"
#include "core/status.h"
#include "overlay/overlay_window.h"

#include <cwchar>
#include <string>

namespace dc::overlay {

std::wstring OverlayWindow::StatusText(const std::string &status) const
{
	if (status == kStatusNoTarget)
		return strings_.noTarget;
	if (status == kStatusNoMonitor)
		return strings_.noMonitor;
	if (status == kStatusWgcUnavailable)
		return strings_.wgcUnavailable;
	return strings_.captureFailed;
}

bool OverlayWindow::UpdateDisplay()
{
	FramePtr newFrame;
	std::wstring newText;

	if (activeSource_) {
		const OverlaySnapshot snap = activeSource_->PollForOverlay(NowNs());
		if (snap.hasStatus) {
			newText = StatusText(snap.status);
		} else if (snap.frame) {
			newFrame = snap.frame;
		} else if (snap.filling) {
			int seconds = static_cast<int>(std::ceil(snap.readyInSec - 0.05));
			if (seconds < 0)
				seconds = 0;
			wchar_t buf[256];
			swprintf(buf, std::size(buf), strings_.waitingFmt.c_str(), seconds);
			newText = buf;
		} else {
			newText = strings_.capturing;
		}
	} else {
		newText = strings_.noSource;
	}

	if (newFrame) {
		const bool changed = !currentFrame_ || currentFrame_->id != newFrame->id || showingPlaceholder_;
		currentFrame_ = std::move(newFrame);
		showingPlaceholder_ = false;
		placeholderText_.clear();
		return changed;
	}

	const bool changed = !showingPlaceholder_ || placeholderText_ != newText;
	currentFrame_.reset();
	showingPlaceholder_ = true;
	placeholderText_ = std::move(newText);
	return changed;
}

void OverlayWindow::UpdateVisibility()
{
	const HWND hwnd = hwnd_.load();
	if (!hwnd)
		return;

	const bool shouldShow = !userHidden_ && activeSource_ != nullptr;
	const bool visible = IsWindowVisible(hwnd) != FALSE;
	if (shouldShow && !visible) {
		ShowWindow(hwnd, SW_SHOWNOACTIVATE);
		if (settings_.topmost)
			SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
				     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	} else if (!shouldShow && visible) {
		ShowWindow(hwnd, SW_HIDE);
	}
}

void OverlayWindow::RefreshActiveSource()
{
	activeSource_ = getActive_();
	UpdateVisibility();
	if (activeSource_ && !userHidden_) {
		UpdateDisplay();
		if (const HWND hwnd = hwnd_.load())
			InvalidateRect(hwnd, nullptr, FALSE);
	}
}

void OverlayWindow::OnTimer()
{
	const HWND hwnd = hwnd_.load();
	if (!hwnd || !IsWindowVisible(hwnd))
		return;

	if (settings_.topmost && ++topmostReassertTicks_ >= 30) {
		topmostReassertTicks_ = 0;
		if ((GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0)
			SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	}

	if (UpdateDisplay())
		InvalidateRect(hwnd, nullptr, FALSE);
}

void OverlayWindow::Paint()
{
	const HWND hwnd = hwnd_.load();
	PAINTSTRUCT ps{};
	HDC dc = BeginPaint(hwnd, &ps);
	if (!dc)
		return;

	RECT cr{};
	GetClientRect(hwnd, &cr);
	const int cw = cr.right - cr.left;
	const int ch = cr.bottom - cr.top;

	if (cw > 0 && ch > 0) {
		EnsureBackBuffer(cw, ch);
		if (memDC_ && dibBits_) {
			FillRect(memDC_, &cr, bgBrush_);

			if (!showingPlaceholder_ && currentFrame_ && !currentFrame_->data.empty())
				DrawFrame(cw, ch);
			else
				DrawPlaceholder(cw, ch);

			if (editMode_)
				DrawEditOverlay(cw, ch);

			BitBlt(dc, 0, 0, cw, ch, memDC_, 0, 0, SRCCOPY);
		}
	}

	EndPaint(hwnd, &ps);
}

void OverlayWindow::DrawFrame(int cw, int ch)
{
	const Frame &f = *currentFrame_;
	const double scale = std::min(static_cast<double>(cw) / f.width, static_cast<double>(ch) / f.height);
	const int dw = std::max(1, static_cast<int>(std::lround(f.width * scale)));
	const int dh = std::max(1, static_cast<int>(std::lround(f.height * scale)));
	const int dx = (cw - dw) / 2;
	const int dy = (ch - dh) / 2;

	BITMAPINFO bmi{};
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = static_cast<LONG>(f.width);
	bmi.bmiHeader.biHeight = -static_cast<LONG>(f.height);
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	SetStretchBltMode(memDC_, HALFTONE);
	SetBrushOrgEx(memDC_, 0, 0, nullptr);
	StretchDIBits(memDC_, dx, dy, dw, dh, 0, 0, static_cast<int>(f.width), static_cast<int>(f.height),
		      f.data.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
}

void OverlayWindow::DrawPlaceholder(int cw, int ch)
{
	RECT stripe{0, 0, cw, std::min(3, ch)};
	FillRect(memDC_, &stripe, accentBrush_);

	const std::wstring &text = placeholderText_.empty() ? strings_.noSource : placeholderText_;

	HGDIOBJ oldFont = SelectObject(memDC_, font_);
	SetBkMode(memDC_, TRANSPARENT);
	SetTextColor(memDC_, RGB(232, 236, 244));

	const int padX = std::max(12, cw / 12);
	RECT calc{0, 0, std::max(1, cw - padX * 2), 0};
	DrawTextW(memDC_, text.c_str(), -1, &calc, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);

	const int textH = calc.bottom - calc.top;
	int y = std::max(8, (ch - textH) / 2);
	RECT tr{padX, y, cw - padX, std::min(ch, y + textH + 4)};
	DrawTextW(memDC_, text.c_str(), -1, &tr, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);

	SelectObject(memDC_, oldFont);
}

void OverlayWindow::DrawEditOverlay(int cw, int ch)
{
	HGDIOBJ oldPen = SelectObject(memDC_, editPen_);
	HGDIOBJ oldBrush = SelectObject(memDC_, GetStockObject(NULL_BRUSH));
	Rectangle(memDC_, 1, 1, cw - 1, ch - 1);
	SelectObject(memDC_, oldBrush);
	SelectObject(memDC_, oldPen);

	const int gs = std::min(kOverlayGripSize, std::min(cw, ch) / 3);
	if (gs >= 6) {
		RECT grip{cw - gs, ch - gs, cw, ch};
		FillRect(memDC_, &grip, accentBrush_);

		oldPen = SelectObject(memDC_, gripPen_);
		for (int i = 1; i <= 3; ++i) {
			const int off = gs * i / 4;
			MoveToEx(memDC_, cw - gs + 4, ch - off, nullptr);
			LineTo(memDC_, cw - off, ch - gs + 4);
		}
		SelectObject(memDC_, oldPen);
	}
}

}
