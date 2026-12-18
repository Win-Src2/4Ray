#pragma once

// Fixed-size 512 KiB pool allocator for uRender (falls back to main heap when full).
struct rmem_constructor : public threading::spin_lock
{
	static constexpr size_t kPoolSize = 0x80000;
	static constexpr size_t kDefaultAlign = 0x10;

	void* rmem_pool = nullptr;

	rmem_constructor();
	~rmem_constructor();

	bool _inside(const void* ptr) const;
	void* _alloc(size_t size);
	void _free(void* ptr);
};
static_assert(sizeof(rmem_constructor) == 16, "rmem_constructor must be 16 bytes");

rmem_constructor& rmem_storage();

// Vector-compatible allocator using rmem_storage().
template <size_t ElementSize, size_t Alignment>
class rmem_alloc
{
public:
	rmem_alloc& operator=(const rmem_alloc&) = default;

	void* allocate(u32 count, const char* /*desc*/ = nullptr) const
	{
		if (count == 0)
			return nullptr;
		const size_t bytes = static_cast<size_t>(count) * ElementSize;
		return rmem_storage()._alloc(bytes);
	}

	void deallocate(void* ptr, u32 /*count*/ = 0, const char* /*desc*/ = nullptr) const
	{
		if (ptr)
			rmem_storage()._free(ptr);
	}
};

template <typename T, typename SizeType = u16>
using r_vector = u_vector<T, rmem_alloc, SizeType>;

template <typename T>
inline T* r_alloc_arr(size_t count)
{
	return static_cast<T*>(memory().main_realloc(nullptr, static_cast<u64>(count * sizeof(T)), 0, "", false));
}

inline void r_free_mem(void* ptr)
{
	if (ptr)
		memory().main_realloc(ptr, 0, 0, "", false);
}
