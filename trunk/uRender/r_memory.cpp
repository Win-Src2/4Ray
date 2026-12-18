#include "stdafx.h"
#include "r_memory.h"

// Ported from rmem_constructor::rmem_constructor (0x1800347a0).
rmem_constructor::rmem_constructor()
	: threading::spin_lock()
{
	u_memory& mem = memory(); // orig: v2
	rmem_pool = mem.pool_create("uRender", static_cast<u64>(kPoolSize), nullptr);
}

// Ported from rmem_constructor::~rmem_constructor (0x1800347f0).
rmem_constructor::~rmem_constructor()
{
	u_memory& mem = memory(); // orig: v2
	mem.pool_destroy(rmem_pool);
	rmem_pool = nullptr;
}

// Ported from rmem_constructor::_inside (0x1800441b0).
bool rmem_constructor::_inside(const void* ptr) const
{
	const auto addr = reinterpret_cast<uintptr_t>(ptr);
	const auto pool_base = reinterpret_cast<uintptr_t>(rmem_pool);
	return ptr && addr >= pool_base && addr < (pool_base + kPoolSize);
}

// Ported from rmem_constructor::_alloc (0x180044010).
void* rmem_constructor::_alloc(size_t size)
{
	u_memory& mem = memory(); // orig: v4
	lock();

	void* pool_ptr = mem.pool_realloc(rmem_pool, nullptr, size, kDefaultAlign, "rmem", true); // orig: v5, v6
	void* allocated = nullptr; // orig: result
	if (pool_ptr)
	{
		R_ASSERT(_inside(pool_ptr));
		allocated = pool_ptr;
	}
	else
	{
		allocated = mem.main_realloc(nullptr, size, kDefaultAlign, "rmem", false);
	}

	unlock();
	return allocated;
}

// Ported from rmem_constructor::_free (0x180044100).
void rmem_constructor::_free(void* ptr)
{
	if (!ptr)
		return;

	u_memory& mem = memory(); // orig: v4
	lock();

	if (_inside(ptr))
		mem.pool_realloc(rmem_pool, ptr, 0, kDefaultAlign, "rmem", false);
	else
		mem.main_realloc(ptr, 0, kDefaultAlign, "rmem", false);

	unlock();
}

// Ported from rmem_storage (0x180034820).
rmem_constructor& rmem_storage()
{
	static rmem_constructor s_rmem_storage;
	return s_rmem_storage;
}
