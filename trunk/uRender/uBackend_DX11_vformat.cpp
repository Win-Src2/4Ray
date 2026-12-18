#include "stdafx.h"
#include "uBackend_DX11.h"
#include "uBackend_DX11_state.h"

#pragma warning(disable: 4324)

// Vertex format declarations (ported from uBackend_DX11_vformat.cpp globals 0x18030d1a0..0x18030da90)

D3D11_INPUT_ELEMENT_DESC dclv_video[3] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT,          0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_model_skin[7] =
{
	{ "POSITION", 0, DXGI_FORMAT_R16G16B16A16_SINT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "NORMAL",   0, DXGI_FORMAT_R8G8B8A8_UNORM,    0,  8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TANGENT",  0, DXGI_FORMAT_R8G8B8A8_UNORM,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "BINORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM,    0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "BONES",    0, DXGI_FORMAT_R8G8B8A8_UINT,     0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "WEIGHTS",  0, DXGI_FORMAT_R8G8B8A8_UNORM,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R16G16_SINT,       0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_model_static[5] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "NORMAL",   0, DXGI_FORMAT_R8G8B8A8_UNORM,  0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TANGENT",  0, DXGI_FORMAT_R8G8B8A8_UNORM,  0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "BINORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM,  0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_level[5] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,   0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "NORMAL",   0, DXGI_FORMAT_R8G8B8A8_UNORM,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TANGENT",  0, DXGI_FORMAT_R8G8B8A8_UNORM,    0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "BINORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM,    0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R16G16B16A16_SINT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_model_skin_inst[11] =
{
	{ "POSITION", 0, DXGI_FORMAT_R16G16B16A16_SINT,  0,  0, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "NORMAL",   0, DXGI_FORMAT_R8G8B8A8_UNORM,     0,  8, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "TANGENT",  0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 12, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "BINORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 16, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "BONES",    0, DXGI_FORMAT_R8G8B8A8_UINT,      0, 20, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "WEIGHTS",  0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 24, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R16G16_SINT,        0, 28, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "xform",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1,  0, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "xform",    1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "xform",    2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "xform",    3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_model_static_inst[9] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0,  0, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "NORMAL",   0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 12, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "TANGENT",  0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 16, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "BINORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 20, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 24, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "inst",     0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1,  0, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_XYZ[1] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_XYZC[2] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM,  0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_XYZT[2] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_XYZCT[3] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM,  0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_XFCT[3] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_P4T4[2] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_XFT8[9] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,   0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  32, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  48, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  64, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 4, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  80, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 5, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  96, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 6, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 112, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 7, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 128, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_particle[9] =
{
	{ "TEXCOORD", 0, DXGI_FORMAT_R32_UINT,           0,  0, D3D11_INPUT_PER_VERTEX_DATA,   0 },
	{ "inst",     0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1,  0, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     2, DXGI_FORMAT_R16G16B16A16_UNORM, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     3, DXGI_FORMAT_R16G16_UNORM,       1, 40, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     4, DXGI_FORMAT_R16G16_UINT,        1, 44, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     5, DXGI_FORMAT_R16G16B16A16_UNORM, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     6, DXGI_FORMAT_R8G8B8A8_UNORM,     1, 56, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
	{ "inst",     7, DXGI_FORMAT_R8G8B8A8_UNORM,     1, 60, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
};

static D3D11_INPUT_ELEMENT_DESC dclv_soft_vertex[4] =
{
	{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "AUX",      0, DXGI_FORMAT_R8G8B8A8_UNORM,  0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	{ "TEXCOORD", 0, DXGI_FORMAT_R16G16_SINT,     0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
};

// Ported from get_decl_size (0x18011a3e0)
u32 get_decl_size(const D3D11_INPUT_ELEMENT_DESC* decl, u32 count, bool only_vertex_part)
{
	u32 total = 0;
	for (u32 i = 0; i < count; ++i)
	{
		if (only_vertex_part && decl[i].InputSlot != 0)
			continue;

		u32 elem_bytes = 0;
		switch (decl[i].Format)
		{
		case DXGI_FORMAT_R32G32B32A32_FLOAT:
		case DXGI_FORMAT_R32G32B32A32_UINT:
		case DXGI_FORMAT_R32G32B32A32_SINT:
		case DXGI_FORMAT_R8G8_B8G8_UNORM:
		case DXGI_FORMAT_G8R8_G8B8_UNORM:
			elem_bytes = 16;
			break;
		case DXGI_FORMAT_R32G32B32_FLOAT:
		case DXGI_FORMAT_R32G32B32_UINT:
		case DXGI_FORMAT_R32G32B32_SINT:
			elem_bytes = 12;
			break;
		case DXGI_FORMAT_R16G16B16A16_FLOAT:
		case DXGI_FORMAT_R16G16B16A16_UNORM:
		case DXGI_FORMAT_R16G16B16A16_UINT:
		case DXGI_FORMAT_R16G16B16A16_SNORM:
		case DXGI_FORMAT_R16G16B16A16_SINT:
		case DXGI_FORMAT_R32G32_FLOAT:
		case DXGI_FORMAT_R32G32_UINT:
		case DXGI_FORMAT_R32G32_SINT:
			elem_bytes = 8;
			break;
		case DXGI_FORMAT_R10G10B10A2_UNORM:
		case DXGI_FORMAT_R10G10B10A2_UINT:
		case DXGI_FORMAT_R11G11B10_FLOAT:
		case DXGI_FORMAT_D32_FLOAT:
		case DXGI_FORMAT_B8G8R8A8_UNORM:
			NODEFAULT;
			elem_bytes = 4;
			break;
		case DXGI_FORMAT_R8G8B8A8_UNORM:
		case DXGI_FORMAT_R8G8B8A8_UINT:
		case DXGI_FORMAT_R8G8B8A8_SNORM:
		case DXGI_FORMAT_R8G8B8A8_SINT:
		case DXGI_FORMAT_R16G16_FLOAT:
		case DXGI_FORMAT_R16G16_UNORM:
		case DXGI_FORMAT_R16G16_UINT:
		case DXGI_FORMAT_R16G16_SNORM:
		case DXGI_FORMAT_R16G16_SINT:
		case DXGI_FORMAT_R32_FLOAT:
		case DXGI_FORMAT_R32_UINT:
		case DXGI_FORMAT_R32_SINT:
			elem_bytes = 4;
			break;
		case DXGI_FORMAT_B5G6R5_UNORM:
		case DXGI_FORMAT_B5G5R5A1_UNORM:
			NODEFAULT;
			elem_bytes = 2;
			break;
		case DXGI_FORMAT_R8G8_UNORM:
		case DXGI_FORMAT_R8G8_UINT:
		case DXGI_FORMAT_R8G8_SNORM:
		case DXGI_FORMAT_R8G8_SINT:
		case DXGI_FORMAT_R16_FLOAT:
		case DXGI_FORMAT_R16_UNORM:
		case DXGI_FORMAT_R16_UINT:
		case DXGI_FORMAT_R16_SNORM:
		case DXGI_FORMAT_R16_SINT:
			elem_bytes = 2;
			break;
		case DXGI_FORMAT_R8_UNORM:
		case DXGI_FORMAT_R8_UINT:
		case DXGI_FORMAT_R8_SNORM:
		case DXGI_FORMAT_R8_SINT:
		case DXGI_FORMAT_A8_UNORM:
			elem_bytes = 1;
			break;
		default:
			NODEFAULT;
			elem_bytes = 0;
			break;
		}
		total += elem_bytes;
	}

	R_ASSERT2(total > 0, "ret > 0");
	return total;
}

// Ported from cbackend_DX11::layout_register (0x180108db0)
void cbackend_DX11::layout_register(u32 type, D3D11_INPUT_ELEMENT_DESC* data, u32 count, const char* shader_tech_name)
{
	R_ASSERT2(shader_tech_name && std::strlen(shader_tech_name), "shader_tech_name && sz_len(shader_tech_name)");
	R_ASSERT2(type && (type < 32), "type && (type < 32)");

	while (type >= layouts.size())
		layouts.push_back(layout_pair{});

	const u32 decl_size = get_decl_size(data, count, true);
	layouts[type].key = decl_size;

	if (!e_layout)
	{
		rlog("!DX11: layout [%s] skipped (e_layout not initialized yet)", shader_tech_name);
		return;
	}

	D3DX11_PASS_DESC pass_desc{};
	R_CHK(e_layout->GetTechniqueByName(shader_tech_name)->GetPassByIndex(0)->GetDesc(&pass_desc));
	R_CHK(p_device->CreateInputLayout(
		data,
		count,
		pass_desc.pIAInputSignature,
		pass_desc.IAInputSignatureSize,
		layouts[type].layout.put()));
	R_ASSERT2(layouts[type].layout, "layouts[type].layout");
	rlog("DX11: layout [%s] size: [%d]", shader_tech_name, decl_size);
}

// Ported from cbackend_DX11::layout_register_all (0x1801092d0)
void cbackend_DX11::layout_register_all()
{
	layout_register(1u, dclv_model_skin, 7u, "layout_technique__v_model_skinned");
	layout_register(2u, dclv_model_static, 5u, "layout_technique__layout_static");
	layout_register(3u, dclv_level, 5u, "layout_technique__v_level");

	while (layouts.size() <= 4)
		layouts.push_back(layout_pair{});
	layouts[4] = layouts[3];

	layout_register(5u, dclv_model_skin_inst, 11u, "layout_technique__i_model_skinned");

	while (layouts.size() <= 6)
		layouts.push_back(layout_pair{});
	layouts[6] = layouts[5];

	layout_register(7u,  dclv_model_static_inst, 9u, "layout_technique__i_static");
	layout_register(8u,  dclv_XYZ,               1u, "layout_technique__layout_v_XYZ");
	layout_register(9u,  dclv_XYZC,              2u, "layout_technique__layout_v_XYZC");
	layout_register(10u, dclv_XYZT,              2u, "layout_technique__layout_v_XYZT");
	layout_register(11u, dclv_XYZCT,             3u, "layout_technique__layout_v_XYZCT");
	layout_register(13u, dclv_XFCT,              3u, "layout_technique__layout_v_XFCT");
	layout_register(14u, dclv_P4T4,              2u, "layout_technique__layout_v_P4T4");
	layout_register(15u, dclv_XFT8,              9u, "layout_technique__layout_v_XFT8");
	layout_register(16u, dclv_particle,          9u, "layout_technique__particle");
	layout_register(17u, dclv_soft_vertex,       4u, "layout_technique__soft_vertex");
}
