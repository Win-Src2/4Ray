#include "stdafx.h"
#include "uBackend_DX11.h"
#include "backend_mt_record.h"
#include <algorithm>

namespace
{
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

	inline void mtx_invert(Fmatrix& dst, const Fmatrix& src)
	{
		float m[4][4];
		std::memcpy(m, &src, sizeof(m));

		const float a0 = m[0][0] * m[1][1] - m[0][1] * m[1][0];
		const float a1 = m[0][0] * m[1][2] - m[0][2] * m[1][0];
		const float a2 = m[0][0] * m[1][3] - m[0][3] * m[1][0];
		const float a3 = m[0][1] * m[1][2] - m[0][2] * m[1][1];
		const float a4 = m[0][1] * m[1][3] - m[0][3] * m[1][1];
		const float a5 = m[0][2] * m[1][3] - m[0][3] * m[1][2];

		const float b0 = m[2][0] * m[3][1] - m[2][1] * m[3][0];
		const float b1 = m[2][0] * m[3][2] - m[2][2] * m[3][0];
		const float b2 = m[2][0] * m[3][3] - m[2][3] * m[3][0];
		const float b3 = m[2][1] * m[3][2] - m[2][2] * m[3][1];
		const float b4 = m[2][1] * m[3][3] - m[2][3] * m[3][1];
		const float b5 = m[2][2] * m[3][3] - m[2][3] * m[3][2];

		const float det = a0 * b5 - a1 * b4 + a2 * b3 + a3 * b2 - a4 * b1 + a5 * b0;
		const float inv_det = 1.0f / det;

		float out[4][4];
		out[0][0] = (+m[1][1] * b5 - m[1][2] * b4 + m[1][3] * b3) * inv_det;
		out[1][0] = (-m[1][0] * b5 + m[1][2] * b2 - m[1][3] * b1) * inv_det;
		out[2][0] = (+m[1][0] * b4 - m[1][1] * b2 + m[1][3] * b0) * inv_det;
		out[3][0] = (-m[1][0] * b3 + m[1][1] * b1 - m[1][2] * b0) * inv_det;

		out[0][1] = (-m[0][1] * b5 + m[0][2] * b4 - m[0][3] * b3) * inv_det;
		out[1][1] = (+m[0][0] * b5 - m[0][2] * b2 + m[0][3] * b1) * inv_det;
		out[2][1] = (-m[0][0] * b4 + m[0][1] * b2 - m[0][3] * b0) * inv_det;
		out[3][1] = (+m[0][0] * b3 - m[0][1] * b1 + m[0][2] * b0) * inv_det;

		out[0][2] = (+m[3][1] * a5 - m[3][2] * a4 + m[3][3] * a3) * inv_det;
		out[1][2] = (-m[3][0] * a5 + m[3][2] * a2 - m[3][3] * a1) * inv_det;
		out[2][2] = (+m[3][0] * a4 - m[3][1] * a2 + m[3][3] * a0) * inv_det;
		out[3][2] = (-m[3][0] * a3 + m[3][1] * a1 - m[3][2] * a0) * inv_det;

		out[0][3] = (-m[2][1] * a5 + m[2][2] * a4 - m[2][3] * a3) * inv_det;
		out[1][3] = (+m[2][0] * a5 - m[2][2] * a2 + m[2][3] * a1) * inv_det;
		out[2][3] = (-m[2][0] * a4 + m[2][1] * a2 - m[2][3] * a0) * inv_det;
		out[3][3] = (+m[2][0] * a3 - m[2][1] * a1 + m[2][2] * a0) * inv_det;

		std::memcpy(&dst, out, sizeof(dst));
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
}

// ============================================================================
// cbackend_base implementation (ported from uBackend.cpp / urender_m.dll)
// ============================================================================

// Ported from cbackend_base::cbackend_base (0x18011df50)
cbackend_base::cbackend_base()
{
	initialized = 0;
}

// Ported from cbackend_base::~cbackend_base (0x1800f78b0)
cbackend_base::~cbackend_base() = default;

u32 cbackend_base::ed_get_pixel_color(const _vec2<int>&)
{
	debug::fatal("Not Implemented Yet");
	return 0;
}

int cbackend_base::ed_pps_supported() const
{
	return 0;
}

void cbackend_base::ed_save_snapshot(const char*, vfs::reader_base&)
{
	debug::fatal("Illegal call!");
}

// Ported from cbackend_base::ed_make_snapshot(snapshot_ptr, bool) (0x1800f7fb0)
void cbackend_base::ed_make_snapshot(const urender::snapshot_ptr& snap, bool hdr)
{
	if (hdr)
		_snapshot_hdr_buffer = snap;
	else
		_snapshot_buffer = snap;
}

// Ported from cbackend_base::ed_make_snapshot(u32) (0x1800f8020)
void cbackend_base::ed_make_snapshot(u32 flags)
{
	_hq_mode = static_cast<hq_mode>(flags);
}

void cbackend_base::ed_dump_snapshot_hdr(const urender::texture_ptr&)
{
}

void cbackend_base::set_ui_params(const _vector&)
{
	debug::fatal("not implemented");
}

// Ported from cbackend_base::set_w(const Fmatrix43&) (0x1800f5cb0)
void cbackend_base::set_w(const Fmatrix43& m)
{
	mtx43_to_44(m_w, m);
	mtx_invert(m_iw, m_w);
	mtx_mul(m_wv, m_w, m_v);
	mtx_mul(m_wvp, m_wv, m_p);
}

// Ported from cbackend_base::set_w(const Fmatrix&) (0x1800f6260)
void cbackend_base::set_w(const Fmatrix& m)
{
	m_w = m;
	mtx_invert(m_iw, m_w);
	mtx_mul(m_wv, m_w, m_v);
	mtx_mul(m_wvp, m_wv, m_p);
}

// Ported from cbackend_base::set_v (0x1800f67d0)
void cbackend_base::set_v(const Fmatrix& m)
{
	m_v = m;
	mtx_invert(m_iv, m_v);
	mtx_mul(m_wv, m_w, m_v);
	mtx_mul(m_vp, m_v, m_p);
	mtx_mul(m_wvp, m_wv, m_p);
}

// Ported from cbackend_base::set_p (0x1800f6e80)
void cbackend_base::set_p(const Fmatrix& m)
{
	m_p = m;
	mtx_invert(m_ip, m_p);
	mtx_mul(m_vp, m_v, m_p);
	mtx_mul(m_wvp, m_wv, m_p);
}

// Ported from cbackend_base::pformat_bytesize (0x1800f7400)
u32 cbackend_base::pformat_bytesize(pformat::type fmt)
{
	switch (fmt)
	{
	case pformat::_4xU8n:
	case pformat::_4xS8n:
	case pformat::_D24S8:
	case pformat::_D32F:
	case pformat::_1xFP32:
	case pformat::_4xU8n_sRGB:
	case pformat::_4xU8nL:
		return 4;
	case pformat::_2xU8n:
	case pformat::_2xU8nL:
		return 2;
	case pformat::_4xFP16:
	case pformat::_4xU16:
		return 8;
	default:
		debug::fatal("nodefault: reached");
		return 0;
	}
}

urender::com_unknown_ptr cbackend_base::create_sbuffer(const urender::com_unknown_ptr&)
{
	debug::fatal("Illegal call: unsupported by backend!");
	return {};
}

void cbackend_base::set_sbuffer(rsbuffer*)
{
	debug::fatal("Illegal call: unsupported by backend!");
}

void cbackend_base::copy_resource(const urender::com_unknown_ptr&, const urender::com_unknown_ptr&)
{
	debug::fatal("Illegal call: unsupported by backend!");
}

float cbackend_base::pixel_offset()
{
	return 0.5f;
}

int cbackend_base::lmblur_support()
{
	return 0;
}

// Ported from cbackend_base::set_shader (0x1800f74b0)
void cbackend_base::set_shader(const urender::shader_ptr& sh, const char* tech)
{
	R_ASSERT2(sh.get(), "render-backend cannot use empty shader");
	rshader* shader = const_cast<rshader*>(sh.get());
	const int tech_id = tech ? static_cast<int>(shader->get_tech_id(tech)) : 0;
	set_effect(shader, tech_id);

	const utechnique& t = shader->techniques[static_cast<u32>(tech_id)];
	set_textures(const_cast<utextureset*>(t.textures_set.get()), 20.0f);
}

void cbackend_base::set_texture(const void* const&, rtexture*)
{
	debug::fatal("Illegal Call!");
}

// Ported from cbackend_base::draw_squad (0x1800f7660)
void cbackend_base::draw_squad(float scale)
{
	u32 offset = 0;
	auto* verts = static_cast<volatile float*>(backend_mt.vb_lock(3u, 12u, offset));
	verts[0] = -1.0f; verts[1] = -1.0f; verts[2] = scale;
	verts[3] =  3.0f; verts[4] = -1.0f; verts[5] = scale;
	verts[6] = -1.0f; verts[7] =  3.0f; verts[8] = scale;
	backend_mt.vb_unlock(3u, 12u);

	const urender::com_unknown_ptr empty_ib;
	set_geometry(8u, _svertex->buffer(), empty_ib);
	draw_nonindexed(urender::pt_trilist, offset, 1u);
}

int cbackend_base::initialize()
{
	initialized = 1;
	return 1;
}

void* cbackend_base::video_context_create(u32, u32)
{
	return nullptr;
}

void cbackend_base::video_context_destroy(void*)
{
}

int cbackend_base::video_render(void*, fastdelegate::FastDelegate<void(void*, u32)>, fastdelegate::FastDelegate<void()>)
{
	return 1;
}

void cbackend_base::enable_depth_range(bool)
{
}

void cbackend_base::set_depth_range(float, float)
{
}

u32 cbackend_base::hw_id()
{
	return 0;
}

// Ported from cbackend_base::list_resolutions (0x1800f7770)
void cbackend_base::list_resolutions(u_vector<urender::res_mode, allocator_t, u16>& out)
{
	R_ASSERT(!out.empty());
	std::sort(out.begin(), out.end(), [](const urender::res_mode& a, const urender::res_mode& b)
	{
		return (a.x != b.x) ? (a.x < b.x) : (a.y < b.y);
	});
	auto* unique_end = std::unique(out.begin(), out.end(), [](const urender::res_mode& a, const urender::res_mode& b)
	{
		return a.x == b.x && a.y == b.y;
	});
	out.erase(unique_end, out.end());
	const urender::res_mode& best = out.back();
	engine_set_aspect_ratio_hardware(static_cast<float>(best.x) / static_cast<float>(best.y));
}

int cbackend_base::is_lockable_pformat(pformat::type fmt)
{
	return (fmt == pformat::_1xFP32DYN) ? 1 : 0;
}

int cbackend_base::is_initialized()
{
	return initialized;
}

// Ported from create_qib (0x1800f7930)
urender::com_unknown_ptr create_qib()
{
	constexpr u32 kQuadCount = 2048;
	u16 indices[kQuadCount * 6]{};
	for (u32 i = 0; i < kQuadCount; ++i)
	{
		const u16 base = static_cast<u16>(i * 4);
		indices[i * 6 + 0] = static_cast<u16>(base + 0);
		indices[i * 6 + 1] = static_cast<u16>(base + 1);
		indices[i * 6 + 2] = static_cast<u16>(base + 2);
		indices[i * 6 + 3] = static_cast<u16>(base + 3);
		indices[i * 6 + 4] = static_cast<u16>(base + 2);
		indices[i * 6 + 5] = static_cast<u16>(base + 1);
	}
	return backend_DX11.create_immutable_ib(sizeof(indices), indices, 0);
}
