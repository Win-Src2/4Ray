#include "stdafx.h"
#include "uBackend_DX11.h"
#include "uBackend_DX11_state.h"
#include "uEngine_compat.h"
#include "backend_mt_record.h"
#include "rimpl.h"

#pragma warning(disable: 4324)

// Private data GUIDs (ported from uBackend_DX11_resources.cpp 0x180282b60..0x180282bf0)
static const GUID gpu_cpu_ib_guid     = { 0xE8966C44, 0xE69C, 0x4ECF, { 0xA6, 0x30, 0x8A, 0x72, 0x4C, 0x06, 0xB6, 0x17 } };
static const GUID gpu_cpu_vb_guid     = { 0x00693BFF, 0x67FB, 0x4A6A, { 0x8B, 0x2D, 0xD6, 0xDB, 0xCA, 0x49, 0xC5, 0x06 } };
static const GUID texture_sview_guid  = { 0xD7A4FB7F, 0x3A57, 0x47CA, { 0x96, 0xFB, 0x0D, 0x2D, 0xCE, 0x67, 0xE1, 0xBA } };
static const GUID texture_sview_guid2 = { 0x2C3FA5DB, 0x3E46, 0x4046, { 0xB5, 0xF5, 0x15, 0x14, 0x0F, 0x8D, 0x65, 0x34 } };
static const GUID texture_dsview_guid = { 0x5098125A, 0xFDDB, 0x456A, { 0xBF, 0x41, 0x01, 0x12, 0xD2, 0x62, 0x71, 0x1E } };
static const GUID texture_rtview_guid = { 0x66451E30, 0x17CD, 0x4883, { 0xBD, 0xF8, 0x4B, 0x1A, 0xE3, 0xEA, 0x7D, 0xEB } };
static const GUID staging_t_guid      = { 0xD1EE63C0, 0xCA01, 0x4481, { 0x8B, 0xBD, 0x45, 0x3B, 0x0C, 0x46, 0x3B, 0x29 } };
static const GUID GUID_lockable_rt    = { 0x2F46F016, 0x7725, 0x4196, { 0x85, 0x9D, 0x6B, 0x46, 0x31, 0x03, 0x97, 0x53 } };

namespace
{
	const char* numeric_define_str(u32 value)
	{
		static const char* const kNumbers[65] =
		{
			"0",  "1",  "2",  "3",  "4",  "5",  "6",  "7",  "8",  "9",
			"10", "11", "12", "13", "14", "15", "16", "17", "18", "19",
			"20", "21", "22", "23", "24", "25", "26", "27", "28", "29",
			"30", "31", "32", "33", "34", "35", "36", "37", "38", "39",
			"40", "41", "42", "43", "44", "45", "46", "47", "48", "49",
			"50", "51", "52", "53", "54", "55", "56", "57", "58", "59",
			"60", "61", "62", "63", "64",
		};
		if (value <= 64u)
			return kNumbers[value];
		if (value == static_cast<u32>(-1))
			return "-1";
		if (value == 255u)
			return "255";
		debug::fatal("Unexpected Number Detected!");
		return "";
	}

	// Ported from add_numeric_def (0x180076400)
	void add_numeric_def(r_vector<pair<const char*, const char*>>& dst_defines, const char* name, u32 value)
	{
		R_ASSERT2(name && (std::strlen(name) > 0), "name && (sz_len(name) > 0)");
		dst_defines.push_back(pair<const char*, const char*>{ name, numeric_define_str(value) });
	}

	bool is_depth_stencil_typeless(DXGI_FORMAT fmt)
	{
		return fmt == DXGI_FORMAT_R32G8X24_TYPELESS
			|| fmt == DXGI_FORMAT_R32_TYPELESS
			|| fmt == DXGI_FORMAT_R24G8_TYPELESS;
	}

	bool is_special_texture_format(DXGI_FORMAT fmt)
	{
		return fmt == DXGI_FORMAT_A8_UNORM
			|| fmt == DXGI_FORMAT_BC1_UNORM
			|| fmt == DXGI_FORMAT_BC1_UNORM_SRGB
			|| fmt == DXGI_FORMAT_BC3_UNORM
			|| fmt == DXGI_FORMAT_BC3_UNORM_SRGB;
	}

	void copy_bgra_to_rgba(const u8* src, u8* dst, u32 byte_count)
	{
		for (u32 off = 0; off < byte_count; off += 4)
		{
			const u8 b = src[off + 0];
			const u8 g = src[off + 1];
			const u8 r = src[off + 2];
			const u8 a = src[off + 3];
			dst[off + 0] = r;
			dst[off + 1] = g;
			dst[off + 2] = b;
			dst[off + 3] = a;
		}
	}

	void validate_window_thread()
	{
		const DWORD tid = GetCurrentThreadId();
		R_ASSERT2(
			tid == engine_window_construction_thread() || tid == get_safe_thread(),
			"id == _construction_thread || id == get_safe_thread()");
	}

	// Ported from fake_includer (0x18011e0b0..0x180121c00)
	struct fake_includer final : ID3DInclude
	{
		HRESULT STDMETHODCALLTYPE Open(D3D_INCLUDE_TYPE, LPCSTR, LPCVOID, LPCVOID*, UINT*) override
		{
			debug::fatal("DX11: Video Shader Must Use No Includes!");
			return 1;
		}

		HRESULT STDMETHODCALLTYPE Close(LPCVOID) override
		{
			debug::fatal("DX11: Video Shader Must Use No Includes!");
			return 1;
		}
	};
}

// Ported from setup_hw_defines (0x18007a810)
void setup_hw_defines(const shaders_cache_desc* preset, r_vector<pair<const char*, const char*>>& macro_def)
{
	R_ASSERT2(preset, "preset");

	u32 hwapi = preset->_hwapi_platform;
	switch (hwapi)
	{
	case 2u:
	case 9u:
		add_numeric_def(macro_def, "DX11_MODE", 1u);
		add_numeric_def(macro_def, "DX11_TESSELLATION", preset->_dx11_tess_level);
		hwapi = 2u;
		break;
	case 1u:
		hwapi = 2u;
		break;
	case 8u:
		add_numeric_def(macro_def, "DX11_MODE", 1u);
		break;
	default:
		break;
	}

	add_numeric_def(macro_def, "SHADERS_PLATFORM", hwapi);
	add_numeric_def(macro_def, "QUALITY_LEVEL", preset->_quality_level);

	if (preset->_colored_ao)
	{
		const char* cmd = core.params();
		R_ASSERT2(!(std::strstr(cmd, "-trace")) && hwapi < 3u, "!(sz_strstr(core.params(), \"-trace\")) && shaders_platform < sp_count");
		add_numeric_def(macro_def, "COLORED_AO", 1u);
	}
	if (preset->_xbox_sm_emu)
		add_numeric_def(macro_def, "XBOX_SM_EMU", 1u);

	add_numeric_def(macro_def, "SP_DX11", 2u);
	add_numeric_def(macro_def, "SP_XBOX", 4u);
	add_numeric_def(macro_def, "SP_PS3",  5u);
	add_numeric_def(macro_def, "SP_WIIU", 6u);
	add_numeric_def(macro_def, "SP_OGL",  7u);
	add_numeric_def(macro_def, "SP_ORBIS", 8u);

	if (hwapi <= 2u)
		macro_def.push_back(pair<const char*, const char*>{ "PPS_EXPO", "0.9" });
}

// ============================================================================
// Vertex / Index Buffers
// ============================================================================

// Ported from cbackend_DX11::ivb_create (0x18010da30)
urender::com_unknown_ptr cbackend_DX11::ivb_create(u32 byte_size)
{
	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = byte_size;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

	gtl::intrusive_ptr_com<ID3D11Buffer> gpu_vb;
	R_CHK(p_device->CreateBuffer(&desc, nullptr, gpu_vb.put()));
	return urender::com_unknown_ptr(gpu_vb.get());
}

// Ported from cbackend_DX11::mvb_create (0x18010d930)
urender::com_unknown_ptr cbackend_DX11::mvb_create(u32 byte_size)
{
	urender::com_unknown_ptr gpu_vb = ivb_create(byte_size);

	D3D11_BUFFER_DESC cpu_desc{};
	cpu_desc.ByteWidth = byte_size;
	cpu_desc.Usage = D3D11_USAGE_STAGING;
	cpu_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE | D3D11_CPU_ACCESS_READ;

	gtl::intrusive_ptr_com<ID3D11Buffer> cpu_vb;
	R_CHK(p_device->CreateBuffer(&cpu_desc, nullptr, cpu_vb.put()));
	R_CHK(static_cast<ID3D11DeviceChild*>(gpu_vb.get())->SetPrivateDataInterface(gpu_cpu_vb_guid, cpu_vb.get()));
	return gpu_vb;
}

