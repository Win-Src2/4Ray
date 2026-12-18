#include "stdafx.h"
#include "backend_mt_record.h"
#include "uBackend_DX11.h"
#include "rimpl.h"

namespace
{
	constexpr float kFloatZero = 1.1754944e-38f; // orig: flt_zero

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

	inline float det3x3_43(const Fmatrix43& m)
	{
		return ((m.j.y * m.k.z) - (m.j.z * m.k.y)) * m.i.x
			 - ((m.i.y * m.k.z) - (m.i.z * m.k.y)) * m.j.x
			 + ((m.i.y * m.j.z) - (m.i.z * m.j.y)) * m.k.x;
	}

	inline float det3x3_44(const Fmatrix& m)
	{
		return ((m.j.y * m.k.z) - (m.j.z * m.k.y)) * m.i.x
			 - ((m.j.x * m.k.z) - (m.k.x * m.j.z)) * m.i.y
			 + ((m.j.x * m.k.y) - (m.k.x * m.j.y)) * m.i.z;
	}

	inline void mtx43_to_44(Fmatrix& dst, const Fmatrix43& src)
	{
		const __m128 unit_w = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
		const __m128 s1 = _mm_loadu_ps(&src.i.x);
		const __m128 s2 = _mm_loadu_ps(&src.j.x);
		const __m128 s3 = _mm_loadu_ps(&src.k.x);
		const __m128 hi3 = _mm_shuffle_ps(s3, unit_w, _MM_SHUFFLE(3, 2, 3, 2));
		const __m128 hi12 = _mm_shuffle_ps(s1, s2, _MM_SHUFFLE(3, 2, 3, 2));
		const __m128 lo3 = _mm_shuffle_ps(s3, unit_w, _MM_SHUFFLE(1, 0, 1, 0));
		const __m128 lo12 = _mm_shuffle_ps(s1, s2, _MM_SHUFFLE(1, 0, 1, 0));
		_mm_storeu_ps(&dst.i.x, _mm_shuffle_ps(lo12, lo3, _MM_SHUFFLE(2, 0, 2, 0)));
		_mm_storeu_ps(&dst.j.x, _mm_shuffle_ps(lo12, lo3, _MM_SHUFFLE(3, 1, 3, 1)));
		_mm_storeu_ps(&dst.k.x, _mm_shuffle_ps(hi12, hi3, _MM_SHUFFLE(2, 0, 2, 0)));
		_mm_storeu_ps(&dst.c.x, _mm_shuffle_ps(hi12, hi3, _MM_SHUFFLE(3, 1, 3, 1)));
	}

	inline void mtx44_to_43(Fmatrix43& dst, const Fmatrix& src)
	{
		const __m128 lo12 = _mm_shuffle_ps(_mm_loadu_ps(&src.i.x), _mm_loadu_ps(&src.j.x), _MM_SHUFFLE(1, 0, 1, 0));
		const __m128 lo34 = _mm_shuffle_ps(_mm_loadu_ps(&src.k.x), _mm_loadu_ps(&src.c.x), _MM_SHUFFLE(1, 0, 1, 0));
		const __m128 hi12 = _mm_shuffle_ps(_mm_loadu_ps(&src.i.x), _mm_loadu_ps(&src.j.x), _MM_SHUFFLE(3, 2, 3, 2));
		const __m128 hi34 = _mm_shuffle_ps(_mm_loadu_ps(&src.k.x), _mm_loadu_ps(&src.c.x), _MM_SHUFFLE(3, 2, 3, 2));
		_mm_storeu_ps(&dst.i.x, _mm_shuffle_ps(lo12, lo34, _MM_SHUFFLE(2, 0, 2, 0)));
		_mm_storeu_ps(&dst.j.x, _mm_shuffle_ps(lo12, lo34, _MM_SHUFFLE(3, 1, 3, 1)));
		_mm_storeu_ps(&dst.k.x, _mm_shuffle_ps(hi12, hi34, _MM_SHUFFLE(2, 0, 2, 0)));
	}

	template <typename T>
	inline u32 read_u32(const u8*& ptr)
	{
		u32 val = 0;
		std::memcpy(&val, ptr, sizeof(val));
		ptr += sizeof(val);
		return val;
	}

	inline float read_f32(const u8*& ptr)
	{
		float val = 0.0f;
		std::memcpy(&val, ptr, sizeof(val));
		ptr += sizeof(val);
		return val;
	}

	inline u64 read_u64(const u8*& ptr)
	{
		u64 val = 0;
		std::memcpy(&val, ptr, sizeof(val));
		ptr += sizeof(val);
		return val;
	}

	template <typename T>
	inline T* read_ptr(const u8*& ptr)
	{
		T* val = nullptr;
		std::memcpy(&val, ptr, sizeof(val));
		ptr += sizeof(val);
		return val;
	}
}

// Globals exported / owned by backend replay subsystem
backend_replay backend_player; // VA: 0x18031a340
threading::mutex backend_lock; // VA: 0x18031a448
u32 backend_thread_id = 0;     // VA: 0x18031a334
int backend_serial = 0;        // VA: 0x18031a338
static u32 s_chunk_alloc_count = 0; // orig: counter @ 0x18031a330
backend_layer backend_mt;      // VA: 0x18030ce60

// ============================================================================
// Global chunk allocator & replay entrypoint
// ============================================================================

// Ported from backend_alloc (0x1800f27b0)
void* backend_alloc()
{
	if (s_chunk_alloc_count == 32)
	{
		u32* recycled = nullptr;
		for (;;)
		{
			recycled = backend_player.getfreechunk();
			if (recycled)
				break;
			engine_mtrpc().execute_or_yield(1u);
		}
		return recycled;
	}

	void* mem = memory().main_realloc(nullptr, kBackendVbMemBytes, 16u, "render-buffer", 0);
	rlog("BACKEND::ALLOC [%2d] %08X", s_chunk_alloc_count, static_cast<u32>(reinterpret_cast<uintptr_t>(mem)));
	++s_chunk_alloc_count;
	return mem;
}

