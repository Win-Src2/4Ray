#pragma once

// Dynamic loader for DXGI / D3D11 / D3DCompiler (sizeof == 72).
struct stub_DX11
{
	using PFN_CreateDXGIFactory = HRESULT(WINAPI*)(REFIID riid, void** ppFactory);
	using PFN_D3D11CreateDevice = HRESULT(WINAPI*)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
	using PFN_D3DCompile = HRESULT(WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
	using PFN_D3DReflect = HRESULT(WINAPI*)(LPCVOID, SIZE_T, REFIID, void**);
	using PFN_D3DGetInputSignatureBlob = HRESULT(WINAPI*)(LPCVOID, SIZE_T, ID3DBlob**);
	using PFN_D3DDisassemble = HRESULT(WINAPI*)(LPCVOID, SIZE_T, UINT, LPCSTR, ID3DBlob**);

	HINSTANCE _hDXGI = nullptr;
	HINSTANCE _hD3D11 = nullptr;
	HINSTANCE _hD3DCompiler = nullptr;
	PFN_CreateDXGIFactory CreateDXGIFactory = nullptr;
	PFN_D3D11CreateDevice D3D11CreateDevice = nullptr;
	PFN_D3DCompile D3DCompile = nullptr;
	PFN_D3DReflect D3DReflect = nullptr;
	PFN_D3DGetInputSignatureBlob D3DGetInputSignatureBlob = nullptr;
	PFN_D3DDisassemble D3DDisassemble = nullptr;

	stub_DX11();
	~stub_DX11();
	void cleanup();
};
static_assert(sizeof(stub_DX11) == 72, "stub_DX11 must be 72 bytes");

struct _constructable
{
	virtual _constructable* _construct() { return this; }
	virtual void _destruct() {}
	virtual ~_constructable() = default;
};
static_assert(sizeof(_constructable) == 8, "_constructable must be 8 bytes");

struct _occlusion_query
{
	urender::com_unknown_ptr Q;
	u32 O = 0;
};
static_assert(sizeof(_occlusion_query) == 16, "_occlusion_query must be 16 bytes");

// Base occlusion query pool server (sizeof == 48, 11 vtable slots).
class _occlusion_query_server : public _constructable
{
public:
	r_vector<urender::com_unknown_ptr> pool;
	u32 pool_size = 0;
	u32 order = 0;

	_occlusion_query_server();
	_constructable* _construct() override;
	void _destruct() override;
	~_occlusion_query_server() override = default;

	virtual urender::com_unknown_ptr i_create() = 0;
	virtual u32 i_get(const urender::com_unknown_ptr& q) = 0;
	virtual void i_begin(const urender::com_unknown_ptr& q) = 0;
	virtual void i_end(const urender::com_unknown_ptr& q) = 0;
	virtual void pred_begin(u32 id);
	virtual void pred_end(u32 id);
	virtual void cond_begin(u32 id);
	virtual void cond_end();

	void _alloc(_occlusion_query& id);
	void _free(_occlusion_query& id);
	void _begin(_occlusion_query& id);
	void _end(_occlusion_query& id);
	u32 _get(_occlusion_query& id);
};
static_assert(sizeof(_occlusion_query_server) == 48, "_occlusion_query_server must be 48 bytes");

// DX11 occlusion query & predication server (sizeof == 560).
class _occlusion_query_server_DX11 : public _occlusion_query_server
{
public:
	ID3D11Predicate* predicates[64]{};

	_occlusion_query_server_DX11() = default;
	_constructable* _construct() override;
	void _destruct() override;
	~_occlusion_query_server_DX11() override = default;