// Ported from cbackend_DX11::mvb_lock (0x1801155f0)
void* cbackend_DX11::mvb_lock(const urender::com_unknown_ptr& vb, D3D11_MAP map_type)
{
	ID3D11Buffer* cpu_vb = nullptr;
	u32 data_size = sizeof(cpu_vb);
	R_CHK(static_cast<ID3D11DeviceChild*>(vb.get())->GetPrivateData(gpu_cpu_vb_guid, &data_size, &cpu_vb));
	R_ASSERT2(data_size == sizeof(cpu_vb) && cpu_vb, "data_size == sizeof(cpu_vb) && cpu_vb");
	const ULONG rc = cpu_vb->Release();
	R_ASSERT2(rc == 1, "rc == 1");

	backend_lock.lock();
	D3D11_MAPPED_SUBRESOURCE subres{};
	R_CHK(p_context->Map(cpu_vb, 0, map_type, 0, &subres));
	return subres.pData;
}

// Ported from cbackend_DX11::mvb_lock (0x18010daf0)
void* cbackend_DX11::mvb_lock(const urender::com_unknown_ptr& vb)
{
	return mvb_lock(vb, D3D11_MAP_WRITE);
}

// Ported from cbackend_DX11::mvb_unlock (0x180115870)
void cbackend_DX11::mvb_unlock(const urender::com_unknown_ptr& vb, D3D11_MAP map_type, u32 offset, u32 size)
{
	ID3D11Buffer* cpu_vb = nullptr;
	u32 data_size = sizeof(cpu_vb);
	R_CHK(static_cast<ID3D11DeviceChild*>(vb.get())->GetPrivateData(gpu_cpu_vb_guid, &data_size, &cpu_vb));
	R_ASSERT2(data_size == sizeof(cpu_vb) && cpu_vb, "data_size == sizeof(cpu_vb) && cpu_vb");
	const ULONG rc = cpu_vb->Release();
	R_ASSERT2(rc == 1, "rc == 1");

	p_context->Unmap(cpu_vb, 0);
	backend_lock.unlock();

	if (map_type == D3D11_MAP_WRITE)
	{
		backend_lock.lock();
		if (size)
		{
			D3D11_BOX box{};
			box.left = offset;
			box.right = offset + size;
			box.top = 0;
			box.bottom = 1;
			box.front = 0;
			box.back = 1;
			p_context->CopySubresourceRegion(static_cast<ID3D11Resource*>(vb.get()), 0, offset, 0, 0, cpu_vb, 0, &box);
		}
		else
		{
			R_ASSERT2(offset == 0, "updated_pos == 0");
			p_context->CopyResource(static_cast<ID3D11Resource*>(vb.get()), cpu_vb);
		}
		backend_lock.unlock();
	}
}

// Ported from cbackend_DX11::mvb_unlock (0x18010db10)
void cbackend_DX11::mvb_unlock(const urender::com_unknown_ptr& vb, u32 offset, u32 size)
{
	mvb_unlock(vb, D3D11_MAP_WRITE, offset, size);
}

// Ported from cbackend_DX11::_vbib_update (0x180118fa0)
void cbackend_DX11::_vbib_update(const void* src, const urender::com_unknown_ptr& dst, u32 size)
{
	R_ASSERT2(src && dst && size, "src && dst && size");
	backend_lock.lock();
	p_context->UpdateSubresource(static_cast<ID3D11Resource*>(dst.get()), 0, nullptr, src, size, size);
	backend_lock.unlock();
}

// Ported from cbackend_DX11::ivb_update (0x18010db40)
void cbackend_DX11::ivb_update(const void* data, const urender::com_unknown_ptr& vb, u32 size)
{
	_vbib_update(data, vb, size);
}

// Ported from cbackend_DX11::iib_create (0x18010dc50)
urender::com_unknown_ptr cbackend_DX11::iib_create(u32 byte_size)
{
	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = byte_size;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	gtl::intrusive_ptr_com<ID3D11Buffer> gpu_ib;
	R_CHK(p_device->CreateBuffer(&desc, nullptr, gpu_ib.put()));
	return urender::com_unknown_ptr(gpu_ib.get());
}

// Ported from cbackend_DX11::mib_create (0x18010db50)
urender::com_unknown_ptr cbackend_DX11::mib_create(u32 byte_size)
{
	urender::com_unknown_ptr gpu_ib = iib_create(byte_size);

	D3D11_BUFFER_DESC cpu_desc{};
	cpu_desc.ByteWidth = byte_size;
	cpu_desc.Usage = D3D11_USAGE_STAGING;
	cpu_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE | D3D11_CPU_ACCESS_READ;

	gtl::intrusive_ptr_com<ID3D11Buffer> cpu_ib;
	R_CHK(p_device->CreateBuffer(&cpu_desc, nullptr, cpu_ib.put()));
	R_CHK(static_cast<ID3D11DeviceChild*>(gpu_ib.get())->SetPrivateDataInterface(gpu_cpu_ib_guid, cpu_ib.get()));
	return gpu_ib;
}

// Ported from cbackend_DX11::mib_lock (0x180115730)
void* cbackend_DX11::mib_lock(const urender::com_unknown_ptr& ib, D3D11_MAP map_type)
{
	ID3D11Buffer* cpu_ib = nullptr;
	u32 data_size = sizeof(cpu_ib);
	R_CHK(static_cast<ID3D11DeviceChild*>(ib.get())->GetPrivateData(gpu_cpu_ib_guid, &data_size, &cpu_ib));
	R_ASSERT2(data_size == sizeof(cpu_ib) && cpu_ib, "data_size == sizeof(cpu_ib) && cpu_ib");
	const ULONG rc = cpu_ib->Release();
	R_ASSERT2(rc == 1, "rc == 1");

	backend_lock.lock();
	D3D11_MAPPED_SUBRESOURCE subres{};
	R_CHK(p_context->Map(cpu_ib, 0, map_type, 0, &subres));
	return subres.pData;
}

// Ported from cbackend_DX11::mib_lock (0x18010dd10)
void* cbackend_DX11::mib_lock(const urender::com_unknown_ptr& ib)
{
	return mib_lock(ib, D3D11_MAP_WRITE);
}

// Ported from cbackend_DX11::mib_unlock (0x180115a60)
void cbackend_DX11::mib_unlock(const urender::com_unknown_ptr& ib, D3D11_MAP map_type, u32 offset, u32 size)
{
	ID3D11Buffer* cpu_ib = nullptr;
	u32 data_size = sizeof(cpu_ib);
	R_CHK(static_cast<ID3D11DeviceChild*>(ib.get())->GetPrivateData(gpu_cpu_ib_guid, &data_size, &cpu_ib));
	R_ASSERT2(data_size == sizeof(cpu_ib) && cpu_ib, "data_size == sizeof(cpu_ib) && cpu_ib");
	const ULONG rc = cpu_ib->Release();
	R_ASSERT2(rc == 1, "rc == 1");

	p_context->Unmap(cpu_ib, 0);
	backend_lock.unlock();

	if (map_type == D3D11_MAP_WRITE)
	{
		backend_lock.lock();
		if (size)
		{
			D3D11_BOX box{};
			box.left = offset;
			box.right = offset + size;
			box.top = 0;
			box.bottom = 1;
			box.front = 0;
			box.back = 1;
			p_context->CopySubresourceRegion(static_cast<ID3D11Resource*>(ib.get()), 0, offset, 0, 0, cpu_ib, 0, &box);
		}
		else
		{
			R_ASSERT2(offset == 0, "updated_pos == 0");
			p_context->CopyResource(static_cast<ID3D11Resource*>(ib.get()), cpu_ib);
		}
		backend_lock.unlock();
	}
}

// Ported from cbackend_DX11::mib_unlock (0x18010dd30)
void cbackend_DX11::mib_unlock(const urender::com_unknown_ptr& ib, u32 offset, u32 size)
{
	mib_unlock(ib, D3D11_MAP_WRITE, offset, size);
}

// Ported from cbackend_DX11::iib_update (0x18010dd60)
void cbackend_DX11::iib_update(const void* data, const urender::com_unknown_ptr& ib, u32 size)
{
	_vbib_update(data, ib, size);
}