// Ported from backend_kickoff (0x1800f2700)
void backend_kickoff()
{
	backend_mt.kickoff(false);
}

// Ported from cb_replay (0x180026a60)
void cb_replay(u32* commands)
{
	cprofile_portion profile_portion("GPU-CHUNK");
	_mm_prefetch(reinterpret_cast<const char*>(commands), _MM_HINT_T1);
	_mm_prefetch(reinterpret_cast<const char*>(commands + 8), _MM_HINT_T1);

	R_ASSERT(engine_flags_rendering());
	R_ASSERT(commands);

	const u8* cursor = reinterpret_cast<const u8*>(commands);
	for (;;)
	{
		_mm_prefetch(reinterpret_cast<const char*>(cursor + 256), _MM_HINT_T1);
		const u32 opcode = read_u32<u32>(cursor);
		switch (opcode)
		{
		case bcmd_eod:
			return;

		case bcmd_nop:
		case bcmd_nop_25:
		case bcmd_pix_end:
			continue;

		case bcmd_clear_rtv:
		{
			_vec4<float> color{};
			std::memcpy(&color, cursor, sizeof(color));
			cursor += sizeof(color);
			backend_DX11.clear_rtv(color);
			break;
		}

		case bcmd_clear_dsv:
		{
			const float depth = read_f32(cursor);
			const u8 stencil = static_cast<u8>(read_u32<u32>(cursor));
			backend_DX11.clear_dsv(depth, stencil);
			break;
		}

		case bcmd_set_rtargets:
		{
			rtexture* raw_rt0 = read_ptr<rtexture>(cursor);
			rtexture* raw_rt1 = read_ptr<rtexture>(cursor);
			rtexture* raw_rt2 = read_ptr<rtexture>(cursor);
			rtexture* raw_zb  = read_ptr<rtexture>(cursor);
			urender::texture_ptr rt0(raw_rt0);
			urender::texture_ptr rt1(raw_rt1);
			urender::texture_ptr rt2(raw_rt2);
			urender::texture_ptr zb(raw_zb);
			backend_DX11.set_rtargets(rt0, rt1, rt2, zb);
			break;
		}

		case bcmd_set_effect:
		{
			rshader* shader = read_ptr<rshader>(cursor);
			_mm_prefetch(reinterpret_cast<const char*>(shader), _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(shader) + 64, _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(shader) + 128, _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(shader) + 192, _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(shader) + 256, _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(shader) + 320, _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(shader) + 384, _MM_HINT_T1);
			const int tech_id = static_cast<int>(read_u32<u32>(cursor));
			backend_DX11.set_effect(shader, tech_id);
			break;
		}

		case bcmd_set_textures:
		{
			utextureset* tex_set = read_ptr<utextureset>(cursor);
			_mm_prefetch(reinterpret_cast<const char*>(tex_set), _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(tex_set) + 64, _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(tex_set) + 128, _MM_HINT_T1);
			_mm_prefetch(reinterpret_cast<const char*>(tex_set) + 192, _MM_HINT_T1);
			const float lod = read_f32(cursor);
			backend_DX11.set_textures(tex_set, lod);
			break;
		}

		case bcmd_set_texture:
		{
			const void* handle = read_ptr<const void>(cursor);
			rtexture* tex = read_ptr<rtexture>(cursor);
			backend_DX11.set_texture(handle, tex);
			break;
		}

		case bcmd_set_clipplane:
		{
			const u32 cnt = read_u32<u32>(cursor);
			R_ASSERT(cnt <= 6);
			alignas(16) u8 planes_storage[sizeof(_plane) * 6]{};
			_plane* planes = reinterpret_cast<_plane*>(planes_storage);
			if (cnt)
			{
				std::memcpy(planes, cursor, cnt * sizeof(_plane));
				cursor += cnt * sizeof(_plane);
			}
			backend_DX11.set_clipplane(cnt, planes);
			break;
		}

		case bcmd_clear_clipplanes:
			backend_DX11.set_clipplane(0, nullptr);
			break;

		case bcmd_set_viewport:
		{
			const int x = static_cast<int>(read_u32<u32>(cursor));
			const int y = static_cast<int>(read_u32<u32>(cursor));
			const int w = static_cast<int>(read_u32<u32>(cursor));
			const int h = static_cast<int>(read_u32<u32>(cursor));
			const float zmin = read_f32(cursor);
			const float zmax = read_f32(cursor);
			backend_DX11.set_viewport(x, y, w, h, zmin, zmax);
			break;
		}

		case bcmd_set_filtering:
		{
			const int aniso = static_cast<int>(read_u32<u32>(cursor));
			const float mipbias = read_f32(cursor);
			backend_DX11.set_filtering(aniso, mipbias);
			break;
		}

		case bcmd_set_stencilref:
		{
			const int ref = static_cast<int>(read_u32<u32>(cursor));
			backend_DX11.set_stencilref(ref);
			break;
		}

		case bcmd_set_geometry:
		{
			const u32 geom_type = read_u32<u32>(cursor);
			IUnknown* raw_vb = read_ptr<IUnknown>(cursor);
			IUnknown* raw_ib = read_ptr<IUnknown>(cursor);
			urender::com_unknown_ptr vb(raw_vb);
			urender::com_unknown_ptr ib(raw_ib);
			backend_DX11.set_geometry(geom_type, vb, ib);
			break;
		}

		case bcmd_draw_instanced:
		{
			const u32 packed_pc = read_u32<u32>(cursor);
			const u32 basev = read_u32<u32>(cursor);
			const u32 countv = read_u32<u32>(cursor);
			const u32 starti = read_u32<u32>(cursor);
			const u32 instance_byteoffset = read_u32<u32>(cursor);
			drawinst inst{};
			inst.command = read_u32<u32>(cursor);

			const auto pt = static_cast<urender::primitive_type>((packed_pc >> 24) & 0x7Fu);
			const u32 pc = packed_pc & 0xFFFFFFu;
			const int need_inst_id = static_cast<int>(packed_pc >> 31);
			backend_DX11.draw_instanced(pt, basev, countv, starti, pc, inst.icount, instance_byteoffset, inst.istride, need_inst_id);
			break;
		}

		case bcmd_draw_indexed:
		{
			const u32 packed_pc = read_u32<u32>(cursor);
			const u32 basev = read_u32<u32>(cursor);
			const u32 countv = read_u32<u32>(cursor);
			const u32 starti = read_u32<u32>(cursor);
			const auto pt = static_cast<urender::primitive_type>((packed_pc >> 24) & 0x7Fu);
			const u32 pc = packed_pc & 0xFFFFFFu;
			backend_DX11.draw_indexed(pt, basev, countv, starti, pc);
			break;
		}

		case bcmd_draw_nonindexed:
		{
			const u32 packed_pc = read_u32<u32>(cursor);
			const u32 basev = read_u32<u32>(cursor);
			const auto pt = static_cast<urender::primitive_type>((packed_pc >> 24) & 0x7Fu);
			const u32 pc = packed_pc & 0xFFFFFFu;
			backend_DX11.draw_nonindexed(pt, basev, pc);
			break;
		}

		case bcmd_draw_squad:
		{
			const float scale = read_f32(cursor);
			backend_DX11.draw_squad(scale);
			break;
		}

		case bcmd_phase:
			backend_DX11._phase = read_u32<u32>(cursor);
			break;

		case bcmd_set_w:
		{
			R_ASSERT((reinterpret_cast<uintptr_t>(cursor) & 0xF) == 0);
			alignas(16) Fmatrix43 m{};
			std::memcpy(&m, cursor, sizeof(m));
			cursor += sizeof(m);
			backend_DX11.set_w(m);
			break;
		}

		case bcmd_set_v:
		{
			R_ASSERT((reinterpret_cast<uintptr_t>(cursor) & 0xF) == 0);
			alignas(16) Fmatrix m{};
			std::memcpy(&m, cursor, sizeof(m));
			cursor += sizeof(m);
			backend_DX11.set_v(m);
			break;
		}

		case bcmd_set_p:
		{
			R_ASSERT((reinterpret_cast<uintptr_t>(cursor) & 0xF) == 0);
			alignas(16) Fmatrix m{};
			std::memcpy(&m, cursor, sizeof(m));
			cursor += sizeof(m);
			backend_DX11.set_p(m);
			break;
		}

		case bcmd_cvar_set_matrix:
		{
			const u8 ind = static_cast<u8>(read_u32<u32>(cursor));
			R_ASSERT((reinterpret_cast<uintptr_t>(cursor) & 0xF) == 0);
			alignas(16) Fmatrix m{};
			std::memcpy(&m, cursor, sizeof(m));
			cursor += sizeof(m);
			backend_DX11.cvar_set_matrix(ind, m);
			break;
		}

		case bcmd_cvar_set_vector:
		{
			const u8 ind = static_cast<u8>(read_u32<u32>(cursor));
			_vec4<float> v{};
			std::memcpy(&v, cursor, sizeof(v));
			cursor += sizeof(v);
			backend_DX11.cvar_set_vector(ind, v);
			break;
		}

		case bcmd_cvar_set_array:
		{
			const u8 ind = static_cast<u8>(read_u32<u32>(cursor));
			const u32 count = read_u32<u32>(cursor);
			const _vector* vectors = reinterpret_cast<const _vector*>(cursor);
			backend_DX11.cvar_set_array(ind, vectors, count);
			cursor += count * sizeof(_vector);
			break;
		}

		case bcmd_cvar_set_int:
		{
			const u8 ind = static_cast<u8>(read_u32<u32>(cursor));
			const int val = static_cast<int>(read_u32<u32>(cursor));
			backend_DX11.cvar_set_int(ind, val);
			break;
		}

		case bcmd_occq_begin:
		{
			_occlusion_query* query = read_ptr<_occlusion_query>(cursor);
			if (query->Q)
				backend_DX11._occq->i_begin(query->Q);
			break;
		}

		case bcmd_occq_end:
		{
			_occlusion_query* query = read_ptr<_occlusion_query>(cursor);
			if (query->Q)
				backend_DX11._occq->i_end(query->Q);
			break;
		}

		case bcmd_occq_pred_begin:
			backend_DX11._occq->pred_begin(read_u32<u32>(cursor));
			break;

		case bcmd_occq_pred_end:
			backend_DX11._occq->pred_end(read_u32<u32>(cursor));
			break;

		case bcmd_occq_cond_begin:
			backend_DX11._occq->cond_begin(read_u32<u32>(cursor));
			break;

		case bcmd_occq_cond_end:
			backend_DX11._occq->cond_end();
			break;

		case bcmd_dispatch:
		{
			const u32 x = read_u32<u32>(cursor);
			const u32 y = read_u32<u32>(cursor);
			const u32 z = read_u32<u32>(cursor);
			backend_DX11.dispatch(x, y, z);
			break;
		}

		case bcmd_set_sbuffer:
			backend_DX11.set_sbuffer(read_ptr<rsbuffer>(cursor));
			break;

		case bcmd_copy_resource:
		{
			IUnknown* raw_src = read_ptr<IUnknown>(cursor);
			IUnknown* raw_dst = read_ptr<IUnknown>(cursor);
			urender::com_unknown_ptr src(raw_src);
			urender::com_unknown_ptr dst(raw_dst);
			backend_DX11.copy_resource(src, dst);
			break;
		}

		case bcmd_callback:
		{
			fastdelegate::FastDelegate<void()> fn;
			std::memcpy(&fn, cursor, sizeof(fn));
			cursor += sizeof(fn);
			fn();
			break;
		}

		case bcmd_pix_begin:
			read_ptr<const char>(cursor);
			break;

		case bcmd_enable_depth_rng:
			backend_DX11.enable_depth_range(read_u32<u32>(cursor) != 0);
			break;

		case bcmd_set_depth_range:
		{
			const float zmin = read_f32(cursor);
			const float zmax = read_f32(cursor);
			backend_DX11.set_depth_range(zmin, zmax);
			break;
		}

		default:
			__debugbreak();
			break;
		}
	}
}

