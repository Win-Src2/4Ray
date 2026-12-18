#pragma once

#include "uBackend_DX11.h"

inline constexpr u32 BACKEND_VB_SIZE = 1024u;
extern threading::mutex backend_lock;

inline u32 get_ref_count11(IUnknown* p)
{
	if (!p)
		return 0;
	p->AddRef();
	return static_cast<u32>(p->Release());
}

namespace dx11_state
{
	inline constexpr u32 kDirtyEffect = 1u;
	inline constexpr u32 kDirtySRVs   = 2u;
	inline constexpr u32 kMaxSrvSlots = 16u;

	extern u32 dirty;

	extern ID3D11BlendState*        cached_BS;
	extern ID3D11DepthStencilState* cached_DSS;
	extern u32                      cached_SRef;
	extern ID3D11RasterizerState*   cached_RS;

	extern ID3D11DeviceChild* cached_PS;
	extern ID3D11DeviceChild* cached_VS;
	extern ID3D11DeviceChild* cached_GS;
	extern ID3D11DeviceChild* cached_HS;
	extern ID3D11DeviceChild* cached_DS;
	extern ID3D11DeviceChild* cached_CS;

	extern u32 cached_ia;

	extern ID3D11ShaderResourceView* srv_PS[kMaxSrvSlots];
	extern u32 srv_PS_range;
	extern ID3D11ShaderResourceView* srv_VS[kMaxSrvSlots];
	extern u32 srv_VS_range;
	extern ID3D11ShaderResourceView* srv_HS[kMaxSrvSlots];
	extern u32 srv_HS_range;
	extern ID3D11ShaderResourceView* srv_DS[kMaxSrvSlots];
	extern u32 srv_DS_range;
	extern ID3D11ShaderResourceView* srv_GS[kMaxSrvSlots];
	extern u32 srv_GS_range;
	extern ID3D11ShaderResourceView* srv_CS[kMaxSrvSlots];
	extern u32 srv_CS_range;
}

extern D3D11_INPUT_ELEMENT_DESC dclv_video[3];

struct shaders_cache_desc
{
	u32 _files_crc = 0;
	u32 _version = 0;
	u32 _hwapi_platform = 0;
	u32 _quality_level = 0;
	u32 _dx11_tess_level = 0;
	u32 _colored_ao = 0;
	u32 _xbox_sm_emu = 0;
};
static_assert(sizeof(shaders_cache_desc) == 28, "shaders_cache_desc must be 28 bytes");

struct dx11_video_context
{
	ID3D11Texture2D*           _texture = nullptr;
	ID3D11ShaderResourceView*  _srv = nullptr;
	ID3DX11Effect*             _effect = nullptr;
	ID3D11Buffer*              _quad_cpu = nullptr;
	ID3D11Buffer*              _quad_gpu = nullptr;
	pair<ID3D11InputLayout*, u32> _layout{};
	ID3DX11EffectTechnique*    _technique = nullptr;
	ID3DX11EffectPass*         _pass = nullptr;
};
static_assert(sizeof(dx11_video_context) == 72, "dx11_video_context must be 72 bytes");

struct video_vertex
{
	_vec3<float> P{};
	_vec4<float> crop{};
	float time_factor = 0.0f;
};
static_assert(sizeof(video_vertex) == 32, "video_vertex must be 32 bytes");

void setup_hw_defines(const shaders_cache_desc* preset, r_vector<pair<const char*, const char*>>& macro_def);
u32 get_decl_size(const D3D11_INPUT_ELEMENT_DESC* decl, u32 count, bool only_vertex_part);

HRESULT D3DX11CreateEffectFromMemory(
	const void* data,
	SIZE_T data_length,
	UINT fx_flags,
	ID3D11Device* device,
	ID3DX11Effect** out_effect);