	urender::com_unknown_ptr i_create() override;
	u32 i_get(const urender::com_unknown_ptr& q) override;
	void i_begin(const urender::com_unknown_ptr& q) override;
	void i_end(const urender::com_unknown_ptr& q) override;
	void pred_begin(u32 id) override;
	void pred_end(u32 id) override;
	void cond_begin(u32 id) override;
	void cond_end() override;
};
static_assert(sizeof(_occlusion_query_server_DX11) == 560, "_occlusion_query_server_DX11 must be 560 bytes");

// Dynamic streaming vertex buffer interface (sizeof == 8, 6 vtable slots matching _vertex_stream_DX11).
class vertex_stream
{
public:
	virtual const urender::com_unknown_ptr& buffer() = 0;
	virtual void on_frame() = 0;
	virtual void update(void* data, u32 pos, u32 size) = 0;
	virtual volatile void* lock(u32 pos, u32 size) = 0;
	virtual void unlock() = 0;
	virtual ~vertex_stream() = default;
};
static_assert(sizeof(vertex_stream) == 8, "vertex_stream must be 8 bytes");

// DX11 dynamic vertex buffer ring implementation (sizeof == 24).
class _vertex_stream_DX11 : public vertex_stream
{
public:
	gtl::intrusive_ptr_com<ID3D11Buffer> p_vb;
	u32 m_size = 0;

	_vertex_stream_DX11();
	~_vertex_stream_DX11() override;

	const urender::com_unknown_ptr& buffer() override;
	void on_frame() override;
	void update(void* data, u32 pos, u32 size) override;
	volatile void* lock(u32 pos, u32 size) override;
	void unlock() override;
private:
	void _clear();
};
static_assert(sizeof(_vertex_stream_DX11) == 24, "_vertex_stream_DX11 must be 24 bytes");

urender::com_unknown_ptr create_qib();

struct texture_handle11
{
	str_shared _name;
	u32 _handle = 0;
};
static_assert(sizeof(texture_handle11) == 16, "texture_handle11 must be 16 bytes");

class technique_reflection11
{
public:
	ID3DX11EffectTechnique* _technique = nullptr;
	u_svector<texture_handle11, 16, u16> _used_textures;

	technique_reflection11();
	void release();
};
static_assert(sizeof(technique_reflection11) == 288, "technique_reflection11 must be 288 bytes");

class effect_reflection11
{
public:
	u_vector<technique_reflection11*, allocator_t, u16> _techniques;
	ID3DX11Effect* _effect = nullptr;

	effect_reflection11();
	~effect_reflection11();
	void release();
};
static_assert(sizeof(effect_reflection11) == 40, "effect_reflection11 must be 40 bytes");

// Global shader constant-buffer & sampler manager (sizeof == 14176).
class cbuffer_manager
{
public:
	static constexpr u32 kMaxBuffers = 14;
	static constexpr u32 kMaxStorageVecs = 640;

	u32 dirtymask = 0;
	pair<void*, u32> shadow[kMaxBuffers]{};
	const void* upperbound[kMaxBuffers]{};
	gtl::intrusive_ptr_com<ID3D11Buffer> cbs[kMaxBuffers];
	union
	{
		_vector storage[kMaxStorageVecs];
		u8 _storage_raw[sizeof(_vector) * kMaxStorageVecs]{};
	};
	u8 sizes[kMaxStorageVecs]{};
	gtl::intrusive_ptr_com<ID3D11SamplerState> samplers_a4[8];
	gtl::intrusive_ptr_com<ID3D11SamplerState> samplers_a16[8];
	u32 construct_gvarid = 0;
	u_svector<pair<const char*, u32>, 16, u16> mapping_cbs;
	u_svector<pair<const char*, u32>, 128, u16> mapping_var;
	u_sarray<u32, 80> remapping;

	cbuffer_manager();
	~cbuffer_manager();

	void construct_cbuffer_begin(const char* name);
	void construct_cbuffer_end();
	void construct_cbuffer_var(const char* name, u32 size);
	void construct();
	void bind(ID3DX11Effect* effect);
	u32 get_handle(const char* name);
	const u32& get_handle(u8 cvar_id);
	void commit_data();
	void commit();
	u32 access(u32 cvar_id);
	u32 access(u32 cvar_id, u32& max_size);
	void set_vec1(u32 id, const _vector& v);
	void set_vec3(u32 id, const _vector* __restrict m);
	void set_vec4(u32 id, const _vector* __restrict m);
	void set_vecA(u32 id, const _vector* __restrict arr, u32 count);
	void set_vecN(u32 id, const _vector* __restrict m);

