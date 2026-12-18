#include "stdafx.h"
#include "uBackend_DX11.h"
#include "rimpl.h"

extern void init_tesslib(int init);

// ============================================================================
// cbackend_DX11 destruction (ported from uBackend_DX11_destroy.cpp / 0x180108ab0, 0x180114500)
// ============================================================================

// Ported from cbackend_DX11::~cbackend_DX11 (0x180108ab0)
cbackend_DX11::~cbackend_DX11() = default;

// Ported from cbackend_DX11::destroy (0x180114500)
void cbackend_DX11::destroy()
{
	_so_wireframe = false;
	_so_disable_stn = false;
	for (u32 i = 0; i < 5; ++i)
		tcs[i].reset();

	u_delete(_scenecvars);
	init_tesslib(0);

	if (p_context)
		p_context->IASetInputLayout(nullptr);
	layouts.release();

	e_default.reset();
	e_current.reset();
	e_current_pass = nullptr;
	e_current_tech_id = 0;
	e_layout.reset();
	e_current_shader = {};
	e_pool_effect.reset();

	p_base_rtexture.reset();
	p_base_dsv_rw.reset();
	p_base_dsv_ro.reset();
	if (p_context)
		p_context->OMSetRenderTargets(0, nullptr, nullptr);
	_base_rtv = {};
	_base_dsv = {};
	for (u32 i = 0; i < 4; ++i)
		p_rtv[i].reset();
	p_dsv.reset();
	p_rtv_counter = 0;

	gres_shader()->hw_destroy();
	gres_texture()->hw_destroy();
	gres_shader()->cleanup(0, 1);
	gres_texture()->cleanup();

	_dxt1_swaper.reset();
	_dxt5_swaper.reset();

	if (_svertex)
	{
		u_delete(_svertex);
		_svertex = nullptr;
	}
	_qindex.reset();
	if (_occq)
	{
		_occq->_destruct();
		u_delete(_occq);
		_occq = nullptr;
	}

	R_ASSERT(p_swap_chain);
	p_swap_chain->SetFullscreenState(FALSE, nullptr);

	p_context.reset();
	p_device.reset();
	p_swap_chain.reset();
	p_output.reset();
	p_adapter.reset();
	p_dxgi_factory.reset();
}
