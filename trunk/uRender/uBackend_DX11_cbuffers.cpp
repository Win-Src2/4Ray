#include "stdafx.h"
#include "uBackend_DX11.h"
#include "rimpl.h"
#include "r_console.h"
#include <cfloat>
#include <cstring>

cbuffer_manager g_cbuffer_manager;

namespace
{
	inline void store_matrix_transposed(
		cbuffer_manager& cb,
		u32 handle,
		const Fmatrix& mat,
		bool clamp_to_3_rows,
		bool force_4_rows)
	{
		__m128 row0 = _mm_loadu_ps(&mat.i.x);
		__m128 row1 = _mm_loadu_ps(&mat.j.x);
		__m128 row2 = _mm_loadu_ps(&mat.k.x);
		__m128 row3 = _mm_loadu_ps(&mat.c.x);
		_MM_TRANSPOSE4_PS(row0, row1, row2, row3);

		const u32 slot = handle & 0xFFFFu;
		cb.dirtymask |= 1u << ((handle >> 16) & 0xFFu);
		_mm_storeu_ps(&cb.storage[slot].x, row0);
		_mm_storeu_ps(&cb.storage[slot + 1].x, row1);
		_mm_storeu_ps(&cb.storage[slot + 2].x, row2);

		if (force_4_rows)
		{
			_mm_storeu_ps(&cb.storage[slot + 3].x, row3);
		}
		else if (!clamp_to_3_rows && cb.sizes[slot] > 3)
		{
			_mm_storeu_ps(&cb.storage[slot + 3].x, row3);
		}
	}

	inline void mtx_mul(Fmatrix& dst, const Fmatrix& a, const Fmatrix& b)
	{
		const __m128 ai = _mm_loadu_ps(&a.i.x);
		const __m128 aj = _mm_loadu_ps(&a.j.x);
		const __m128 ak = _mm_loadu_ps(&a.k.x);
		const __m128 ac = _mm_loadu_ps(&a.c.x);
		const __m128 bi = _mm_loadu_ps(&b.i.x);
		const __m128 bj = _mm_loadu_ps(&b.j.x);
		const __m128 bk = _mm_loadu_ps(&b.k.x);
		const __m128 bc = _mm_loadu_ps(&b.c.x);

		auto mul_row = [&](__m128 r) -> __m128
		{
			return _mm_add_ps(
				_mm_add_ps(
					_mm_add_ps(
						_mm_mul_ps(_mm_shuffle_ps(r, r, _MM_SHUFFLE(0, 0, 0, 0)), bi),
						_mm_mul_ps(_mm_shuffle_ps(r, r, _MM_SHUFFLE(1, 1, 1, 1)), bj)),
					_mm_mul_ps(_mm_shuffle_ps(r, r, _MM_SHUFFLE(2, 2, 2, 2)), bk)),
				_mm_mul_ps(_mm_shuffle_ps(r, r, _MM_SHUFFLE(3, 3, 3, 3)), bc));
		};

		_mm_storeu_ps(&dst.i.x, mul_row(ai));
		_mm_storeu_ps(&dst.j.x, mul_row(aj));
		_mm_storeu_ps(&dst.k.x, mul_row(ak));
		_mm_storeu_ps(&dst.c.x, mul_row(ac));
	}

	inline D3D11_SAMPLER_DESC make_default_sampler(
		D3D11_FILTER filter,
		D3D11_TEXTURE_ADDRESS_MODE address_mode,
		UINT max_aniso,
		D3D11_COMPARISON_FUNC comp_func)
	{
		D3D11_SAMPLER_DESC desc{};
		desc.Filter = filter;
		desc.AddressU = address_mode;
		desc.AddressV = address_mode;
		desc.AddressW = address_mode;
		desc.MipLODBias = 0.0f;
		desc.MaxAnisotropy = max_aniso;
		desc.ComparisonFunc = comp_func;
		desc.BorderColor[0] = 1.0f;
		desc.BorderColor[1] = 1.0f;
		desc.BorderColor[2] = 1.0f;
		desc.BorderColor[3] = 1.0f;
		desc.MinLOD = -D3D11_FLOAT32_MAX;
		desc.MaxLOD = D3D11_FLOAT32_MAX;
		return desc;
	}
}

// ============================================================================
// cbuffer_manager (ported from uBackend_DX11_cbuffers.cpp)
// ============================================================================