	void initialize() { construct(); }
	void destroy() {}
	void flush() { commit_data(); }
};
static_assert(sizeof(cbuffer_manager) == 14176, "cbuffer_manager must be 14176 bytes");
static_assert(offsetof(cbuffer_manager, storage) == 464, "cbuffer_manager::storage offset mismatch");
static_assert(offsetof(cbuffer_manager, samplers_a4) == 11344, "cbuffer_manager::samplers_a4 offset mismatch");
static_assert(offsetof(cbuffer_manager, remapping) == 13832, "cbuffer_manager::remapping offset mismatch");

// Scene-wide cvar binding table (sizeof == 1376).
class cvar_sceneglobals
{
public:
	Fmatrix _prev_xform_value{};
	urender::com_unknown_ptr _particles_quad;
	u_svector<pair<const char*, u8>, 80, u16> strings_mapping;

	cvar_sceneglobals();
	~cvar_sceneglobals();

	void update();
	void ambient_normal(float t);
	void ambient_envlit();
	void initialize() {}
	void bind_frame() {}
	u8 lookup(const char* name) const;
};
static_assert(sizeof(cvar_sceneglobals) == 1376, "cvar_sceneglobals must be 1376 bytes");

struct rsbuffer;

// Base DX/console backend (sizeof == 688 / 0x2b0, 81 vtable slots).
class cbackend_base
{
public:
	enum hq_mode : int
	{
		hqm_default          = 0,
		hqm_to_accum0        = 1,
		hqm_to_accum1        = 2,
		hqm_a0_to_backbuffer = 3,
		hqm_a1_to_backbuffer = 4,
	};

	struct locked_surface
	{
		void* data = nullptr;
		u32 row_pitch = 0;
	};
	static_assert(sizeof(locked_surface) == 16, "cbackend_base::locked_surface must be 16 bytes");

	urender::snapshot_ptr _snapshot_buffer;
	urender::snapshot_ptr _snapshot_hdr_buffer;
	hq_mode _hq_mode = hqm_default;
	u32 _stat_dcls = 0;
	u32 _stat_dips = 0;
	u32 _stat_states = 0;
	u32 _stat_diptimer = 0;
	_occlusion_query_server* _occq = nullptr;
	vertex_stream* _svertex = nullptr;
	urender::com_unknown_ptr _qindex;
	cvar_sceneglobals* _scenecvars = nullptr;
	urender::texture_ptr _base_rtv;
	urender::texture_ptr _base_dsv;
	Fmatrix m_w{};
	Fmatrix m_v{};
	Fmatrix m_p{};
	Fmatrix m_iw{};
	Fmatrix m_iv{};
	Fmatrix m_ip{};
	Fmatrix m_wv{};
	Fmatrix m_vp{};
	Fmatrix m_wvp{};
	u32 _phase = 0;
	volatile int initialized = 0;
	u8 _tail_pad[8]{};

	cbackend_base();

	// Slots 0..6
	virtual u32 ed_get_pixel_color(const _vec2<int>& uv);
	virtual int ed_pps_supported() const;
	virtual void ed_save_snapshot(const char* name, vfs::reader_base& reader);
	// Overloaded ed_make_snapshot (reverse order for MSVC vtable slots 3..4)
	virtual void ed_make_snapshot(const urender::snapshot_ptr& snap, bool hdr);
	virtual void ed_make_snapshot(u32 flags);
	virtual void ed_dump_snapshot_hdr(const urender::texture_ptr& tex);
	virtual void set_ui_params(const _vector& params);

	// Slots 7..10 (overloaded set_w: reverse order for MSVC vtable slots 7..8)
	virtual void set_w(const Fmatrix43& m);
	virtual void set_w(const Fmatrix& m);
	virtual void set_v(const Fmatrix& m);
	virtual void set_p(const Fmatrix& m);