// ============================================================================
// backend_commandbuffer
// ============================================================================

// Ported from backend_commandbuffer::backend_commandbuffer (0x1800f4130)
backend_commandbuffer::backend_commandbuffer()
	: buffer(nullptr)
	, wptr(0)
{
	buffer = static_cast<u32*>(backend_alloc());
}

// Ported from backend_commandbuffer::begin (0x18002a070)
u32* backend_commandbuffer::begin(u32 command, u32 size)
{
	const u32 total = size + 1;
	if (wptr + size + 2 >= kBackendChunkDwords)
		backend_kickoff();
	u32* dst = &buffer[wptr];
	wptr += total;
	*dst = command;
	return dst + 1;
}

// Ported from backend_commandbuffer::begin_a16 (0x180031420)
u32* backend_commandbuffer::begin_a16(u32 command, u32 offs, u32 size)
{
	u32 aligned = (offs + wptr + 4) & ~3u;
	while (aligned + size + 1 >= kBackendChunkDwords)
	{
		backend_kickoff();
		aligned = (offs + wptr + 4) & ~3u;
	}
	u32 pad_count = aligned - offs - wptr - 1;
	while (pad_count--)
		buffer[wptr++] = bcmd_nop;
	buffer[wptr++] = command;
	R_ASSERT(((wptr + offs) & 3u) == 0);
	u32* dst = &buffer[wptr];
	wptr += size;
	return dst;
}