// Ported from cbuffer_manager::cbuffer_manager (0x18011df80)
cbuffer_manager::cbuffer_manager()
{
	std::memset(storage, 0, sizeof(storage));
	std::memset(shadow, 0, sizeof(shadow));
	std::memset(upperbound, 0, sizeof(upperbound));
	std::memset(sizes, 0, sizeof(sizes));
}

// Ported from cbuffer_manager::~cbuffer_manager (0x18011ef80)
cbuffer_manager::~cbuffer_manager() = default;

// Ported from cbuffer_manager::construct_cbuffer_begin (0x180106aa0)
void cbuffer_manager::construct_cbuffer_begin(const char* name)
{
	VERIFY(mapping_cbs.size() < kMaxBuffers);
	mapping_cbs.push_back(pair<const char*, u32>(name, construct_gvarid));
}

// Ported from cbuffer_manager::construct_cbuffer_end (0x180106ba0)
void cbuffer_manager::construct_cbuffer_end()
{
	const u32 base_offset = mapping_cbs.back().second;
	const u32 cb_index = static_cast<u32>(mapping_cbs.size() - 1);
	shadow[cb_index].first = &storage[base_offset];
	shadow[cb_index].second = construct_gvarid - base_offset;
}

// Ported from cbuffer_manager::construct_cbuffer_var (0x180106c10)
void cbuffer_manager::construct_cbuffer_var(const char* name, u32 size)
{
	VERIFY(size > 0 && size < 256);
	VERIFY(construct_gvarid + size <= kMaxStorageVecs);

	sizes[construct_gvarid] = static_cast<u8>(size);
	const u32 cb_index = static_cast<u32>(mapping_cbs.size() - 1);
	const u32 handle = (cb_index << 16) | construct_gvarid;
	mapping_var.push_back(pair<const char*, u32>(name, handle));
	construct_gvarid += size;
}