// Ported from cbackend_DX11::create_immutable_vb (0x18010dd70)
urender::com_unknown_ptr cbackend_DX11::create_immutable_vb(u32 size, const void* data, int /*flag*/)
{
	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = size;
	desc.Usage = D3D11_USAGE_IMMUTABLE;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

	D3D11_SUBRESOURCE_DATA init_data{};
	init_data.pSysMem = data;

	gtl::intrusive_ptr_com<ID3D11Buffer> vb;
	R_CHK(p_device->CreateBuffer(&desc, &init_data, vb.put()));
	return urender::com_unknown_ptr(vb.get());
}

// Ported from cbackend_DX11::create_immutable_ib (0x18010de40)
urender::com_unknown_ptr cbackend_DX11::create_immutable_ib(u32 size, const void* data, int /*flag*/)
{
	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = size;
	desc.Usage = D3D11_USAGE_IMMUTABLE;
	desc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA init_data{};
	init_data.pSysMem = data;

	gtl::intrusive_ptr_com<ID3D11Buffer> ib;
	R_CHK(p_device->CreateBuffer(&desc, &init_data, ib.put()));
	return urender::com_unknown_ptr(ib.get());
}

// Ported from cbackend_DX11::readback_vbib (0x1801122b0)
void cbackend_DX11::readback_vbib(
	fastdelegate::FastDelegate<void(const void*, const void*, const void*)> cb,
	const void* ctx,
	const urender::com_unknown_ptr& vb,
	const urender::com_unknown_ptr& ib)
{
	void* ib_ptr = mib_lock(ib, D3D11_MAP_READ);
	void* vb_ptr = mvb_lock(vb, D3D11_MAP_READ);
	cb(vb_ptr, ib_ptr, ctx);
	mib_unlock(ib, D3D11_MAP_READ, 0, 0);
	mvb_unlock(vb, D3D11_MAP_READ, 0, 0);
}

// ============================================================================
// Pixel Formats & Textures
// ============================================================================

// Ported from cbackend_DX11::pformat_translate (0x18010f250)
u32 cbackend_DX11::pformat_translate(pformat::type fmt)
{
	switch (static_cast<u32>(fmt))
	{
	case 0:  return DXGI_FORMAT_BC1_UNORM;
	case 1:  return DXGI_FORMAT_BC3_UNORM;
	case 2:  return DXGI_FORMAT_R8G8B8A8_UNORM;
	case 3:  return DXGI_FORMAT_R8G8B8A8_SNORM;
	case 4:  return DXGI_FORMAT_R8G8_UNORM;
	case 6:  return DXGI_FORMAT_R24G8_TYPELESS;
	case 7:  return DXGI_FORMAT_R32_TYPELESS;
	case 8:
	case 16:
	case 22: return DXGI_FORMAT_R32_FLOAT;
	case 9:  return DXGI_FORMAT_R16G16B16A16_FLOAT;
	case 11: return DXGI_FORMAT_A8_UNORM;
	case 13: return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	case 17: return DXGI_FORMAT_R16G16_UINT;
	case 21: return DXGI_FORMAT_R8_UNORM;
	default:
		NODEFAULT;
		return 0xFFFFFFFFu;
	}
}

bool cbackend_DX11::is_dxt1_format(DXGI_FORMAT fmt)
{
	return fmt == DXGI_FORMAT_BC1_UNORM || fmt == DXGI_FORMAT_BC1_UNORM_SRGB;
}

bool cbackend_DX11::is_dxt5_format(DXGI_FORMAT fmt)
{
	return fmt == DXGI_FORMAT_BC3_UNORM || fmt == DXGI_FORMAT_BC3_UNORM_SRGB;
}

bool cbackend_DX11::is_dxt_format(DXGI_FORMAT fmt)
{
	return is_dxt1_format(fmt) || is_dxt5_format(fmt);
}

bool cbackend_DX11::is_2d_texture(ID3D11Resource* res)
{
	R_ASSERT2(res, "d3d11_resource");
	D3D11_RESOURCE_DIMENSION dim = D3D11_RESOURCE_DIMENSION_UNKNOWN;
	res->GetType(&dim);
	return dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D;
}

// Ported from cbackend_DX11::_surf_bytesize (0x180118ae0)
u32 cbackend_DX11::_surf_bytesize(DXGI_FORMAT fmt, u32 w, u32 h)
{
	if (static_cast<u32>(fmt) == pformat_translate(pformat::_DXT1))
		return (_max(static_cast<int>(w), 4) * _max(static_cast<int>(h), 4)) / 2;

	if (static_cast<u32>(fmt) == pformat_translate(pformat::_DXT5))
		return static_cast<u32>(_max(static_cast<int>(w), 4) * _max(static_cast<int>(h), 4));

	if (static_cast<u32>(fmt) == pformat_translate(pformat::_1xU8n))
		return w * h;

	if (static_cast<u32>(fmt) == pformat_translate(pformat::_4xU8n)
		|| static_cast<u32>(fmt) == pformat_translate(pformat::_4xU8n_sRGB))
	{
		return 4u * w * h;
	}

	NODEFAULT;
	return 0xFFFFFFFFu;
}

// Ported from cbackend_DX11::create_mutable_texture (0x18010df10)
urender::com_unknown_ptr cbackend_DX11::create_mutable_texture(pformat::type fmt, _vec4<int>& dims, const void* data)
{
	const DXGI_FORMAT dxgi_fmt = static_cast<DXGI_FORMAT>(pformat_translate(fmt));
	gtl::intrusive_ptr_com<ID3D11ShaderResourceView> srv;

	if (data)
	{
		const bool is_spec = is_special_texture_format(dxgi_fmt);
		u32 pitch = 0;
		u32 face_pitch = 0;

		if (is_dxt5_format(dxgi_fmt))
		{
			pitch = 16u * static_cast<u32>(dims.x / 4);
			face_pitch = pitch * static_cast<u32>(dims.y / 4);
		}
		else if (is_spec)
		{
			const u32 bytes = _surf_bytesize(dxgi_fmt, static_cast<u32>(dims.x), static_cast<u32>(dims.y));
			NODEFAULT;
			pitch = 4u * (bytes / static_cast<u32>(dims.y));
		}
		else
		{
			const u32 fmt_size = pformat_bytesize(fmt);
			R_ASSERT2(fmt_size > 0, "format_size > 0");
			pitch = fmt_size * static_cast<u32>(dims.x);
			face_pitch = pitch * static_cast<u32>(dims.y);
		}

		R_ASSERT2(pitch > 0, "pitch > 0");

		if (dims.z != -6 && dims.z > 1)
		{
			debug::fatal("implement this!!!");
			return urender::com_unknown_ptr();
		}

		const u8* src_bytes = static_cast<const u8*>(data);
		if (dims.y == 1)
		{
			D3D11_TEXTURE1D_DESC desc1d{};
			desc1d.Width = static_cast<u32>(dims.x);
			desc1d.MipLevels = 1;
			desc1d.ArraySize = 1;
			desc1d.Format = dxgi_fmt;
			desc1d.Usage = D3D11_USAGE_DEFAULT;
			desc1d.BindFlags = D3D11_BIND_SHADER_RESOURCE;

			u8* reordered = nullptr;
			const u8* payload = src_bytes;
			if (dxgi_fmt == DXGI_FORMAT_R8G8B8A8_UNORM || dxgi_fmt == DXGI_FORMAT_R8G8B8A8_SNORM)
			{
				R_ASSERT2(!is_spec, "!is_spec_format");
				const u32 total = 4u * static_cast<u32>(dims.x);
				reordered = r_alloc_arr<u8>(total);
				copy_bgra_to_rgba(src_bytes, reordered, total);
				payload = reordered;
			}

			D3D11_SUBRESOURCE_DATA init_data{};
			init_data.pSysMem = payload;
			init_data.SysMemPitch = pitch;

			gtl::intrusive_ptr_com<ID3D11Texture1D> tex1d;
			R_CHK(p_device->CreateTexture1D(&desc1d, &init_data, tex1d.put()));
			R_CHK(p_device->CreateShaderResourceView(tex1d.get(), nullptr, srv.put()));
			R_CHK(srv->SetPrivateDataInterface(texture_sview_guid, tex1d.get()));

			if (reordered)
				r_free_mem(reordered);
		}
		else
		{
			D3D11_TEXTURE2D_DESC desc2d{};
			desc2d.Width = static_cast<u32>(dims.x);
			desc2d.Height = static_cast<u32>(dims.y);
			desc2d.MipLevels = 1;
			desc2d.ArraySize = (dims.z == -6) ? 6u : 1u;
			desc2d.Format = dxgi_fmt;
			desc2d.SampleDesc.Count = 1;
			desc2d.Usage = D3D11_USAGE_DEFAULT;
			desc2d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			desc2d.MiscFlags = (dims.z == -6) ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0u;

			u8* reordered = nullptr;
			const u8* payload = src_bytes;
			if (dxgi_fmt == DXGI_FORMAT_R8G8B8A8_UNORM || dxgi_fmt == DXGI_FORMAT_R8G8B8A8_SNORM)
			{
				R_ASSERT2(!is_spec, "!is_spec_format");
				const u32 total = 4u * static_cast<u32>(dims.x) * static_cast<u32>(dims.y) * desc2d.ArraySize;
				reordered = r_alloc_arr<u8>(total);
				copy_bgra_to_rgba(src_bytes, reordered, total);
				payload = reordered;
			}
			R_ASSERT2(payload, "reordered_data");

			D3D11_SUBRESOURCE_DATA init_data[6]{};
			init_data[0].pSysMem = payload;
			init_data[0].SysMemPitch = pitch;
			if (dims.z == -6)
			{
				R_ASSERT2(face_pitch > 0, "face_pitch > 0");
				for (u32 face = 1; face < 6u; ++face)
				{
					init_data[face].pSysMem = payload + face * face_pitch;
					init_data[face].SysMemPitch = pitch;
				}
			}

			gtl::intrusive_ptr_com<ID3D11Texture2D> tex2d;
			R_CHK(p_device->CreateTexture2D(&desc2d, init_data, tex2d.put()));
			R_CHK(p_device->CreateShaderResourceView(tex2d.get(), nullptr, srv.put()));
			R_CHK(srv->SetPrivateDataInterface(texture_sview_guid, tex2d.get()));

			if (reordered)
				r_free_mem(reordered);
		}
		return urender::com_unknown_ptr(srv.get());
	}

	if (dims.z > 1)
	{
		D3D11_TEXTURE3D_DESC desc3d{};
		desc3d.Width = static_cast<u32>(dims.x);
		desc3d.Height = static_cast<u32>(dims.y);
		desc3d.Depth = static_cast<u32>(dims.z);
		desc3d.MipLevels = (dims.w == 0) ? 1u : 0u;
		desc3d.Format = dxgi_fmt;
		desc3d.Usage = D3D11_USAGE_DEFAULT;
		desc3d.BindFlags = D3D11_BIND_SHADER_RESOURCE;

		gtl::intrusive_ptr_com<ID3D11Texture3D> tex3d;
		R_CHK(p_device->CreateTexture3D(&desc3d, nullptr, tex3d.put()));
		R_CHK(p_device->CreateShaderResourceView(tex3d.get(), nullptr, srv.put()));
		R_CHK(srv->SetPrivateDataInterface(texture_sview_guid, tex3d.get()));
	}
	else
	{
		D3D11_TEXTURE2D_DESC desc2d{};
		desc2d.Width = static_cast<u32>(dims.x);
		desc2d.Height = static_cast<u32>(dims.y);
		desc2d.MipLevels = (dims.w == 0) ? 1u : 0u;
		desc2d.ArraySize = (dims.z == -6) ? 6u : 1u;
		desc2d.Format = dxgi_fmt;
		desc2d.SampleDesc.Count = 1;
		desc2d.Usage = D3D11_USAGE_DEFAULT;
		desc2d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		desc2d.MiscFlags = (dims.z == -6) ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0u;

		gtl::intrusive_ptr_com<ID3D11Texture2D> tex2d;
		R_CHK(p_device->CreateTexture2D(&desc2d, nullptr, tex2d.put()));
		R_CHK(p_device->CreateShaderResourceView(tex2d.get(), nullptr, srv.put()));
		R_CHK(srv->SetPrivateDataInterface(texture_sview_guid, tex2d.get()));
	}

	return urender::com_unknown_ptr(srv.get());
}