void backend_commandbuffer::put(u32* dst, float& value)
{
	std::memcpy(dst, &value, sizeof(float));
}

void backend_commandbuffer::put(u32* dst, int value)
{
	*dst = static_cast<u32>(value);
}

void backend_commandbuffer::put(u32* dst, u32 value)
{
	*dst = value;
}

void backend_commandbuffer::put(u32* dst, const void* value)
{
	std::memcpy(dst, &value, sizeof(value));
}

void backend_commandbuffer::put(u32* dst, const _vec4<float>& value)
{
	std::memcpy(dst, &value, sizeof(value));
}

void backend_commandbuffer::put(u32* dst, const _vector& value)
{
	R_ASSERT((reinterpret_cast<uintptr_t>(dst) & 0xF) == 0);
	*reinterpret_cast<_vector*>(dst) = value;
}

void backend_commandbuffer::put(u32* dst, const Fmatrix43& value)
{
	put(dst, value.i);
	put(dst + 4, value.j);
	put(dst + 8, value.k);
}

void backend_commandbuffer::put(u32* dst, const Fmatrix& value)
{
	put(dst, value.i);
	put(dst + 4, value.j);
	put(dst + 8, value.k);
	put(dst + 12, value.c);
}

void backend_commandbuffer::new_chunk()
{
	buffer = static_cast<u32*>(backend_alloc());
}

// ============================================================================
// backend_replay
// ============================================================================

// Ported from backend_replay::getfreechunk (0x1800f49e0)
u32* backend_replay::getfreechunk()
{
	if (!workset_free.size())
		return nullptr;
	workset_lock.lock();
	u32* chunk = workset_free.back();
	workset_free.pop_back();
	workset_lock.unlock();
	return chunk;
}

// Ported from backend_replay::start (0x1800f5270)
void backend_replay::start()
{
	fastdelegate::FastDelegate<void(void*)> entry(this, &backend_replay::worker);
	threading::spawn(1, entry, "uEngine : R-Backend", 0, 0);
}

// Ported from backend_replay::stop (0x1800f52b0)
void backend_replay::stop()
{
	while (chunk_submitted != chunk_processed)
		threading::yield(1u);
	exitflag = 1;
	u32* marker = nullptr;
	const u32 fence_id = submit(marker);
	wait_fence(fence_id);
}

// Ported from backend_replay::submit (0x1800f5310)
u32 backend_replay::submit(u32*& chunk)
{
	unit item{};
	item.chunk = chunk;

	workset_lock.lock();
	workset.push_back(item);
	if (chunk)
	{
		chunk = nullptr;
		if (workset_free.size())
		{
			chunk = workset_free.back();
			workset_free.pop_back();
		}
	}
	++chunk_submitted;
	workset_lock.unlock();
	chunk_ready.signal();
	return chunk_submitted;
}

// Ported from backend_replay::submit_callback (0x1800f53f0)
void backend_replay::submit_callback(fastdelegate::FastDelegate<void()>& task)
{
	unit item{};
	item.callback = task;

	workset_lock.lock();
	workset.push_back(item);
	++chunk_submitted;
	workset_lock.unlock();
	chunk_ready.signal();
}

// Ported from backend_replay::submit_vb (0x1800f5480)
void backend_replay::submit_vb(u32*& vb, u32 pos, u32 size)
{
	R_ASSERT(vb && size);
	unit item{};
	item.chunk = vb;
	item.vpos = pos;
	item.vsize = size;
	vb = nullptr;

	workset_lock.lock();
	workset.push_back(item);
	if (workset_free.size())
	{
		vb = workset_free.back();
		workset_free.pop_back();
	}
	++chunk_submitted;
	workset_lock.unlock();
	chunk_ready.signal();
}

