#include "stdafx.h"
#include "uBackend_DX11.h"
#include "uBackend_DX11_state.h"
#include "rimpl.h"

#pragma warning(disable: 4324)

namespace dx11_state
{
	u32 dirty = 0;

	ID3D11BlendState*        cached_BS   = nullptr;
	ID3D11DepthStencilState* cached_DSS  = nullptr;
	u32                      cached_SRef = 0;
	ID3D11RasterizerState*   cached_RS   = nullptr;

	ID3D11DeviceChild* cached_PS = nullptr;
	ID3D11DeviceChild* cached_VS = nullptr;
	ID3D11DeviceChild* cached_GS = nullptr;
	ID3D11DeviceChild* cached_HS = nullptr;
	ID3D11DeviceChild* cached_DS = nullptr;
	ID3D11DeviceChild* cached_CS = nullptr;

	u32 cached_ia = 0;

	ID3D11ShaderResourceView* srv_PS[kMaxSrvSlots]{};
	u32 srv_PS_range = 0;
	ID3D11ShaderResourceView* srv_VS[kMaxSrvSlots]{};
	u32 srv_VS_range = 0;
	ID3D11ShaderResourceView* srv_HS[kMaxSrvSlots]{};
	u32 srv_HS_range = 0;
	ID3D11ShaderResourceView* srv_DS[kMaxSrvSlots]{};
	u32 srv_DS_range = 0;
	ID3D11ShaderResourceView* srv_GS[kMaxSrvSlots]{};
	u32 srv_GS_range = 0;
	ID3D11ShaderResourceView* srv_CS[kMaxSrvSlots]{};
	u32 srv_CS_range = 0;
}

// ============================================================================
// _vertex_stream_DX11
// ============================================================================

// Ported from _vertex_stream_DX11::_vertex_stream_DX11 (0x180106460)
_vertex_stream_DX11::_vertex_stream_DX11()
{
	m_size = BACKEND_VB_SIZE * 1024u;

	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = m_size;
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;

	R_CHK(backend_DX11.p_device->CreateBuffer(&desc, nullptr, p_vb.put()));
	R_ASSERT2(p_vb, "p_vb");
}

// Ported from _vertex_stream_DX11::~_vertex_stream_DX11 (0x180106540)
_vertex_stream_DX11::~_vertex_stream_DX11()
{
	_clear();
}

// Ported from _vertex_stream_DX11::_clear (0x180121c20)
void _vertex_stream_DX11::_clear()
{
	p_vb.reset();
	m_size = 0;
}

// Ported from _vertex_stream_DX11::buffer (0x180122580)
const urender::com_unknown_ptr& _vertex_stream_DX11::buffer()
{
	return reinterpret_cast<const urender::com_unknown_ptr&>(p_vb);
}

// Ported from _vertex_stream_DX11::on_frame (0x180106250)
void _vertex_stream_DX11::on_frame()
{
	D3D11_MAPPED_SUBRESOURCE subres{};
	backend_lock.lock();
	backend_DX11.p_context->Map(p_vb.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &subres);
	backend_DX11.p_context->Unmap(p_vb.get(), 0);
	backend_lock.unlock();
}

// Ported from _vertex_stream_DX11::update (0x1801062c0)
void _vertex_stream_DX11::update(void* data, u32 mem_position, u32 mem_size)
{
	R_ASSERT2(
		data && mem_size && ((mem_position + mem_size) <= (BACKEND_VB_SIZE * 1024u)),
		"data && mem_size && ((mem_position+mem_size) <= (BACKEND_VB_SIZE * 1024) )");

	D3D11_MAPPED_SUBRESOURCE subres{};
	backend_lock.lock();
	backend_DX11.p_context->Map(p_vb.get(), 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &subres);
	u8* dst = static_cast<u8*>(subres.pData) + mem_position;
	const u8* src = static_cast<const u8*>(data);
	R_ASSERT2((src < dst) || (src >= (dst + mem_size)), "(s<db) || (s>=de)");
	std::memcpy(dst, src, mem_size);
	backend_DX11.p_context->Unmap(p_vb.get(), 0);
	backend_lock.unlock();
}

