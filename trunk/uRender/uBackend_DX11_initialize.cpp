#include "stdafx.h"
#include "uBackend_DX11.h"
#include "backend_mt_record.h"
#include "r_console.h"
#include "rimpl.h"

cbackend_DX11 backend_DX11;
urender::server::presentation_mode g_presentation_mode = urender::server::rm_normal;

namespace
{
	bool s_tesslib_inited = false; // orig: inited

	inline bool is_multimon_res(const urender::res_mode& m)
	{
		return m.y > 0 && (static_cast<float>(m.x) / static_cast<float>(m.y)) > 2.6f;
	}

	// Ported from move_wnd2sec_mon (0x180119b30)
	void move_wnd2sec_mon(IDXGIOutput* output, int w, int h)
	{
		R_ASSERT(output);
		DXGI_OUTPUT_DESC output_desc{};
		R_CHK(output->GetDesc(&output_desc));
		if (output_desc.AttachedToDesktop)
		{
			HWND hwnd = engine_window_hwnd_render();
			RECT primary_rect{};
			R_ASSERT(GetWindowRect(hwnd, &primary_rect));
			const int new_x = output_desc.DesktopCoordinates.left + primary_rect.left;
			const int new_y = output_desc.DesktopCoordinates.top + primary_rect.top;
			R_ASSERT(MoveWindow(hwnd, new_x, new_y, w, h, FALSE));
		}
	}

	// Ported from find_closest_resolution (0x180119dc0)
	void find_closest_resolution(
		const u_vector<urender::res_mode, allocator_t, u16>& available_resolutions,
		const _vec2<int>& target_resolution,
		_vec2<int>& result_resolution)
	{
		for (int i = static_cast<int>(available_resolutions.size()) - 1; i >= 0; --i)
		{
			const urender::res_mode& m = available_resolutions[static_cast<u32>(i)];
			if (m.x > m.y && static_cast<int>(m.x) <= target_resolution.x && static_cast<int>(m.y) <= target_resolution.y)
			{
				result_resolution.x = static_cast<int>(m.x);
				result_resolution.y = static_cast<int>(m.y);
				return;
			}
		}
		result_resolution.x = static_cast<int>(available_resolutions[0].x);
		result_resolution.y = static_cast<int>(available_resolutions[0].y);
	}

	// Ported from list_resolutions_multimon (0x1801ae40c)
	void list_resolutions_multimon(
		const u_vector<urender::res_mode, allocator_t, u16>& api_resolutions,
		u_vector<urender::res_mode, allocator_t, u16>& dst)
	{
		R_ASSERT(!api_resolutions.empty());
		if (is_multimon_res(api_resolutions.back()))
		{
			dst.reserve(api_resolutions.size());
			for (u32 i = 0; i < api_resolutions.size(); ++i)
			{
				if (is_multimon_res(api_resolutions[i]))
					dst.push_back(api_resolutions[i]);
			}
		}
		else
		{
			dst = api_resolutions;
		}
	}

	// Ported from commit_wsizes (0x180119c90)
	void commit_wsizes(_vec2<int> new_sizes, bool wnd_mode, IDXGIOutput* output)
	{
		if (g_editor)
		{
			engine_window_set_size(static_cast<u32>(new_sizes.x), static_cast<u32>(new_sizes.y));
			engine_window_update_supersampling();
		}
		else
		{
			engine_window_resize(static_cast<u32>(new_sizes.x), static_cast<u32>(new_sizes.y), wnd_mode);
			const char* cmd = core.params();
			R_ASSERT(cmd);
			if (std::strstr(cmd, "-m1") && wnd_mode)
			{
				move_wnd2sec_mon(
					output,
					static_cast<int>(engine_window_width()),
					static_cast<int>(engine_window_height()));
			}
		}
	}
}

void nv_api_on_lost_device()
{
	// NvAPI stereo handle teardown (external library not yet integrated).
}

void init_tesslib(int init)
{
	if (rimpl.o_front.hwapi_platform == 2)
	{
		if (init)
		{
			if (!s_tesslib_inited)
			{
				R_ASSERT(backend_DX11.p_context && backend_DX11.link.D3DReflect);
				s_tesslib_inited = true;
			}
		}
		else if (s_tesslib_inited)
		{
			s_tesslib_inited = false;
		}
	}
}