// Ported from backend_replay::wait_fence (0x1800f5660)
void backend_replay::wait_fence(volatile u32 fence)
{
	while (fence > chunk_processed)
	{
		if (engine_flags_mapstate() == 8u) // mapstate_running
			engine_mtrpc().wait_signal(chunk_fence);
		else
			chunk_fence.wait();
	}
}

// Ported from backend_replay::worker (0x1800f56d0)
void backend_replay::worker(void*)
{
	backend_thread_id = GetCurrentThreadId();
	for (;;)
	{
		if (engine_flags_mapstate() == 8u) // mapstate_running
			engine_mtrpc().wait_signal(chunk_ready);
		else
			chunk_ready.wait();

		workset_lock.lock();
		R_ASSERT(workset.size());
		unit item = workset.front();
		workset.erase(0);
		workset_lock.unlock();

		backend_lock.lock();
		if (item.callback)
		{
			item.callback();
			++chunk_processed;
		}
		else if (item.vsize)
		{
			backend_DX11._svertex->update(item.chunk, item.vpos, item.vsize);
			++chunk_processed;
			workset_lock.lock();
			workset_free.push_back(item.chunk);
			workset_lock.unlock();
		}
		else if (item.chunk)
		{
			cb_replay(item.chunk);
			++chunk_processed;
			workset_lock.lock();
			workset_free.push_back(item.chunk);
			workset_lock.unlock();
		}
		else
		{
			++chunk_processed;
			chunk_fence.signal();
			if (exitflag)
			{
				backend_lock.unlock();
				return;
			}
		}
		backend_lock.unlock();
	}
}

// ============================================================================
// backend_layer
// ============================================================================

// Ported from backend_layer::backend_layer (0x1800f3510)
backend_layer::backend_layer()
{
	m_vb = backend_alloc();
}

void* backend_layer::r_device()
{
	return nullptr;
}

const char* backend_layer::r_device_supported()
{
	return nullptr;
}

const urender::com_unknown_ptr& backend_layer::r_quad_ib()
{
	return backend_DX11._qindex;
}

u32 backend_layer::r_dips()
{
	return backend_DX11._stat_dips;
}

volatile void* backend_layer::vs_lock(u32 vertex_count, u32 vertex_stride, u32& out_offset)
{
	return vb_lock(vertex_count, vertex_stride, out_offset);
}

void backend_layer::vs_unlock(u32 vertex_count, u32 vertex_stride)
{
	vb_unlock(vertex_count, vertex_stride);
}

const urender::com_unknown_ptr& backend_layer::vs_buffer()
{
	return backend_DX11._svertex->buffer();
}

void backend_layer::st_geometry(u32 stride, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib)
{
	set_geometry(stride, vb, ib);
}

void backend_layer::dp_indexed(urender::primitive_type pt, u32 base_vertex, u32 min_vertex, u32 num_vertices, u32 start_index)
{
	draw_indexed(pt, base_vertex, min_vertex, num_vertices, start_index);
}

void backend_layer::dp_nonindexed(urender::primitive_type pt, u32 start_vertex, u32 primitive_count)
{
	draw_nonindexed(pt, start_vertex, primitive_count);
}

float backend_layer::pixel_offset()
{
	return backend_DX11.pixel_offset();
}

void backend_layer::set_ui_params(const _vector& params)
{
	u32* dst = cb.begin(bcmd_cvar_set_vector, 5);
	cb.put(dst + 0, 20u);
	std::memcpy(dst + 1, &params, sizeof(_vector));
}

void backend_layer::st_shader(const urender::shader_ptr& shader, const char* technique)
{
	set_shader(shader, technique);
}

int backend_layer::is_initialized()
{
	return backend_DX11.is_initialized();
}

void backend_layer::list_resolutions(u_vector<urender::res_mode, allocator_t, u16>& out)
{
	backend_DX11.list_resolutions(out);
}

void backend_layer::ed_make_snapshot(urender::snapshot_ptr snap, bool hdr)
{
	backend_DX11.ed_make_snapshot(snap, hdr);
}

void backend_layer::ed_make_snapshot(u32 flags)
{
	backend_DX11.ed_make_snapshot(flags);
}

u32 backend_layer::ed_get_pixel_color(const _vec2<int>& uv)
{
	return backend_DX11.ed_get_pixel_color(uv);
}

// Ported from backend_layer::kickoff (0x1800f2b40)
void backend_layer::kickoff(bool unsafe_serial)
{
	if (!cb.wptr)
		return;

	vb_commit();
	cb.buffer[cb.wptr] = bcmd_eod;
	cb.wptr = 0;

	if (backend_serial == 0)
	{
		if (unsafe_serial)
		{
			cb_replay(cb.buffer);
		}
		else
		{
			backend_player.submit(cb.buffer);
			if (!cb.buffer)
				cb.new_chunk();
		}
	}
	else
	{
		backend_lock.lock();
		R_ASSERT(!unsafe_serial);
		cb_replay(cb.buffer);
		backend_lock.unlock();
	}
}

// Ported from backend_layer::fence (0x1800f2c30)
u32 backend_layer::fence()
{
	if (backend_serial)
		return 0;
	if (cb.wptr)
		cb_replay(cb.buffer);
	R_ASSERT(cb.empty());
	u32* marker = nullptr;
	return backend_player.submit(marker);
}

// Ported from backend_layer::serialize (0x1800f2cb0)
void backend_layer::serialize(volatile u32 fence_id)
{
	if (!backend_serial)
		backend_player.wait_fence(fence_id);
}

// Ported from backend_layer::task (0x1800f2d30)
void backend_layer::task(fastdelegate::FastDelegate<void()> fn)
{
	if (backend_serial)
	{
		backend_lock.lock();
		fn();
		backend_lock.unlock();
	}
	else
	{
		backend_player.submit_callback(fn);
	}
}

int backend_layer::serial()
{
	return backend_serial;
}

void backend_layer::serial(int val)
{
	backend_serial = val;
}

