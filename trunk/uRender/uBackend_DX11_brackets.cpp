#include "stdafx.h"
#include "uBackend_DX11.h"
#include "backend_mt_record.h"
#include "r_console.h"
#include "rimpl.h"
#include <algorithm>
#include <cmath>

namespace
{
	float s_prev_gamma_val = 1.0f; // orig: prev_gamma_val @ 0x18031e4fc
}

// ============================================================================
// Frame brackets & presentation (ported from uBackend_DX11_brackets.cpp)
// ============================================================================

// Ported from cbackend_DX11::scene_begin (0x180114a50)
bool cbackend_DX11::scene_begin()
{
	gtl::intrusive_ptr_com<IDXGIOutput> fullscreen_out;
	BOOL is_fullscreen = FALSE;
	R_CHK(p_swap_chain->GetFullscreenState(&is_fullscreen, fullscreen_out.put()));

	const bool b_windowed = engine_window_b_windowed();
	if ((b_windowed == (is_fullscreen != FALSE)) && engine_window_b_active() && !b_windowed)
		g_render->reset_deffered();

	const int af_level = rimpl.o_front.af_level;
	engine_set_flags_rendering(true);

	e_current = e_default;
	e_current_tech_id = 0;
	e_current_pass = nullptr;
	e_current_shader = {};
	_so_wireframe = false;
	_so_disable_stn = false;

	backend_mt.vb_onframe();
	_svertex->on_frame();

	R_ASSERT(_scenecvars);
	_scenecvars->bind_frame();

	ID3D11SamplerState* const* samplers = af_level
		? reinterpret_cast<ID3D11SamplerState* const*>(g_cbuffer_manager.samplers_a16)
		: reinterpret_cast<ID3D11SamplerState* const*>(g_cbuffer_manager.samplers_a4);

	p_context->PSSetSamplers(0, 8, samplers);
	p_context->VSSetSamplers(0, 8, samplers);
	p_context->GSSetSamplers(0, 8, samplers);
	p_context->HSSetSamplers(0, 8, samplers);
	p_context->DSSetSamplers(0, 8, samplers);
	p_context->CSSetSamplers(0, 8, samplers);

	return true;
}

// Ported from cbackend_DX11::_dump_buffer (0x180118790)
void cbackend_DX11::_dump_buffer(urender::com_unknown_ptr rtv, urender::isnapshot& wbuffer, u32 step)
{
	backend_lock.lock();
	R_ASSERT(rtv);

	auto* rtv_view = static_cast<ID3D11RenderTargetView*>(rtv.get());
	ID3D11Resource* resource = nullptr;
	rtv_view->GetResource(&resource);
	R_ASSERT(resource);

	D3D11_RESOURCE_DIMENSION dim = D3D11_RESOURCE_DIMENSION_UNKNOWN;
	resource->GetType(&dim);
	R_ASSERT(dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D);

	auto* src_tex = static_cast<ID3D11Texture2D*>(resource);
	D3D11_TEXTURE2D_DESC src_desc{};
	src_tex->GetDesc(&src_desc);
	R_ASSERT(src_desc.Width >= 1 && src_desc.Height >= 1);

	wbuffer.space(4 * src_desc.Width * src_desc.Height + 12);
	wbuffer.width(src_desc.Width);
	wbuffer.height(src_desc.Height);
	wbuffer.step(step);

	const _vec2<int> sizes{ static_cast<int>(src_desc.Width), static_cast<int>(src_desc.Height) };
	auto staging = create_staging_texture(sizes, true, false, src_desc);
	p_context->CopyResource(staging, src_tex);

	D3D11_MAPPED_SUBRESOURCE mapped{};
	R_CHK(p_context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped));
	auto* src_bytes = static_cast<u8*>(mapped.pData);
	const u32 row_bytes = 4 * src_desc.Width;
	for (u32 y = 0; y < src_desc.Height; ++y)
		wbuffer.w(src_bytes + y * mapped.RowPitch, row_bytes);

	p_context->Unmap(staging, 0);
	resource->Release();
	backend_lock.unlock();
}

