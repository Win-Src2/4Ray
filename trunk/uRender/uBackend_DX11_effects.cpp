#include "stdafx.h"
#include "uBackend_DX11.h"
#include "uBackend_DX11_state.h"
#include "r_console.h"
#include "rimpl.h"
#include <d3dcompiler.h>
#include <cmath>
#include <cstring>

namespace
{
	// {9CA1C196-4D1C-4286-AEA8-0F1D7E2982B9} (original engine spelling "stecnil")
	const GUID GUID_stecnil_ref =
		{ 0x9CA1C196, 0x4D1C, 0x4286, { 0xAE, 0xA8, 0x0F, 0x1D, 0x7E, 0x29, 0x82, 0xB9 } };

	// DXSDK June 2010 / d3dcompiler_43 IID_ID3D11ShaderReflection used by original urender_m.dll
	const GUID kIID_ID3D11ShaderReflection_43 =
		{ 0x0A233719, 0x3960, 0x4578, { 0x9D, 0x7C, 0x20, 0x3B, 0x8B, 0x1D, 0x9C, 0xC1 } };
	// Win8+ SDK / d3dcompiler_47 fallback
	const GUID kIID_ID3D11ShaderReflection_47 =
		{ 0x8D536CA1, 0x0CCA, 0x4956, { 0xA8, 0x37, 0x78, 0x69, 0x63, 0x75, 0x55, 0x84 } };

	threading::mutex s_refl_lock("effect_reflection11"); // orig: refl_lock

	str_shared wire_0("normal");   // orig: wire_0 (0x18026bb70)
	str_shared wire_1("simple");   // orig: wire_1 (0x18026bba0)
	str_shared wire_2("ids_tech"); // orig: wire_2 (0x18026bbd0)

	// Ported from t_make_handle (uBackend_DX11.h line 67 in original)
	inline u32 t_make_handle(u32 stage, u32 slot)
	{
		R_ASSERT2(stage < 6 && slot < 15, "stage<6 && slot<15");
		return (slot + 1u) << (4u * stage);
	}

	inline void bind_srv_handle(u32 packed_handle, ID3D11ShaderResourceView* srv)
	{
		R_ASSERT(packed_handle != 0);

		const u32 ps_slot = packed_handle & 0xFu;
		if (ps_slot != 0)
		{
			dx11_state::srv_PS[ps_slot - 1u] = srv;
			if (ps_slot > dx11_state::srv_PS_range)
				dx11_state::srv_PS_range = ps_slot;
		}

		u32 shift_handle = packed_handle >> 4u;
		if (shift_handle == 0)
			return;
		const u32 vs_slot = shift_handle & 0xFu;
		if (vs_slot != 0)
		{
			dx11_state::srv_VS[vs_slot - 1u] = srv;
			if (vs_slot > dx11_state::srv_VS_range)
				dx11_state::srv_VS_range = vs_slot;
		}

		shift_handle >>= 4u;
		if (shift_handle == 0)
			return;
		const u32 hs_slot = shift_handle & 0xFu;
		if (hs_slot != 0)
		{
			dx11_state::srv_HS[hs_slot - 1u] = srv;
			if (hs_slot > dx11_state::srv_HS_range)
				dx11_state::srv_HS_range = hs_slot;
		}

		shift_handle >>= 4u;
		if (shift_handle == 0)
			return;
		const u32 ds_slot = shift_handle & 0xFu;
		if (ds_slot != 0)
		{
			dx11_state::srv_DS[ds_slot - 1u] = srv;
			if (ds_slot > dx11_state::srv_DS_range)
				dx11_state::srv_DS_range = ds_slot;
		}

		shift_handle >>= 4u;
		if (shift_handle == 0)
			return;
		const u32 gs_slot = shift_handle & 0xFu;
		if (gs_slot != 0)
		{
			dx11_state::srv_GS[gs_slot - 1u] = srv;
			if (gs_slot > dx11_state::srv_GS_range)
				dx11_state::srv_GS_range = gs_slot;
		}

		shift_handle >>= 4u;
		if (shift_handle == 0)
			return;
		const u32 cs_slot = shift_handle & 0xFu;
		if (cs_slot != 0)
		{
			dx11_state::srv_CS[cs_slot - 1u] = srv;
			if (cs_slot > dx11_state::srv_CS_range)
				dx11_state::srv_CS_range = cs_slot;
		}
	}

	// Ported from a_get_bool (0x18011a650)
	bool a_get_bool(
		gtl::intrusive_ptr_com<ID3DX11Effect> fx,
		u32 tech_idx,
		const char* name,
		bool default_val)
	{
		BOOL value = default_val ? TRUE : FALSE;
		ID3DX11EffectTechnique* tech = fx->GetTechniqueByIndex(tech_idx);
		if (tech)
		{
			ID3DX11EffectVariable* ann = tech->GetAnnotationByName(name);
			if (ann)
			{
				ID3DX11EffectScalarVariable* scalar = ann->AsScalar();
				if (scalar)
					scalar->GetBool(&value);
			}
		}
		return value != FALSE;
	}