// Ported from backend_layer::start (0x1800f2da0)
void backend_layer::start()
{
	backend_serial = (platform_cpucount() < 4) ? 1 : 0;
	const char* cmd_params = core.params();
	R_ASSERT(cmd_params);
	if (std::strstr(cmd_params, "-backend_serial") || g_trace)
		backend_serial = 1;

	rlog("* [render] backend: %s", backend_serial ? "serial" : "multi-threaded");
	if (!backend_serial)
		backend_player.start();
}

// Ported from backend_layer::stop (0x1800f2ea0)
void backend_layer::stop()
{
	if (!backend_serial)
		backend_player.stop();
}

// Ported from backend_layer::vb_commit (0x1800f2f80)
void backend_layer::vb_commit()
{
	const u32 slice_size = m_position_global - m_position_base;
	R_ASSERT(slice_size <= kBackendVbMemBytes);
	if (!slice_size)
		return;

	if (backend_serial)
	{
		backend_lock.lock();
		backend_DX11._svertex->update(m_vb, m_position_base, slice_size);
		backend_lock.unlock();
	}
	else
	{
		backend_player.submit_vb(reinterpret_cast<u32*&>(m_vb), m_position_base, slice_size);
		if (!m_vb)
			m_vb = backend_alloc();
	}

	const u32 aligned = (m_position_global + 15u) & ~15u;
	m_position_global = aligned;
	m_position_base = aligned;
}

// Ported from backend_layer::vb_lock (0x1800f3080)
volatile void* backend_layer::vb_lock(u32 vertex_count, u32 vertex_stride, u32& out_offset)
{
	const u32 size_bytes = vertex_stride * vertex_count;
	const u32 limit = kBackendVbMemBytes - vertex_stride;
	for (;;)
	{
		R_ASSERT((m_position_global - m_position_base) < kBackendVbMemBytes);
		R_ASSERT2(m_locked_size == 0, "double-lock");

		if (size_bytes >= limit)
			break;

		const u32 aligned_vertex = (vertex_stride + m_position_global - 1) / vertex_stride;
		const u32 new_pos = vertex_stride * aligned_vertex + size_bytes;
		if (new_pos - m_position_base < kBackendVbMemBytes)
		{
			if (new_pos < kBackendVbSizeBytes)
			{
				const u32 start_offset = vertex_stride * aligned_vertex;
				m_position_global = new_pos;
				out_offset = aligned_vertex;
				m_locked_size = size_bytes;
				return static_cast<u8*>(m_vb) + (start_offset - m_position_base);
			}
			vb_overflow();
		}
		else
		{
			vb_commit();
		}
	}
	return vb_large_lock(vertex_count, vertex_stride, out_offset);
}

// Ported from backend_layer::vb_unlock (0x1800f31d0)
void backend_layer::vb_unlock(u32 count, u32 stride)
{
	const u32 size_bytes = stride * count;
	R_ASSERT(size_bytes == m_locked_size);
	if (m_locked_size < kBackendVbMemBytes - stride)
	{
		m_locked_size = 0;
		R_ASSERT((m_position_global - m_position_base) < kBackendVbMemBytes);
	}
	else
	{
		backend_DX11._svertex->unlock();
		m_locked_size = 0;
		const u32 aligned = (m_position_global + size_bytes + 15u) & ~15u;
		m_position_global = aligned;
		m_position_base = aligned;
	}
}

// Ported from backend_layer::vb_large_lock (0x1800f32c0)
void* backend_layer::vb_large_lock(u32 vertex_count, u32 vertex_stride, u32& out_offset)
{
	const u32 size_bytes = vertex_stride * vertex_count;
	for (;;)
	{
		R_ASSERT(size_bytes < kBackendVbSizeBytes);
		vb_commit();
		const u32 aligned_vertex = (vertex_stride + m_position_global - 1) / vertex_stride;
		if (vertex_stride * aligned_vertex + size_bytes < kBackendVbSizeBytes)
		{
			m_position_global = vertex_stride * aligned_vertex;
			out_offset = aligned_vertex;
			m_locked_size = size_bytes;
			return const_cast<void*>(backend_DX11._svertex->lock(m_position_global, size_bytes));
		}
		vb_overflow();
	}
}

// Ported from backend_layer::vb_large_unlock (0x1800f3380)
void backend_layer::vb_large_unlock(u32 count, u32 stride)
{
	backend_DX11._svertex->unlock();
	m_locked_size = 0;
	const u32 aligned = (stride * count + 15u + m_position_global) & ~15u;
	m_position_global = aligned;
	m_position_base = aligned;
}

// Ported from backend_layer::vb_overflow (0x1800f33f0)
void backend_layer::vb_overflow()
{
	R_ASSERT(engine_flags_rendering());
	kickoff(false);
	const u32 f = fence();
	serialize(f);
	vb_onframe();
	backend_DX11._svertex->on_frame();
}

// Ported from backend_layer::vb_onframe (0x1800f55c0)
void backend_layer::vb_onframe()
{
	R_ASSERT(m_locked_size == 0);
	m_position_base = 0;
	m_position_global = 0;
}

void backend_layer::pix_begin(const char* name)
{
	u32* dst = cb.begin(bcmd_pix_begin, 2);
	cb.put(dst, name);
}

void backend_layer::pix_end()
{
	cb.begin(bcmd_pix_end, 0);
}

void backend_layer::phase(u32 new_phase)
{
	u32* dst = cb.begin(bcmd_phase, 1);
	cb.put(dst, new_phase);
}

void backend_layer::enable_submission(int val)
{
	_enable_submission = val;
}

void backend_layer::enable_culling(bool)
{
}

void backend_layer::callback(const fastdelegate::FastDelegate<void()>& cb_fn)
{
	u32* dst = cb.begin(bcmd_callback, 4);
	std::memcpy(dst, &cb_fn, sizeof(cb_fn));
}