// Ported from _vertex_stream_DX11::lock (0x1801063d0)
volatile void* _vertex_stream_DX11::lock(u32 m_pos, u32 /*m_count*/)
{
	D3D11_MAPPED_SUBRESOURCE subres{};
	backend_lock.lock();
	backend_DX11.p_context->Map(p_vb.get(), 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &subres);
	return static_cast<u8*>(subres.pData) + m_pos;
}

// Ported from _vertex_stream_DX11::unlock (0x180106430)
void _vertex_stream_DX11::unlock()
{
	backend_DX11.p_context->Unmap(p_vb.get(), 0);
	backend_lock.unlock();
}

// ============================================================================
// cbackend_DX11 geometry & draw methods
// ============================================================================

namespace
{
	D3D_PRIMITIVE_TOPOLOGY primitive_to_topology(urender::primitive_type pt)
	{
		switch (pt)
		{
		case urender::pt_pointlist: return D3D_PRIMITIVE_TOPOLOGY_POINTLIST;
		case urender::pt_linelist:  return D3D_PRIMITIVE_TOPOLOGY_LINELIST;
		case urender::pt_linestrip: return D3D_PRIMITIVE_TOPOLOGY_LINESTRIP;
		case urender::pt_trilist:   return D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
		default:                    return static_cast<D3D_PRIMITIVE_TOPOLOGY>(pt);
		}
	}

	u32 primitive_vertex_multiplier(urender::primitive_type pt)
	{
		if (pt == urender::pt_linelist)
			return 2u;
		if (pt == urender::pt_linestrip)
			return 1u;
		return 3u;
	}
}

// Ported from cbackend_DX11::set_geometry (0x18010c8a0)
void cbackend_DX11::set_geometry(u32 type, const urender::com_unknown_ptr& vb_in, const urender::com_unknown_ptr& ib_in)
{
	R_ASSERT2(type < layouts.size(), "_type < layouts.size()");

	const auto& layout_entry = layouts[type];
	if (cur_layout != layout_entry.layout.get())
	{
		cur_layout = layout_entry.layout.get();
		p_context->IASetInputLayout(cur_layout);
	}

	ID3D11Buffer* vb_ptr = static_cast<ID3D11Buffer*>(vb_in.get());
	if (vb != vb_ptr || vb_stride != layout_entry.key)
	{
		vb = vb_ptr;
		vb_stride = layout_entry.key;
		const u32 offset = 0;
		p_context->IASetVertexBuffers(0, 1, &vb_ptr, &vb_stride, &offset);
	}

	ID3D11Buffer* ib_ptr = static_cast<ID3D11Buffer*>(ib_in.get());
	if (ib != ib_ptr)
	{
		ib = ib_ptr;
		if (ib_ptr)
			p_context->IASetIndexBuffer(ib_ptr, DXGI_FORMAT_R16_UINT, 0);
	}
}