	inline void transform_plane_44(_vector& dst, const _vector& src, const Fmatrix& m)
	{
		const __m128 p = _mm_loadu_ps(&src.x);
		const __m128 p2 = _mm_mul_ps(p, p);
		const float len3 = std::sqrt(p.m128_f32[0] * p.m128_f32[0] + p.m128_f32[1] * p.m128_f32[1] + p.m128_f32[2] * p.m128_f32[2]);
		(void)p2;
		const __m128 pn = _mm_div_ps(p, _mm_set1_ps(len3));
		__m128 u = pn;
		u.m128_i32[3] = 0;

		const float neg_d = -pn.m128_f32[3];
		__m128 ua = _mm_mul_ps(_mm_set1_ps(neg_d), u);
		ua.m128_f32[3] = 1.0f;

		const __m128 mi = _mm_loadu_ps(&m.i.x);
		const __m128 mj = _mm_loadu_ps(&m.j.x);
		const __m128 mk = _mm_loadu_ps(&m.k.x);
		const __m128 mc = _mm_loadu_ps(&m.c.x);

		const __m128 dir_t = _mm_add_ps(
			_mm_add_ps(
				_mm_add_ps(
					_mm_mul_ps(_mm_shuffle_ps(u, u, _MM_SHUFFLE(0, 0, 0, 0)), mi),
					_mm_mul_ps(_mm_shuffle_ps(u, u, _MM_SHUFFLE(1, 1, 1, 1)), mj)),
				_mm_mul_ps(_mm_shuffle_ps(u, u, _MM_SHUFFLE(2, 2, 2, 2)), mk)),
			_mm_mul_ps(_mm_shuffle_ps(u, u, _MM_SHUFFLE(3, 3, 3, 3)), mc));

		const __m128 pt_t = _mm_add_ps(
			_mm_add_ps(
				_mm_add_ps(
					_mm_mul_ps(_mm_shuffle_ps(ua, ua, _MM_SHUFFLE(0, 0, 0, 0)), mi),
					_mm_mul_ps(_mm_shuffle_ps(ua, ua, _MM_SHUFFLE(1, 1, 1, 1)), mj)),
				_mm_mul_ps(_mm_shuffle_ps(ua, ua, _MM_SHUFFLE(2, 2, 2, 2)), mk)),
			_mm_mul_ps(_mm_shuffle_ps(ua, ua, _MM_SHUFFLE(3, 3, 3, 3)), mc));

		const __m128 d2 = _mm_mul_ps(dir_t, dir_t);
		const float inv_len4 = 1.0f / std::sqrt(d2.m128_f32[0] + d2.m128_f32[1] + d2.m128_f32[2] + d2.m128_f32[3]);
		const __m128 pd = _mm_mul_ps(pt_t, dir_t);
		const float dot = pd.m128_f32[0] + pd.m128_f32[1] + pd.m128_f32[2] + pd.m128_f32[3];

		__m128 out = _mm_mul_ps(dir_t, _mm_set1_ps(inv_len4));
		out.m128_f32[3] = -(dot * inv_len4);
		_mm_storeu_ps(&dst.x, out);
	}

	// Shader #include handler loading files from content\shaders\ (ported from dx11_includer)
	class dx11_includer final : public ID3DInclude
	{
	public:
		HRESULT WINAPI Open(
			D3D_INCLUDE_TYPE /*include_type*/,
			LPCSTR file_name,
			LPCVOID /*parent_data*/,
			LPCVOID* pp_data,
			UINT* p_bytes) override
		{
			char path[260]{};
			if (strcpy_s(path, sizeof(path), "content\\shaders\\") != 0)
				R_ASSERT(false);
			if (strcat_s(path, sizeof(path), file_name) != 0)
				R_ASSERT(false);

			gtl::intrusive_ptr<vfs::ireader> reader = vfs::ropen(path);
			if (!reader.get())
				return E_FAIL;

			const u32 len = static_cast<u32>(reader->length());
			char* buf = r_alloc_arr<char>(len + 1u);
			std::memcpy(buf, reader->data(), len);
			buf[len] = '\0';
			*pp_data = buf;
			*p_bytes = len;
			return S_OK;
		}

		HRESULT WINAPI Close(LPCVOID p_data) override
		{
			r_free_mem(const_cast<void*>(p_data));
			return S_OK;
		}
	};
}

// Stub until Effects11 is ported or linked statically.
HRESULT WINAPI D3DX11CreateEffectFromMemory(
	const void* /*pData*/,
	SIZE_T /*DataLength*/,
	UINT /*FXFlags*/,
	ID3D11Device* /*pDevice*/,
	ID3DX11Effect** ppEffect)
{
	if (ppEffect)
		*ppEffect = nullptr;
	rlog("! DX11: D3DX11CreateEffectFromMemory stub called (Effects11 not yet linked)");
	return E_NOTIMPL;
}

// Ported from tess_enabled (0x180042c20)
bool tess_enabled()
{
	return rimpl.o_front.hwapi_platform == 2 && rimpl.o_front.dx11_tess_level == 1;
}

// Ported from ss_tess_enabled (0x18011a7d0)
bool ss_tess_enabled()
{
	return !g_trace && rimpl.o_front.hwapi_platform == 2 && rimpl.o_front.tess_ss != 0 && rimpl.stereo == 0;
}

// ============================================================================
// Reflection metadata (ported from uBackend_DX11_effects.cpp)
// ============================================================================

// Ported from technique_reflection11::technique_reflection11 (0x18011e0c0)
technique_reflection11::technique_reflection11() = default;

// Ported from technique_reflection11::release (0x180124b10)
void technique_reflection11::release()
{
	_technique = nullptr;
	_used_textures.clear();
}

// Ported from effect_reflection11::effect_reflection11 (0x18011e090)
effect_reflection11::effect_reflection11() = default;

// Ported from effect_reflection11::~effect_reflection11 (0x18011f0b0)
effect_reflection11::~effect_reflection11()
{
	release();
}

// Ported from effect_reflection11::release (0x180124940)
void effect_reflection11::release()
{
	for (u32 i = 0; i < _techniques.size(); ++i)
	{
		if (_techniques[i])
		{
			_techniques[i]->release();
			u_delete(_techniques[i]);
		}
	}
	_techniques.clear();
	_effect = nullptr;
}