void backend_layer::set_viewport(int x, int y, int w, int h, float zmin, float zmax)
{
	vp_x = x;
	vp_y = y;
	vp_w = w;
	vp_h = h;
	u32* dst = cb.begin(bcmd_set_viewport, 6);
	cb.put(dst + 0, x);
	cb.put(dst + 1, y);
	cb.put(dst + 2, w);
	cb.put(dst + 3, h);
	cb.put(dst + 4, zmin);
	cb.put(dst + 5, zmax);
}

void backend_layer::get_viewport(int& x, int& y, int& w, int& h)
{
	x = vp_x;
	y = vp_y;
	w = vp_w;
	h = vp_h;
}

void backend_layer::set_depth_range(float z_min, float z_max)
{
	u32* dst = cb.begin(bcmd_set_depth_range, 2);
	cb.put(dst + 0, z_min);
	cb.put(dst + 1, z_max);
}

void backend_layer::set_clipplane(u32 count, _plane* planes)
{
	if (count && planes)
	{
		u32* dst = cb.begin(bcmd_set_clipplane, 1 + 4 * count);
		cb.put(dst, count);
		std::memcpy(dst + 1, planes, count * sizeof(_plane));
	}
	else
	{
		cb.begin(bcmd_clear_clipplanes, 0);
	}
}

void backend_layer::clear_dsv(float depth, u8 stencil)
{
	u32* dst = cb.begin(bcmd_clear_dsv, 2);
	cb.put(dst + 0, depth);
	cb.put(dst + 1, static_cast<u32>(stencil));
}

void backend_layer::clear_rtv(const _vec4<float>& color)
{
	u32* dst = cb.begin(bcmd_clear_rtv, 4);
	cb.put(dst, color);
}

void backend_layer::copy_resource(const urender::com_unknown_ptr& src, const urender::com_unknown_ptr& dst)
{
	u32* out = cb.begin(bcmd_copy_resource, 4);
	cb.put(out + 0, static_cast<const void*>(src.get()));
	cb.put(out + 2, static_cast<const void*>(dst.get()));
}

void backend_layer::set_filtering(int aniso, float mipbias)
{
	u32* dst = cb.begin(bcmd_set_filtering, 2);
	cb.put(dst + 0, aniso);
	cb.put(dst + 1, mipbias);
}

void backend_layer::set_rtargets(
	const urender::texture_ptr& rt1,
	const urender::texture_ptr& rt2,
	const urender::texture_ptr& rt3,
	const urender::texture_ptr& zb)
{
	u32* dst = cb.begin(bcmd_set_rtargets, 8);
	cb.put(dst + 0, static_cast<const void*>(rt1.get()));
	cb.put(dst + 2, static_cast<const void*>(rt2.get()));
	cb.put(dst + 4, static_cast<const void*>(rt3.get()));
	cb.put(dst + 6, static_cast<const void*>(zb.get()));
}

void backend_layer::set_effect(rshader* shader, int id)
{
	R_ASSERT(id < static_cast<int>(rshader::technique_limit) && id >= 0);
	u32* dst = cb.begin(bcmd_set_effect, 3);
	cb.put(dst + 0, static_cast<const void*>(shader));
	cb.put(dst + 2, id);
}

// Ported from backend_layer::set_shader (0x1800e9e40)
void backend_layer::set_shader(const urender::shader_ptr& shader, const char* technique)
{
	R_ASSERT2(shader.get(), "render-backend cannot use empty shader");
	rshader* sh = const_cast<rshader*>(shader.get());
	const int tech_id = technique ? static_cast<int>(sh->get_tech_id(technique)) : 0;
	set_effect(sh, tech_id);

	const utechnique& tech = sh->techniques[static_cast<u32>(tech_id)];
	if (tech.textures_set)
		set_textures(const_cast<utextureset*>(tech.textures_set.get()), 20.0f);
}

void backend_layer::set_textures(utextureset* textures, float lod)
{
	if (!textures)
		return;
	u32* dst = cb.begin(bcmd_set_textures, 3);
	cb.put(dst + 0, static_cast<const void*>(textures));
	cb.put(dst + 2, lod);
}

void backend_layer::set_texture(const void* const& handle, const urender::texture_ptr& texture)
{
	u32* dst = cb.begin(bcmd_set_texture, 4);
	cb.put(dst + 0, handle);
	cb.put(dst + 2, static_cast<const void*>(texture.get()));
}

void backend_layer::set_geometry(u32 type, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib)
{
	u32* dst = cb.begin(bcmd_set_geometry, 5);
	cb.put(dst + 0, type);
	cb.put(dst + 1, static_cast<const void*>(vb.get()));
	cb.put(dst + 3, static_cast<const void*>(ib.get()));
}

// Ported from backend_layer::set_w(const Fmatrix43&) (0x180033850)
void backend_layer::set_w(const Fmatrix43& m)
{
	R_ASSERT2(std::fabs(det3x3_43(m)) > kFloatZero, "WTF?!!");
	mtx43_to_44(m_w, m);
	mtx_mul(m_wv, m_w, m_v);
	u32* dst = cb.begin_a16(bcmd_set_w, 0, 12);
	cb.put(dst, m);
}

// Ported from backend_layer::set_w(const Fmatrix&) (0x1800ea0e0)
void backend_layer::set_w(const Fmatrix& m)
{
	R_ASSERT2(std::fabs(det3x3_44(m)) > kFloatZero, "WTF?!!");
	m_w = m;
	mtx_mul(m_wv, m_w, m_v);
	Fmatrix43 m43{};
	mtx44_to_43(m43, m);
	u32* dst = cb.begin_a16(bcmd_set_w, 0, 12);
	cb.put(dst, m43);
}

