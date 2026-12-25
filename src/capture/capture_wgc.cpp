#include "capture/capture_worker.h"
#include "core/common.h"

#include <d3d11.h>
#include <dxgi.h>

#include <Windows.Graphics.Capture.Interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>

namespace dc {
namespace {

namespace wgc = winrt::Windows::Graphics::Capture;
namespace wdx = winrt::Windows::Graphics::DirectX;
namespace wd3d = winrt::Windows::Graphics::DirectX::Direct3D11;
namespace wf = winrt::Windows::Foundation;

bool IsBorderToggleSupported()
{
	static std::once_flag once;
	static bool supported = false;
	std::call_once(once, [] {
		try {
			supported = wf::Metadata::ApiInformation::IsPropertyPresent(
				L"Windows.Graphics.Capture.GraphicsCaptureSession", L"IsBorderRequired");
		} catch (...) {
			supported = false;
		}
	});
	return supported;
}

bool IsCursorToggleSupported()
{
	static std::once_flag once;
	static bool supported = false;
	std::call_once(once, [] {
		try {
			supported = wf::Metadata::ApiInformation::IsPropertyPresent(
				L"Windows.Graphics.Capture.GraphicsCaptureSession", L"IsCursorCaptureEnabled");
		} catch (...) {
			supported = false;
		}
	});
	return supported;
}

template<typename T> winrt::com_ptr<T> GetDXGIInterfaceFromObject(const wf::IInspectable &object)
{
	auto access = object.as<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
	winrt::com_ptr<T> result;
	winrt::check_hresult(access->GetInterface(winrt::guid_of<T>(), result.put_void()));
	return result;
}

struct WgcShared {
	std::mutex mutex;
	bool stopped = false;
	CaptureConfig cfg;
	CaptureEngine::FrameCallback onFrame;

	winrt::com_ptr<ID3D11Device> d3dDevice;
	winrt::com_ptr<ID3D11DeviceContext> d3dContext;
	wd3d::IDirect3DDevice rtDevice{nullptr};
	wgc::Direct3D11CaptureFramePool pool{nullptr};
	winrt::Windows::Graphics::SizeInt32 poolSize{0, 0};

	winrt::com_ptr<ID3D11Texture2D> staging;
	uint32_t stagingW = 0;
	uint32_t stagingH = 0;

	int64_t nextProcessNs = 0;
};

void OnFrameArrived(const wgc::Direct3D11CaptureFramePool &sender, const std::shared_ptr<WgcShared> &shared)
{
	try {
		std::lock_guard<std::mutex> lock(shared->mutex);
		if (shared->stopped || !shared->d3dContext)
			return;

		wgc::Direct3D11CaptureFrame frame = sender.TryGetNextFrame();
		if (!frame)
			return;

		const winrt::Windows::Graphics::SizeInt32 contentSize = frame.ContentSize();

		winrt::com_ptr<ID3D11Texture2D> surface =
			GetDXGIInterfaceFromObject<ID3D11Texture2D>(frame.Surface());
		if (!surface)
			return;

		D3D11_TEXTURE2D_DESC desc{};
		surface->GetDesc(&desc);
		const uint32_t srcW = desc.Width;
		const uint32_t srcH = desc.Height;
		if (srcW == 0 || srcH == 0)
			return;

		const bool sizeChanged = contentSize.Width > 0 && contentSize.Height > 0 &&
					 (contentSize.Width != shared->poolSize.Width ||
					  contentSize.Height != shared->poolSize.Height);

		const int64_t nowNs = NowNs();
		const int fps = std::clamp(shared->cfg.fps, 1, 120);
		const int64_t intervalNs = 1'000'000'000LL / fps;

		if (!sizeChanged && nowNs < shared->nextProcessNs)
			return;
		shared->nextProcessNs = nowNs + intervalNs * 9 / 10;

		if (!shared->staging || shared->stagingW != srcW || shared->stagingH != srcH) {
			shared->staging = nullptr;
			D3D11_TEXTURE2D_DESC sd{};
			sd.Width = srcW;
			sd.Height = srcH;
			sd.MipLevels = 1;
			sd.ArraySize = 1;
			sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
			sd.SampleDesc.Count = 1;
			sd.Usage = D3D11_USAGE_STAGING;
			sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			if (FAILED(shared->d3dDevice->CreateTexture2D(&sd, nullptr, shared->staging.put())))
				return;
			shared->stagingW = srcW;
			shared->stagingH = srcH;
		}

		shared->d3dContext->CopyResource(shared->staging.get(), surface.get());

		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(shared->d3dContext->Map(shared->staging.get(), 0, D3D11_MAP_READ, 0, &mapped))) {
			uint32_t tw = 0, th = 0;
			ComputeTargetSize(static_cast<int>(srcW), static_cast<int>(srcH), shared->cfg.resolution, tw, th);

			auto out = MakeFrame(tw, th, NowNs());
			ScaleBGRA(static_cast<const uint8_t *>(mapped.pData), static_cast<int>(srcW),
				  static_cast<int>(srcH), static_cast<int>(mapped.RowPitch), out->data.data(),
				  static_cast<int>(tw), static_cast<int>(th));

			shared->d3dContext->Unmap(shared->staging.get(), 0);

			if (shared->onFrame)
				shared->onFrame(out);
		}

		if (sizeChanged && shared->rtDevice) {
			try {
				sender.Recreate(shared->rtDevice, wdx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 2,
						contentSize);
				shared->poolSize = contentSize;
			} catch (const winrt::hresult_error &e) {
				Log(LOG_WARNING, "WGC Recreate (0x%08X) : %s", static_cast<unsigned>(e.code().value),
				    winrt::to_string(e.message()).c_str());
			} catch (...) {
			}
		}
	} catch (const winrt::hresult_error &e) {
		Log(LOG_WARNING, "WGC FrameArrived (0x%08X) : %s", static_cast<unsigned>(e.code().value),
		    winrt::to_string(e.message()).c_str());
	} catch (...) {
	}
}

class WgcEngine final : public CaptureWorker {
public:
	WgcEngine() : CaptureWorker("WGC") {}

private:
	struct ActiveSession {
		std::shared_ptr<WgcShared> shared;
		std::shared_ptr<std::atomic<bool>> closed;
		wgc::GraphicsCaptureItem item{nullptr};
		wgc::Direct3D11CaptureFramePool pool{nullptr};
		wgc::GraphicsCaptureSession session{nullptr};
		winrt::event_token frameToken{};
		winrt::event_token closedToken{};
		bool hasFrameToken = false;
		bool hasClosedToken = false;
	};