// Ported from cbackend_DX11::reflect_effect (0x180116190)
void cbackend_DX11::reflect_effect(gtl::intrusive_ptr_com<ID3DX11Effect>& fx)
{
	R_ASSERT2(fx && !fx->IsOptimized(), "effect && !effect->IsOptimized()");

	D3DX11_EFFECT_DESC effect_desc{};
	R_CHK(fx->GetDesc(&effect_desc));
	if (!effect_desc.Techniques)
		return;

	effect_reflection11* reflection = u_new<effect_reflection11>();
	reflection->_effect = fx.get();
	reflection->_techniques.resize(effect_desc.Techniques);

	for (u32 i = 0; i < effect_desc.Techniques; ++i)
	{
		reflection->_techniques[i] = u_new<technique_reflection11>();
		ID3DX11EffectTechnique* tech = fx->GetTechniqueByIndex(i);
		reflect_technique(tech, reflection, i);
	}

	s_refl_lock.lock();
	_effect_reflections.push_back(reflection);
	s_refl_lock.unlock();
}

// Ported from cbackend_DX11::reflect_technique (0x180116580)
void cbackend_DX11::reflect_technique(ID3DX11EffectTechnique* src_technique, effect_reflection11* dst_reflection, u32 tech_idx)
{
	R_ASSERT2(src_technique && src_technique->IsValid(), "src_technique && src_technique->IsValid()");
	dst_reflection->_techniques[tech_idx]->_technique = src_technique;

	ID3DX11EffectPass* zero_pass = src_technique->GetPassByIndex(0);
	R_ASSERT2(zero_pass && zero_pass->IsValid(), "zero_pass && zero_pass->IsValid()");

	D3DX11_PASS_SHADER_DESC shader_descs[6]{};
	R_CHK(zero_pass->GetPixelShaderDesc(&shader_descs[0]));
	R_CHK(zero_pass->GetVertexShaderDesc(&shader_descs[1]));
	R_CHK(zero_pass->GetHullShaderDesc(&shader_descs[2]));
	R_CHK(zero_pass->GetDomainShaderDesc(&shader_descs[3]));
	R_CHK(zero_pass->GetGeometryShaderDesc(&shader_descs[4]));
	R_CHK(zero_pass->GetComputeShaderDesc(&shader_descs[5]));

	for (u32 stage = 0; stage < 6; ++stage)
		reflect_shader(shader_descs[stage], dst_reflection, tech_idx, stage);
}

// Ported from cbackend_DX11::reflect_shader (0x1801168d0)
void cbackend_DX11::reflect_shader(D3DX11_PASS_SHADER_DESC& ps_desc, effect_reflection11* dst_reflection, u32 tech_idx, u32 stage)
{
	if (!ps_desc.pShaderVariable || !ps_desc.pShaderVariable->IsValid())
		return;

	D3DX11_EFFECT_SHADER_DESC effect_shader_desc{};
	ps_desc.pShaderVariable->GetShaderDesc(0, &effect_shader_desc);
	if (!effect_shader_desc.pBytecode)
		return;

	gtl::intrusive_ptr_com<ID3D11ShaderReflection> d3d11_reflection;
	HRESULT refl_hr = link.D3DReflect(
		effect_shader_desc.pBytecode,
		effect_shader_desc.BytecodeLength,
		kIID_ID3D11ShaderReflection_43,
		reinterpret_cast<void**>(d3d11_reflection.put()));
	if (refl_hr == E_NOINTERFACE)
	{
		refl_hr = link.D3DReflect(
			effect_shader_desc.pBytecode,
			effect_shader_desc.BytecodeLength,
			kIID_ID3D11ShaderReflection_47,
			reinterpret_cast<void**>(d3d11_reflection.put()));
	}
	R_CHK(refl_hr);
	R_ASSERT(d3d11_reflection);

	D3D11_SHADER_DESC shader_desc{};
	R_CHK(d3d11_reflection->GetDesc(&shader_desc));

	technique_reflection11* tech_reflection = dst_reflection->_techniques[tech_idx];
	R_ASSERT2(tech_reflection && tech_reflection->_technique, "tech_reflection && tech_reflection->_technique");

	for (u32 res_idx = 0; res_idx < shader_desc.BoundResources; ++res_idx)
	{
		D3D11_SHADER_INPUT_BIND_DESC bind_desc{};
		R_CHK(d3d11_reflection->GetResourceBindingDesc(res_idx, &bind_desc));

		// Original filter: ((bind_desc.Type - 1) & 0xFFFFFFFA) == 0 && bind_desc.Type != D3D_SIT_UAV_RWSTRUCTURED
		// Matches D3D_SIT_TBUFFER (1), D3D_SIT_TEXTURE (2), D3D_SIT_STRUCTURED (5)
		if (bind_desc.Type != D3D_SIT_TBUFFER &&
			bind_desc.Type != D3D_SIT_TEXTURE &&
			bind_desc.Type != D3D_SIT_STRUCTURED)
		{
			continue;
		}

		bool found = false;
		for (u32 tex_idx = 0; tex_idx < tech_reflection->_used_textures.size(); ++tex_idx)
		{
			if (std::strcmp(bind_desc.Name, tech_reflection->_used_textures[tex_idx]._name.c_str()) == 0)
			{
				tech_reflection->_used_textures[tex_idx]._handle |= t_make_handle(stage, bind_desc.BindPoint);
				found = true;
				break;
			}
		}

		if (!found && bind_desc.Name)
		{
			texture_handle11 new_handle;
			new_handle._name = str_shared(bind_desc.Name);
			new_handle._handle = t_make_handle(stage, bind_desc.BindPoint);
			tech_reflection->_used_textures.push_back(new_handle);
		}
	}
}