// Ported from cbackend_DX11::draw_commit (0x18010cae0)
void cbackend_DX11::draw_commit(urender::primitive_type pt)
{
	++_stat_dips;

	if (g_cbuffer_manager.dirtymask)
		g_cbuffer_manager.flush();

	if (dx11_state::dirty & dx11_state::kDirtyEffect)
	{
		D3DX11Effects::IEffectState* st = e_current_pass->State();

		if (dx11_state::cached_BS != st->pBS)
		{
			dx11_state::cached_BS = st->pBS;
			p_context->OMSetBlendState(st->pBS, nullptr, 0xFFFFFFFFu);
		}
		if (dx11_state::cached_DSS != st->pDS || dx11_state::cached_SRef != st->SRef)
		{
			dx11_state::cached_DSS = st->pDS;
			dx11_state::cached_SRef = st->SRef;
			p_context->OMSetDepthStencilState(st->pDS, st->SRef);
		}
		if (dx11_state::cached_RS != st->pRS)
		{
			dx11_state::cached_RS = st->pRS;
			p_context->RSSetState(st->pRS);
		}
		if (dx11_state::cached_PS != st->PS_shader)
		{
			dx11_state::cached_PS = st->PS_shader;
			p_context->PSSetShader(static_cast<ID3D11PixelShader*>(st->PS_shader), nullptr, 0);
		}
		if (dx11_state::cached_VS != st->VS_shader)
		{
			dx11_state::cached_VS = st->VS_shader;
			p_context->VSSetShader(static_cast<ID3D11VertexShader*>(st->VS_shader), nullptr, 0);
		}
		if (dx11_state::cached_GS != st->GS_shader)
		{
			dx11_state::cached_GS = st->GS_shader;
			p_context->GSSetShader(static_cast<ID3D11GeometryShader*>(st->GS_shader), nullptr, 0);
		}
		if (dx11_state::cached_HS != st->HS_shader)
		{
			dx11_state::cached_HS = st->HS_shader;
			p_context->HSSetShader(static_cast<ID3D11HullShader*>(st->HS_shader), nullptr, 0);
		}
		if (dx11_state::cached_DS != st->DS_shader)
		{
			dx11_state::cached_DS = st->DS_shader;
			p_context->DSSetShader(static_cast<ID3D11DomainShader*>(st->DS_shader), nullptr, 0);
		}
		if (dx11_state::cached_CS != st->CS_shader)
		{
			dx11_state::cached_CS = st->CS_shader;
			p_context->CSSetShader(static_cast<ID3D11ComputeShader*>(st->CS_shader), nullptr, 0);
		}
	}

	u32 topology = static_cast<u32>(primitive_to_topology(pt));
	if (dx11_state::cached_HS)
		topology = D3D_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST;

	if (dx11_state::cached_ia != topology)
	{
		dx11_state::cached_ia = topology;
		p_context->IASetPrimitiveTopology(static_cast<D3D_PRIMITIVE_TOPOLOGY>(topology));
	}

	if (dx11_state::dirty & dx11_state::kDirtySRVs)
	{
		if (dx11_state::srv_PS_range)
		{
			p_context->PSSetShaderResources(0, dx11_state::srv_PS_range, dx11_state::srv_PS);
			dx11_state::srv_PS_range = 0;
		}
		if (dx11_state::srv_VS_range)
		{
			p_context->VSSetShaderResources(0, dx11_state::srv_VS_range, dx11_state::srv_VS);
			dx11_state::srv_VS_range = 0;
		}
		if (dx11_state::srv_HS_range)
		{
			p_context->HSSetShaderResources(0, dx11_state::srv_HS_range, dx11_state::srv_HS);
			dx11_state::srv_HS_range = 0;
		}
		if (dx11_state::srv_DS_range)
		{
			p_context->DSSetShaderResources(0, dx11_state::srv_DS_range, dx11_state::srv_DS);
			dx11_state::srv_DS_range = 0;
		}
		if (dx11_state::srv_GS_range)
		{
			p_context->GSSetShaderResources(0, dx11_state::srv_GS_range, dx11_state::srv_GS);
			dx11_state::srv_GS_range = 0;
		}
		if (dx11_state::srv_CS_range)
		{
			p_context->CSSetShaderResources(0, dx11_state::srv_CS_range, dx11_state::srv_CS);
			dx11_state::srv_CS_range = 0;
		}
	}

	dx11_state::dirty = 0;
	overload_rstate();
}

// Ported from cbackend_DX11::draw_instanced (0x18010ce10)
void cbackend_DX11::draw_instanced(
	urender::primitive_type pt,
	u32 base_vtx,
	u32 /*min_vtx*/,
	u32 start_idx,
	int prim_count,
	u32 instance_count,
	u32 instance_byte_offset,
	u32 instance_stride,
	int /*flag*/)
{
	draw_commit(pt);

	ID3D11Buffer* inst_vb = static_cast<ID3D11Buffer*>(_svertex->buffer().get());
	p_context->IASetVertexBuffers(1, 1, &inst_vb, &instance_stride, &instance_byte_offset);

	const u32 mult = primitive_vertex_multiplier(pt);
	p_context->DrawIndexedInstanced(static_cast<u32>(prim_count) * mult, instance_count, start_idx, static_cast<INT>(base_vtx), 0);
}