	// Slots 11..29 (pure virtual)
	virtual void cvar_set_matrix(u8 id, const Fmatrix& m) = 0;
	virtual void cvar_set_vector(u8 id, const _vec4<float>& v) = 0;
	virtual void cvar_set_array(u8 id, const _vector* arr, u32 count) = 0;
	virtual void cvar_set_int(u8 id, int v) = 0;
	virtual urender::com_unknown_ptr mvb_create(u32 size) = 0;
	virtual urender::com_unknown_ptr ivb_create(u32 size) = 0;
	virtual void* mvb_lock(const urender::com_unknown_ptr& vb) = 0;
	virtual void mvb_unlock(const urender::com_unknown_ptr& vb, u32 offset, u32 size) = 0;
	virtual void ivb_update(const void* data, const urender::com_unknown_ptr& vb, u32 size) = 0;
	virtual urender::com_unknown_ptr mib_create(u32 size) = 0;
	virtual urender::com_unknown_ptr iib_create(u32 size) = 0;
	virtual void* mib_lock(const urender::com_unknown_ptr& ib) = 0;
	virtual void mib_unlock(const urender::com_unknown_ptr& ib, u32 offset, u32 size) = 0;
	virtual void iib_update(const void* data, const urender::com_unknown_ptr& ib, u32 size) = 0;
	virtual urender::com_unknown_ptr create_immutable_vb(u32 size, const void* data, int flag) = 0;
	virtual urender::com_unknown_ptr create_immutable_ib(u32 size, const void* data, int flag) = 0;
	virtual urender::com_unknown_ptr create_mutable_texture(pformat::type fmt, _vec4<int>& dims, const void* data) = 0;
	virtual pair<urender::com_unknown_ptr, urender::com_unknown_ptr> create_renderable_tex(pformat::type fmt, _vec3<int>& dims) = 0;
	virtual u32 pformat_translate(pformat::type fmt) = 0;

	// Slots 30..33
	virtual u32 pformat_bytesize(pformat::type fmt);
	virtual urender::com_unknown_ptr create_sbuffer(const urender::com_unknown_ptr& src);
	virtual void set_sbuffer(rsbuffer* buf);
	virtual void copy_resource(const urender::com_unknown_ptr& dst, const urender::com_unknown_ptr& src);

	// Slots 34..46 (pure virtual)
	virtual void load_surface_from_RAM(const urender::com_unknown_ptr& dst, u32 mip, u32 slice, const void* data, u32 pitch) = 0;
	virtual void load_surface_from_surface(const urender::com_unknown_ptr& dst, u32 dst_sub, const urender::com_unknown_ptr& src, u32 src_sub, bool flag) = 0;
	virtual u32 load_surface_partial(const urender::com_unknown_ptr& dst, u32 mip, u32 slice, void* const src, u32 w, u32 h) = 0;
	virtual locked_surface lock_surface(const urender::com_unknown_ptr& surf, bool write, bool wait) = 0;
	virtual void unlock_surface(const urender::com_unknown_ptr& surf) = 0;
	virtual urender::com_unknown_ptr effect_create(gtl::intrusive_ptr<vfs::ireader> file, r_vector<utechnique>& tset) = 0;
	virtual int effect_compile(gtl::intrusive_ptr<vfs::ireader> file, gtl::intrusive_ptr<vfs::iwriter> dst, const r_vector<pair<const char*, const char*>>& macros) = 0;
	virtual void effect_maphandles(const urender::com_unknown_ptr& fx, const void* const data, r_vector<pair<const char*, const void*>>& out) = 0;
	virtual void shader_disassemble(const urender::com_unknown_ptr& fx, const void* bytecode, u32 size, gtl::intrusive_ptr<vfs::iwriter> dst) = 0;
	virtual void effects_reset_begin(const r_vector<urender::shader_ptr>& shaders) = 0;
	virtual void effects_reset_end() = 0;
	virtual void shaders_reset(const r_vector<urender::shader_ptr>& shaders) = 0;
	virtual void readback_vbib(fastdelegate::FastDelegate<void(const void*, const void*, const void*)> cb, const void* ctx, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib) = 0;

	// Slots 47..49
	virtual float pixel_offset();
	virtual int lmblur_support();
	virtual void set_shader(const urender::shader_ptr& sh, const char* tech);

	// Slots 50..52 (pure virtual)
	virtual void set_rtargets(const urender::texture_ptr& rt0, const urender::texture_ptr& rt1, const urender::texture_ptr& rt2, const urender::texture_ptr& dsv) = 0;
	virtual void set_effect(rshader* sh, int tech_id) = 0;
	virtual void set_textures(utextureset* tset, float priority) = 0;