// Ported from cbackend_DX11::texture_is_used (0x180115c50)
u32 cbackend_DX11::texture_is_used(ID3DX11EffectTechnique* technique, const char* var_name, const effect_reflection11* metadata)
{
	R_ASSERT2(technique && var_name && metadata, "technique && var_name && metadata");

	const technique_reflection11* found_tech = nullptr;
	for (u32 i = 0; i < metadata->_techniques.size(); ++i)
	{
		if (metadata->_techniques[i] && metadata->_techniques[i]->_technique == technique)
		{
			found_tech = metadata->_techniques[i];
			break;
		}
	}
	R_ASSERT2(found_tech != nullptr, "found != metadata->_techniques.end()");

	char legacy_names[3][256]{};
	if (std::strlen(var_name) > 0)
	{
		strcpy_s(legacy_names[0], sizeof(legacy_names[0]), var_name);
		strcpy_s(legacy_names[1], sizeof(legacy_names[1]), var_name);
		if (legacy_names[0][0] == 't')
		{
			legacy_names[0][0] = 's';
			legacy_names[1][0] = 's';
			strcat_s(legacy_names[1], sizeof(legacy_names[1]), "_local");
		}
		else
		{
			rlog("! detected effect texture with unexpected name! [%s]", var_name);
		}
	}
	strcpy_s(legacy_names[2], sizeof(legacy_names[2]), var_name);

	u32 packed_handle = 0;
	const auto& used = found_tech->_used_textures;
	for (u32 name_idx = 0; name_idx < 3; ++name_idx)
	{
		for (u32 tex_idx = 0; tex_idx < used.size(); ++tex_idx)
		{
			if (std::strcmp(legacy_names[name_idx], used[tex_idx]._name.c_str()) == 0)
				packed_handle |= used[tex_idx]._handle;
		}
	}
	return packed_handle;
}

// ============================================================================
// Effects compilation, creation, resets, and state binding
// ============================================================================

// Ported from cbackend_DX11::effect_create (0x180110ce0)
urender::com_unknown_ptr cbackend_DX11::effect_create(
	gtl::intrusive_ptr<vfs::ireader> file,
	r_vector<utechnique>& tset)
{
	gtl::intrusive_ptr_com<ID3DX11Effect> fx;
	const SIZE_T len = static_cast<SIZE_T>(file->length());
	const void* data = file->data();

	if (D3DX11CreateEffectFromMemory(data, len, 0, p_device.get(), fx.put()) >= 0 && fx)
	{
		for (u32 i = 0; i < rshader::technique_limit; ++i)
		{
			tset.push_back(utechnique{});
			utechnique& tech = tset.back();
			tech.flags._storage = 0;
			tech.textures_hash = 0;

			ID3DX11EffectTechnique* cur_tech = fx->GetTechniqueByIndex(i);
			tech.technique = cur_tech;
			tech.textures_set.set(nullptr);
			tech.technique_name = str_shared();

			if (!cur_tech)
				break;

			if (cur_tech->IsValid())
			{
				D3DX11_TECHNIQUE_DESC desc{};
				R_CHK(cur_tech->GetDesc(&desc));
				tech.technique_name = str_shared(desc.Name);
				tech.flags.wmark = a_get_bool(fx, i, "wmark", false) ? 1u : 0u;
				tech.flags.instancing = a_get_bool(fx, i, "instancing", false) ? 1u : 0u;

				ID3DX11EffectPass* pass0 = cur_tech->GetPassByIndex(0);
				if (pass0 && pass0->State())
					tech.technique_hash = pass0->State()->state_hash;
			}
			else
			{
				tech.technique = nullptr;
			}
		}
		reflect_effect(fx);
	}
	else
	{
		fx.reset();
		debug::fatal("DX11: Can Not Create Shader-Effect!");
	}

	return urender::com_unknown_ptr(fx.get());
}

// Ported from cbackend_DX11::effect_compile (0x180111070)
int cbackend_DX11::effect_compile(
	gtl::intrusive_ptr<vfs::ireader> file,
	gtl::intrusive_ptr<vfs::iwriter> dst,
	const r_vector<pair<const char*, const char*>>& macros)
{
	dx11_includer includer;
	gtl::intrusive_ptr_com<ID3DBlob> fx_code;
	gtl::intrusive_ptr_com<ID3DBlob> errors;

	const D3D_SHADER_MACRO* d3d_macros = reinterpret_cast<const D3D_SHADER_MACRO*>(macros.begin());
	const SIZE_T src_len = static_cast<SIZE_T>(file->length());
	const void* src_data = file->data();

	// Flags 32776 (0x8008) = D3DCOMPILE_PACK_MATRIX_ROW_MAJOR | D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY
	const HRESULT hr = link.D3DCompile(
		src_data,
		src_len,
		"uRender",
		d3d_macros,
		&includer,
		"uRender",
		"fx_5_0",
		32776u,
		0,
		fx_code.put(),
		errors.put());

	if (SUCCEEDED(hr) && fx_code)
	{
		dst->w(fx_code->GetBufferPointer(), static_cast<u32>(fx_code->GetBufferSize()));
		if (errors)
			rlog(static_cast<const char*>(errors->GetBufferPointer()));
		return 1;
	}

	const u32 err_len = errors ? static_cast<u32>(errors->GetBufferSize()) : 0u;
	char* msg = r_alloc_arr<char>(err_len + 256u);
	if (errors)
		std::snprintf(msg, err_len + 256u, "! DX11: error on shader compilation! [%s]", static_cast<const char*>(errors->GetBufferPointer()));
	else
		strcpy_s(msg, err_len + 256u, "! DX11: Unknown error on shaders compilation!");
	rlog(msg);
	r_free_mem(msg);
	return 0;
}