// ============================================================================
// stub_DX11 (ported from 0x180125c20..0x180125e30)
// ============================================================================

stub_DX11::stub_DX11()
{
	_hDXGI = LoadLibraryW(L"dxgi.dll");
	if (!_hDXGI)
	{
		cleanup();
		rlog("DX11 isn't supported on this system - cannot load dll [dxgi.dll]!");
		return;
	}
	_hD3D11 = LoadLibraryW(L"d3d11.dll");
	if (!_hD3D11)
	{
		cleanup();
		rlog("DX11 isn't supported on this system - cannot load dll [d3d11.dll]!");
		return;
	}
	_hD3DCompiler = LoadLibraryW(L"d3dcompiler_43.dll");
	if (!_hD3DCompiler)
	{
		cleanup();
		rlog("DX11 isn't supported on this system - cannot load dll [d3dcompiler_43.dll]!");
		return;
	}

	auto load_proc = [&](HMODULE mod, const char* name, auto& fn) -> bool
	{
		fn = reinterpret_cast<std::decay_t<decltype(fn)>>(GetProcAddress(mod, name));
		if (!fn)
		{
			cleanup();
			rlog("DX11 isn't supported on this system - cannot get function [%s]!", name);
			return false;
		}
		return true;
	};

	if (!load_proc(_hDXGI, "CreateDXGIFactory", CreateDXGIFactory)) return;
	if (!load_proc(_hD3D11, "D3D11CreateDevice", D3D11CreateDevice)) return;
	if (!load_proc(_hD3DCompiler, "D3DCompile", D3DCompile)) return;
	if (!load_proc(_hD3DCompiler, "D3DReflect", D3DReflect)) return;
	if (!load_proc(_hD3DCompiler, "D3DGetInputSignatureBlob", D3DGetInputSignatureBlob)) return;
	if (!load_proc(_hD3DCompiler, "D3DDisassemble", D3DDisassemble)) return;
}

stub_DX11::~stub_DX11()
{
	cleanup();
}

void stub_DX11::cleanup()
{
	if (_hD3DCompiler) { FreeLibrary(_hD3DCompiler); _hD3DCompiler = nullptr; }
	if (_hD3D11)       { FreeLibrary(_hD3D11);       _hD3D11 = nullptr; }
	if (_hDXGI)        { FreeLibrary(_hDXGI);        _hDXGI = nullptr; }
	CreateDXGIFactory = nullptr;
	D3D11CreateDevice = nullptr;
	D3DCompile = nullptr;
	D3DReflect = nullptr;
	D3DGetInputSignatureBlob = nullptr;
	D3DDisassemble = nullptr;
}

// ============================================================================
// cbackend_DX11 construction & lifecycle
// ============================================================================

cbackend_DX11& backend_hw()
{
	return backend_DX11;
}

// Ported from cbackend_DX11::cbackend_DX11 (0x18011de00)
cbackend_DX11::cbackend_DX11() = default;

u32 cbackend_DX11::hw_id()
{
	return id_vendor ^ id_device;
}

int cbackend_DX11::lmblur_support()
{
	return 1;
}

float cbackend_DX11::pixel_offset()
{
	return 0.0f;
}

// Ported from cbackend_DX11::reinit_pixel_color_res (0x1801197a0)
void cbackend_DX11::reinit_pixel_color_res(int init)
{
	_pixel_color = 0;
	_pixel_color_uv = { -1, -1 };
	_pixel_color_tex.reset();
	if (init && g_editor)
	{
		D3D11_TEXTURE2D_DESC bb_desc{};
		p_base_rtexture->GetDesc(&bb_desc);
		_pixel_color_tex = create_staging_texture(_vec2<int>{ 1, 1 }, true, false, bb_desc);
		R_ASSERT(_pixel_color_tex);
	}
}

// Ported from cbackend_DX11::_reinit_tcs (0x180119620)
void cbackend_DX11::_reinit_tcs(int init)
{
	for (u32 i = 0; i < 5; ++i)
		tcs[i].reset();

	if (init)
	{
		static const u32 tc_colors[5] = { 0xFF525252u, 0xFFAAAAAAu, 0xFFC0392Bu, 0xFF2980B9u, 0xFF000000u };
		for (u32 i = 0; i < 5; ++i)
		{
			u32 clr[4] = { tc_colors[i], tc_colors[i], tc_colors[i], tc_colors[i] };
			_vec4<int> dims{ 2, 2, 0, 0 };
			tcs[i] = create_mutable_texture(pformat::_4xU8n, dims, clr);
		}
	}
}