// Ported from cbackend_DX11::create_renderable_tex (0x18010e8e0)
pair<urender::com_unknown_ptr, urender::com_unknown_ptr> cbackend_DX11::create_renderable_tex(pformat::type u_format, _vec3<int>& dims)
{
	pair<urender::com_unknown_ptr, urender::com_unknown_ptr> result;

	const bool new_srv = is_lockable_pformat(u_format) == 0;
	const DXGI_FORMAT fmt = static_cast<DXGI_FORMAT>(pformat_translate(u_format));
	const u32 srv_flag = new_srv ? D3D11_BIND_SHADER_RESOURCE : 0u;

	if (dims.z > 1)
	{
		D3D11_TEXTURE3D_DESC desc3d{};
		desc3d.Width = static_cast<u32>(dims.x);
		desc3d.Height = static_cast<u32>(dims.y);
		desc3d.Depth = static_cast<u32>(dims.z);
		desc3d.MipLevels = 1;
		desc3d.Format = fmt;
		desc3d.Usage = D3D11_USAGE_DEFAULT;
		desc3d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;

		gtl::intrusive_ptr_com<ID3D11Texture3D> texture;
		R_CHK(p_device->CreateTexture3D(&desc3d, nullptr, texture.put()));

		D3D11_SHADER_RESOURCE_VIEW_DESC sr_desc{};
		sr_desc.Format = fmt;
		sr_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D;
		sr_desc.Texture3D.MostDetailedMip = 0;
		sr_desc.Texture3D.MipLevels = 1;

		gtl::intrusive_ptr_com<ID3D11ShaderResourceView> srv;
		R_CHK(p_device->CreateShaderResourceView(texture.get(), &sr_desc, srv.put()));
		R_CHK(srv->SetPrivateDataInterface(texture_sview_guid2, texture.get()));

		D3D11_RENDER_TARGET_VIEW_DESC rt_desc{};
		rt_desc.Format = fmt;
		rt_desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE3D;
		rt_desc.Texture3D.MipSlice = 0;
		rt_desc.Texture3D.FirstWSlice = 0;
		rt_desc.Texture3D.WSize = 0xFFFFFFFFu;

		gtl::intrusive_ptr_com<ID3D11RenderTargetView> rtv;
		R_CHK(p_device->CreateRenderTargetView(texture.get(), &rt_desc, rtv.put()));
		R_CHK(rtv->SetPrivateDataInterface(texture_rtview_guid, texture.get()));

		result.first = srv.get();
		result.second = rtv.get();
		return result;
	}

	const bool is_ds = is_depth_stencil_typeless(fmt);
	const u32 bind_flags = srv_flag | (is_ds ? D3D11_BIND_DEPTH_STENCIL : D3D11_BIND_RENDER_TARGET);
	const bool is_array = (static_cast<u32>(u_format) == 21u || static_cast<u32>(u_format) == 22u);

	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = static_cast<u32>(dims.x);
	desc.Height = static_cast<u32>(dims.y);
	desc.MipLevels = 1;
	desc.ArraySize = is_array ? 16u : 1u;
	desc.Format = fmt;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = bind_flags;

	gtl::intrusive_ptr_com<ID3D11Texture2D> buffer;
	R_CHK(p_device->CreateTexture2D(&desc, nullptr, buffer.put()));

	D3D11_DEPTH_STENCIL_VIEW_DESC depth_desc{};
	D3D11_DEPTH_STENCIL_VIEW_DESC* depth_desc_ptr = nullptr;
	D3D11_SHADER_RESOURCE_VIEW_DESC shader_desc{};
	D3D11_SHADER_RESOURCE_VIEW_DESC* shader_desc_ptr = nullptr;

	if (is_ds && (bind_flags & D3D11_BIND_DEPTH_STENCIL))
	{
		R_ASSERT2(new_srv, "new_srv");
		if (fmt == DXGI_FORMAT_R32_TYPELESS)
		{
			depth_desc.Format = DXGI_FORMAT_D32_FLOAT;
			shader_desc.Format = DXGI_FORMAT_R32_FLOAT;
		}
		else if (fmt == DXGI_FORMAT_R32G8X24_TYPELESS)
		{
			depth_desc.Format = DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
			shader_desc.Format = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
		}
		else
		{
			depth_desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
			shader_desc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
		}
		depth_desc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
		depth_desc.Texture2D.MipSlice = 0;
		depth_desc_ptr = &depth_desc;

		shader_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		shader_desc.Texture2D.MostDetailedMip = 0;
		shader_desc.Texture2D.MipLevels = 1;
		shader_desc_ptr = &shader_desc;
	}
	else if (is_array)
	{
		R_ASSERT2(new_srv, "new_srv");
		R_ASSERT2(
			desc.Format == DXGI_FORMAT_R32_FLOAT || desc.Format == DXGI_FORMAT_R8_UNORM,
			"desc.Format == DXGI_FORMAT_R32_FLOAT || desc.Format == DXGI_FORMAT_R8_UNORM");
		shader_desc.Format = desc.Format;
		shader_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
		shader_desc.Texture2DArray.MostDetailedMip = 0;
		shader_desc.Texture2DArray.MipLevels = 1;
		shader_desc.Texture2DArray.FirstArraySlice = 0;
		shader_desc.Texture2DArray.ArraySize = 16;
		shader_desc_ptr = &shader_desc;
	}
	else if (static_cast<u32>(u_format) == 17u)
	{
		R_ASSERT2(new_srv, "new_srv");
		R_ASSERT2(
			desc.Format == DXGI_FORMAT_R16G16_UINT && fmt == DXGI_FORMAT_R16G16_UINT,
			"desc.Format == DXGI_FORMAT_R16G16_UINT && fmt == DXGI_FORMAT_R16G16_UINT");
		shader_desc.Format = DXGI_FORMAT_R16G16_UINT;
		shader_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		shader_desc.Texture2D.MostDetailedMip = 0;
		shader_desc.Texture2D.MipLevels = 1;
		shader_desc_ptr = &shader_desc;
	}

	gtl::intrusive_ptr_com<ID3D11ShaderResourceView> srv;
	if (new_srv)
	{
		R_CHK(p_device->CreateShaderResourceView(buffer.get(), shader_desc_ptr, srv.put()));
		R_CHK(srv->SetPrivateDataInterface(texture_sview_guid2, buffer.get()));
	}

	gtl::intrusive_ptr_com<ID3D11View> second_view;
	if (bind_flags & D3D11_BIND_DEPTH_STENCIL)
	{
		gtl::intrusive_ptr_com<ID3D11DepthStencilView> dsv;
		R_CHK(p_device->CreateDepthStencilView(buffer.get(), depth_desc_ptr, dsv.put()));
		R_CHK(dsv->SetPrivateDataInterface(texture_dsview_guid, buffer.get()));
		second_view = dsv.get();
	}
	else
	{
		D3D11_RENDER_TARGET_VIEW_DESC rtv_desc{};
		rtv_desc.Format = fmt;
		rtv_desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
		if (is_array)
		{
			R_ASSERT2(
				rtv_desc.Format == DXGI_FORMAT_R32_FLOAT || rtv_desc.Format == DXGI_FORMAT_R8_UNORM,
				"rtv_desc.Format == DXGI_FORMAT_R32_FLOAT || rtv_desc.Format == DXGI_FORMAT_R8_UNORM");
			rtv_desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
			rtv_desc.Texture2DArray.MipSlice = 0;
			rtv_desc.Texture2DArray.FirstArraySlice = 0;
			rtv_desc.Texture2DArray.ArraySize = 16;
		}

		gtl::intrusive_ptr_com<ID3D11RenderTargetView> rtv;
		R_CHK(p_device->CreateRenderTargetView(buffer.get(), &rtv_desc, rtv.put()));
		R_CHK(rtv->SetPrivateDataInterface(texture_rtview_guid, buffer.get()));
		second_view = rtv.get();

		if (p_context)
		{
			static const float kZeroColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			p_context->ClearRenderTargetView(rtv.get(), kZeroColor);
		}
	}

	if (is_lockable_pformat(u_format) || static_cast<u32>(u_format) == 17u)
	{
		gtl::intrusive_ptr_com<ID3D11Texture2D> st_t =
			create_staging_texture(_vec2<int>{ dims.x, dims.y }, true, false, desc);
		R_ASSERT2(second_view, "second_view");
		R_CHK(second_view->SetPrivateDataInterface(GUID_lockable_rt, st_t.get()));
	}

	result.first = srv.get();
	result.second = second_view.get();
	return result;
}