// Ported from cbackend_DX11::draw_indexed (0x18010ced0)
void cbackend_DX11::draw_indexed(urender::primitive_type pt, u32 base_vtx, u32 /*num_vtx*/, u32 start_idx, u32 prim_count)
{
	draw_commit(pt);
	const u32 mult = primitive_vertex_multiplier(pt);
	R_ASSERT2(e_current_shader, "e_current_shader");

	if (!g_trace && rimpl.o_front.hwapi_platform == 2 && rimpl.o_front.tess_ss && !rimpl.stereo &&
		cur_layout == layouts[3].layout.get() && !_phase && e_current_shader->shortcut_normal != -1)
	{
		_draw_indexed_tess(prim_count * mult, start_idx, static_cast<int>(base_vtx));
	}
	else
	{
		p_context->DrawIndexed(prim_count * mult, start_idx, static_cast<INT>(base_vtx));
	}
}

// Ported from cbackend_DX11::draw_nonindexed (0x18010d100)
void cbackend_DX11::draw_nonindexed(urender::primitive_type pt, u32 start_vtx, u32 prim_count)
{
	draw_commit(pt);

	u32 mult = 3u;
	if (pt == urender::pt_pointlist || pt == urender::pt_linestrip)
		mult = 1u;
	else if (pt == urender::pt_linelist)
		mult = 2u;

	p_context->Draw(prim_count * mult, start_vtx);
}

// Ported from cbackend_DX11::overload_rstate (0x180119050)
void cbackend_DX11::overload_rstate()
{
	if (_so_disable_stn)
	{
		ID3D11DepthStencilState* cur_ds = nullptr;
		u32 stencil_ref = 1;
		p_context->OMGetDepthStencilState(&cur_ds, &stencil_ref);
		R_ASSERT2(get_ref_count11(cur_ds) > 1, "get_ref_count11(cur_ds) > 1");

		D3D11_DEPTH_STENCIL_DESC ds_desc{};
		cur_ds->GetDesc(&ds_desc);
		cur_ds->Release();

		ds_desc.StencilEnable = FALSE;
		ID3D11DepthStencilState* new_ds = nullptr;
		R_CHK(p_device->CreateDepthStencilState(&ds_desc, &new_ds));
		if (get_ref_count11(new_ds) > 1)
			new_ds->Release();
		p_context->OMSetDepthStencilState(new_ds, stencil_ref);
	}
	else if (_so_wireframe)
	{
		ID3D11RasterizerState* cur_rs = nullptr;
		p_context->RSGetState(&cur_rs);
		R_ASSERT2(get_ref_count11(cur_rs) > 1, "get_ref_count11(cur_rs) > 1");

		D3D11_RASTERIZER_DESC rs_desc{};
		cur_rs->GetDesc(&rs_desc);
		cur_rs->Release();

		rs_desc.FillMode = D3D11_FILL_WIREFRAME;
		ID3D11RasterizerState* new_rs = nullptr;
		R_CHK(p_device->CreateRasterizerState(&rs_desc, &new_rs));
		if (get_ref_count11(new_rs) > 1)
			new_rs->Release();
		p_context->RSSetState(new_rs);
	}
}

// Ported from cbackend_DX11::_draw_indexed_tess (0x180118680)
void cbackend_DX11::_draw_indexed_tess(u32 index_count, u32 start_index, int base_vertex)
{
	if (_curr_hm && _curr_disp_value > 0.01f)
	{
		// Original binary invokes NVSDK_TESSLIB_SetTessellationFactorMultiplier,
		// NVSDK_TESSLIB_SetDisplacementScale, and NVSDK_TESSLIB_DrawIndexed here.
		// Fallback to direct DrawIndexed until NVSDK TessLib is linked.
		float delta = 0.1f - _curr_disp_value;
		if (delta <= 0.0f)
			delta = 0.0f;
		(void)(30.0f - (delta * 200.0f));
	}
	p_context->DrawIndexed(index_count, start_index, base_vertex);
}
