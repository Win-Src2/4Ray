#pragma once

class rtx_server_pc;
class r_skybox;
class wmark_server;
class r_water;
class instancer;
class light_server;

struct r_item_std { u8 data[48]{}; }; // orig: r_item_std (48 bytes)

// Main renderer server implementation (sizeof == 4096 / 0x1000).
class crender : public urender::server, public thread_check_first_usage
{
public:
	struct render_options // orig: crender::render_options (64 bytes)
	{
		int disasm = 0;
		int xbox_sm_emu = 0;
		int wireframe = 0;
		int colored_ao = 0;
		int nvperf = 0;
		int hor_resolution = 0;
		int vert_resolution = 0;
		int hwapi_platform = 0;
		int quality_level = 0;
		int af_level = 0;
		int mblur_level = 0;
		int dx11_tess_level = 0;
		int dx11_gi_level = 0;
		int vsync = 0;
		float ssaa = 1.0f;
		int tess_ss = 0;
	};
	static_assert(sizeof(render_options) == 64, "crender::render_options must be 64 bytes");
	struct engine_camera_storage { u8 data[864]{}; };              // orig: engine_camera (align 16 handled by explicit layout)
	struct alignas(8) rstats_collector_storage { u8 data[224]{}; }; // orig: rstats::collector
	struct frustum_storage { u8 data[432]{}; };                    // orig: frustum
	struct alignas(16) aabb3_storage { u8 data[32]{}; };      // orig: _aabb3
	struct alignas(16) sector_server_storage { u8 data[368]{}; }; // orig: sector_server
	struct mesh_server_storage { u8 data[448]{}; };                // orig: mesh_server
	struct sun_renderer_storage { u8 data[224]{}; };               // orig: sun_renderer
	struct font_library_storage { u8 data[64]{}; };                // orig: font_library
	struct pps_item { u8 data[64]{}; };                            // orig: crender::pps_item (64 bytes)
	struct pps_shader { u8 data[48]{}; };                          // orig: crender::pps_shader (48 bytes)

	float async_fps = 0.0f;
	render_options o_front{};
	render_options* o_back = nullptr;
	u_vector<urender::enum_roption, allocator_t, u16> enumerated_options;
	urender::light_ptr _player_light;
	engine_camera_storage camera_prev{};
	engine_camera_storage camera{};
	Fmatrix camera_hudp{};
	Fmatrix camera_altxform{};
	struct viewentity_ptr_storage { uobject* _object = nullptr; }; // orig: gtl::intrusive_ptr<uobject>
	viewentity_ptr_storage viewentity{};
	int stereo = 0;
	rstats_collector_storage stats{};
	frustum_storage view_base{};
	u32 rphase = 0;
	bool b_loaded = false;
	volatile int ranalyzer_stage = 0;
	u_vector<r_item_std, allocator_t, u16> ranalyzer_saved_nrm;
	u_vector<r_item_std, allocator_t, u16> ranalyzer_saved_fwd;
	u_vector<r_item_std, allocator_t, u16> ranalyzer_filtered;
	aabb3_storage ranalyzer_farsun_bb{};
	sector_server_storage sectors{};
	mesh_server_storage meshes{};
	rtx_server_pc* _rtx = nullptr;
	r_skybox* _sky = nullptr;
	wmark_server* _wallmarks = nullptr;
	r_water* _water = nullptr;
	instancer* _batcher = nullptr;
	light_server* _lights = nullptr;
	sun_renderer_storage _rsun{};
	font_library_storage _fonts{};
	str_shared _level_name;
	str_shared _level_path;
	u_vector16<pps_item, allocator_t, u16> _pps_IDS_public;
	u_vector16<pps_item, allocator_t, u16> _pps_IDS_private;
	urender::texture_ptr _pps_IDS_rt;
	urender::texture_ptr _pps_IDS_zb;
	bool _pps_enabled = false;
	u32 _pps_frames2reset = 0;
	u_vector16<pps_shader, allocator_t, u16> _pps_IDS_shaders;
	u32 _pps_alt_mbone_skin_shader = 0;
	u8 _tail_pad[4]{};

	crender();
	~crender() override;