// Ported from cbuffer_manager::construct (0x180106d50)
void cbuffer_manager::construct()
{
	construct_gvarid = 0;
	mapping_cbs.clear();
	mapping_var.clear();
	std::memset(upperbound, 0, sizeof(upperbound));

	// CB 0: cb_main_matrices0 (13 vectors)
	construct_cbuffer_begin("cb_main_matrices0");
	construct_cbuffer_var("m_W", 3);
	construct_cbuffer_var("m_iW", 3);
	construct_cbuffer_var("m_WV", 3);
	construct_cbuffer_var("m_WVP", 4);
	construct_cbuffer_end();

	// CB 1: cb_main_matrices1 (22 vectors)
	construct_cbuffer_begin("cb_main_matrices1");
	construct_cbuffer_var("m_V", 3);
	construct_cbuffer_var("m_iV", 3);
	construct_cbuffer_var("m_P", 4);
	construct_cbuffer_var("m_iP", 4);
	construct_cbuffer_var("m_VP", 4);
	construct_cbuffer_var("m_iVP", 4);
	construct_cbuffer_end();

	// CB 2: cb_screen (12 vectors)
	construct_cbuffer_begin("cb_screen");
	construct_cbuffer_var("rtdim", 1);
	construct_cbuffer_var("depth_xform", 1);
	construct_cbuffer_var("envmap_color", 1);
	construct_cbuffer_var("sph_r", 3);
	construct_cbuffer_var("sph_g", 3);
	construct_cbuffer_var("sph_b", 3);
	construct_cbuffer_end();

	// CB 3: cb_misc_0 (17 vectors)
	construct_cbuffer_begin("cb_misc_0");
	construct_cbuffer_var("fog_color", 1);
	construct_cbuffer_var("fog_height", 1);
	construct_cbuffer_var("sky_color", 1);
	construct_cbuffer_var("clouds_dir", 1);
	construct_cbuffer_var("ambient", 1);
	construct_cbuffer_var("pp_dof", 1);
	construct_cbuffer_var("pp_gasmask", 1);
	construct_cbuffer_var("pp_gasmask_c", 1);
	construct_cbuffer_var("g_color", 1);
	construct_cbuffer_var("m_screen", 4);
	construct_cbuffer_var("ddof_params", 1);
	construct_cbuffer_var("gi_bbox", 3);
	construct_cbuffer_end();

	// CB 4: cb_misc_1 (8 vectors)
	construct_cbuffer_begin("cb_misc_1");
	construct_cbuffer_var("eye_position", 1);
	construct_cbuffer_var("timers", 1);
	construct_cbuffer_var("clipplanes", 6);
	construct_cbuffer_end();

	// CB 5: cb_surface (4 vectors)
	construct_cbuffer_begin("cb_surface");
	construct_cbuffer_var("fade_params", 1);
	construct_cbuffer_var("surf_params", 1);
	construct_cbuffer_var("surf_color", 1);
	construct_cbuffer_var("surf_scale", 1);
	construct_cbuffer_end();

	// CB 6: cb_sun (19 vectors)
	construct_cbuffer_begin("cb_sun");
	construct_cbuffer_var("sun_direction", 1);
	construct_cbuffer_var("sun_position", 1);
	construct_cbuffer_var("sun_color", 1);
	construct_cbuffer_var("sun_shadow_near", 4);
	construct_cbuffer_var("sun_shadow_mid", 4);
	construct_cbuffer_var("sun_shadow_far", 4);
	construct_cbuffer_var("lshafts_color", 4);
	construct_cbuffer_end();

	// CB 7: cb_mblur (9 vectors)
	construct_cbuffer_begin("cb_mblur");
	construct_cbuffer_var("mblur_current", 4);
	construct_cbuffer_var("mblur_previous", 4);
	construct_cbuffer_var("mblur_blur", 1);
	construct_cbuffer_end();

	// CB 8: cb_bones (241 vectors)
	construct_cbuffer_begin("cb_bones");
	construct_cbuffer_var("sbones_istep", 1);
	construct_cbuffer_var("sbones_array", 240);
	construct_cbuffer_end();

	// CB 9: cb_water (9 vectors)
	construct_cbuffer_begin("cb_water");
	construct_cbuffer_var("water_color", 1);
	construct_cbuffer_var("water_blend", 1);
	construct_cbuffer_var("water_transition", 1);
	construct_cbuffer_var("water_move", 1);
	construct_cbuffer_var("water_filter", 1);
	construct_cbuffer_var("water_ssrefl", 4);
	construct_cbuffer_end();

	// CB 10: cb_particles (7 vectors)
	construct_cbuffer_begin("cb_particles");
	construct_cbuffer_var("particles_T", 1);
	construct_cbuffer_var("particles_R", 1);
	construct_cbuffer_var("particles_U", 1);
	construct_cbuffer_var("particles_params", 1);
	construct_cbuffer_var("particles_flags", 1);
	construct_cbuffer_var("particles_vel_scale", 1);
	construct_cbuffer_var("particles_angle", 1);
	construct_cbuffer_end();

	// CB 11: cb_instance (2 vectors)
	construct_cbuffer_begin("cb_instance");
	construct_cbuffer_var("entity_instance", 1);
	construct_cbuffer_var("sbody_params", 1);
	construct_cbuffer_end();

	// CB 12: cb_light (16 vectors)
	construct_cbuffer_begin("cb_light");
	construct_cbuffer_var("Ldynamic_pos", 1);
	construct_cbuffer_var("Ldynamic_color", 1);
	construct_cbuffer_var("Ldynamic_params", 1);
	construct_cbuffer_var("m_shadow", 4);
	construct_cbuffer_var("m_lmap", 1);
	construct_cbuffer_var("light_xform_inv", 4);
	construct_cbuffer_var("eye_pos_lxfi", 1);
	construct_cbuffer_var("Ldynamic_triC", 3);
	construct_cbuffer_end();

	// CB 13: cb_bones_prev (243 vectors)
	construct_cbuffer_begin("cb_bones_prev");
	construct_cbuffer_var("prev_xform", 3);
	construct_cbuffer_var("sbones_array_prev", 240);
	construct_cbuffer_end();

	const u32 cb_count = static_cast<u32>(mapping_cbs.size());
	D3D11_BUFFER_DESC buf_desc{};
	buf_desc.Usage = D3D11_USAGE_DYNAMIC;
	buf_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buf_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	for (u32 i = 0; i < cb_count; ++i)
	{
		rlog("* render: creating CB '%s', %d bytes", mapping_cbs[i].first, shadow[i].second);
		buf_desc.ByteWidth = 16u * shadow[i].second;
		ID3D11Buffer* raw_buf = nullptr;
		const HRESULT create_hr = backend_DX11.p_device->CreateBuffer(&buf_desc, nullptr, &raw_buf);
		R_CHK(create_hr);
		cbs[i].attach(raw_buf);
	}

	ID3D11Buffer* cb_ptrs[kMaxBuffers]{};
	for (u32 i = 0; i < cb_count; ++i)
		cb_ptrs[i] = cbs[i].get();

	ID3D11DeviceContext* ctx = backend_DX11.p_context.get();
	ctx->PSSetConstantBuffers(0, cb_count, cb_ptrs);
	ctx->VSSetConstantBuffers(0, cb_count, cb_ptrs);
	ctx->GSSetConstantBuffers(0, cb_count, cb_ptrs);
	ctx->HSSetConstantBuffers(0, cb_count, cb_ptrs);
	ctx->DSSetConstantBuffers(0, cb_count, cb_ptrs);
	ctx->CSSetConstantBuffers(0, cb_count, cb_ptrs);

	const auto& mappings = backend_DX11._scenecvars->strings_mapping;
	for (u32 i = 0; i < mappings.size(); ++i)
	{
		const u32 handle = get_handle(mappings[i].first);
		remapping[mappings[i].second] = handle;
	}

	// Build 8 standard sampler states (a4 variants)
	const D3D11_SAMPLER_DESC sampler_descs[8] =
	{
		make_default_sampler(D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT, D3D11_TEXTURE_ADDRESS_CLAMP, 1, D3D11_COMPARISON_LESS),
		make_default_sampler(D3D11_FILTER_ANISOTROPIC, D3D11_TEXTURE_ADDRESS_WRAP, 4, D3D11_COMPARISON_NEVER),
		make_default_sampler(D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_WRAP, 1, D3D11_COMPARISON_NEVER),
		make_default_sampler(D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT, D3D11_TEXTURE_ADDRESS_WRAP, 1, D3D11_COMPARISON_NEVER),
		make_default_sampler(D3D11_FILTER_MIN_MAG_MIP_POINT, D3D11_TEXTURE_ADDRESS_WRAP, 1, D3D11_COMPARISON_NEVER),
		make_default_sampler(D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_CLAMP, 1, D3D11_COMPARISON_NEVER),
		make_default_sampler(D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT, D3D11_TEXTURE_ADDRESS_CLAMP, 1, D3D11_COMPARISON_NEVER),
		make_default_sampler(D3D11_FILTER_MIN_MAG_MIP_POINT, D3D11_TEXTURE_ADDRESS_CLAMP, 1, D3D11_COMPARISON_NEVER),
	};

	for (u32 i = 0; i < 8; ++i)
	{
		ID3D11SamplerState* raw_sampler = nullptr;
		const HRESULT sampler_hr = backend_DX11.p_device->CreateSamplerState(&sampler_descs[i], &raw_sampler);
		R_CHK(sampler_hr);
		samplers_a4[i].attach(raw_sampler);
		samplers_a16[i] = samplers_a4[i];
	}

	// Override samplers_a16[1] with 16x anisotropic filtering
	const D3D11_SAMPLER_DESC aniso16_desc =
		make_default_sampler(D3D11_FILTER_ANISOTROPIC, D3D11_TEXTURE_ADDRESS_WRAP, 16, D3D11_COMPARISON_NEVER);
	ID3D11SamplerState* raw_aniso16 = nullptr;
	const HRESULT hr_a16 = backend_DX11.p_device->CreateSamplerState(&aniso16_desc, &raw_aniso16);
	R_CHK(hr_a16);
	samplers_a16[1].attach(raw_aniso16);

	std::memset(upperbound, 0, sizeof(upperbound));
}