	// Slot 53
	virtual void set_texture(const void* const& handle, rtexture* tex);

	// Slots 54..61 (pure virtual)
	virtual void set_clipplane(u32 idx, _plane* plane) = 0;
	virtual void set_viewport(int x, int y, int w, int h, float zmin, float zmax) = 0;
	virtual void set_filtering(int mode, float aniso) = 0;
	virtual void set_stencilref(int ref) = 0;
	virtual void set_geometry(u32 stride, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib) = 0;
	virtual void draw_instanced(urender::primitive_type pt, u32 idx_cnt, u32 inst_cnt, u32 start_idx, int base_vtx, u32 start_inst, u32 vtx_cnt, u32 start_vtx, int flag) = 0;
	virtual void draw_indexed(urender::primitive_type pt, u32 base_vtx, u32 min_vtx, u32 num_vtx, u32 start_idx) = 0;
	virtual void draw_nonindexed(urender::primitive_type pt, u32 start_vtx, u32 prim_cnt) = 0;

	// Slot 62
	virtual void draw_squad(float scale);

	// Slots 63..70 (pure virtual)
	virtual void clear_rtv(const _vec4<float>& color) = 0;
	virtual void clear_dsv(float depth, u8 stencil) = 0;
	virtual int initialize() = 0;
	virtual void release_context() = 0;
	virtual void capture_context(int flag) = 0;
	virtual void destroy() = 0;
	virtual bool scene_begin() = 0;
	virtual void scene_end() = 0;

	// Slots 71..80
	virtual void* video_context_create(u32 w, u32 h);
	virtual void video_context_destroy(void* ctx);
	virtual int video_render(void* ctx, fastdelegate::FastDelegate<void(void*, u32)> on_lock, fastdelegate::FastDelegate<void()> on_unlock);
	virtual void enable_depth_range(bool enable);
	virtual void set_depth_range(float zmin, float zmax);
	virtual u32 hw_id();
	virtual void list_resolutions(u_vector<urender::res_mode, allocator_t, u16>& out);
	virtual int is_lockable_pformat(pformat::type fmt);
	virtual ~cbackend_base() = 0;
	virtual int is_initialized();
};

static_assert(sizeof(cbackend_base) == 688, "cbackend_base must be 688 bytes");
static_assert(offsetof(cbackend_base, _hq_mode) == 24, "cbackend_base::_hq_mode offset mismatch");
static_assert(offsetof(cbackend_base, m_w) == 96, "cbackend_base::m_w offset mismatch");
static_assert(offsetof(cbackend_base, _phase) == 672, "cbackend_base::_phase offset mismatch");
static_assert(offsetof(cbackend_base, initialized) == 676, "cbackend_base::initialized offset mismatch");

// DirectX 11 hardware backend (sizeof == 1280 / 0x500, 83 vtable slots).
class cbackend_DX11 : public cbackend_base
{
public:
	struct layout_pair
	{
		gtl::intrusive_ptr_com<ID3D11InputLayout> layout;
		u32 key = 0;
	};