	// urender::server overrides (106 vtable slots matching ??_7crender@@6B@)
	int create() override;                                                                 // TODO: port from 0x1801ada44
	void destroy() override;                                                               // TODO: port from 0x1801add20
	void reset_deffered() override;                                                        // TODO: port from 0x180177470
	void level_load(gtl::intrusive_ptr<vfs::ireader> reader) override;                     // TODO: port from 0x1801c0758
	void level_postload() override;                                                        // TODO: port from 0x1801c0cc4
	void level_unload() override;                                                          // TODO: port from 0x1801c0cf8
	void unload_dynamic() override;                                                        // TODO: port from 0x1801c0df8
	void add_water(u16 sector, Fvector3* verts, urender::water_config& cfg) override;      // TODO: port from 0x1801f1650
	int quality_level() override;                                                          // TODO: port from 0x1801ab530
	void add_model(gather_context& ctx, const Fmatrix43* xform, const urender::model_ptr& mdl, bool dynamic, bool hud, renderable* rnd) override; // TODO: port from 0x180196550
	int add_decal(const urender::model_ptr& mdl) override;                                 // TODO: port from 0x180196210
	void load_decals(const gtl::intrusive_ptr<vfs::ireader>& reader) override;             // TODO: port from 0x1801964e0
	void add_bulletmark(u16 sector, const _vector& pos, const _vector& dir, float size, bool wall, const gtl::weak_ptr<uobject>& obj, u16 bone, float ttl, const _vector& normal) override; // TODO: port from 0x1801965f0
	void ui_model(const _aabb3& box, const Fmatrix& xform, float fov, bool ortho, const urender::model_ptr& mdl, const urender::shader_ptr& sh, const _vector& light_dir, const Fvector4& color, float alpha) override; // TODO: port from 0x180196700
	int rsg_render_single_system(const Fmatrix43* xform, urender::model_ptr& mdl) override; // TODO: port from 0x1801b3b70
	urender::light_ptr create_light() override;                                            // TODO: port from 0x1801985c0
	urender::font_ptr create_font(const str_shared& name) override;                        // TODO: port from 0x1801985f0
	urender::font_ptr create_font_ext(const str_shared& name, const str_shared& path) override; // TODO: port from 0x180198620
	void reload_fonts() override;                                                          // TODO: port from 0x180198650
	void unload_fonts_ext() override;                                                      // TODO: port from 0x180198670
	void set_player_light(const urender::light_ptr& l) override;                           // TODO: port from 0x180198690
	urender::shader_ptr create_particles_shader(const str_shared& s, const str_shared& t) override; // TODO: port from 0x180198970
	urender::shader_ptr create_shader(const char* s, const char* t, const char* c, u32 variation, const char* args) override; // TODO: port from 0x180198700
	urender::texture_ptr create_texture_as_file(const char* name) override;                // TODO: port from 0x180198a60
	urender::texture_ptr create_texture_as_array(const char* name, pformat::type fmt, u32 w, u32 h, u32 slices, const void* data) override; // TODO: port from 0x180198ad0
	urender::texture_ptr create_texture_as_rt(const char* name, pformat::type fmt, u32 w, u32 h, u32 flags) override; // TODO: port from 0x180198b70
	gtl::intrusive_ptr<flares::instance> create_flares(const str_shared& name) override;   // TODO: port from 0x180198c10
	flares::manager* create_flares_manager() override;                                     // TODO: port from 0x180198c80
	float fps_measure(int* frames) override;                                               // TODO: port from 0x180199190
	float fps_current() override;                                                          // TODO: port from 0x180199260
	void mega_uber_update() override;                                                      // TODO: port from 0x180199060
	void switch_to_2d(Fmatrix* out_prev) override;                                         // TODO: port from 0x180198c90
	void get_2d_matrix(Fmatrix& out) override;                                             // TODO: port from 0x180199050
	const u_vector<urender::enum_roption, allocator_t, u16>& enumerate_options() override; // TODO: port from 0x1801adff8
	void get_resolution_options(uconsole::cmd_integer*& width_opt, uconsole::cmd_integer*& height_opt) override; // TODO: port from 0x1801ae0f0
	urender::model_ptr model_create_particles(const str_shared& name) override;            // TODO: port from 0x180199270
	urender::model_ptr model_create(const str_shared& name, gtl::intrusive_ptr<vfs::ireader> reader, u32 flags) override; // TODO: port from 0x18019c5f0
	void model_destroy(urender::model* mdl) override;                                      // TODO: port from 0x18019ce60
	env_effect_base* create_env_effect(u32 type) override;                                 // TODO: port from 0x18019ce20
	void set_envmap(const str_shared& name, const Fvector4& params) override;              // TODO: port from 0x18019ce80
	void get_envmap(str_shared& name, Fvector4& params) const override;                    // TODO: port from 0x18019cf10
	void set_dao_base(float value) override;                                               // TODO: port from 0x18019cf70
	void set_color_cube(const str_shared& name, u32 index) override;                       // TODO: port from 0x18019cf90
	u32 sectors_count() const override;                                                    // TODO: port from 0x18019cfc0
	u32 get_level_portals(u_vector<urender::portal_def, allocator_t, u16>& out) const override; // TODO: port from 0x18019cfe0
	int portals_linked() const override;                                                   // TODO: port from 0x1801ab3e0
	void portal_throughput(u32 portal_id, float value) override;                           // TODO: port from 0x1801ab270
	u16 get_sector_at_position(uspatial::collider& col, const _vector& pos) override;      // TODO: port from 0x18019d280
	void update() override;                                                                // TODO: port from 0x18019d330
	void update_viewentity(bool reset) override;                                           // TODO: port from 0x18019e2e0
	void update_sync() override;                                                           // TODO: port from 0x18019e510
	void serialize() override;                                                             // TODO: port from 0x18019e550
	void render(presentation_mode mode) override;                                          // TODO: port from 0x1801774a0
	void play_video(const char* name) override;                                            // TODO: port from 0x180236dc0
	void stop_video() override;                                                            // TODO: port from 0x180236ff0
	void skip_video() override;                                                            // TODO: port from 0x180237000
	bool is_video_playing() override;                                                      // TODO: port from 0x180237020
	bool is_video_async() override;                                                        // TODO: port from 0x180237070
	int is_stereo() override;                                                              // TODO: port from 0x1801aa9c0
	void threadcontrol(bool enable) override;                                              // TODO: port from 0x18019e580
	void release_context() override;                                                       // TODO: port from 0x1801ae184
	void capture_context() override;                                                       // TODO: port from 0x1801ae1a0
	void* alloc_shared_memory(u32 size, u32 align) override;                               // TODO: port from 0x18019e590
	void free_shared_memory(void* ptr) override;                                           // TODO: port from 0x18019e5e0
	float cur_ssaa() const override;                                                       // TODO: port from 0x1801a89b0
	urender::model_ptr e_model_create_p_system(const str_shared& name, bool flag) override; // TODO: port from 0x180199420
	urender::model_ptr e_model_create_p_effect(const str_shared& name) override;           // TODO: port from 0x180199550
	const hash_asset_container<urender::texture_handle_ptr, 53>& e_texture_handles() const override; // TODO: port from 0x180199660
	const urender::texture_handle_ptr& e_texture(const str_shared& name) const override;   // TODO: port from 0x180199690
	const urender::texture_handle_ptr& e_texture_aliased(const str_shared& name) const override; // TODO: port from 0x1801996d0
	const str_shared& e_texture_alias(const str_shared& name) const override;              // TODO: port from 0x180199740
	void e_set_texture_alias(const str_shared& name, const str_shared& target) const override; // TODO: port from 0x180199770
	const urender::texture_handle_ptr& e_add_texture(const str_shared& name) const override; // TODO: port from 0x1801997b0
	int e_save_texture(const urender::texture_handle_ptr& tex, int flags) const override;  // TODO: port from 0x1801997d0
	void e_delete_texture(const urender::texture_handle_ptr& tex) const override;          // TODO: port from 0x1801997f0
	const u_vector<textures::alias, allocator_t, u16>& e_texture_aliases() const override; // TODO: port from 0x180199810
	void e_enum_fonts(u_vector16<str_shared, allocator_t, u16>& out) override;             // TODO: port from 0x180199830
	void e_fill_shaders(u_vector<choose::item, allocator_t, u16>& out, bool a, bool b) override; // TODO: port from 0x180199850
	void e_clear_meshes() override;                                                        // TODO: port from 0x180199a50
	void e_discard_cache(const str_shared& name) override;                                 // TODO: port from 0x180199b60
	void e_discard_ed_cache() override;                                                    // TODO: port from 0x180199bb0
	void e_reset_scripts() override;                                                       // TODO: port from 0x180199c90
	u16 e_camera_sector() const override;                                                  // TODO: port from 0x180199cb0
	void e_set_sector_visible(u16 sector, bool visible) override;                          // TODO: port from 0x180199be0
	void e_enable_trace() override;                                                        // TODO: port from 0x1801ae10c
	u32 e_query_lights(const _vector& pos, u_vector<gtl::weak_ptr<uobject>, allocator_t, u16>& out, bool flag) override; // TODO: port from 0x180199cd0
	void e_rsg_objects(u_vector<editable*, allocator_t, u16>& out) override;               // TODO: port from 0x18019a830
	void e_get_clothmem_stats(cloth_memstats& out) override;                               // TODO: port from 0x18019a8b0
	urender::model_ptr e_sector_model(u32 sector) override;                                // TODO: port from 0x18019a8c0
	void e_decals_clear(u_vector<urender::model_ptr, allocator_t, u16>* out) override;     // TODO: port from 0x18019a970
	int e_decals_append(const urender::model_ptr& mdl) override;                           // TODO: port from 0x18019ae00
	void e_decals_remove(const str_shared& name, bool flag) override;                      // TODO: port from 0x18019ae10
	urender::model_ptr e_decals_link(const str_shared& a, const str_shared& b) override;   // TODO: port from 0x18019b4b0
	void e_draw_utils_update() override;                                                   // TODO: port from 0x18019bad0
	void e_dao_calculate(renderable* rnd) override;                                        // TODO: port from 0x18019bae0
	void e_reload_texture(const str_shared& name) override;                                // TODO: port from 0x18019bb00
	void e_unload_texture(const str_shared& name) override;                                // TODO: port from 0x18019bb60
	void e_save_snapshot(const char* name, vfs::reader_base& reader) override;             // TODO: port from 0x18019bb90
	bool e_pps_enabled(bool value) override;                                               // TODO: port from 0x18002d0d0
	bool e_pps_get_object(u32 x, u32 y, editable** out_ed, float* out_dist, urender::model** out_mdl) override; // TODO: port from 0x18002d120
	void e_pps_reset(int value) override;                                                  // TODO: port from 0x18002d550
	const vformat::v_XYZ* e_sphere_vertices() const override;                              // TODO: port from 0x18019ea60
	const u16* e_sphere_faces() const override;                                            // TODO: port from 0x18019ea70
	u32 e_sphere_vertices_count() const override;                                          // TODO: port from 0x18019ea80
	u32 e_sphere_faces_count() const override;                                             // TODO: port from 0x18019ea90

	// Phase-3 reset/PPS hooks called by cbackend_DX11
	void ed_pps_on_reset_invoked();
	void reset_begin();
	void reset_end();
};

static_assert(sizeof(crender) == 4096, "crender must be 4096 bytes");
static_assert(offsetof(crender, o_front) == 16, "crender::o_front offset mismatch");
static_assert(offsetof(crender, camera_prev) == 128, "crender::camera_prev offset mismatch");
static_assert(offsetof(crender, camera) == 992, "crender::camera offset mismatch");
static_assert(offsetof(crender, view_base) == 2224, "crender::view_base offset mismatch");
static_assert(offsetof(crender, sectors) == 2800, "crender::sectors offset mismatch");
static_assert(offsetof(crender, meshes) == 3168, "crender::meshes offset mismatch");
static_assert(offsetof(crender, _rsun) == 3664, "crender::_rsun offset mismatch");
static_assert(offsetof(crender, _fonts) == 3888, "crender::_fonts offset mismatch");
static_assert(offsetof(crender, _pps_alt_mbone_skin_shader) == 4088, "crender::_pps_alt_mbone_skin_shader offset mismatch");

extern crender rimpl;
