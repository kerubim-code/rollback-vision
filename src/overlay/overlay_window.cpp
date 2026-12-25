#include "core/common.h"
#include "overlay/overlay_window.h"

#include "app/resource_ids.h"

#include <windowsx.h>

namespace dc::overlay {
namespace {

constexpr wchar_t kWindowClass[] = L"RollbackVisionOverlay";
constexpr wchar_t kWindowTitle[] = L"Rollback Vision Overlay";
constexpr UINT kMsgSourcesChanged = WM_APP + 1;
constexpr UINT kMsgAction = WM_APP + 2;
constexpr UINT_PTR kTimerId = 1;
constexpr int kTimerMs = 33;
constexpr UINT kExcludeFromCapture = 0x00000011;
constexpr UINT kMonitorOnlyAffinity = 0x00000001;

}

OverlayWindow::OverlayWindow(std::function<std::shared_ptr<OverlayFeed>()> getActive, const OverlayStrings &strings)
	: getActive_(std::move(getActive)), strings_(strings)
{
}

void OverlayWindow::RequestClose()
{
	const HWND hwnd = hwnd_.load();
	if (hwnd)
		PostMessageW(hwnd, WM_CLOSE, 0, 0);
}

void OverlayWindow::ThreadMain(std::function<void()> onReady)
{
	HINSTANCE hinst = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			   reinterpret_cast<LPCWSTR>(&OverlayWindow::WndProc), &hinst);

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = &OverlayWindow::WndProc;
	wc.hInstance = hinst;
	wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	wc.lpszClassName = kWindowClass;

	if (!RegisterClassExW(&wc)) {
		const DWORD err = GetLastError();
		if (err != ERROR_CLASS_ALREADY_EXISTS) {
			Log(LOG_ERROR, "Overlay : RegisterClassExW a échoué (erreur %lu)", err);
			onReady();
			return;
		}
	}

	LoadSettings();

	const int w = settings_.rect.right - settings_.rect.left;
	const int h = settings_.rect.bottom - settings_.rect.top;
	HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, kWindowClass,
				    kWindowTitle, WS_POPUP, settings_.rect.left, settings_.rect.top, w, h, nullptr,
				    nullptr, hinst, this);
	if (!hwnd) {
		Log(LOG_ERROR, "Overlay : CreateWindowExW a échoué (erreur %lu)", GetLastError());
		onReady();
		UnregisterClassW(kWindowClass, hinst);
		return;
	}

	HICON iconBig = static_cast<HICON>(LoadImageW(hinst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
						     GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
						     LR_SHARED));
	HICON iconSmall = static_cast<HICON>(LoadImageW(hinst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
						       GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
						       LR_SHARED));
	if (iconBig)
		SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(iconBig));
	if (iconSmall)
		SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(iconSmall));

	InitGraphics();

	wchar_t noExclude[8]{};
	if (GetEnvironmentVariableW(L"ROLLBACK_VISION_NO_EXCLUDE", noExclude,
				    static_cast<DWORD>(std::size(noExclude))) == 0) {
		if (!SetWindowDisplayAffinity(hwnd, kExcludeFromCapture))
			SetWindowDisplayAffinity(hwnd, kMonitorOnlyAffinity);
	} else {
		Log(LOG_WARNING, "Overlay : exclusion des captures désactivée (ROLLBACK_VISION_NO_EXCLUDE)");
	}

	ApplyWindowStyle();
	SetTimer(hwnd, kTimerId, kTimerMs, nullptr);

	RefreshActiveSource();

	onReady();

	MSG msg;
	while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}

	hwnd_.store(nullptr);
	UnregisterClassW(kWindowClass, hinst);
}

void OverlayWindow::LoadSettings()
{
	iniPath_ = ResolveOverlaySettingsPath();
	LoadOverlaySettings(iniPath_, settings_);
}

void OverlayWindow::SaveSettings()
{
	SaveOverlaySettings(iniPath_, settings_);
}