// Ported from backend_layer::set_v (0x1800fe690)
void backend_layer::set_v(const Fmatrix& m)
{
	m_v = m;
	mtx_mul(m_wv, m_w, m_v);
	mtx_mul(m_vp, m_v, m_p);
	u32* dst = cb.begin_a16(bcmd_set_v, 0, 16);
	cb.put(dst, m_v);
}

// Ported from backend_layer::set_p (0x1800f4e60)
void backend_layer::set_p(const Fmatrix& m)
{
	m_p = m;
	mtx_mul(m_vp, m_v, m_p);
	u32* dst = cb.begin_a16(bcmd_set_p, 0, 16);
	cb.put(dst, m_p);
}

// Ported from backend_layer::set_p_altcam (0x1800f28e0)
void backend_layer::set_p_altcam(const Fmatrix& m)
{
	Fmatrix p_alt{};
	mtx_mul(p_alt, rimpl.camera_altxform, m);
	set_p(p_alt);
}

const Fmatrix& backend_layer::get_w()  { return m_w; }
const Fmatrix& backend_layer::get_wv() { return m_wv; }
const Fmatrix& backend_layer::get_v()  { return m_v; }

void backend_layer::cvar_set_matrix(u8 ind, const Fmatrix& v)
{
	u32* dst = cb.begin_a16(bcmd_cvar_set_matrix, 1, 17);
	cb.put(dst, static_cast<u32>(ind));
	cb.put(dst + 1, v);
}

void backend_layer::cvar_set_vector(u8 ind, const _vec4<float>& v)
{
	u32* dst = cb.begin(bcmd_cvar_set_vector, 5);
	cb.put(dst + 0, static_cast<u32>(ind));
	cb.put(dst + 1, v);
}

void backend_layer::cvar_set_array(u8 ind, const _vector* v, u32 count)
{
	u32* dst = cb.begin_a16(bcmd_cvar_set_array, 2, 2 + 4 * count);
	cb.put(dst + 0, static_cast<u32>(ind));
	cb.put(dst + 1, count);
	u32* out = dst + 2;
	for (u32 i = 0; i < count; ++i)
		cb.put(out + 4 * i, v[i]);
}

void backend_layer::cvar_set_int(u8 ind, int v)
{
	u32* dst = cb.begin(bcmd_cvar_set_int, 2);
	cb.put(dst + 0, static_cast<u32>(ind));
	cb.put(dst + 1, v);
}

void backend_layer::draw_indexed(urender::primitive_type pt, u32 basev, u32 countv, u32 starti, u32 pc)
{
	const u32 packed = (pc & 0xFFFFFFu) | ((static_cast<u32>(pt) & 0x7Fu) << 24);
	u32* dst = cb.begin(bcmd_draw_indexed, 4);
	cb.put(dst + 0, packed);
	cb.put(dst + 1, basev);
	cb.put(dst + 2, countv);
	cb.put(dst + 3, starti);
}

void backend_layer::draw_nonindexed(urender::primitive_type pt, u32 basev, u32 pc)
{
	const u32 packed = (pc & 0xFFFFFFu) | ((static_cast<u32>(pt) & 0x7Fu) << 24);
	u32* dst = cb.begin(bcmd_draw_nonindexed, 2);
	cb.put(dst + 0, packed);
	cb.put(dst + 1, basev);
}

void backend_layer::draw_instanced(
	urender::primitive_type pt,
	u32 basev,
	u32 countv,
	u32 starti,
	u32 pc,
	u32 instance_count,
	u32 instance_byteoffset,
	u32 instance_stride,
	int need_instance_id)
{
	const u32 inst_flag = need_instance_id ? (1u << 7) : 0u;
	const u32 packed = (pc & 0xFFFFFFu) | (((static_cast<u32>(pt) & 0x7Fu) | inst_flag) << 24);
	drawinst inst{};
	inst.icount = static_cast<u16>(instance_count);
	inst.istride = static_cast<u16>(instance_stride);

	u32* dst = cb.begin(bcmd_draw_instanced, 6);
	cb.put(dst + 0, packed);
	cb.put(dst + 1, basev);
	cb.put(dst + 2, countv);
	cb.put(dst + 3, starti);
	cb.put(dst + 4, instance_byteoffset);
	cb.put(dst + 5, inst.command);
}

// Ported from backend_layer::draw_squad (0x1800f2a20)
void backend_layer::draw_squad(float z)
{
	u32 offset = 0;
	auto* verts = static_cast<volatile float*>(vb_lock(3u, 12u, offset));
	verts[0] = -1.0f; verts[1] = -1.0f; verts[2] = z;
	verts[3] =  3.0f; verts[4] = -1.0f; verts[5] = z;
	verts[6] = -1.0f; verts[7] =  3.0f; verts[8] = z;
	vb_unlock(3u, 12u);

	const urender::com_unknown_ptr empty_ib;
	set_geometry(8u, backend_DX11._svertex->buffer(), empty_ib);
	draw_nonindexed(urender::pt_trilist, offset, 1u);
}

void backend_layer::occq_begin(_occlusion_query& id)
{
	backend_DX11._occq->_alloc(id);
	u32* dst = cb.begin(bcmd_occq_begin, 2);
	cb.put(dst, &id);
}

void backend_layer::occq_end(_occlusion_query& id)
{
	u32* dst = cb.begin(bcmd_occq_end, 2);
	cb.put(dst, &id);
}

u32 backend_layer::occq_get(_occlusion_query& id)
{
	return backend_DX11._occq->_get(id);
}

const urender::com_unknown_ptr& backend_layer::quad_ib() { return backend_DX11._qindex; }
vertex_stream& backend_layer::vstream() { return *backend_DX11._svertex; }
const urender::texture_ptr& backend_layer::base_dsv() { return backend_DX11._base_dsv; }
const urender::texture_ptr& backend_layer::base_rtv() { return backend_DX11._base_rtv; }
cvar_sceneglobals& backend_layer::cvars() { return *backend_DX11._scenecvars; }