	stub_DX11 link{};
	gtl::intrusive_ptr_com<ID3D11Texture2D> p_base_rtexture;
	gtl::intrusive_ptr_com<ID3D11DepthStencilView> p_base_dsv_rw;
	gtl::intrusive_ptr_com<ID3D11DepthStencilView> p_base_dsv_ro;
	gtl::intrusive_ptr_com<ID3D11Texture2D> _dxt1_swaper;
	gtl::intrusive_ptr_com<ID3D11Texture2D> _dxt5_swaper;
	bool on_predicate = false;
	gtl::intrusive_ptr_com<IDXGISwapChain> p_swap_chain;
	gtl::intrusive_ptr_com<ID3D11Device> p_device;
	gtl::intrusive_ptr_com<ID3D11DeviceContext> p_context;
	gtl::intrusive_ptr_com<IDXGIFactory> p_dxgi_factory;
	u32 id_vendor = 0;
	u32 id_device = 0;
	gtl::intrusive_ptr_com<IDXGIAdapter> p_adapter;
	gtl::intrusive_ptr_com<IDXGIOutput> p_output;
	gtl::intrusive_ptr_com<ID3DX11Effect> e_pool_effect;
	gtl::intrusive_ptr_com<ID3DX11Effect> e_default;
	gtl::intrusive_ptr_com<ID3DX11Effect> e_layout;
	gtl::intrusive_ptr_com<ID3DX11Effect> e_current;
	ID3DX11EffectPass* e_current_pass = nullptr;
	int e_current_tech_id = 0;
	urender::shader_ptr e_current_shader;
	bool _so_wireframe = false;
	bool _so_disable_stn = false;
	urender::com_unknown_ptr tcs[5];
	gtl::intrusive_ptr_com<ID3D11RenderTargetView> p_rtv[4];
	u32 p_rtv_counter = 0;
	gtl::intrusive_ptr_com<ID3D11DepthStencilView> p_dsv;
	ID3D11InputLayout* cur_layout = nullptr;
	ID3D11Buffer* vb = nullptr;
	ID3D11Buffer* ib = nullptr;
	u32 vb_stride = 0;
	r_vector<layout_pair> layouts;
	u32 c_w = 0;
	u32 c_v = 0;
	u32 c_p = 0;
	u32 c_iw = 0;
	u32 c_iv = 0;
	u32 c_ip = 0;
	u32 c_wv = 0;
	u32 c_vp = 0;
	u32 c_wvp = 0;
	u32 c_shortcut_surfparams = 0;
	u32 c_shortcut_surfcolor = 0;
	u32 c_cliplanes = 0;
	u32 c_ivp = 0;
	u32 _pad_ivp = 0;
	Fmatrix m_ivp{};
	u_vector<effect_reflection11*, allocator_t, u16> _effect_reflections;
	int _af_level = 0;
	float _curr_disp_value = 0.0f;
	ID3D11ShaderResourceView* _curr_hm = nullptr;
	u32 _pixel_color = 0;
	_vec2<int> _pixel_color_uv{};
	gtl::intrusive_ptr_com<ID3D11Texture2D> _pixel_color_tex;
	u8 _tail_pad_dx11[8]{};

	cbackend_DX11();
	~cbackend_DX11() override;

	// cbackend_base overrides
	u32 ed_get_pixel_color(const _vec2<int>& uv) override;
	int ed_pps_supported() const override;
	void ed_save_snapshot(const char* name, vfs::reader_base& reader) override;
	void ed_dump_snapshot_hdr(const urender::texture_ptr& tex) override;

	void set_w(const Fmatrix43& m) override;
	void set_w(const Fmatrix& m) override;
	void set_v(const Fmatrix& m) override;
	void set_p(const Fmatrix& m) override;

	void cvar_set_matrix(u8 id, const Fmatrix& m) override;
	void cvar_set_vector(u8 id, const _vec4<float>& v) override;
	void cvar_set_array(u8 id, const _vector* arr, u32 count) override;
	void cvar_set_int(u8 id, int v) override;

	urender::com_unknown_ptr mvb_create(u32 size) override;
	urender::com_unknown_ptr ivb_create(u32 size) override;
	void* mvb_lock(const urender::com_unknown_ptr& vb) override;
	void mvb_unlock(const urender::com_unknown_ptr& vb, u32 offset, u32 size) override;
	void ivb_update(const void* data, const urender::com_unknown_ptr& vb, u32 size) override;

	urender::com_unknown_ptr mib_create(u32 size) override;
	urender::com_unknown_ptr iib_create(u32 size) override;
	void* mib_lock(const urender::com_unknown_ptr& ib) override;
	void mib_unlock(const urender::com_unknown_ptr& ib, u32 offset, u32 size) override;
	void iib_update(const void* data, const urender::com_unknown_ptr& ib, u32 size) override;

	urender::com_unknown_ptr create_immutable_vb(u32 size, const void* data, int flag) override;
	urender::com_unknown_ptr create_immutable_ib(u32 size, const void* data, int flag) override;
	urender::com_unknown_ptr create_mutable_texture(pformat::type fmt, _vec4<int>& dims, const void* data) override;
	pair<urender::com_unknown_ptr, urender::com_unknown_ptr> create_renderable_tex(pformat::type fmt, _vec3<int>& dims) override;
	u32 pformat_translate(pformat::type fmt) override;