void OverlayWindow::InitGraphics()
{
	UINT dpi = 96;
	HMODULE user32 = GetModuleHandleW(L"user32.dll");
	if (user32) {
		using GetDpiForWindowFn = UINT(WINAPI *)(HWND);
		auto fn = reinterpret_cast<GetDpiForWindowFn>(
			reinterpret_cast<void *>(GetProcAddress(user32, "GetDpiForWindow")));
		if (fn) {
			const UINT d = fn(hwnd_.load());
			if (d >= 72 && d <= 480)
				dpi = d;
		}
	}

	font_ = CreateFontW(-MulDiv(11, static_cast<int>(dpi), 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
			    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
			    DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
	if (font_) {
		fontOwned_ = true;
	} else {
		font_ = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
		fontOwned_ = false;
	}

	bgBrush_ = CreateSolidBrush(RGB(14, 16, 22));
	accentBrush_ = CreateSolidBrush(RGB(64, 156, 255));
	gripPen_ = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
	editPen_ = CreatePen(PS_SOLID, 2, RGB(64, 156, 255));
}

void OverlayWindow::ReleaseBackBuffer()
{
	if (memDC_) {
		if (memOldBitmap_) {
			SelectObject(memDC_, memOldBitmap_);
			memOldBitmap_ = nullptr;
		}
		DeleteDC(memDC_);
		memDC_ = nullptr;
	}
	if (memBitmap_) {
		DeleteObject(memBitmap_);
		memBitmap_ = nullptr;
	}
	dibBits_ = nullptr;
	memW_ = 0;
	memH_ = 0;
}

void OverlayWindow::ReleaseGraphics()
{
	ReleaseBackBuffer();
	if (fontOwned_ && font_) {
		DeleteObject(font_);
		fontOwned_ = false;
	}
	font_ = nullptr;
	if (bgBrush_) {
		DeleteObject(bgBrush_);
		bgBrush_ = nullptr;
	}
	if (accentBrush_) {
		DeleteObject(accentBrush_);
		accentBrush_ = nullptr;
	}
	if (gripPen_) {
		DeleteObject(gripPen_);
		gripPen_ = nullptr;
	}
	if (editPen_) {
		DeleteObject(editPen_);
		editPen_ = nullptr;
	}
}

void OverlayWindow::EnsureBackBuffer(int width, int height)
{
	if (memDC_ && memW_ == width && memH_ == height)
		return;

	ReleaseBackBuffer();

	HDC screen = GetDC(nullptr);
	memDC_ = CreateCompatibleDC(screen);
	if (screen)
		ReleaseDC(nullptr, screen);
	if (!memDC_)
		return;

	BITMAPINFO bmi{};
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void *bits = nullptr;
	memBitmap_ = CreateDIBSection(memDC_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (!memBitmap_ || !bits) {
		ReleaseBackBuffer();
		return;
	}

	memOldBitmap_ = SelectObject(memDC_, memBitmap_);
	dibBits_ = static_cast<uint8_t *>(bits);
	memW_ = width;
	memH_ = height;
}

void OverlayWindow::ApplyWindowStyle()
{
	const HWND hwnd = hwnd_.load();
	if (!hwnd)
		return;

	LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
	ex |= WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED;
	if (settings_.clickThrough && !editMode_)
		ex |= WS_EX_TRANSPARENT;
	else
		ex &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
	SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);

	SetWindowPos(hwnd, settings_.topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
		     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	ApplyLayeredOpacity();
}

void OverlayWindow::ApplyLayeredOpacity()
{
	const HWND hwnd = hwnd_.load();
	if (hwnd)
		SetLayeredWindowAttributes(hwnd, 0, static_cast<BYTE>(settings_.opacityAlpha), LWA_ALPHA);
}

LRESULT CALLBACK OverlayWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	OverlayWindow *self = reinterpret_cast<OverlayWindow *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
	if (msg == WM_NCCREATE) {
		auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
		self = static_cast<OverlayWindow *>(cs->lpCreateParams);
		SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
		if (self)
			self->hwnd_.store(hwnd);
	}
	if (self)
		return self->HandleMessage(hwnd, msg, wParam, lParam);
	return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT OverlayWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	case WM_MOUSEACTIVATE:
		return MA_NOACTIVATE;

	case WM_ERASEBKGND:
		return 1;

	case WM_PAINT:
		Paint();
		return 0;

	case WM_TIMER:
		if (wParam == kTimerId) {
			OnTimer();
			return 0;
		}
		break;

	case kMsgSourcesChanged:
		RefreshActiveSource();
		return 0;

	case kMsgAction:
		HandleAction(static_cast<Action>(wParam));
		return 0;

	case WM_LBUTTONDOWN: {
		POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
		OnLButtonDown(pt);
		return 0;
	}

	case WM_MOUSEMOVE:
		OnMouseMove();
		return 0;

	case WM_LBUTTONUP:
		OnLButtonUp();
		return 0;

	case WM_CAPTURECHANGED:
		dragging_ = false;
		resizing_ = false;
		return 0;

	case WM_RBUTTONUP: {
		POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
		ClientToScreen(hwnd, &pt);
		ShowContextMenu(pt);
		return 0;
	}

	case WM_SETCURSOR:
		if (LOWORD(lParam) == HTCLIENT && editMode_) {
			POINT pt{};
			GetCursorPos(&pt);
			ScreenToClient(hwnd, &pt);
			SetCursor(LoadCursorW(nullptr, IsOnGrip(pt) ? IDC_SIZENWSE : IDC_SIZEALL));
			return TRUE;
		}
		break;

	case WM_DISPLAYCHANGE:
	case WM_DPICHANGED:
		InvalidateRect(hwnd, nullptr, FALSE);
		return 0;

	case WM_CLOSE:
		DestroyWindow(hwnd);
		return 0;

	case WM_DESTROY:
		KillTimer(hwnd, kTimerId);
		if (GetCapture() == hwnd)
			ReleaseCapture();
		dragging_ = false;
		resizing_ = false;
		ReleaseGraphics();
		currentFrame_.reset();
		activeSource_.reset();
		PostQuitMessage(0);
		return 0;

	default:
		break;
	}
	return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}