// Ported from cbuffer_manager::bind (0x180108350)
void cbuffer_manager::bind(ID3DX11Effect* effect)
{
	static threading::mutex cbuffers_lock("cbuffer_manager");
	cbuffers_lock.lock();

	const u32 cb_count = static_cast<u32>(mapping_cbs.size());
	for (u32 i = 0; i < cb_count; ++i)
	{
		ID3DX11EffectConstantBuffer* fx_cb = effect->GetConstantBufferByName(mapping_cbs[i].first);
		if (fx_cb && fx_cb->IsValid())
		{
			const HRESULT bind_hr = fx_cb->SetConstantBuffer(cbs[i].get());
			R_CHK(bind_hr);
		}
	}

	cbuffers_lock.unlock();
}

// Ported from cbuffer_manager::get_handle(const char*) (0x180108580)
u32 cbuffer_manager::get_handle(const char* name)
{
	const u32 count = static_cast<u32>(mapping_var.size());
	for (u32 i = 0; i < count; ++i)
	{
		if (std::strcmp(name, mapping_var[i].first) == 0)
			return mapping_var[i].second;
	}
	debug::fatal("unknown shader constant %s", name);
	return 0;
}

// Ported from cbuffer_manager::get_handle(u8) (0x180108810)
const u32& cbuffer_manager::get_handle(u8 cvar_id)
{
	VERIFY(cvar_id < remapping.size());
	return remapping[cvar_id];
}