// Ported from cbackend_DX11::effect_maphandles (0x180111390)
void cbackend_DX11::effect_maphandles(
	const urender::com_unknown_ptr& fx,
	const void* const data,
	r_vector<pair<const char*, const void*>>& handles)
{
	ID3DX11Effect* effect = static_cast<ID3DX11Effect*>(fx.get());
	ID3DX11EffectTechnique* tec = const_cast<ID3DX11EffectTechnique*>(static_cast<const ID3DX11EffectTechnique*>(data));

	R_ASSERT(effect != nullptr);
	R_ASSERT(tec != nullptr);
	R_ASSERT2(tec->IsValid(), "d3d10_tec && d3d10_tec->IsValid()");
	R_ASSERT2(effect->IsValid(), "_E && _E->IsValid()");

	s_refl_lock.lock();
	const effect_reflection11* found_refl = nullptr;
	for (u32 i = 0; i < _effect_reflections.size(); ++i)
	{
		if (_effect_reflections[i] && _effect_reflections[i]->_effect == effect)
		{
			found_refl = _effect_reflections[i];
			break;
		}
	}
	s_refl_lock.unlock();
	R_ASSERT2(found_refl != nullptr, "found != _effect_reflections.end()");

	for (u32 i = 0; i < handles.size(); ++i)
	{
		const char* var_name = handles[i].first;
		ID3DX11EffectVariable* var = effect->GetVariableByName(var_name);
		R_ASSERT2(handles[i].second == nullptr, "!handles[_it].second");
		if (var && var->IsValid())
		{
			const u32 packed = texture_is_used(tec, var_name, found_refl);
			handles[i].second = reinterpret_cast<const void*>(static_cast<uintptr_t>(packed));
		}
	}
}

// Ported from cbackend_DX11::shader_disassemble (0x1801118d0)
void cbackend_DX11::shader_disassemble(
	const urender::com_unknown_ptr& /*fx*/,
	const void* bytecode,
	u32 size,
	gtl::intrusive_ptr<vfs::iwriter> dst)
{
	gtl::intrusive_ptr_com<ID3DBlob> listing;
	if (FAILED(link.D3DDisassemble(bytecode, size, 0, nullptr, listing.put())))
		debug::fatal("![shader] error on shader disassembling!");

	dst->w(listing->GetBufferPointer(), static_cast<u32>(listing->GetBufferSize()));
}

// Ported from cbackend_DX11::effects_reset_begin (0x1801119a0)
void cbackend_DX11::effects_reset_begin(const r_vector<urender::shader_ptr>& ignore_shaders)
{
	if (ignore_shaders.empty())
	{
		e_pool_effect.reset();
		e_default.reset();
		e_layout.reset();
		e_current.reset();
		e_current_pass = nullptr;
		e_current_tech_id = 0;
		e_current_shader.set(nullptr);
		_so_wireframe = false;
		_so_disable_stn = false;
		cur_layout = nullptr;

		r_vector<urender::shader_ptr> empty_set;
		shaders_reset(empty_set);

		for (u32 i = 0; i < layouts.size(); ++i)
			layouts[i].layout.reset();
		layouts.release();

		set_filtering(rimpl.o_front.af_level ? 16 : 4, 0.0f);
	}
	else
	{
		shaders_reset(ignore_shaders);
	}
}

// Ported from cbackend_DX11::effects_reset_end (0x180111c40)
void cbackend_DX11::effects_reset_end()
{
	ushader_manager* sm = gres_shader();

	// Guard against null rshader while Phase-3 ushader_manager::create_shader is stubbed.
	if (urender::shader_ptr pool_sh = sm->create_shader("dx10_main", "null", "null", 0xFFFFFFFFu, "unknown"))
		e_pool_effect = static_cast<ID3DX11Effect*>(pool_sh->effect.get());

	if (urender::shader_ptr def_sh = sm->create_shader("_default", "null", "null", 0xFFFFFFFFu, "unknown"))
	{
		e_default = static_cast<ID3DX11Effect*>(def_sh->effect.get());
		R_ASSERT2(e_default, "e_default");
	}

	if (urender::shader_ptr lay_sh = sm->create_shader("dx10_layouts", "null", "null", 0xFFFFFFFFu, "unknown"))
	{
		e_layout = static_cast<ID3DX11Effect*>(lay_sh->effect.get());
		R_ASSERT2(e_layout, "e_layout");
	}

	c_w = g_cbuffer_manager.get_handle("m_W");
	c_v = g_cbuffer_manager.get_handle("m_V");
	c_p = g_cbuffer_manager.get_handle("m_P");
	c_iw = g_cbuffer_manager.get_handle("m_iW");
	c_iv = g_cbuffer_manager.get_handle("m_iV");
	c_ip = g_cbuffer_manager.get_handle("m_iP");
	c_wv = g_cbuffer_manager.get_handle("m_WV");
	c_vp = g_cbuffer_manager.get_handle("m_VP");
	c_wvp = g_cbuffer_manager.get_handle("m_WVP");
	c_ivp = g_cbuffer_manager.get_handle("m_iVP");
	c_shortcut_surfparams = g_cbuffer_manager.get_handle("surf_params");
	c_shortcut_surfcolor = g_cbuffer_manager.get_handle("surf_color");

	if (e_layout)
		layout_register_all();
}

// Ported from cbackend_DX11::shaders_reset (0x180112010)
void cbackend_DX11::shaders_reset(const r_vector<urender::shader_ptr>& set)
{
	s_refl_lock.lock();

	u32 idx = 0;
	while (idx < _effect_reflections.size())
	{
		effect_reflection11* refl = _effect_reflections[idx];
		ID3DX11Effect* fx = refl->_effect;
		R_ASSERT(fx != nullptr);

		bool still_alive = false;
		for (u32 j = 0; j < set.size(); ++j)
		{
			if (set[j] && set[j]->effect.get() == fx)
			{
				still_alive = true;
				break;
			}
		}

		if (!still_alive)
		{
			u_delete(refl);
			_effect_reflections.erase(idx);
		}
		else
		{
			++idx;
		}
	}

	s_refl_lock.unlock();
}

// ============================================================================
// Runtime render targets, effects, textures, states & compute
// ============================================================================

// Ported from cbackend_DX11::clear_rtv (0x18010b670)
void cbackend_DX11::clear_rtv(const _vec4<float>& color)
{
	constexpr u32 kMapstateLoading = 1u;
	if (engine_flags_mapstate() == kMapstateLoading)
	{
		ID3D11RenderTargetView* base_rtv = _base_rtv ? static_cast<ID3D11RenderTargetView*>(_base_rtv->_rtview.get()) : nullptr;
		if (base_rtv)
			p_context->ClearRenderTargetView(base_rtv, &color.x);
		return;
	}

	for (u32 i = 0; i < 3; ++i)
	{
		if (p_rtv[i])
			p_context->ClearRenderTargetView(p_rtv[i].get(), &color.x);
	}
}