// Ported from cbackend_DX11::create_staging_texture (0x180117db0)
gtl::intrusive_ptr_com<ID3D11Texture2D> cbackend_DX11::create_staging_texture(
	_vec2<int> sizes,
	bool managed,
	bool writable,
	const D3D11_TEXTURE2D_DESC& src_desc)
{
	D3D11_TEXTURE2D_DESC desc = src_desc;
	const bool is_dxt = is_dxt_format(desc.Format);
	R_ASSERT2(is_dxt ? (sizes.x >= 4 || sizes.y >= 4) : true, "is_dxt ? (sizes.x >= 4 || sizes.y >= 4) : true");

	desc.BindFlags = 0;
	desc.MiscFlags = 0;
	desc.CPUAccessFlags = writable ? D3D11_CPU_ACCESS_WRITE : D3D11_CPU_ACCESS_READ;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Width = static_cast<u32>(sizes.x);
	desc.Height = static_cast<u32>(sizes.y);
	desc.Usage = managed ? D3D11_USAGE_STAGING : D3D11_USAGE_DEFAULT;

	gtl::intrusive_ptr_com<ID3D11Texture2D> ret;
	R_CHK(p_device->CreateTexture2D(&desc, nullptr, ret.put()));
	return ret;
}

// Ported from cbackend_DX11::create_staging_texture (0x180117f10)
gtl::intrusive_ptr_com<ID3D11Texture2D> cbackend_DX11::create_staging_texture(
	_vec2<int> sizes,
	bool managed,
	bool writable,
	DXGI_FORMAT fmt)
{
	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = static_cast<u32>(sizes.x);
	desc.Height = static_cast<u32>(sizes.y);
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = fmt;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	return create_staging_texture(sizes, managed, writable, desc);
}

// Ported from cbackend_DX11::copy_resource (0x18010f370)
void cbackend_DX11::copy_resource(const urender::com_unknown_ptr& src, const urender::com_unknown_ptr& dst)
{
	if (src.get() == dst.get())
	{
		ID3D11Texture2D* cpu_texture = nullptr;
		u32 cpu_data_size = sizeof(cpu_texture);
		R_CHK(static_cast<ID3D11DeviceChild*>(src.get())->GetPrivateData(GUID_lockable_rt, &cpu_data_size, &cpu_texture));

		ID3D11Texture2D* gpu_texture = nullptr;
		u32 gpu_data_size = sizeof(gpu_texture);
		R_CHK(static_cast<ID3D11DeviceChild*>(src.get())->GetPrivateData(texture_rtview_guid, &gpu_data_size, &gpu_texture));

		backend_DX11.p_context->CopyResource(cpu_texture, gpu_texture);
		if (cpu_texture)
			cpu_texture->Release();
		if (gpu_texture)
			gpu_texture->Release();
	}
	else
	{
		debug::fatal("WTF?!!!");
	}
}

// Ported from cbackend_DX11::load_surface_from_RAM (0x18010f460)
void cbackend_DX11::load_surface_from_RAM(const urender::com_unknown_ptr& dest_srv, u32 mip, u32 slice, const void* data, u32 /*pitch*/)
{
	R_ASSERT2(dest_srv, "dest_srv");
	ID3D11ShaderResourceView* srv = static_cast<ID3D11ShaderResourceView*>(dest_srv.get());
	srv->AddRef();

	ID3D11Resource* resource = nullptr;
	srv->GetResource(&resource);
	R_ASSERT2(resource, "resource");

	if (is_2d_texture(resource))
	{
		ID3D11Texture2D* tex2d = static_cast<ID3D11Texture2D*>(resource);
		D3D11_TEXTURE2D_DESC t_desc{};
		tex2d->GetDesc(&t_desc);

		int mip_w = static_cast<int>(t_desc.Width >> mip);
		int mip_h = static_cast<int>(t_desc.Height >> mip);
		if (is_dxt_format(t_desc.Format))
		{
			mip_w = _max(mip_w, 4);
			mip_h = _max(mip_h, 4);
		}

		u32 row_pitch = 0;
		const void* payload = data;
		u8* scratch_rgba = nullptr;

		if (is_dxt1_format(t_desc.Format))
		{
			row_pitch = 8u * static_cast<u32>(mip_w / 4);
		}
		else if (is_dxt5_format(t_desc.Format))
		{
			row_pitch = 16u * static_cast<u32>(mip_w / 4);
		}
		else
		{
			const u32 texel_count = static_cast<u32>(mip_w * mip_h);
			row_pitch = 4u * static_cast<u32>(mip_w);
			scratch_rgba = static_cast<u8*>(_alloca(texel_count * 4u));
			copy_bgra_to_rgba(static_cast<const u8*>(data), scratch_rgba, texel_count * 4u);
			payload = scratch_rgba;
		}

		backend_lock.lock();
		p_context->UpdateSubresource(
			tex2d,
			mip + t_desc.MipLevels * slice,
			nullptr,
			payload,
			row_pitch,
			0);
		const ULONG rc = resource->Release();
		R_ASSERT2(rc == 1, "rc == 1");
	}
	else
	{
		ID3D11Texture3D* tex3d = static_cast<ID3D11Texture3D*>(resource);
		D3D11_TEXTURE3D_DESC t_desc{};
		tex3d->GetDesc(&t_desc);
		R_ASSERT2(t_desc.MipLevels == 1 && mip == 0, "(1==t_desc.MipLevels) && (0==mip_level_idx)");
		R_ASSERT2(!is_dxt1_format(t_desc.Format) && !is_dxt5_format(t_desc.Format), "!is_dxt1_format(t_desc.Format) && !is_dxt5_format(t_desc.Format)");

		backend_lock.lock();
		p_context->UpdateSubresource(tex3d, mip, nullptr, data, 4u * t_desc.Width, 0);
		const ULONG rc = resource->Release();
		R_ASSERT2(rc == 1, "rc == 1");
	}

	backend_lock.unlock();
	srv->Release();
}