	void TeardownSession(ActiveSession &s)
	{
		try {
			if (s.hasFrameToken && s.pool)
				s.pool.FrameArrived(s.frameToken);
		} catch (...) {
		}
		try {
			if (s.hasClosedToken && s.item)
				s.item.Closed(s.closedToken);
		} catch (...) {
		}

		if (s.shared) {
			std::lock_guard<std::mutex> lock(s.shared->mutex);
			s.shared->stopped = true;
			s.shared->staging = nullptr;
			try {
				if (s.pool)
					s.pool.Close();
			} catch (...) {
			}
			try {
				if (s.session)
					s.session.Close();
			} catch (...) {
			}
			s.shared->pool = nullptr;
			s.shared->d3dDevice = nullptr;
			s.shared->d3dContext = nullptr;
			s.shared->rtDevice = nullptr;
		}

		s.pool = nullptr;
		s.session = nullptr;
		s.item = nullptr;
		s.shared.reset();
		s.closed.reset();
	}

	bool CreateSession(HWND window, HMONITOR monitor, ActiveSession &s)
	{
		try {
			auto shared = std::make_shared<WgcShared>();
			shared->cfg = cfg_;
			shared->onFrame = onFrame_;

			const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
			const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
							    D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
			winrt::com_ptr<ID3D11Device> device;
			winrt::com_ptr<ID3D11DeviceContext> context;

			HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels,
						       ARRAYSIZE(levels), D3D11_SDK_VERSION, device.put(), nullptr,
						       context.put());
			if (FAILED(hr)) {
				hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels,
						       ARRAYSIZE(levels), D3D11_SDK_VERSION, device.put(), nullptr,
						       context.put());
			}
			if (FAILED(hr) || !device || !context) {
				Log(LOG_WARNING, "WGC : impossible de créer le périphérique D3D11 (0x%08X)",
				    static_cast<unsigned>(hr));
				return false;
			}

			IDXGIDevice *rawDxgi = nullptr;
			hr = device->QueryInterface(IID_PPV_ARGS(&rawDxgi));
			if (FAILED(hr) || !rawDxgi) {
				Log(LOG_WARNING, "WGC : IDXGIDevice indisponible (0x%08X)", static_cast<unsigned>(hr));
				return false;
			}
			winrt::com_ptr<IDXGIDevice> dxgiDevice;
			dxgiDevice.attach(rawDxgi);

