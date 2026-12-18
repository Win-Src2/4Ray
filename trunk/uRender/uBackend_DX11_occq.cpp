#include "stdafx.h"
#include "uBackend_DX11.h"
#include "backend_mt_record.h"
#include "r_console.h"
#include <algorithm>

// ============================================================================
// _occlusion_query_server base implementation (ported from uBackend_occq.cpp)
// ============================================================================

// Ported from _occlusion_query_server::_occlusion_query_server (0x18011ddb0)
_occlusion_query_server::_occlusion_query_server() = default;

// Ported from _occlusion_query_server::_construct (0x1800f8490)
_constructable* _occlusion_query_server::_construct()
{
	constexpr u32 kQueryPoolCount = 1536; // 0x600
	pool.reserve(kQueryPoolCount);
	for (u32 i = 0; i < kQueryPoolCount; ++i)
		pool.push_back(i_create());
	std::reverse(pool.begin(), pool.end());
	pool_size = pool.size();
	order = 0;
	return this;
}

// Ported from _occlusion_query_server::_destruct (0x1800f85c0)
void _occlusion_query_server::_destruct()
{
	if (pool_size != pool.size())
		debug::fatal("Occlusion query leak: %d queries leaked", pool_size - pool.size());
	pool.release();
}

// Ported from _occlusion_query_server::_alloc (0x1800f86b0)
void _occlusion_query_server::_alloc(_occlusion_query& id)
{
	if (pool.size())
	{
		id.Q = pool.back();
		pool.pop_back();
		id.O = ++order;
	}
	else
	{
		R_ASSERT(0);
	}
}

// Ported from _occlusion_query_server::_free (0x1800f8790)
void _occlusion_query_server::_free(_occlusion_query& id)
{
	if (id.Q)
	{
		pool.push_back(id.Q);
		id.Q.reset();
	}
}

// Ported from _occlusion_query_server::_begin (0x1800f8810)
void _occlusion_query_server::_begin(_occlusion_query& id)
{
	if (pool.size())
	{
		id.Q = pool.back();
		pool.pop_back();
		id.O = ++order;
		i_begin(id.Q);
	}
}

// Ported from _occlusion_query_server::_end (0x1800f88b0)
void _occlusion_query_server::_end(_occlusion_query& id)
{
	if (id.Q)
		i_end(id.Q);
}

// Ported from _occlusion_query_server::_get (0x1800f88d0)
u32 _occlusion_query_server::_get(_occlusion_query& id)
{
	if (!id.Q)
		return 0xFFFFu;
	const u32 result = i_get(id.Q);
	_free(id);
	return result;
}

void _occlusion_query_server::pred_begin(u32) {}
void _occlusion_query_server::pred_end(u32) {}
void _occlusion_query_server::cond_begin(u32) {}
void _occlusion_query_server::cond_end() {}

// ============================================================================
// _occlusion_query_server_DX11 (ported from uBackend_DX11_occq.cpp)
// ============================================================================

// Ported from _occlusion_query_server_DX11::_construct (0x180106970)
_constructable* _occlusion_query_server_DX11::_construct()
{
	std::memset(predicates, 0, sizeof(predicates));
	D3D11_QUERY_DESC desc{};
	desc.Query = D3D11_QUERY_OCCLUSION_PREDICATE;
	for (u32 p = 0; p < 64; ++p)
	{
		R_CHK(backend_DX11.p_device->CreatePredicate(&desc, &predicates[p]));
		R_ASSERT(predicates[p]);
	}
	backend_DX11.on_predicate = false;
	return _occlusion_query_server::_construct();
}

// Ported from _occlusion_query_server_DX11::_destruct (0x180106a50)
void _occlusion_query_server_DX11::_destruct()
{
	_occlusion_query_server::_destruct();
	for (u32 p = 0; p < 64; ++p)
	{
		if (predicates[p])
		{
			predicates[p]->Release();
			predicates[p] = nullptr;
		}
	}
}

// Ported from _occlusion_query_server_DX11::i_create (0x1801065a0)
urender::com_unknown_ptr _occlusion_query_server_DX11::i_create()
{
	D3D11_QUERY_DESC desc{};
	desc.Query = D3D11_QUERY_OCCLUSION;
	ID3D11Query* query = nullptr;
	R_CHK(backend_DX11.p_device->CreateQuery(&desc, &query));
	urender::com_unknown_ptr res;
	res.attach(query);
	return res;
}

// Ported from _occlusion_query_server_DX11::i_get (0x180106630)
u32 _occlusion_query_server_DX11::i_get(const urender::com_unknown_ptr& q)
{
	R_ASSERT(q.get());
	u64 fragments = 0;
	timing::timer timer;
	timer.start();
	if (r_dbg_disable_occq.get_value())
		return 0xFFFFu;

	auto* async_query = static_cast<ID3D11Asynchronous*>(q.get());
	backend_lock.lock();
	HRESULT hr = backend_DX11.p_context->GetData(async_query, &fragments, sizeof(fragments), 0);
	backend_lock.unlock();
	if (hr == S_OK)
		return static_cast<u32>(fragments);

	for (;;)
	{
		engine_mtrpc().execute_or_yield(1u);
		if (timer.get_elapsed_ms() > 1000u)
			return 0xFFFFu;

		backend_lock.lock();
		hr = backend_DX11.p_context->GetData(async_query, &fragments, sizeof(fragments), 0);
		backend_lock.unlock();
		if (hr == S_OK)
			return static_cast<u32>(fragments);
	}
}

// Ported from _occlusion_query_server_DX11::i_begin (0x180106780)
void _occlusion_query_server_DX11::i_begin(const urender::com_unknown_ptr& q)
{
	backend_lock.lock();
	if (!r_dbg_disable_occq.get_value())
		backend_DX11.p_context->Begin(static_cast<ID3D11Asynchronous*>(q.get()));
	backend_lock.unlock();
}

// Ported from _occlusion_query_server_DX11::i_end (0x1801067d0)
void _occlusion_query_server_DX11::i_end(const urender::com_unknown_ptr& q)
{
	backend_lock.lock();
	if (!r_dbg_disable_occq.get_value())
		backend_DX11.p_context->End(static_cast<ID3D11Asynchronous*>(q.get()));
	backend_lock.unlock();
}

// Ported from _occlusion_query_server_DX11::pred_begin (0x180106820)
void _occlusion_query_server_DX11::pred_begin(u32 id)
{
	backend_lock.lock();
	R_ASSERT(id < 64);
	backend_lock.unlock();
}

// Ported from _occlusion_query_server_DX11::pred_end (0x180106880)
void _occlusion_query_server_DX11::pred_end(u32 id)
{
	backend_lock.lock();
	R_ASSERT(id < 64);
	backend_lock.unlock();
}

// Ported from _occlusion_query_server_DX11::cond_begin (0x1801068e0)
void _occlusion_query_server_DX11::cond_begin(u32 id)
{
	backend_lock.lock();
	R_ASSERT(id < 64);
	backend_lock.unlock();
}

// Ported from _occlusion_query_server_DX11::cond_end (0x180106940)
void _occlusion_query_server_DX11::cond_end()
{
	backend_lock.lock();
	backend_lock.unlock();
}