// Ported from cbackend_DX11::load_surface_from_surface (0x18010f8e0)
void cbackend_DX11::load_surface_from_surface(
	const urender::com_unknown_ptr& dst_srv,
	u32 dst_sub,
	const urender::com_unknown_ptr& src_srv,
	u32 src_sub,
	bool exchange)
{
	R_ASSERT2(dst_srv && src_srv, "dst_srv && src_srv");

	ID3D11Resource* dst_resource = nullptr;
	ID3D11Resource* src_resource = nullptr;
	static_cast<ID3D11ShaderResourceView*>(dst_srv.get())->GetResource(&dst_resource);
	static_cast<ID3D11ShaderResourceView*>(src_srv.get())->GetResource(&src_resource);
	R_ASSERT2(dst_resource && src_resource, "dst_resource && src_resource");
	R_ASSERT2(is_2d_texture(src_resource) && is_2d_texture(dst_resource), "is_2d_texture(src_resource) && is_2d_texture(dst_resource)");

	ID3D11Texture2D* tex_src = static_cast<ID3D11Texture2D*>(src_resource);
	ID3D11Texture2D* tex_dst = static_cast<ID3D11Texture2D*>(dst_resource);

	D3D11_TEXTURE2D_DESC src_desc{};
	D3D11_TEXTURE2D_DESC dst_desc{};
	tex_src->GetDesc(&src_desc);
	tex_dst->GetDesc(&dst_desc);

	R_ASSERT2(src_desc.Format == dst_desc.Format, "src_desc.Format == dst_desc.Format");
	R_ASSERT2(is_dxt_format(src_desc.Format), "is_dxt_format(src_desc.Format)");

	int src_w = static_cast<int>(src_desc.Width >> src_sub);
	int src_h = static_cast<int>(src_desc.Height >> src_sub);
	if (is_dxt_format(src_desc.Format))
	{
		src_w = _max(src_w, 4);
		src_h = _max(src_h, 4);
	}

	int dst_w = static_cast<int>(dst_desc.Width >> dst_sub);
	int dst_h = static_cast<int>(dst_desc.Height >> dst_sub);
	if (is_dxt_format(dst_desc.Format))
	{
		dst_w = _max(dst_w, 4);
		dst_h = _max(dst_h, 4);
	}

	R_ASSERT2(src_w == dst_w, "src_mip_sizes.x == dst_mip_sizes.x");
	R_ASSERT2(src_h == dst_h, "src_mip_sizes.y == dst_mip_sizes.y");

	backend_lock.lock();
	if (exchange)
	{
		ID3D11Texture2D* swaper = is_dxt1_format(src_desc.Format) ? _dxt1_swaper.get() : _dxt5_swaper.get();
		const u32 swaper_sub = src_sub - src_desc.MipLevels + 12u;
		p_context->CopySubresourceRegion(swaper, swaper_sub, 0, 0, 0, tex_dst, dst_sub, nullptr);
		p_context->CopySubresourceRegion(tex_dst, dst_sub, 0, 0, 0, tex_src, src_sub, nullptr);
		p_context->CopySubresourceRegion(tex_src, src_sub, 0, 0, 0, swaper, swaper_sub, nullptr);
	}
	else
	{
		p_context->CopySubresourceRegion(tex_dst, dst_sub, 0, 0, 0, tex_src, src_sub, nullptr);
	}
	backend_lock.unlock();

	R_ASSERT2(dst_resource->Release() == 1, "rc == 1");
	R_ASSERT2(src_resource->Release() == 1, "rc == 1");
}

// Ported from cbackend_DX11::load_surface_partial (0x18010fe50)
u32 cbackend_DX11::load_surface_partial(
	const urender::com_unknown_ptr& dest_srv,
	u32 face,
	u32 level,
	void* const data,
	u32 data_size,
	u32 offset)
{
	backend_lock.lock();
	R_ASSERT2(face < 6u, "face < 6");
	R_ASSERT2(dest_srv, "dest_srv");

	ID3D11Resource* resource = nullptr;
	static_cast<ID3D11ShaderResourceView*>(dest_srv.get())->GetResource(&resource);
	R_ASSERT2(resource, "resource");

	ID3D11Texture2D* tex2d = static_cast<ID3D11Texture2D*>(resource);
	D3D11_TEXTURE2D_DESC t_desc{};
	tex2d->GetDesc(&t_desc);

	const bool is_cube = (t_desc.MiscFlags & D3D11_RESOURCE_MISC_TEXTURECUBE) != 0;
	R_ASSERT2(!is_cube || t_desc.ArraySize == 6u, "!is_cube_t || t_desc.ArraySize == 6");
	R_ASSERT2(is_cube || t_desc.ArraySize == 1u, "is_cube_t || t_desc.ArraySize == 1");

	const u32 slice = is_cube ? face : 0u;
	_vec2<int> sizes{ static_cast<int>(t_desc.Width >> level), static_cast<int>(t_desc.Height >> level) };
	if (is_dxt_format(t_desc.Format))
	{
		sizes.x = _max(sizes.x, 4);
		sizes.y = _max(sizes.y, 4);
	}

	const u32 mip_size = _surf_bytesize(t_desc.Format, static_cast<u32>(sizes.x), static_cast<u32>(sizes.y));
	u32 copying_size = data_size;
	if (mip_size - offset < data_size)
		copying_size = mip_size - offset;

	const bool update_mip = (offset + copying_size == mip_size);
	const bool full_mip = update_mip && (offset == 0);

	if (full_mip)
	{
		const ULONG rc = resource->Release();
		R_ASSERT2(rc == 1, "rc == 1");
		resource = nullptr;
		tex2d = nullptr;
		if (update_mip)
			load_surface_from_RAM(dest_srv, level, face, data, copying_size);
		backend_lock.unlock();
		return copying_size;
	}

	gtl::intrusive_ptr_com<ID3D11Texture2D> st_t;
	u32 priv_data_size = sizeof(ID3D11Texture2D*);
	HRESULT priv_hr = tex2d->GetPrivateData(staging_t_guid, &priv_data_size, st_t.put());
	if (st_t)
	{
		D3D11_TEXTURE2D_DESC st_desc{};
		st_t->GetDesc(&st_desc);
		if (st_desc.Width != static_cast<u32>(sizes.x) || st_desc.Height != static_cast<u32>(sizes.y))
		{
			R_ASSERT2(get_ref_count11(st_t.get()) == 2, "get_ref_count11(st_t) == 2");
			tex2d->SetPrivateData(staging_t_guid, 0, nullptr);
			R_ASSERT2(get_ref_count11(st_t.get()) == 1, "get_ref_count11(st_t) == 1");
			st_t.reset();
			priv_hr = E_FAIL;
		}
	}

	if (!st_t)
	{
		R_ASSERT2(!update_mip || (copying_size == mip_size), "!update_mip || (coping_size == mip_size)");
		R_ASSERT2(FAILED(priv_hr), "FAILED(_hr)");
		st_t = create_staging_texture(sizes, true, true, t_desc);
		R_CHK(tex2d->SetPrivateDataInterface(staging_t_guid, st_t.get()));
	}
	else
	{
		R_CHK(priv_hr);
		R_ASSERT2(priv_data_size == sizeof(ID3D11Texture2D*), "priv_data_size == sizeof(st_t)");
	}

	R_ASSERT2(st_t, "st_t");
	R_ASSERT2(get_ref_count11(st_t.get()) == 2, "get_ref_count11(st_t) == 2");

	D3D11_MAPPED_SUBRESOURCE rect{};
	R_CHK(p_context->Map(st_t.get(), 0, D3D11_MAP_WRITE, 0, &rect));

	u32 block_w = static_cast<u32>(sizes.x);
	u32 block_h = static_cast<u32>(sizes.y);
	u32 block_size = 0;

	R_ASSERT2(t_desc.Format != DXGI_FORMAT_R8G8B8A8_SNORM, "t_desc.Format != DXGI_FORMAT_R8G8B8A8_SNORM");
	if (is_dxt1_format(t_desc.Format))
	{
		R_ASSERT2((block_w % 4) == 0, "(sizes.x % 4) == 0");
		R_ASSERT2((block_h % 4) == 0, "(sizes.y % 4) == 0");
		block_w /= 4;
		block_h /= 4;
		block_size = 8;
	}
	else if (is_dxt5_format(t_desc.Format))
	{
		R_ASSERT2((block_w % 4) == 0, "(sizes.x % 4) == 0");
		R_ASSERT2((block_h % 4) == 0, "(sizes.y % 4) == 0");
		block_w /= 4;
		block_h /= 4;
		block_size = 16;
	}
	else if (t_desc.Format == DXGI_FORMAT_A8_UNORM)
	{
		block_size = 1;
	}
	else if (t_desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM)
	{
		block_size = 4;
	}
	else
	{
		block_w = 0;
		block_h = 0;
		NODEFAULT;
	}

	R_ASSERT2((copying_size % block_size) == 0 && (offset == 0 || (offset % block_size) == 0),
		"coping_size % block_size == 0 && (offset == 0 || offset % block_size==0)");

	const u32 block_count = copying_size / block_size;
	const u32 start_block = offset / block_size;
	const u32 end_block = start_block + block_count;

	u8* data_bytes = static_cast<u8*>(data);
	if (t_desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM)
		copy_bgra_to_rgba(data_bytes, data_bytes, block_count * block_size);

	u8* dst_base = static_cast<u8*>(rect.pData);
	u32 cur_src = 0;
	u32 cur_block = 0;
	for (u32 row = 0; row < block_h; ++row)
	{
		const u32 next_block = cur_block + block_w;
		if (next_block > start_block)
		{
			if (cur_block >= end_block)
				break;
			const u32 copy_start = (cur_block > start_block) ? cur_block : start_block;
			const u32 row_avail = next_block - copy_start;
			const u32 rem_blocks = end_block - cur_block;
			const u32 blocks_to_copy = (row_avail < rem_blocks) ? row_avail : rem_blocks;
			const u32 copy_bytes = blocks_to_copy * block_size;
			R_ASSERT2(cur_src + copy_bytes <= data_size, "cur_src + block_size * cur__blocks2copy <= data_size");

			std::memcpy(
				dst_base + row * rect.RowPitch + (copy_start - cur_block) * block_size,
				data_bytes + cur_src,
				copy_bytes);
			cur_src += copy_bytes;
		}
		cur_block = next_block;
	}

	R_ASSERT2(cur_src == copying_size, "cur_src == coping_size");
	p_context->Unmap(st_t.get(), 0);

	if (update_mip)
	{
		p_context->CopySubresourceRegion(
			tex2d,
			level + slice * t_desc.MipLevels,
			0, 0, 0,
			st_t.get(),
			0,
			nullptr);
		if (level != 0)
		{
			tex2d->SetPrivateData(staging_t_guid, 0, nullptr);
			R_ASSERT2(get_ref_count11(st_t.get()) == 1, "get_ref_count11(st_t) == 1");
		}
		else
		{
			R_ASSERT2(get_ref_count11(st_t.get()) == 2, "get_ref_count11(st_t) == 2");
		}
	}

	R_ASSERT2(resource && tex2d, "resource && _2d_texture");
	R_ASSERT2(resource->Release() == 1, "rc == 1");

	backend_lock.unlock();
	return copying_size;
}