// Ported from cbackend_DX11::clear_dsv (0x18010b720)
void cbackend_DX11::clear_dsv(float depth, u8 stencil)
{
	if (p_dsv)
		p_context->ClearDepthStencilView(p_dsv.get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, depth, stencil);
}

// Ported from cbackend_DX11::base_dsv_RW (0x18010b760)
void cbackend_DX11::base_dsv_RW()
{
	R_ASSERT2(rimpl.o_front.hwapi_platform == 2, "sp_dx11_dx11==rimpl.o_front.hwapi_platform");
	_base_dsv->_rtview = p_base_dsv_rw.get();
}

// Ported from cbackend_DX11::base_dsv_RO (0x18010b7e0)
void cbackend_DX11::base_dsv_RO()
{
	R_ASSERT2(rimpl.o_front.hwapi_platform == 2, "sp_dx11_dx11==rimpl.o_front.hwapi_platform");
	_base_dsv->_rtview = p_base_dsv_ro.get();
}

// Ported from cbackend_DX11::set_rtargets (0x18010b860)
void cbackend_DX11::set_rtargets(
	const urender::texture_ptr& rt0,
	const urender::texture_ptr& rt1,
	const urender::texture_ptr& rt2,
	const urender::texture_ptr& dsv)
{
	p_rtv_counter = 0;

	ID3D11RenderTargetView* rtvs[3]{};
	if (rt0)
	{
		rtvs[0] = static_cast<ID3D11RenderTargetView*>(rt0->_rtview.get());
		p_rtv_counter = 1;
	}
	if (rt1)
	{
		rtvs[1] = static_cast<ID3D11RenderTargetView*>(rt1->_rtview.get());
		++p_rtv_counter;
	}
	if (rt2)
	{
		rtvs[2] = static_cast<ID3D11RenderTargetView*>(rt2->_rtview.get());
		++p_rtv_counter;
	}

	ID3D11DepthStencilView* target_dsv = dsv ? static_cast<ID3D11DepthStencilView*>(dsv->_rtview.get()) : nullptr;

	if (!p_rtv_counter ||
		p_rtv[0].get() != rtvs[0] ||
		p_rtv[1].get() != rtvs[1] ||
		p_rtv[2].get() != rtvs[2] ||
		p_dsv.get() != target_dsv)
	{
		p_rtv[0] = rtvs[0];
		p_rtv[1] = rtvs[1];
		p_rtv[2] = rtvs[2];
		p_dsv = target_dsv;

		p_context->OMSetRenderTargets(p_rtv_counter, rtvs, target_dsv);

		ID3D11View* size_view = p_rtv_counter ? static_cast<ID3D11View*>(rtvs[0]) : static_cast<ID3D11View*>(target_dsv);
		if (size_view)
		{
			ID3D11Resource* resource = nullptr;
			size_view->GetResource(&resource);
			R_ASSERT(resource != nullptr);
			D3D11_TEXTURE2D_DESC desc{};
			static_cast<ID3D11Texture2D*>(resource)->GetDesc(&desc);
			set_viewport(0, 0, static_cast<int>(desc.Width), static_cast<int>(desc.Height), 0.0f, 1.0f);
			const ULONG ref = resource->Release();
			R_ASSERT(ref > 0);
		}
	}
}

// Ported from cbackend_DX11::set_4rtargets (0x18010bb30)
void cbackend_DX11::set_4rtargets(
	const urender::texture_ptr& rt0,
	const urender::texture_ptr& rt1,
	const urender::texture_ptr& rt2,
	const urender::texture_ptr& rt3)
{
	p_rtv_counter = 0;

	ID3D11RenderTargetView* rtvs[4]{};
	if (rt0)
	{
		rtvs[0] = static_cast<ID3D11RenderTargetView*>(rt0->_rtview.get());
		p_rtv_counter = 1;
	}
	if (rt1)
	{
		rtvs[1] = static_cast<ID3D11RenderTargetView*>(rt1->_rtview.get());
		++p_rtv_counter;
	}
	if (rt2)
	{
		rtvs[2] = static_cast<ID3D11RenderTargetView*>(rt2->_rtview.get());
		++p_rtv_counter;
	}
	if (rt3)
	{
		rtvs[3] = static_cast<ID3D11RenderTargetView*>(rt3->_rtview.get());
		++p_rtv_counter;
	}

	if (!p_rtv_counter ||
		p_rtv[0].get() != rtvs[0] ||
		p_rtv[1].get() != rtvs[1] ||
		p_rtv[2].get() != rtvs[2] ||
		p_rtv[3].get() != rtvs[3])
	{
		p_rtv[0] = rtvs[0];
		p_rtv[1] = rtvs[1];
		p_rtv[2] = rtvs[2];
		p_rtv[3] = rtvs[3];

		p_context->OMSetRenderTargets(p_rtv_counter, rtvs, nullptr);

		if (p_rtv_counter)
		{
			ID3D11Resource* resource = nullptr;
			rtvs[0]->GetResource(&resource);
			R_ASSERT(resource != nullptr);
			D3D11_TEXTURE2D_DESC desc{};
			static_cast<ID3D11Texture2D*>(resource)->GetDesc(&desc);
			set_viewport(0, 0, static_cast<int>(desc.Width), static_cast<int>(desc.Height), 0.0f, 1.0f);
			const ULONG ref = resource->Release();
			R_ASSERT(ref > 0);
		}
	}
}