			winrt::com_ptr<IInspectable> inspectable;
			winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgiDevice.get(), inspectable.put()));
			wd3d::IDirect3DDevice rtDevice = inspectable.as<wd3d::IDirect3DDevice>();

			auto factory = winrt::get_activation_factory<wgc::GraphicsCaptureItem>();
			auto interop = factory.as<IGraphicsCaptureItemInterop>();

			wgc::GraphicsCaptureItem item{nullptr};
			HRESULT hrItem = E_FAIL;
			if (window) {
				hrItem = interop->CreateForWindow(
					window, winrt::guid_of<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>(),
					reinterpret_cast<void **>(winrt::put_abi(item)));
			} else {
				hrItem = interop->CreateForMonitor(
					monitor, winrt::guid_of<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>(),
					reinterpret_cast<void **>(winrt::put_abi(item)));
			}
			if (FAILED(hrItem) || !item) {
				Log(LOG_WARNING,
				    "WGC (%s) : création de l'élément de capture impossible (0x%08X)",
				    cfg_.debugName.c_str(), static_cast<unsigned>(hrItem));
				return false;
			}

			const winrt::Windows::Graphics::SizeInt32 size = item.Size();
			if (size.Width <= 0 || size.Height <= 0)
				return false;

			wgc::Direct3D11CaptureFramePool pool = wgc::Direct3D11CaptureFramePool::CreateFreeThreaded(
				rtDevice, wdx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, size);
			wgc::GraphicsCaptureSession session = pool.CreateCaptureSession(item);

			if (IsBorderToggleSupported()) {
				try {
					wgc::GraphicsCaptureAccess::RequestAccessAsync(
						wgc::GraphicsCaptureAccessKind::Borderless)
						.get();
				} catch (...) {
				}
				try {
					session.IsBorderRequired(false);
				} catch (...) {
				}
			}
			if (IsCursorToggleSupported()) {
				try {
					session.IsCursorCaptureEnabled(cfg_.cursor);
				} catch (...) {
				}
			}

			shared->d3dDevice = device;
			shared->d3dContext = context;
			shared->rtDevice = rtDevice;
			shared->pool = pool;
			shared->poolSize = size;
			shared->nextProcessNs = 0;

			auto closed = std::make_shared<std::atomic<bool>>(false);

			s.shared = shared;
			s.closed = closed;
			s.item = item;
			s.pool = pool;
			s.session = session;

			s.frameToken = pool.FrameArrived(
				[shared](const wgc::Direct3D11CaptureFramePool &sender, const wf::IInspectable &) {
					OnFrameArrived(sender, shared);
				});
			s.hasFrameToken = true;

			s.closedToken = item.Closed(
				[closed](const wgc::GraphicsCaptureItem &, const wf::IInspectable &) {
					closed->store(true);
				});
			s.hasClosedToken = true;

			session.StartCapture();
			return true;
		} catch (const winrt::hresult_error &e) {
			Log(LOG_WARNING, "WGC (%s) : 0x%08X : %s", cfg_.debugName.c_str(),
			    static_cast<unsigned>(e.code().value), winrt::to_string(e.message()).c_str());
			TeardownSession(s);
			return false;
		} catch (...) {
			Log(LOG_WARNING, "WGC (%s) : erreur inconnue", cfg_.debugName.c_str());
			TeardownSession(s);
			return false;
		}
	}

	void Run() override
	{
		winrt::init_apartment(winrt::apartment_type::multi_threaded);
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

		HWND cachedWindow = nullptr;

		while (!stop_.load(std::memory_order_acquire)) {
			HWND window = nullptr;
			HMONITOR monitor = nullptr;

			if (cfg_.monitor) {
				monitor = GetMonitorHandle(cfg_.monitorIndex);
				if (!monitor) {
					ReportStatus(kStatusNoMonitor);
					if (WaitFor(400))
						break;
					continue;
				}
			} else {
				if (!cachedWindow || !IsWindow(cachedWindow))
					cachedWindow = FindTargetWindow(cfg_);
				if (!cachedWindow) {
					ReportStatus(kStatusNoTarget);
					if (WaitFor(500))
						break;
					continue;
				}
				window = cachedWindow;
			}

			ActiveSession session;
			if (!CreateSession(window, monitor, session)) {
				ReportStatus(kStatusCaptureFailed);
				cachedWindow = nullptr;
				if (WaitFor(800))
					break;
				continue;
			}

			ReportStatus("");

			while (!stop_.load(std::memory_order_acquire) && session.closed && !session.closed->load()) {
				if (WaitFor(150)) {
					if (window && !IsWindow(window))
						break;
				}
			}

			TeardownSession(session);

			if (!stop_.load(std::memory_order_acquire)) {
				cachedWindow = nullptr;
				if (WaitFor(200))
					break;
			}
		}

		winrt::uninit_apartment();
	}
};

}

bool WgcIsSupported()
{
	static std::once_flag once;
	static bool supported = false;
	std::call_once(once, [] {
		try {
			supported = wf::Metadata::ApiInformation::IsApiContractPresent(
					    L"Windows.Foundation.UniversalApiContract", 8) &&
				    wf::Metadata::ApiInformation::IsMethodPresent(
					    L"Windows.Graphics.Capture.Direct3D11CaptureFramePool",
					    L"CreateFreeThreaded");
		} catch (...) {
			supported = false;
		}
	});
	return supported;
}

std::unique_ptr<CaptureEngine> CreateWgcEngine()
{
	return std::make_unique<WgcEngine>();
}

}