// Ported from cbackend_DX11::lock_surface (0x180110ad0)
cbackend_base::locked_surface cbackend_DX11::lock_surface(const urender::com_unknown_ptr& surface, bool read, bool write)
{
	backend_lock.lock();
	locked_surface res{};
	R_ASSERT2(surface, "rtsv_view");

	ID3D11Texture2D* staging_texture = nullptr;
	u32 staging_size = sizeof(staging_texture);
	if (FAILED(static_cast<ID3D11DeviceChild*>(surface.get())->GetPrivateData(GUID_lockable_rt, &staging_size, &staging_texture)))
	{
		debug::fatal("WTF?!!!");
		return res;
	}

	R_ASSERT2(read && !write, "read && !write");
	D3D11_MAPPED_SUBRESOURCE rect{};
	R_CHK(backend_DX11.p_context->Map(staging_texture, 0, D3D11_MAP_READ, 0, &rect));
	staging_texture->Release();

	res.data = rect.pData;
	res.row_pitch = rect.RowPitch;
	return res;
}

// Ported from cbackend_DX11::unlock_surface (0x180110c30)
void cbackend_DX11::unlock_surface(const urender::com_unknown_ptr& surface)
{
	R_ASSERT2(surface, "rtsv_view");

	ID3D11Texture2D* staging_texture = nullptr;
	u32 staging_size = sizeof(staging_texture);
	if (FAILED(static_cast<ID3D11DeviceChild*>(surface.get())->GetPrivateData(GUID_lockable_rt, &staging_size, &staging_texture)))
	{
		debug::fatal("WTF?!!!");
	}
	else
	{
		backend_DX11.p_context->Unmap(staging_texture, 0);
		staging_texture->Release();
	}
	backend_lock.unlock();
}

// ============================================================================
// Editor / Snapshot Helpers
// ============================================================================

// Ported from cbackend_DX11::ed_get_pixel_color (0x180119320)
u32 cbackend_DX11::ed_get_pixel_color(const _vec2<int>& uv_coords)
{
	backend_lock.lock();
	R_ASSERT2(g_editor, "g_editor");
	_pixel_color_uv = uv_coords;

	validate_window_thread();
	_pixel_color_uv.x = _min(_max(_pixel_color_uv.x, 0), static_cast<int>(engine_window_width()) - 1);
	validate_window_thread();
	_pixel_color_uv.y = _min(_max(_pixel_color_uv.y, 0), static_cast<int>(engine_window_height()) - 1);

	const u32 color = _pixel_color;
	backend_lock.unlock();
	return color;
}

// Ported from cbackend_DX11::ed_dump_snapshot_hdr (0x180119590)
void cbackend_DX11::ed_dump_snapshot_hdr(const urender::texture_ptr& rt)
{
	urender::isnapshot* snap = _snapshot_hdr_buffer.get();
	_dump_buffer(rt->_rtview, *snap, 8u);
	_snapshot_hdr_buffer.set(nullptr);
}

// Ported from cbackend_DX11::ed_save_snapshot (0x180119610)
void cbackend_DX11::ed_save_snapshot(const char* /*path*/, vfs::reader_base& /*reader*/)
{
}

// Ported from cbackend_DX11::ed_pps_supported (0x1801231a0)
int cbackend_DX11::ed_pps_supported() const
{
	return 1;
}

// ============================================================================
// Video Playback Context
// ============================================================================