// Ported from cbuffer_manager::commit_data (0x180108960)
void cbuffer_manager::commit_data()
{
	VERIFY(dirtymask != 0);

	ID3D11DeviceContext* ctx = backend_DX11.p_context.get();
	D3D11_MAPPED_SUBRESOURCE mapped{};

	for (u32 i = 0; i < kMaxBuffers; ++i)
	{
		if ((dirtymask & (1u << i)) == 0)
			continue;

		const _vector* src = static_cast<const _vector*>(shadow[i].first);
		u32 vec_count = shadow[i].second;
		if (upperbound[i] != nullptr)
		{
			const ptrdiff_t diff = static_cast<const u8*>(upperbound[i]) - reinterpret_cast<const u8*>(src);
			vec_count = static_cast<u32>(diff >> 4);
		}
		upperbound[i] = nullptr;

		ctx->Map(cbs[i].get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if (mapped.pData && vec_count > 0)
			std::memcpy(mapped.pData, src, static_cast<size_t>(vec_count) * sizeof(_vector));
		ctx->Unmap(cbs[i].get(), 0);
	}

	if (!backend_DX11.on_predicate)
		dirtymask = 0;
}

// Ported from cbuffer_manager::commit (0x1801228a0)
void cbuffer_manager::commit()
{
	if (dirtymask)
		commit_data();
}

// Ported from cbuffer_manager::access(u32) (0x180121de0)
u32 cbuffer_manager::access(u32 cvar_id)
{
	dirtymask |= 1u << ((cvar_id >> 16) & 0xFFu);
	return cvar_id & 0xFFFFu;
}

// Ported from cbuffer_manager::access(u32, u32&) (0x180121e00)
u32 cbuffer_manager::access(u32 cvar_id, u32& max_size)
{
	max_size = cvar_id >> 16;
	dirtymask |= 1u << ((cvar_id >> 16) & 0xFFu);
	return cvar_id & 0xFFFFu;
}

// Ported from cbuffer_manager::set_vec1 (0x180125310)
void cbuffer_manager::set_vec1(u32 id, const _vector& v)
{
	dirtymask |= 1u << ((id >> 16) & 0xFFu);
	storage[id & 0xFFFFu] = v;
}

// Ported from cbuffer_manager::set_vec3 (0x180125340)
void cbuffer_manager::set_vec3(u32 id, const _vector* __restrict m)
{
	const u32 slot = id & 0xFFFFu;
	dirtymask |= 1u << ((id >> 16) & 0xFFu);
	storage[slot] = m[0];
	storage[slot + 1] = m[1];
	storage[slot + 2] = m[2];
}

// Ported from cbuffer_manager::set_vec4 (0x1801253a0)
void cbuffer_manager::set_vec4(u32 id, const _vector* __restrict m)
{
	const u32 slot = id & 0xFFFFu;
	dirtymask |= 1u << ((id >> 16) & 0xFFu);
	storage[slot] = m[0];
	storage[slot + 1] = m[1];
	storage[slot + 2] = m[2];
	storage[slot + 3] = m[3];
}

// Ported from cbuffer_manager::set_vecA (0x180125410)
void cbuffer_manager::set_vecA(u32 id, const _vector* __restrict arr, u32 count)
{
	const u32 cb_index = id >> 16;
	const u32 start_slot = id & 0xFFFFu;
	dirtymask |= 1u << (cb_index & 0xFFu);

	const _vector* end_ptr = &storage[start_slot + count];
	if (end_ptr > static_cast<const _vector*>(upperbound[cb_index]))
		upperbound[cb_index] = end_ptr;

	for (u32 i = 0; i < count; ++i)
		storage[start_slot + i] = arr[i];
}

// Ported from cbuffer_manager::set_vecN (0x180125480)
void cbuffer_manager::set_vecN(u32 id, const _vector* __restrict m)
{
	const u32 slot = id & 0xFFFFu;
	dirtymask |= 1u << ((id >> 16) & 0xFFu);
	storage[slot] = m[0];
	storage[slot + 1] = m[1];
	storage[slot + 2] = m[2];
	if (sizes[slot] > 3)
		storage[slot + 3] = m[3];
}

// ============================================================================
// cvar_sceneglobals (ported from uBackend_DX11_cbuffers.cpp)
// ============================================================================

// Ported from cvar_sceneglobals::cvar_sceneglobals (0x1800f9440)
cvar_sceneglobals::cvar_sceneglobals()
{
	_prev_xform_value.identity();

	static const u32 quad_indices[4] = { 0, 1, 2, 3 };
	_particles_quad = backend_DX11.create_immutable_vb(sizeof(quad_indices), quad_indices, 0);

	static const char* const s_cvar_names[60] =
	{
		"fade_params",
		"fog_color",
		"fog_height",
		"envmap_color",
		"sph_r",
		"sph_g",
		"sph_b",
		"sky_color",
		"clouds_dir",
		"ambient",
		"timers",
		"eye_position",
		"depth_xform",
		"m_screen",
		"rtdim",
		"entity_instance",
		"sbones_array",
		"sbones_istep",
		"clipplanes",
		"pp_dof",
		"g_color",
		"pp_gasmask",
		"pp_gasmask_c",
		"mblur_current",
		"mblur_previous",
		"mblur_blur",
		"sun_position",
		"sun_direction",
		"sun_color",
		"sun_shadow_near",
		"sun_shadow_mid",
		"sun_shadow_far",
		"gi_bbox",
		"Ldynamic_pos",
		"Ldynamic_color",
		"Ldynamic_params",
		"Ldynamic_triC",
		"m_shadow",
		"m_lmap",
		"light_xform_inv",
		"eye_pos_lxfi",
		"water_color",
		"water_blend",
		"water_transition",
		"water_move",
		"water_filter",
		"water_ssrefl",
		"sbones_array_prev",
		"prev_xform",
		"ddof_params",
		"lshafts_color",
		"surf_scale",
		"sbody_params",
		"particles_T",
		"particles_R",
		"particles_U",
		"particles_params",
		"particles_flags",
		"particles_vel_scale",
		"particles_angle",
	};

	for (u8 i = 0; i < 60; ++i)
		strings_mapping.push_back(pair<const char*, u8>(s_cvar_names[i], i));
}

// Ported from cvar_sceneglobals::~cvar_sceneglobals (0x18011f070)
cvar_sceneglobals::~cvar_sceneglobals() = default;

u8 cvar_sceneglobals::lookup(const char* name) const
{
	for (u32 i = 0; i < strings_mapping.size(); ++i)
	{
		if (std::strcmp(strings_mapping[i].first, name) == 0)
			return strings_mapping[i].second;
	}
	return 0xFF;
}

// Phase-3 bridge: original (0x1800fc620) reads rimpl.camera, light_server::sun, and textures::server.
void cvar_sceneglobals::update()
{
	// Populated in Phase 3 once rimpl.camera, textures::server, and light_server are ported.
}

// Phase-3 bridge: original (0x1800fd510) updates spherical-harmonic / envmap ambient cvars.
void cvar_sceneglobals::ambient_normal(float)
{
	// Populated in Phase 3 once textures::server envmap/SH data is ported.
}

// Phase-3 bridge: original (0x1800fd6a0) resets envmap/SH ambient cvars for env-lit passes.
void cvar_sceneglobals::ambient_envlit()
{
	// Populated in Phase 3 once textures::server envmap/SH data is ported.
}

// ============================================================================
// cbackend_DX11 transforms & cvar setters
// ============================================================================

// Ported from cbackend_DX11::set_w(const Fmatrix43&) (0x1801099e0)
void cbackend_DX11::set_w(const Fmatrix43& m)
{
	cbackend_base::set_w(m);
	ic_c3(c_w, m_w);
	ic_c3(c_iw, m_iw);
	ic_c3(c_wv, m_wv);
	ic_c4(c_wvp, m_wvp);
}

// Ported from cbackend_DX11::set_w(const Fmatrix&) (0x18010a1f0)
void cbackend_DX11::set_w(const Fmatrix& m)
{
	cbackend_base::set_w(m);
	ic_c3(c_w, m_w);
	ic_c3(c_iw, m_iw);
	ic_c3(c_wv, m_wv);
	ic_c4(c_wvp, m_wvp);
}

// Ported from cbackend_DX11::set_v (0x18010a9d0)
void cbackend_DX11::set_v(const Fmatrix& m)
{
	cbackend_base::set_v(m);
	mtx_mul(m_ivp, m_ip, m_iv);

	ic_c(c_v, m_v);
	ic_c(c_iv, m_iv);
	ic_c(c_vp, m_vp);
	ic_c(c_wv, m_wv);
	ic_c(c_wvp, m_wvp);
	ic_c(c_ivp, m_ivp);
}

// Ported from cbackend_DX11::set_p (0x18010af50)
void cbackend_DX11::set_p(const Fmatrix& m)
{
	cbackend_base::set_p(m);
	mtx_mul(m_ivp, m_ip, m_iv);

	ic_c(c_p, m_p);
	ic_c(c_ip, m_ip);
	ic_c(c_vp, m_vp);
	ic_c(c_wvp, m_wvp);
	ic_c(c_ivp, m_ivp);
}

// Ported from cbackend_DX11::cvar_set_matrix (0x18010b420)
void cbackend_DX11::cvar_set_matrix(u8 id, const Fmatrix& m)
{
	const u32 handle = g_cbuffer_manager.get_handle(id);
	store_matrix_transposed(g_cbuffer_manager, handle, m, false, false);
}

// Ported from cbackend_DX11::cvar_set_vector (0x18010b4f0)
void cbackend_DX11::cvar_set_vector(u8 id, const _vec4<float>& v)
{
	const u32 handle = g_cbuffer_manager.get_handle(id);
	g_cbuffer_manager.dirtymask |= 1u << ((handle >> 16) & 0xFFu);
	std::memcpy(&g_cbuffer_manager.storage[handle & 0xFFFFu], &v, sizeof(_vector));
}

// Ported from cbackend_DX11::cvar_set_array (0x18010b550)
void cbackend_DX11::cvar_set_array(u8 id, const _vector* arr, u32 count)
{
	const u32 handle = g_cbuffer_manager.get_handle(id);
	g_cbuffer_manager.set_vecA(handle, arr, count);
}

// Ported from cbackend_DX11::cvar_set_int (0x18010b600)
void cbackend_DX11::cvar_set_int(u8 id, int v)
{
	const u32 handle = g_cbuffer_manager.get_handle(id);
	ic_c(handle, v);
}

// Ported from cbackend_DX11::ic_c3 (0x1801234b0)
void cbackend_DX11::ic_c3(u32 id, const Fmatrix& m)
{
	store_matrix_transposed(g_cbuffer_manager, id, m, true, false);
}

// Ported from cbackend_DX11::ic_c4 (0x180123540)
void cbackend_DX11::ic_c4(u32 id, const Fmatrix& m)
{
	store_matrix_transposed(g_cbuffer_manager, id, m, false, true);
}

// Ported from cbackend_DX11::ic_c(u32, const Fmatrix&) (0x1801235e0)
void cbackend_DX11::ic_c(u32 id, const Fmatrix& m)
{
	store_matrix_transposed(g_cbuffer_manager, id, m, false, false);
}

// Ported from cbackend_DX11::ic_c(u32, const _vector&) (0x180123690)
void cbackend_DX11::ic_c(u32 id, const _vector& v)
{
	g_cbuffer_manager.set_vec1(id, v);
}

// Ported from cbackend_DX11::ic_c(u32, int) (0x1801236c0)
void cbackend_DX11::ic_c(u32 id, int v)
{
	g_cbuffer_manager.dirtymask |= 1u << ((id >> 16) & 0xFFu);
	_mm_storeu_ps(&g_cbuffer_manager.storage[id & 0xFFFFu].x, _mm_castsi128_ps(_mm_set1_epi32(v)));
}