	urender::com_unknown_ptr create_sbuffer(const urender::com_unknown_ptr& src) override;
	void set_sbuffer(rsbuffer* buf) override;
	void copy_resource(const urender::com_unknown_ptr& dst, const urender::com_unknown_ptr& src) override;

	void load_surface_from_RAM(const urender::com_unknown_ptr& dst, u32 mip, u32 slice, const void* data, u32 pitch) override;
	void load_surface_from_surface(const urender::com_unknown_ptr& dst, u32 dst_sub, const urender::com_unknown_ptr& src, u32 src_sub, bool flag) override;
	u32 load_surface_partial(const urender::com_unknown_ptr& dst, u32 mip, u32 slice, void* const src, u32 w, u32 h) override;
	locked_surface lock_surface(const urender::com_unknown_ptr& surf, bool write, bool wait) override;
	void unlock_surface(const urender::com_unknown_ptr& surf) override;

	urender::com_unknown_ptr effect_create(gtl::intrusive_ptr<vfs::ireader> file, r_vector<utechnique>& tset) override;
	int effect_compile(gtl::intrusive_ptr<vfs::ireader> file, gtl::intrusive_ptr<vfs::iwriter> dst, const r_vector<pair<const char*, const char*>>& macros) override;
	void effect_maphandles(const urender::com_unknown_ptr& fx, const void* const data, r_vector<pair<const char*, const void*>>& out) override;
	void shader_disassemble(const urender::com_unknown_ptr& fx, const void* bytecode, u32 size, gtl::intrusive_ptr<vfs::iwriter> dst) override;
	void effects_reset_begin(const r_vector<urender::shader_ptr>& shaders) override;
	void effects_reset_end() override;
	void shaders_reset(const r_vector<urender::shader_ptr>& shaders) override;
	void readback_vbib(fastdelegate::FastDelegate<void(const void*, const void*, const void*)> cb, const void* ctx, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib) override;

	float pixel_offset() override;
	int lmblur_support() override;

	void set_rtargets(const urender::texture_ptr& rt0, const urender::texture_ptr& rt1, const urender::texture_ptr& rt2, const urender::texture_ptr& dsv) override;
	void set_effect(rshader* sh, int tech_id) override;
	void set_textures(utextureset* tset, float priority) override;
	void set_texture(const void* const& handle, rtexture* tex) override;

	void set_clipplane(u32 idx, _plane* plane) override;
	void set_viewport(int x, int y, int w, int h, float zmin, float zmax) override;
	void set_filtering(int mode, float aniso) override;
	void set_stencilref(int ref) override;
	void set_geometry(u32 stride, const urender::com_unknown_ptr& vb, const urender::com_unknown_ptr& ib) override;
	void draw_instanced(urender::primitive_type pt, u32 idx_cnt, u32 inst_cnt, u32 start_idx, int base_vtx, u32 start_inst, u32 vtx_cnt, u32 start_vtx, int flag) override;
	void draw_indexed(urender::primitive_type pt, u32 base_vtx, u32 min_vtx, u32 num_vtx, u32 start_idx) override;
	void draw_nonindexed(urender::primitive_type pt, u32 start_vtx, u32 prim_cnt) override;

	void clear_rtv(const _vec4<float>& color) override;
	void clear_dsv(float depth, u8 stencil) override;
	int initialize() override;
	void release_context() override;
	void capture_context(int flag) override;
	void destroy() override;
	bool scene_begin() override;
	void scene_end() override;

	void* video_context_create(u32 w, u32 h) override;
	void video_context_destroy(void* ctx) override;
	int video_render(void* ctx, fastdelegate::FastDelegate<void(void*, u32)> on_lock, fastdelegate::FastDelegate<void()> on_unlock) override;
	void set_depth_range(float zmin, float zmax) override;
	u32 hw_id() override;
	void list_resolutions(u_vector<urender::res_mode, allocator_t, u16>& out) override;