// Ported from cbackend_DX11::video_context_create (0x180112360)
void* cbackend_DX11::video_context_create(u32 w, u32 h)
{
	R_ASSERT2(p_device && p_swap_chain, "p_device && p_swap_chain");

	string256 fname{};
	sz_concat(fname, sizeof(fname), "content\\shaders\\", "video.fx");
	gtl::intrusive_ptr<vfs::ireader> fx_file = vfs::ropen(fname);

	dx11_video_context* ctx = u_new<dx11_video_context>();

	D3D11_TEXTURE2D_DESC rt_desc{};
	rt_desc.Width = w;
	rt_desc.Height = h;
	rt_desc.MipLevels = 1;
	rt_desc.ArraySize = 1;
	rt_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	rt_desc.SampleDesc.Count = 1;
	rt_desc.Usage = D3D11_USAGE_DYNAMIC;
	rt_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	rt_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	R_CHK(p_device->CreateTexture2D(&rt_desc, nullptr, &ctx->_texture));
	R_CHK(p_device->CreateShaderResourceView(ctx->_texture, nullptr, &ctx->_srv));

	shaders_cache_desc cache_desc{};
	cache_desc._version = 20;
	cache_desc._hwapi_platform = 2;
	r_vector<pair<const char*, const char*>> macros;
	setup_hw_defines(&cache_desc, macros);
	macros.push_back(pair<const char*, const char*>{ nullptr, nullptr });

	fake_includer fi;
	gtl::intrusive_ptr_com<ID3DBlob> fx_code;
	gtl::intrusive_ptr_com<ID3DBlob> errors;
	const HRESULT comp_hr = link.D3DCompile(
		fx_file->data(),
		fx_file->length(),
		"",
		reinterpret_cast<const D3D_SHADER_MACRO*>(macros.begin()),
		&fi,
		nullptr,
		"fx_5_0",
		0x8008u,
		0u,
		fx_code.put(),
		errors.put());
	if (FAILED(comp_hr))
	{
		ctx->_effect = nullptr;
		const char* details = errors ? static_cast<const char*>(errors->GetBufferPointer()) : "no additional data";
		debug::fatal("DX11: Can Not Compile 'VIDEO' Shader! Details: [%s]", details);
	}

	if (FAILED(D3DX11CreateEffectFromMemory(
		fx_code->GetBufferPointer(),
		fx_code->GetBufferSize(),
		0u,
		p_device.get(),
		&ctx->_effect)))
	{
		ctx->_effect = nullptr;
		debug::fatal("DX11: Can Not Create 'VIDEO' Effect!");
	}

	D3D11_BUFFER_DESC vb_desc{};
	vb_desc.ByteWidth = sizeof(video_vertex) * 6u;
	vb_desc.Usage = D3D11_USAGE_STAGING;
	vb_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	R_CHK(p_device->CreateBuffer(&vb_desc, nullptr, &ctx->_quad_cpu));

	vb_desc.Usage = D3D11_USAGE_DEFAULT;
	vb_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vb_desc.CPUAccessFlags = 0;
	R_CHK(p_device->CreateBuffer(&vb_desc, nullptr, &ctx->_quad_gpu));

	ctx->_technique = ctx->_effect->GetTechniqueByName("normal");
	R_ASSERT2(ctx->_technique && ctx->_technique->IsValid(), "ctx->_technique && ctx->_technique->IsValid()");

	ctx->_pass = ctx->_technique->GetPassByIndex(0);
	R_ASSERT2(ctx->_pass && ctx->_pass->IsValid(), "ctx->_pass && ctx->_pass->IsValid()");

	ctx->_layout.second = get_decl_size(dclv_video, 3u, true);
	D3DX11_PASS_DESC pass_desc{};
	R_CHK(ctx->_pass->GetDesc(&pass_desc));
	R_CHK(p_device->CreateInputLayout(
		dclv_video,
		3u,
		pass_desc.pIAInputSignature,
		pass_desc.IAInputSignatureSize,
		&ctx->_layout.first));
	R_ASSERT2(ctx->_layout.first, "ctx->_layout.first");

	auto* tex_var = ctx->_effect->GetVariableByName("t_image");
	R_ASSERT2(tex_var && tex_var->IsValid(), "texture && texture->IsValid()");
	R_CHK(tex_var->AsShaderResource()->SetResource(ctx->_srv));

	if (!ctx->_texture || !ctx->_srv || !ctx->_effect || !ctx->_quad_cpu || !ctx->_quad_gpu ||
		!ctx->_technique || !ctx->_pass || !ctx->_layout.first || !ctx->_layout.second)
	{
		u_delete(ctx);
		rlog("!DX11: cannot create video context!");
	}
	return ctx;
}

// Ported from cbackend_DX11::video_context_destroy (0x180112bf0)
void cbackend_DX11::video_context_destroy(void* context)
{
	R_ASSERT2(context, "context");
	dx11_video_context* ctx = static_cast<dx11_video_context*>(context);
	if (ctx->_texture)      ctx->_texture->Release();
	if (ctx->_srv)          ctx->_srv->Release();
	if (ctx->_effect)       ctx->_effect->Release();
	if (ctx->_quad_cpu)     ctx->_quad_cpu->Release();
	if (ctx->_quad_gpu)     ctx->_quad_gpu->Release();
	if (ctx->_layout.first) ctx->_layout.first->Release();
	u_delete(ctx);
}

// Ported from cbackend_DX11::video_render (0x180112ca0)
int cbackend_DX11::video_render(
	void* context,
	fastdelegate::FastDelegate<void(void*, u32)> provider,
	fastdelegate::FastDelegate<void()> post)
{
	backend_lock.lock();
	dx11_video_context* ctx = static_cast<dx11_video_context*>(context);
	int result = 0;

	set_rtargets(_base_rtv, urender::texture_ptr(), urender::texture_ptr(), urender::texture_ptr());

	D3D11_MAPPED_SUBRESOURCE rect{};
	if (SUCCEEDED(p_context->Map(ctx->_texture, 0, D3D11_MAP_WRITE_DISCARD, 0, &rect)))
	{
		provider(rect.pData, rect.RowPitch);
		p_context->Unmap(ctx->_texture, 0);

		float crop_y_margin = 0.0f;
		const float aspect = engine_window_aspect_ratio();
		const float scaled_aspect = aspect * 0.5625f;
		float uv_x_scale = (scaled_aspect + 1.0f) * 0.5f;
		float inv_scale = 1.0f / uv_x_scale;
		if (scaled_aspect > 2.0f)
		{
			const float third_aspect = (aspect * 0.33333334f) * 0.5625f;
			crop_y_margin = ((1.0f - third_aspect) * 0.25f) * 1.005f;
			inv_scale = 1.0f / ((third_aspect + 1.0f) * 0.5f);
			uv_x_scale = inv_scale * scaled_aspect;
		}

		video_vertex vertices[6]{};
		const float rnd_offset = (uv_x_scale * 0.1f) + static_cast<float>(1 - static_cast<int>(urandom::primary.i() % 1024u));
		const float tf = urandom::primary.f();

		auto fill_v = [&](u32 idx, float x, float y)
		{
			vertices[idx].P = { x, y, 1.0f };
			vertices[idx].crop = { rnd_offset, 1.0f - crop_y_margin, crop_y_margin, inv_scale };
			vertices[idx].time_factor = tf;
		};
		fill_v(0, -1.0f, -1.0f);
		fill_v(1,  1.0f, -1.0f);
		fill_v(2,  1.0f,  1.0f);
		fill_v(3,  1.0f,  1.0f);
		fill_v(4, -1.0f,  1.0f);
		fill_v(5, -1.0f, -1.0f);

		D3D11_MAPPED_SUBRESOURCE subres{};
		R_CHK(p_context->Map(ctx->_quad_cpu, 0, D3D11_MAP_WRITE, 0, &subres));
		std::memcpy(subres.pData, vertices, sizeof(vertices));
		p_context->Unmap(ctx->_quad_cpu, 0);

		p_context->CopyResource(ctx->_quad_gpu, ctx->_quad_cpu);
		cur_layout = ctx->_layout.first;
		p_context->IASetInputLayout(cur_layout);
		const u32 stride = ctx->_layout.second;
		const u32 offset = 0;
		p_context->IASetVertexBuffers(0, 1, &ctx->_quad_gpu, &stride, &offset);

		e_current_pass = ctx->_pass;
		dx11_state::dirty = dx11_state::kDirtyEffect | dx11_state::kDirtySRVs;
		dx11_state::srv_PS_range = 1;
		dx11_state::srv_PS[0] = ctx->_srv;
		draw_commit(urender::pt_trilist);
		p_context->Draw(6, 0);

		backend_mt.vb_onframe();
		e_current = e_default;
		e_current_tech_id = 0;
		e_current_pass = nullptr;
		e_current_shader.set(nullptr);
		_so_wireframe = 0;
		_so_disable_stn = 0;
		e_current_tech_id = -1;

		engine_set_flags_rendering(true);
		const u32 prev_serial = backend_mt.serial();
		backend_mt.serial(1);
		set_safe_thread(true);

		validate_window_thread();
		const u32 width = engine_window_width();
		validate_window_thread();
		const u32 height = engine_window_height();

		bool split_stereo = false;
		if (height && width >= 3u * height)
		{
			const u32 sub_w = width / 3u;
			engine_window_set_width(sub_w);
			backend_mt.set_viewport(static_cast<int>(sub_w), 0, static_cast<int>(sub_w), static_cast<int>(height), 0.0f, 1.0f);
			split_stereo = true;
		}

		if (post)
			post();

		if (split_stereo)
		{
			backend_mt.set_viewport(0, 0, static_cast<int>(width), static_cast<int>(height), 0.0f, 1.0f);
			engine_window_set_width(width);
		}

		set_safe_thread(false);
		backend_mt.kickoff(false);
		backend_mt.serial(prev_serial);
		engine_set_flags_rendering(false);

		e_current.reset();
		e_current_tech_id = 0;
		e_current_pass = nullptr;
		e_current_shader.set(nullptr);
		for (u32 i = 0; i < 4; ++i)
			p_rtv[i].reset();
		p_rtv_counter = 0;
		p_dsv.reset();
		vb = nullptr;
		ib = nullptr;
		_so_wireframe = 0;
		_so_disable_stn = 0;

		result = present();
	}

	backend_lock.unlock();
	return result;
}