// Ported from cbackend_DX11::extract_backbuffer (0x180116fc0)
void cbackend_DX11::extract_backbuffer(_vec2<int>& result_sizes)
{
	R_ASSERT(!_base_rtv);
	_base_rtv = gres_texture()->create_texture("$base_rtv");
	R_ASSERT(_base_rtv);

	R_CHK(p_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(p_base_rtexture.put())));
	R_ASSERT(p_base_rtexture);

	gtl::intrusive_ptr_com<ID3D11RenderTargetView> base_rtv_view;
	R_CHK(p_device->CreateRenderTargetView(p_base_rtexture, nullptr, base_rtv_view.put()));
	R_ASSERT(base_rtv_view);

	_base_rtv->_rtview = base_rtv_view;
	R_ASSERT(_base_rtv->_rtview);

	D3D11_TEXTURE2D_DESC bb_desc{};
	p_base_rtexture->GetDesc(&bb_desc);
	result_sizes.x = static_cast<int>(bb_desc.Width);
	result_sizes.y = static_cast<int>(bb_desc.Height);
	rlog("* [render] DX11: extracted back buffer: width - [%d], h - [%d]", bb_desc.Width, bb_desc.Height);

	_base_rtv->_srview.reset();
	reinit_pixel_color_res(1);
}