// Ported from cbackend_DX11::set_effect (0x18010be00)
void cbackend_DX11::set_effect(rshader* S, int tech_id)
{
	ID3DX11Effect* next_fx = static_cast<ID3DX11Effect*>(S->effect.get());
	if (e_current.get() == next_fx && e_current_tech_id == tech_id)
		return;

	R_ASSERT2(tech_id >= 0 && tech_id < static_cast<int>(rshader::technique_limit), "id < rshader::technique_limit && id >= 0");

	e_current_shader = S;
	e_current = next_fx;
	e_current_tech_id = tech_id;

	const utechnique& tech = S->techniques[static_cast<u32>(tech_id)];
	ID3DX11EffectTechnique* dx_tech = static_cast<ID3DX11EffectTechnique*>(const_cast<void*>(tech.technique));
	e_current_pass = dx_tech->GetPassByIndex(0);
	++_stat_states;
	dx11_state::dirty |= dx11_state::kDirtyEffect;

	bool wire = false;
	if (rimpl.o_back && rimpl.o_back->wireframe)
		wire = (tech.technique_name == wire_0 || tech.technique_name == wire_1 || tech.technique_name == wire_2);
	_so_wireframe = wire;

	_so_disable_stn = (g_presentation_mode == urender::server::rm_editor && tech.flags.wmark != 0);
}

// Ported from cbackend_DX11::set_textures (0x18010c080)
void cbackend_DX11::set_textures(utextureset* T, float lod)
{
	g_cbuffer_manager.set_vec1(c_shortcut_surfparams, reinterpret_cast<const _vector&>(T->surf_params));
	g_cbuffer_manager.set_vec1(c_shortcut_surfcolor, reinterpret_cast<const _vector&>(T->surf_color));

	_curr_disp_value = T->surf_color.w;
	_curr_hm = nullptr;

	for (u32 i = 0; i < T->size(); ++i)
	{
		const utexture_loader& entry = (*T)[i];
		rtexture* tex = const_cast<rtexture*>(entry.texture.get());
		tex->_bind(lod);

		ID3D11ShaderResourceView* srv = static_cast<ID3D11ShaderResourceView*>(tex->_srview.get());
		if (!srv)
			continue;

		if (!_curr_hm)
		{
			R_ASSERT(tex->_handle != nullptr);
			// textures::handle_def::_flags is at offset +72 (Phase 3)
			const u32 hflags = *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(tex->_handle.get()) + 72);
			if ((hflags & 0xFu) == 5u &&
				(tess_enabled() || (hflags & 0xC00000u) != 0x800000u) &&
				((hflags >> 22u) & 3u) == 2u)
			{
				_curr_hm = srv;
			}
		}

		const u32 packed_handle = static_cast<u32>(reinterpret_cast<uintptr_t>(entry.loader));
		bind_srv_handle(packed_handle, srv);
	}

	dx11_state::dirty |= dx11_state::kDirtySRVs;
	if (!_curr_hm)
		_curr_disp_value = 0.0f;
}

// Ported from cbackend_DX11::set_texture (0x18010c3a0)
void cbackend_DX11::set_texture(const void* const& handle, rtexture* texture)
{
	R_ASSERT2(handle && texture, "handle && texture");

	if (texture->_flags.complextex)
	{
		g_cbuffer_manager.set_vec1(c_shortcut_surfparams, reinterpret_cast<const _vector&>(texture->_surf_params));
		g_cbuffer_manager.set_vec1(c_shortcut_surfcolor, reinterpret_cast<const _vector&>(texture->_surf_color));
	}

	const u32 packed_handle = static_cast<u32>(reinterpret_cast<uintptr_t>(handle));
	ID3D11ShaderResourceView* srv = static_cast<ID3D11ShaderResourceView*>(texture->_srview.get());
	bind_srv_handle(packed_handle, srv);
	dx11_state::dirty |= dx11_state::kDirtySRVs;
}

// Ported from cbackend_DX11::set_clipplane (0x18010c5d0)
void cbackend_DX11::set_clipplane(u32 count, _plane* planes)
{
	if (!planes)
		return;

	R_ASSERT2(count >= 1 && count <= 6, "count >= 1 && count <= 6");
	alignas(16) u8 result_planes_raw[sizeof(_vector) * 6]{};
	_vector* result_planes = reinterpret_cast<_vector*>(result_planes_raw);
	const _vector* src_vecs = reinterpret_cast<const _vector*>(planes);
	for (u32 i = 0; i < count; ++i)
		transform_plane_44(result_planes[i], src_vecs[i], m_v);

	// 18 = "clipplanes" index in cvar_sceneglobals::strings_mapping
	cvar_set_array(18, result_planes, count);
}

// Ported from cbackend_DX11::set_viewport (0x18010c6e0)
void cbackend_DX11::set_viewport(int x, int y, int w, int h, float zmin, float zmax)
{
	D3D11_VIEWPORT vp{};
	vp.TopLeftX = static_cast<float>(x);
	vp.TopLeftY = static_cast<float>(y);
	vp.Width = static_cast<float>(w);
	vp.Height = static_cast<float>(h);
	vp.MinDepth = zmin;
	vp.MaxDepth = zmax;
	p_context->RSSetViewports(1, &vp);
}

// Ported from cbackend_DX11::set_filtering (0x18010c780)
void cbackend_DX11::set_filtering(int mode, float /*aniso*/)
{
	_af_level = mode;
}

// Ported from cbackend_DX11::set_stencilref (0x18010c790)
void cbackend_DX11::set_stencilref(int ref)
{
	R_ASSERT2(e_current && ref < 256, "e_current && (value < 256 )");
	ID3DX11EffectScalarVariable* stencil_var = nullptr;
	UINT var_size = sizeof(stencil_var);
	ID3D11ClassLinkage* linkage = e_current->GetClassLinkage();
	if (linkage)
	{
		R_CHK(linkage->GetPrivateData(GUID_stecnil_ref, &var_size, &stencil_var));
		R_ASSERT2(stencil_var && sizeof(stencil_var) == var_size, "stencil_var_scalar && sizeof(stencil_var_scalar) == stencil_var_scalar_size");
		stencil_var->SetInt(ref);
	}
}