// Ported from cbackend_DX11::present (0x180119940)
int cbackend_DX11::present()
{
	const UINT sync_interval = rimpl.o_front.vsync ? 1u : 0u;
	if (p_swap_chain->Present(sync_interval, DXGI_PRESENT_TEST) != S_OK)
	{
		rlog("! DX11: present failed, expected capture_context on activation..");
		return 0;
	}
	return SUCCEEDED(p_swap_chain->Present(sync_interval, 0)) ? 1 : 0;
}

// Ported from cbackend_DX11::scene_end (0x180114ca0)
void cbackend_DX11::scene_end()
{
	R_ASSERT(p_device);

	gtl::intrusive_ptr_com<IDXGIOutput> fullscreen_out;
	BOOL is_fullscreen = FALSE;
	R_CHK(p_swap_chain->GetFullscreenState(&is_fullscreen, fullscreen_out.put()));

	if (is_fullscreen && std::fabs(s_prev_gamma_val - r_gamma.get_value()) >= 1e-5f)
	{
		gtl::intrusive_ptr_com<IDXGIOutput> output;
		R_ASSERT(p_swap_chain->GetContainingOutput(output.put()) == S_OK);
		DXGI_GAMMA_CONTROL_CAPABILITIES caps{};
		if (SUCCEEDED(output->GetGammaControlCapabilities(&caps)))
		{
			DXGI_GAMMA_CONTROL gamma{};
			gamma.Scale = { 1.0f, 1.0f, 1.0f };
			gamma.Offset = { 0.0f, 0.0f, 0.0f };
			const UINT count = caps.NumGammaControlPoints;
			for (UINT i = 0; i < count; ++i)
			{
				const float t = (count > 1) ? (static_cast<float>(i) / static_cast<float>(count - 1)) : 0.0f;
				const float val = (std::max)(0.0f, (std::min)(std::pow(t, r_gamma.get_value()), 1.0f));
				gamma.GammaCurve[i].Red   = val;
				gamma.GammaCurve[i].Green = val;
				gamma.GammaCurve[i].Blue  = val;
			}
			if (SUCCEEDED(output->SetGammaControl(&gamma)))
				s_prev_gamma_val = r_gamma.get_value();
		}
	}

	if (g_editor && _pixel_color_uv.y > -1)
	{
		R_ASSERT(_pixel_color_tex);
		D3D11_MAPPED_SUBRESOURCE mapped{};
		R_CHK(p_context->Map(_pixel_color_tex, D3D11CalcSubresource(0, 0, 1), D3D11_MAP_READ, 0, &mapped));
		const u32 raw_px = *static_cast<const u32*>(mapped.pData);
		_pixel_color = (raw_px & 0xFF00FF00u) | ((raw_px & 0xFFu) << 16) | ((raw_px >> 16) & 0xFFu);
		p_context->Unmap(_pixel_color_tex, 0);

		D3D11_BOX src_box{};
		src_box.left   = static_cast<UINT>(_pixel_color_uv.x);
		src_box.right  = src_box.left + 1;
		src_box.top    = static_cast<UINT>(_pixel_color_uv.y);
		src_box.bottom = src_box.top + 1;
		src_box.front  = 0;
		src_box.back   = 1;
		p_context->CopySubresourceRegion(_pixel_color_tex, 0, 0, 0, 0, p_base_rtexture, 0, &src_box);
		_pixel_color_uv = { -1, -1 };
	}

	e_current.reset();
	e_current_tech_id = 0;
	e_current_pass = nullptr;
	e_current_shader = {};
	_so_wireframe = false;
	_so_disable_stn = false;

	for (u32 i = 0; i < 4; ++i)
		p_rtv[i].reset();
	p_rtv_counter = 0;
	p_dsv.reset();
	vb = nullptr;
	ib = nullptr;

	const u32 warmup = engine_warmup_frame();
	if (warmup)
	{
		engine_set_warmup_frame(warmup - 1);
		if (warmup == 1)
			memory()._compact(0);
	}

	engine_set_flags_rendering(false);

	if (_snapshot_buffer)
	{
		_dump_buffer(_base_rtv->_rtview, *_snapshot_buffer.get(), 4u);
		_snapshot_buffer = {};
	}

	present();
}

// Ported from backend_hw_scene_end (0x180178720)
void backend_hw_scene_end()
{
	backend_DX11.scene_end();
}