// Ported from cbackend_DX11::create_depthbuffer (0x1801172c0)
void cbackend_DX11::create_depthbuffer(const _vec2<int>& sizes)
{
	R_ASSERT(!_base_dsv);
	_base_dsv = gres_texture()->create_texture("$base_dsv");
	R_ASSERT(_base_dsv);

	D3D11_TEXTURE2D_DESC desc_depth{};
	desc_depth.Width = static_cast<UINT>(sizes.x);
	desc_depth.Height = static_cast<UINT>(sizes.y);
	desc_depth.MipLevels = 1;
	desc_depth.ArraySize = 1;
	desc_depth.Format = DXGI_FORMAT_R24G8_TYPELESS;
	desc_depth.SampleDesc.Count = 1;
	desc_depth.SampleDesc.Quality = 0;
	desc_depth.Usage = D3D11_USAGE_DEFAULT;
	desc_depth.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

	gtl::intrusive_ptr_com<ID3D11Texture2D> p_base_zb;
	R_CHK(p_device->CreateTexture2D(&desc_depth, nullptr, p_base_zb.put()));

	D3D11_DEPTH_STENCIL_VIEW_DESC desc_dsv{};
	desc_dsv.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	desc_dsv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	R_CHK(p_device->CreateDepthStencilView(p_base_zb, &desc_dsv, p_base_dsv_rw.put()));

	if (rimpl.o_front.hwapi_platform == 2)
	{
		desc_dsv.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL;
		R_CHK(p_device->CreateDepthStencilView(p_base_zb, &desc_dsv, p_base_dsv_ro.put()));
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc{};
	srv_desc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
	srv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srv_desc.Texture2D.MipLevels = 1;

	gtl::intrusive_ptr_com<ID3D11ShaderResourceView> base_zb_srv;
	R_CHK(p_device->CreateShaderResourceView(p_base_zb, &srv_desc, base_zb_srv.put()));

	_base_dsv->_srview = base_zb_srv;
	R_ASSERT(_base_dsv->_srview);
	_base_dsv->_rtview = p_base_dsv_rw;
	R_ASSERT(_base_dsv->_rtview);
	p_dsv = p_base_dsv_rw;
}

// Ported from cbackend_DX11::set_main_rts (0x180117c10)
void cbackend_DX11::set_main_rts()
{
	R_ASSERT(_base_rtv && _base_dsv && _base_rtv->_rtview && _base_dsv->_rtview);
	auto* rt = static_cast<ID3D11RenderTargetView*>(_base_rtv->_rtview.get());
	auto* ds = static_cast<ID3D11DepthStencilView*>(_base_dsv->_rtview.get());
	p_context->OMSetRenderTargets(1, &rt, ds);

	D3D11_VIEWPORT vp{};
	vp.TopLeftX = 0.0f;
	vp.TopLeftY = 0.0f;
	vp.Width = static_cast<float>(engine_window_width());
	vp.Height = static_cast<float>(engine_window_height());
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	p_context->RSSetViewports(1, &vp);
}

// Ported from cbackend_DX11::extract_chain_desc (0x180117fd0)
void cbackend_DX11::extract_chain_desc(DXGI_MODE_DESC& dst_desc, int sync_with_user)
{
	DXGI_MODE_DESC src_desc{};
	src_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	src_desc.Width = sync_with_user ? static_cast<UINT>(rimpl.o_front.hor_resolution) : engine_window_width();
	src_desc.Height = sync_with_user ? static_cast<UINT>(rimpl.o_front.vert_resolution) : engine_window_height();
	src_desc.RefreshRate.Numerator = rimpl.o_front.vsync ? 60u : 0u;
	src_desc.RefreshRate.Denominator = 1u;

	u32 output_idx = 0;
	p_output.reset();
	const char* cmd = core.params();
	R_ASSERT(cmd);
	if (std::strstr(cmd, "-m1") && !g_editor)
	{
		gtl::intrusive_ptr_com<IDXGIOutput> first_output;
		R_ASSERT(p_adapter->EnumOutputs(0, first_output.put()) != DXGI_ERROR_NOT_FOUND);
		gtl::intrusive_ptr_com<IDXGIOutput> second_output;
		if (p_adapter->EnumOutputs(1u, second_output.put()) == DXGI_ERROR_NOT_FOUND)
		{
			rlog("!DX11 second monitor not found! Therefore, '-m1' command cannot be applied!");
		}
		else
		{
			DXGI_OUTPUT_DESC second_desc{};
			R_CHK(second_output->GetDesc(&second_desc));
			if (second_desc.AttachedToDesktop)
			{
				rlog("DX11 m1: second monitor params: left[%d] right[%d] top[%d] bottom[%d]",
					second_desc.DesktopCoordinates.left, second_desc.DesktopCoordinates.right,
					second_desc.DesktopCoordinates.top, second_desc.DesktopCoordinates.bottom);
				output_idx = 1;
			}
			else
			{
				rlog("!DX11 second monitor found but not attached to desktop! Therefore, '-m1' command cannot be applied!");
			}
		}
	}

	while (p_adapter->EnumOutputs(output_idx, p_output.put()) != DXGI_ERROR_NOT_FOUND)
	{
		if (p_output)
		{
			if (engine_window_b_windowed())
			{
				dst_desc = src_desc;
				return;
			}
			if (!g_editor)
			{
				u_vector<urender::res_mode, allocator_t, u16> raw_res;
				u_vector<urender::res_mode, allocator_t, u16> filtered_res;
				_list_resolutions(DXGI_FORMAT_R8G8B8A8_UNORM, raw_res);
				R_ASSERT(!raw_res.empty());
				list_resolutions_multimon(raw_res, filtered_res);
				_vec2<int> target{ static_cast<int>(src_desc.Width), static_cast<int>(src_desc.Height) };
				_vec2<int> closest{};
				find_closest_resolution(filtered_res, target, closest);
				src_desc.Width = static_cast<UINT>(closest.x);
				src_desc.Height = static_cast<UINT>(closest.y);
			}
			if (SUCCEEDED(p_output->FindClosestMatchingMode(&src_desc, &dst_desc, nullptr)))
			{
				if (sync_with_user)
				{
					rlog("* [render] DX11: input resolution: [%d]x[%d], commited resolution: [%d]x[%d]",
						src_desc.Width, src_desc.Height, dst_desc.Width, dst_desc.Height);
					rimpl.o_front.hor_resolution = static_cast<int>(dst_desc.Width);
					rimpl.o_back->hor_resolution = rimpl.o_front.hor_resolution;
					rimpl.o_front.vert_resolution = static_cast<int>(dst_desc.Height);
					rimpl.o_back->vert_resolution = rimpl.o_front.vert_resolution;
				}
				if (output_idx == 1)
				{
					R_ASSERT(!g_editor);
					move_wnd2sec_mon(p_output, static_cast<int>(dst_desc.Width), static_cast<int>(dst_desc.Height));
				}
				R_ASSERT(dst_desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM);
				return;
			}
		}
		++output_idx;
	}
	debug::fatal("DX11: can not find valid output mode!");
}

// Ported from cbackend_DX11::extract_swap_chain (0x1801176f0)
void cbackend_DX11::extract_swap_chain(_vec2<int>& result_sizes, int heavy_update)
{
	HWND base_handle = engine_window_hwnd_render();
	HWND over_handle = engine_window_hwnd_render_override();
	HWND render_context = nullptr;

	if (!p_swap_chain)
	{
		R_ASSERT(heavy_update);
		R_ASSERT(!over_handle);
		render_context = base_handle;
	}
	else
	{
		DXGI_SWAP_CHAIN_DESC cur_sd{};
		R_CHK(p_swap_chain->GetDesc(&cur_sd));
		R_ASSERT(cur_sd.OutputWindow);

		if (base_handle && over_handle)
		{
			R_ASSERT(heavy_update);
			render_context = over_handle;
		}
		else
		{
			R_ASSERT(base_handle && !over_handle);
			if (cur_sd.OutputWindow == base_handle && engine_window_b_windowed())
			{
				R_ASSERT(heavy_update);
				if (!g_editor)
					rlog("! window resizing if 'non-fullscreen' mode enabled only for editor!");
			}
			render_context = base_handle;
		}

		if (engine_window_b_windowed())
		{
			R_ASSERT(heavy_update);
		}
		else if (heavy_update)
		{
			R_CHK(p_swap_chain->SetFullscreenState(FALSE, nullptr));
		}
		if (heavy_update)
			p_swap_chain.reset();
	}

	DXGI_SWAP_CHAIN_DESC sd{};
	if (heavy_update)
	{
		R_ASSERT(render_context && !p_swap_chain);
		extract_chain_desc(sd.BufferDesc, g_editor == 0);
		if (engine_window_b_windowed() && g_editor)
		{
			sd.BufferDesc.Width = engine_window_width_out();
			sd.BufferDesc.Height = engine_window_height_out();
		}
		sd.BufferCount = 3;
		sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		sd.OutputWindow = render_context;
		sd.SampleDesc.Count = 1;
		sd.SampleDesc.Quality = 0;
		sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
		sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
		sd.Windowed = engine_window_b_windowed() ? TRUE : FALSE;

		R_CHK(p_dxgi_factory->CreateSwapChain(p_device, &sd, p_swap_chain.put()));

		u_vector<urender::res_mode, allocator_t, u16> available_resolutions;
		list_resolutions(available_resolutions);
	}
	else
	{
		R_ASSERT(p_swap_chain);
		R_CHK(p_swap_chain->GetDesc(&sd));
	}

	result_sizes.x = static_cast<int>(sd.BufferDesc.Width);
	result_sizes.y = static_cast<int>(sd.BufferDesc.Height);
}

// Ported from cbackend_DX11::_list_resolutions (0x180118cd0)
void cbackend_DX11::_list_resolutions(DXGI_FORMAT desired_format, u_vector<urender::res_mode, allocator_t, u16>& dst_resolutions)
{
	R_ASSERT(p_output);
	if (g_trace)
		return;

	UINT modes_count = 512;
	DXGI_MODE_DESC modes[512]{};
	R_CHK(p_output->GetDisplayModeList(desired_format, DXGI_ENUM_MODES_SCALING, &modes_count, modes));
	R_ASSERT2(modes_count, "DX10: No Available resolutions Detected!");

	dst_resolutions.resize(modes_count);
	for (UINT i = 0; i < modes_count; ++i)
	{
		dst_resolutions[i].x = modes[i].Width;
		dst_resolutions[i].y = modes[i].Height;
	}
	cbackend_base::list_resolutions(dst_resolutions);
}

// Ported from cbackend_DX11::list_resolutions (0x180115310)
void cbackend_DX11::list_resolutions(u_vector<urender::res_mode, allocator_t, u16>& dst_resolutions)
{
	if (g_editor)
	{
		dst_resolutions.push_back(urender::res_mode{ 1024u, 768u });
		return;
	}
	R_ASSERT(p_output);
	DXGI_SWAP_CHAIN_DESC sch_desc{};
	R_CHK(p_swap_chain->GetDesc(&sch_desc));
	_list_resolutions(sch_desc.BufferDesc.Format, dst_resolutions);
}

// Ported from cbackend_DX11::initialize (0x1801137b0)
int cbackend_DX11::initialize()
{
	rlog("DX11 backend API initialization..");

	if (!engine_window_b_windowed())
	{
		DEVMODEA dm{};
		dm.dmSize = sizeof(dm);
		EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm);
		SetWindowPos(engine_window_hwnd(), HWND_NOTOPMOST, 0, 0, static_cast<int>(dm.dmPelsWidth), static_cast<int>(dm.dmPelsHeight), SWP_NOACTIVATE);
	}

	p_dxgi_factory.reset();
	if (!link._hDXGI || !link._hD3D11 || !link._hD3DCompiler)
	{
		rlog("!DX11/DX10.1/DX10 isn't supported on this system - cannot load required dlls!");
		return 0;
	}

	R_CHK(link.CreateDXGIFactory(__uuidof(IDXGIFactory), reinterpret_cast<void**>(p_dxgi_factory.put())));
	if (!p_dxgi_factory)
	{
		rlog("!DX11 isn't supported on this system - cannot create dxgi factory!");
		return 0;
	}

	p_adapter.reset();
	D3D_DRIVER_TYPE driver_type = D3D_DRIVER_TYPE_UNKNOWN;
	for (UINT idx = 0; p_dxgi_factory->EnumAdapters(idx, p_adapter.put()) != DXGI_ERROR_NOT_FOUND; ++idx)
	{
		if (p_adapter)
		{
			DXGI_ADAPTER_DESC desc{};
			if (SUCCEEDED(p_adapter->GetDesc(&desc)))
			{
				if (!rimpl.o_front.nvperf)
					break;
				if (std::wcscmp(desc.Description, L"NVIDIA PerfHUD") == 0)
				{
					driver_type = D3D_DRIVER_TYPE_REFERENCE;
					rlog("NV Perf HUD adapter found, using it");
					break;
				}
			}
			p_adapter.reset();
		}
	}

	if (!p_adapter)
	{
		rlog("!DX11 isn't supported on this system - cannot find hw adapter!");
		return 0;
	}

	DXGI_ADAPTER_DESC selected_desc{};
	HRESULT hr = p_adapter->GetDesc(&selected_desc);
	if (FAILED(hr))
	{
		u_string<32> err = debug::error2string(hr);
		rlog("!DX11 isn't supported on this system - cannot get selected xgi adapter's description, error: %s", err.c_str());
		return 0;
	}

	rlog("* [render] GPU [vendor:%X]-[device:%X]: %S", selected_desc.VendorId, selected_desc.DeviceId, selected_desc.Description);
	id_vendor = selected_desc.VendorId;
	id_device = selected_desc.DeviceId;

	D3D_FEATURE_LEVEL supported_fls[3] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
	const D3D_FEATURE_LEVEL* fls = supported_fls;
	UINT fl_count = 3;
	if (rimpl.o_back->hwapi_platform == 1)
	{
		fls = &supported_fls[1];
		fl_count = 2;
	}

	D3D_FEATURE_LEVEL selected_fl = static_cast<D3D_FEATURE_LEVEL>(0);
	hr = link.D3D11CreateDevice(
		p_adapter,
		driver_type,
		nullptr,
		0,
		fls,
		fl_count,
		D3D11_SDK_VERSION,
		p_device.put(),
		&selected_fl,
		p_context.put());

	if (FAILED(hr) || !p_device)
	{
		rlog("Full hardware DX11 support missing; trying use HW+SW device..");
		hr = link.D3D11CreateDevice(
			p_adapter,
			driver_type,
			nullptr,
			0,
			fls,
			fl_count,
			D3D11_SDK_VERSION,
			p_device.put(),
			&selected_fl,
			p_context.put());
	}

	if (FAILED(hr) || !p_device)
	{
		u_string<32> err = debug::error2string(hr);
		rlog("!DX11 isn't supported on this system - cannot create device, error: %s", err.c_str());
		return 0;
	}

	p_rtv_counter = 0;
	if (rimpl.o_front.hwapi_platform == 2 && selected_fl < D3D_FEATURE_LEVEL_11_0)
	{
		rimpl.o_back->hwapi_platform = 1;
		rimpl.o_front.hwapi_platform = 1;
		rlog("!DX11: device level forced from DX11 to DX10.0, DX11 isn't supported");
	}

	init_tesslib(1);

	p_swap_chain.reset();
	_vec2<int> rt_sizes{};
	extract_swap_chain(rt_sizes, 1);
	commit_wsizes(rt_sizes, engine_window_b_windowed(), p_output);
	extract_backbuffer(rt_sizes);

	rt_sizes.x = static_cast<int>(engine_window_width());
	rt_sizes.y = static_cast<int>(engine_window_height());
	create_depthbuffer(rt_sizes);
	set_main_rts();

	_scenecvars = u_new<cvar_sceneglobals>();
	R_ASSERT(_scenecvars);
	g_cbuffer_manager.initialize();

	D3D11_TEXTURE2D_DESC swap_desc{};
	swap_desc.Width = 2048;
	swap_desc.Height = 2048;
	swap_desc.MipLevels = 12;
	swap_desc.ArraySize = 1;
	swap_desc.Format = static_cast<DXGI_FORMAT>(pformat_translate(pformat::_DXT1));
	R_ASSERT(is_dxt1_format(swap_desc.Format));
	swap_desc.SampleDesc.Count = 1;
	swap_desc.Usage = D3D11_USAGE_DEFAULT;
	R_CHK(p_device->CreateTexture2D(&swap_desc, nullptr, _dxt1_swaper.put()));

	swap_desc.Format = static_cast<DXGI_FORMAT>(pformat_translate(pformat::_DXT5));
	R_ASSERT(is_dxt5_format(swap_desc.Format));
	R_CHK(p_device->CreateTexture2D(&swap_desc, nullptr, _dxt5_swaper.put()));
	R_ASSERT(_dxt1_swaper && _dxt5_swaper);

	_dxt1_swaper->GetDesc(&swap_desc);
	R_ASSERT(swap_desc.MipLevels == 12);

	gres_shader()->hw_initialize();
	gres_texture()->hw_initialize();

	_svertex = u_new<_vertex_stream_DX11>();
	_qindex = create_qib();
	_occq = u_new<_occlusion_query_server_DX11>();

	r_vector<urender::shader_ptr> empty_shaders;
	effects_reset_begin(empty_shaders);
	effects_reset_end();

	if (!core.build_33_34() || g_trace)
		play_video();

	rlog("DX11 is ok!");
	return cbackend_base::initialize();
}