// Ported from cbackend_DX11::set_depth_range (0x18010c890)
void cbackend_DX11::set_depth_range(float /*zmin*/, float /*zmax*/)
{
}

// Ported from cbackend_DX11::set_sbuffer (0x18010d170)
void cbackend_DX11::set_sbuffer(rsbuffer* buf)
{
	R_ASSERT2(rimpl.o_front.hwapi_platform == 2, "rimpl.o_front.hwapi_platform == sp_dx11_dx11");
	ID3D11UnorderedAccessView* uav = static_cast<ID3D11UnorderedAccessView*>(buf->_uavview.get());
	R_ASSERT(uav != nullptr);

	ID3D11RenderTargetView* rtvs[4] =
	{
		p_rtv[0].get(),
		p_rtv[1].get(),
		p_rtv[2].get(),
		p_rtv[3].get(),
	};
	p_context->OMSetRenderTargetsAndUnorderedAccessViews(
		p_rtv_counter,
		rtvs,
		p_dsv.get(),
		buf->_uav_slot,
		1,
		&uav,
		nullptr);
}

// Ported from cbackend_DX11::dispatch (0x18010d260)
void cbackend_DX11::dispatch(u32 x, u32 y, u32 z)
{
	draw_commit(urender::pt_trilist);
	p_context->Dispatch(x, y, z);
	ID3D11UnorderedAccessView* null_uav[1] = { nullptr };
	const UINT initial_count[1] = { 0 };
	p_context->CSSetUnorderedAccessViews(0, 1, null_uav, initial_count);
}

// Ported from cbackend_DX11::create_sbuffer (0x18010d2f0)
urender::com_unknown_ptr cbackend_DX11::create_sbuffer(const urender::com_unknown_ptr& src)
{
	R_ASSERT(src != nullptr);

	ID3D11ShaderResourceView* src_srv = static_cast<ID3D11ShaderResourceView*>(src.get());
	ID3D11Resource* src_resource = nullptr;
	src_srv->GetResource(&src_resource);
	R_ASSERT(is_2d_texture(src_resource));

	D3D11_TEXTURE2D_DESC src_desc{};
	static_cast<ID3D11Texture2D*>(src_resource)->GetDesc(&src_desc);
	R_ASSERT(src_desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM);

	D3D11_BUFFER_DESC sb_desc{};
	sb_desc.ByteWidth = 4u * src_desc.Width * src_desc.Height;
	sb_desc.Usage = D3D11_USAGE_DEFAULT;
	sb_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
	sb_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	sb_desc.StructureByteStride = 4u;

	gtl::intrusive_ptr_com<ID3D11Buffer> sbuffer;
	R_CHK(p_device->CreateBuffer(&sb_desc, nullptr, sbuffer.put()));

	const _vec2<int> tex_size(static_cast<int>(src_desc.Width), static_cast<int>(src_desc.Height));
	D3D11_TEXTURE2D_DESC st_template{};
	st_template.Width = src_desc.Width;
	st_template.Height = src_desc.Height;
	st_template.MipLevels = 1;
	st_template.ArraySize = 1;
	st_template.Format = src_desc.Format;
	st_template.SampleDesc.Count = 1;
	st_template.Usage = D3D11_USAGE_DEFAULT;

	gtl::intrusive_ptr_com<ID3D11Texture2D> staging_tex =
		create_staging_texture(tex_size, true, false, st_template);

	D3D11_BUFFER_DESC st_sb_desc = sb_desc;
	st_sb_desc.Usage = D3D11_USAGE_STAGING;
	st_sb_desc.BindFlags = 0;
	st_sb_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	gtl::intrusive_ptr_com<ID3D11Buffer> staging_sb;
	R_CHK(p_device->CreateBuffer(&st_sb_desc, nullptr, staging_sb.put()));

	D3D11_MAPPED_SUBRESOURCE src_map{};
	D3D11_MAPPED_SUBRESOURCE dst_map{};
	backend_lock.lock();
	p_context->CopyResource(staging_tex.get(), src_resource);
	R_CHK(p_context->Map(staging_tex.get(), 0, D3D11_MAP_READ, 0, &src_map));
	R_CHK(p_context->Map(staging_sb.get(), 0, D3D11_MAP_WRITE, 0, &dst_map));

	const u32 row_bytes = 4u * src_desc.Width;
	R_ASSERT(sb_desc.ByteWidth <= dst_map.RowPitch);
	R_ASSERT((sb_desc.ByteWidth % row_bytes) == 0);
	for (u32 y = 0; y < src_desc.Height; ++y)
	{
		const u8* row_src = static_cast<const u8*>(src_map.pData) + static_cast<size_t>(y) * src_map.RowPitch;
		u8* row_dst = static_cast<u8*>(dst_map.pData) + static_cast<size_t>(y) * row_bytes;
		std::memcpy(row_dst, row_src, row_bytes);
	}

	p_context->Unmap(staging_sb.get(), 0);
	p_context->Unmap(staging_tex.get(), 0);
	p_context->CopyResource(sbuffer.get(), staging_sb.get());
	backend_lock.unlock();

	D3D11_UNORDERED_ACCESS_VIEW_DESC uav_desc{};
	uav_desc.Format = DXGI_FORMAT_UNKNOWN;
	uav_desc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	uav_desc.Buffer.FirstElement = 0;
	uav_desc.Buffer.NumElements = sb_desc.ByteWidth >> 2u;

	gtl::intrusive_ptr_com<ID3D11UnorderedAccessView> uav;
	R_CHK(p_device->CreateUnorderedAccessView(sbuffer.get(), &uav_desc, uav.put()));

	const ULONG rc = src_resource->Release();
	R_ASSERT(rc == 1);

	return urender::com_unknown_ptr(uav.get());
}

// Ported from cbackend_DX11::af_level (0x180175f90)
int cbackend_DX11::af_level() const
{
	return _af_level;
}
