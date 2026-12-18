#pragma once

#include "backend_command_buffer.h"

class cvar_sceneglobals;
class vertex_stream;
struct _occlusion_query;
struct rsbuffer;
class utextureset;

// Multithreaded command-recording backend proxy (sizeof == 400 / 0x190).
class backend_layer : public urender::backend
{
public:
	u32 cached_geom = 0;
	backend_commandbuffer cb{};
	alignas(16) Fmatrix m_w{};
	alignas(16) Fmatrix m_v{};
	alignas(16) Fmatrix m_p{};
	alignas(16) Fmatrix m_wv{};
	alignas(16) Fmatrix m_vp{};
	int vp_x = 0;
	int vp_y = 0;
	int vp_w = 0;
	int vp_h = 0;
	void* m_vb = nullptr;
	u32 m_position_base = 0;
	u32 m_position_global = 0;
	u32 m_locked_size = 0;
	int _enable_submission = 0;

	backend_layer();
	~backend_layer() override = default;

	// urender::backend overrides (19 vtable slots matching ??_7backend_layer@@6B@)
	void* r_device() override;
	const char* r_device_supported() override;
	const urender::com_unknown_ptr& r_quad_ib() override;
	u32 r_dips() override;
	volatile void* vs_lock(u32 vertex_count, u32 vertex_stride, u32& out_offset) override;
	void vs_unlock(u32 vertex_count, u32 vertex_stride) override;
	const urender::com_unknown_ptr& vs_buffer() override;
	void st_geometry(u32 stride, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib) override;
	void dp_indexed(urender::primitive_type pt, u32 base_vertex, u32 min_vertex, u32 num_vertices, u32 start_index) override;
	void dp_nonindexed(urender::primitive_type pt, u32 start_vertex, u32 primitive_count) override;
	float pixel_offset() override;
	void set_ui_params(const _vector& params) override;
	void st_shader(const urender::shader_ptr& shader, const char* technique) override;
	int is_initialized() override;
	void list_resolutions(u_vector<urender::res_mode, allocator_t, u16>& out) override;
	void ed_make_snapshot(urender::snapshot_ptr snap, bool hdr) override;
	void ed_make_snapshot(u32 flags) override;
	u32 ed_get_pixel_color(const _vec2<int>& uv) override;

	// Command recording & replay control methods
	void kickoff(bool unsafe_serial = false);
	u32 fence();
	void serialize(volatile u32 fence_id);
	void task(fastdelegate::FastDelegate<void()> fn);
	int serial();
	void serial(int val);
	void start();
	void stop();

	void vb_commit();
	volatile void* vb_lock(u32 vertex_count, u32 vertex_stride, u32& out_offset);
	void vb_unlock(u32 count, u32 stride);
	void* vb_large_lock(u32 vertex_count, u32 vertex_stride, u32& out_offset);
	void vb_large_unlock(u32 count, u32 stride);
	void vb_overflow();
	void vb_onframe();

	void pix_begin(const char* name);
	void pix_end();
	void phase(u32 new_phase);
	void enable_submission(int val);
	void enable_culling(bool enable);
	void callback(const fastdelegate::FastDelegate<void()>& cb_fn);

	void set_viewport(int x, int y, int w, int h, float zmin, float zmax);
	void get_viewport(int& x, int& y, int& w, int& h);
	void set_depth_range(float z_min, float z_max);
	void set_clipplane(u32 count, _plane* planes);
	void clear_dsv(float depth, u8 stencil);
	void clear_rtv(const _vec4<float>& color);
	void copy_resource(const urender::com_unknown_ptr& src, const urender::com_unknown_ptr& dst);
	void set_filtering(int aniso, float mipbias);

	void set_rtargets(
		const urender::texture_ptr& rt1,
		const urender::texture_ptr& rt2,
		const urender::texture_ptr& rt3,
		const urender::texture_ptr& zb);
	void set_effect(rshader* shader, int id);
	void set_shader(const urender::shader_ptr& shader, const char* technique);
	void set_textures(utextureset* textures, float lod);
	void set_texture(const void* const& handle, const urender::texture_ptr& texture);
	void set_geometry(u32 type, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib);

	void set_w(const Fmatrix43& m);
	void set_w(const Fmatrix& m);
	void set_v(const Fmatrix& m);
	void set_p(const Fmatrix& m);
	void set_p_altcam(const Fmatrix& m);
	const Fmatrix& get_w();
	const Fmatrix& get_wv();
	const Fmatrix& get_v();

	void cvar_set_matrix(u8 ind, const Fmatrix& v);
	void cvar_set_vector(u8 ind, const _vec4<float>& v);
	void cvar_set_array(u8 ind, const _vector* v, u32 count);
	void cvar_set_int(u8 ind, int v);

	void draw_indexed(urender::primitive_type pt, u32 basev, u32 countv, u32 starti, u32 pc);
	void draw_nonindexed(urender::primitive_type pt, u32 basev, u32 pc);
	void draw_instanced(urender::primitive_type pt, u32 basev, u32 countv, u32 starti, u32 pc, u32 instance_count, u32 instance_byteoffset, u32 instance_stride, int need_instance_id);
	void draw_squad(float z);

	void occq_begin(_occlusion_query& id);
	void occq_end(_occlusion_query& id);
	u32 occq_get(_occlusion_query& id);

	const urender::com_unknown_ptr& quad_ib();
	vertex_stream& vstream();
	const urender::texture_ptr& base_dsv();
	const urender::texture_ptr& base_rtv();
	cvar_sceneglobals& cvars();
};

static_assert(sizeof(backend_layer) == 400, "backend_layer must be 400 bytes");
static_assert(offsetof(backend_layer, cb) == 16, "backend_layer::cb offset mismatch");
static_assert(offsetof(backend_layer, m_w) == 32, "backend_layer::m_w offset mismatch");
static_assert(offsetof(backend_layer, vp_x) == 352, "backend_layer::vp_x offset mismatch");
static_assert(offsetof(backend_layer, _enable_submission) == 388, "backend_layer::_enable_submission offset mismatch");

extern backend_layer backend_mt;

inline backend_layer& backend()
{
	return backend_mt;
}