// Ported from cbackend_DX11::release_context (0x1801140f0)
void cbackend_DX11::release_context()
{
	R_CHK(p_swap_chain->SetFullscreenState(FALSE, nullptr));
	rimpl.ed_pps_on_reset_invoked();
}

// Ported from cbackend_DX11::capture_context (0x180114150)
void cbackend_DX11::capture_context(int heavy_update)
{
	backend_lock.lock();
	nv_api_on_lost_device();

	p_context->OMSetRenderTargets(0, nullptr, nullptr);
	p_base_rtexture.reset();
	p_base_dsv_ro.reset();
	p_base_dsv_rw.reset();
	_base_rtv = {};
	_base_dsv = {};
	for (u32 i = 0; i < 4; ++i)
		p_rtv[i].reset();
	p_rtv_counter = 0;
	p_dsv.reset();

	_pixel_color = 0;
	_pixel_color_uv = { -1, -1 };
	_pixel_color_tex.reset();

	for (u32 i = 0; i < 5; ++i)
		tcs[i].reset();

	gres_texture()->reset_begin();
	gres_texture()->cleanup();
	rimpl.reset_begin();

	_vec2<int> rt_sizes{};
	extract_swap_chain(rt_sizes, heavy_update);
	const _vec2<int> saved_sizes = rt_sizes;
	commit_wsizes(rt_sizes, engine_window_b_windowed(), p_output);

	rt_sizes = {};
	extract_backbuffer(rt_sizes);
	rt_sizes.x = static_cast<int>(engine_window_width());
	rt_sizes.y = static_cast<int>(engine_window_height());
	create_depthbuffer(rt_sizes);
	set_main_rts();

	rimpl.reset_end();
	gres_texture()->reset_end();
	commit_wsizes(saved_sizes, engine_window_b_windowed(), p_output);

	reinit_pixel_color_res(1);
	_reinit_tcs(1);
	backend_lock.unlock();
}