	// Slots 81..82 (DX11-specific)
	virtual void set_4rtargets(const urender::texture_ptr& rt0, const urender::texture_ptr& rt1, const urender::texture_ptr& rt2, const urender::texture_ptr& rt3);
	virtual void dispatch(u32 x, u32 y, u32 z);

	// Internal helpers
	void extract_swap_chain(_vec2<int>& result_sizes, int heavy_update);
	void extract_chain_desc(DXGI_MODE_DESC& dst_desc, int sync_with_user);
	void extract_backbuffer(_vec2<int>& result_sizes);
	void create_depthbuffer(const _vec2<int>& sizes);
	void set_main_rts();
	void reinit_pixel_color_res(int init);
	void _reinit_tcs(int init);
	int present();
	void _dump_buffer(urender::com_unknown_ptr rtv, urender::isnapshot& wbuffer, u32 step);

	void layout_register(u32 type, D3D11_INPUT_ELEMENT_DESC* data, u32 count, const char* shader_tech_name);
	void layout_register_all();
	void draw_commit(urender::primitive_type pt);
	void overload_rstate();
	void _draw_indexed_tess(u32 index_count, u32 start_index, int base_vertex);

	void* mvb_lock(const urender::com_unknown_ptr& vb, D3D11_MAP map_type);
	void mvb_unlock(const urender::com_unknown_ptr& vb, D3D11_MAP map_type, u32 offset, u32 size);
	void* mib_lock(const urender::com_unknown_ptr& ib, D3D11_MAP map_type);
	void mib_unlock(const urender::com_unknown_ptr& ib, D3D11_MAP map_type, u32 offset, u32 size);
	void _vbib_update(const void* src, const urender::com_unknown_ptr& dst, u32 size);
	u32 _surf_bytesize(DXGI_FORMAT fmt, u32 w, u32 h);

	gtl::intrusive_ptr_com<ID3D11Texture2D> create_staging_texture(_vec2<int> size, bool cpu_read, bool cpu_write, const D3D11_TEXTURE2D_DESC& src_desc);
	gtl::intrusive_ptr_com<ID3D11Texture2D> create_staging_texture(_vec2<int> size, bool cpu_read, bool cpu_write, DXGI_FORMAT fmt);
	bool is_dxt1_format(DXGI_FORMAT fmt);
	bool is_dxt5_format(DXGI_FORMAT fmt);
	bool is_dxt_format(DXGI_FORMAT fmt);
	bool is_2d_texture(ID3D11Resource* res);
	void _list_resolutions(DXGI_FORMAT fmt, u_vector<urender::res_mode, allocator_t, u16>& out);

	void base_dsv_RW();
	void base_dsv_RO();
	int af_level() const;

	void reflect_effect(gtl::intrusive_ptr_com<ID3DX11Effect>& fx);
	void reflect_technique(ID3DX11EffectTechnique* tech, effect_reflection11* refl, u32 tech_idx);
	void reflect_shader(D3DX11_PASS_SHADER_DESC& ps_desc, effect_reflection11* refl, u32 tech_idx, u32 stage);
	u32 texture_is_used(ID3DX11EffectTechnique* tech, const char* name, const effect_reflection11* refl);

	void ic_c3(u32 id, const Fmatrix& m);
	void ic_c4(u32 id, const Fmatrix& m);
	void ic_c(u32 id, const Fmatrix& m);
	void ic_c(u32 id, const _vector& v);
	void ic_c(u32 id, int v);
};

static_assert(sizeof(cbackend_DX11) == 1280, "cbackend_DX11 must be 1280 bytes");
static_assert(offsetof(cbackend_DX11, link) == 688, "cbackend_DX11::link offset mismatch");
static_assert(offsetof(cbackend_DX11, p_device) == 816, "cbackend_DX11::p_device offset mismatch");
static_assert(offsetof(cbackend_DX11, m_ivp) == 1136, "cbackend_DX11::m_ivp offset mismatch");
static_assert(offsetof(cbackend_DX11, _pixel_color_tex) == 1264, "cbackend_DX11::_pixel_color_tex offset mismatch");

extern cbackend_DX11 backend_DX11;
extern cbuffer_manager g_cbuffer_manager;
extern urender::server::presentation_mode g_presentation_mode;
