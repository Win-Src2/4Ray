#pragma once

namespace urender
{
	// 19 vtable slots (matches ??_7backend_layer@@6B@).
	class URENDER_API backend
	{
	public:
		// Slot 0..3
		virtual void* r_device() = 0;
		virtual const char* r_device_supported() = 0;
		virtual const com_unknown_ptr& r_quad_ib() = 0;
		virtual u32 r_dips() = 0;

		// Slot 4
		virtual ~backend() = default;

		// Slot 5..18
		virtual volatile void* vs_lock(u32 vertex_count, u32 vertex_stride, u32& out_offset) = 0;
		virtual void vs_unlock(u32 vertex_count, u32 vertex_stride) = 0;
		virtual const com_unknown_ptr& vs_buffer() = 0;
		virtual void st_geometry(u32 stride, const com_unknown_ptr& vb, const com_unknown_ptr& ib) = 0;
		virtual void dp_indexed(primitive_type pt, u32 base_vertex, u32 min_vertex, u32 num_vertices, u32 start_index) = 0;
		virtual void dp_nonindexed(primitive_type pt, u32 start_vertex, u32 primitive_count) = 0;
		virtual float pixel_offset() = 0;
		virtual void set_ui_params(const _vector& params) = 0;
		virtual void st_shader(const shader_ptr& shader, const char* technique) = 0;
		virtual int is_initialized() = 0;
		virtual void list_resolutions(u_vector<res_mode, allocator_t, u16>& out) = 0;
		// Note: MSVC groups overloaded virtuals in reverse declaration order.
		virtual void ed_make_snapshot(snapshot_ptr snap, bool hdr) = 0;
		virtual void ed_make_snapshot(u32 flags) = 0;
		virtual u32 ed_get_pixel_color(const _vec2<int>& uv) = 0;
	};
	static_assert(sizeof(backend) == 8, "urender::backend must be 8 bytes");

	// 60 vtable slots (matches ??_7cdebug_renderer@@6B@).
	class URENDER_API debug_renderer
	{
	public:
		struct dr_model
		{
			u8 _renderable_storage[64]{}; // orig: renderable base class
			alignas(16) Fmatrix _xform{};
			model_ptr render_model;
		};
		static_assert(sizeof(dr_model) == 144, "urender::debug_renderer::dr_model must be 144 bytes");

		// Slot 0
		virtual ~debug_renderer() = default;

		// Slot 1..13
		virtual du_graph* append_graph() = 0;
		virtual void create() = 0;
		virtual void destroy() = 0;
		virtual void draw_model(dr_model* mdl, bool wire, float alpha, const Fvector3& color) = 0;
		virtual void remove_model(dr_model* mdl) = 0;
		virtual void draw_blink_model(str_shared name, model* mdl, icform* cf, const Fmatrix& xform, const _vector& color) = 0;
		virtual void draw_light(light* l) = 0;
		virtual void draw_primitive(u32 id, const Fmatrix& xform, u32 color, u32 flags, const editable* ed) = 0;
		virtual void draw_lines(const Fvector3* pts, u32 count, u32 color, u32 flags) = 0;
		virtual void draw_tris(const Fvector3* pts, u32 count, u32 color, u32 flags) = 0;
		virtual void draw_line(const Fvector3& p0, const Fvector3& p1, u32 color, u32 flags) = 0;
		virtual void draw_line2(const Fvector3& p0, const Fvector3& p1, u32 c0, u32 c1, u32 flags) = 0;
		virtual void draw_tri(const Fvector3& p0, const Fvector3& p1, const Fvector3& p2, u32 color, u32 flags) = 0;

		// Slot 14..15 (overloaded draw_flag: reverse order in MSVC vtable)
		virtual int draw_flag(const Fvector3& pos, float w, float h, float s, float a, u32 color, u32 flags) = 0;
		virtual int draw_flag(const Fmatrix& xform, float w, float h, float s, u32 color, u32 flags) = 0;

		// Slot 16..17 (overloaded draw_arrow: reverse order in MSVC vtable)
		virtual void draw_arrow(const Fvector3& p0, const Fvector3& p1, float r, u32 color, u32 flags) = 0;
		virtual void draw_arrow(const Fvector3& p0, const Fvector3& p1, float r, float tip, u32 color, u32 flags) = 0;

		// Slot 18..28
		virtual void draw_object_axis(const Fmatrix& xform, float scale, u32 cx, u32 cy, u32 cz, bool arrows, u32 flags) = 0;
		virtual int gen_move_axis(const Fmatrix& xform, float scale, Fvector3& out_center, Fvector3* ox, Fvector3* oy, Fvector3* oz, Fvector3* oplane) = 0;
		virtual void draw_move_axis(const Fmatrix& xform, float scale, u32 active_axis, const char* label, u32 flags) = 0;
		virtual int gen_rotate_axis(const Fmatrix& xform, float scale, Fvector3* out_pts) = 0;
		virtual void pick_rotate_axis(const Fmatrix& xform, float scale, const Fvector2& mouse, u32& axis, Fvector2& out_p0, Fvector2& out_p1) = 0;
		virtual void draw_rotate_axis(const Fmatrix& xform, float scale, u32 active_axis, const char* label, const Fvector2* p0, const Fvector2* p1) = 0;
		virtual int gen_scale_axis(const Fmatrix& xform, float scale, Fvector3& out_center, Fvector3* ox, Fvector3* oy, Fvector3* oz, Fvector3* oplane) = 0;
		virtual void draw_scale_axis(const Fmatrix& xform, float scale, u32 active_axis) = 0;
		virtual void draw_selection_rect(const _vec2<int>& p0, const _vec2<int>& p1) = 0;
		virtual void draw_grid(float step, bool draw_axes, const Fmatrix* xform) = 0;
		virtual void draw_cross(const Fvector3& pos, float size, u32 color, bool diag, u32 flags) = 0;

		// Slot 29..30 (overloaded draw_selection_box)
		virtual void draw_selection_box(const _aabb3& box, u32 color, const Fmatrix* xform, u32 flags) = 0;
		virtual void draw_selection_box(const Fvector3& center, const Fvector3& half_extents, u32 color, const Fmatrix* xform, u32 flags) = 0;

		// Slot 31..32 (overloaded draw_aabb)
		virtual void draw_aabb(const _aabb3& box, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;
		virtual void draw_aabb(const Fvector3& center, const Fvector3& half_extents, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;

		// Slot 33..34 (overloaded draw_obb)
		virtual void draw_obb(const _obb& box, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;
		virtual void draw_obb(const Fmatrix& obb_xform, const Fvector3& half_extents, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;

		// Slot 35..36 (overloaded draw_sphere)
		virtual void draw_sphere(const _sphere& s, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;
		virtual void draw_sphere(const Fvector3& center, float radius, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;

		// Slot 37..43
		virtual void draw_sphere_line(const Fvector3& center, float radius, u32 color, u32 segs, u32 flags, const Fmatrix* xform, u32 flags2, const editable* ed) = 0;
		virtual void draw_cylinder(const Fvector3& p0, const Fvector3& p1, float r, float h, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;
		virtual void draw_disc(const Fvector3& center, const Fvector3& normal, float r, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;
		virtual void draw_sector(const Fmatrix& xform, float r, float a0, float a1, u8 segs, bool solid, bool wire, u32 color_s, u32 color_w, float y_off) = 0;
		virtual void draw_cone(const Fvector3& pos, const Fvector3& dir, float r, float h, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;
		virtual void draw_sphere_part(const Fvector3& p0, const Fvector3& p1, const Fvector3& p2, float r, float a, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;
		virtual void draw_romboid(const Fvector3& center, const Fvector3& half_extents, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) = 0;

		// Slot 44..45 (overloaded draw_text)
		virtual void draw_text(const Fvector2& pos, const char* text, u32 color, u32 flags) = 0;
		virtual void draw_text(const Fvector3& pos, const char* text, u32 color, bool center, u32 flags) = 0;

		// Slot 46..47 (overloaded draw_text_ex)
		virtual void draw_text_ex(const Fvector2& pos, const char* text, u32 color, h_alignment ha, v_alignment va, u32 flags) = 0;
		virtual void draw_text_ex(const Fvector3& pos, const char* text, u32 color, bool center, bool bg, bool ztest, float s, float ox, float oy, h_alignment ha, v_alignment va, u32 flags) = 0;

		// Slot 48..49 (overloaded draw_symbols)
		virtual void draw_symbols(const Fvector2& pos, const char* text, u32 color, h_alignment ha, v_alignment va, u32 flags) = 0;
		virtual void draw_symbols(const Fvector3& pos, const char* text, u32 color, bool center, bool bg, bool ztest, float s, float ox, h_alignment ha, v_alignment va, u32 flags) = 0;

		// Slot 50..59
		virtual void draw_text_rc(const Fvector3& pos, const char* text, u32 color, bool center, float w, float h, u32 flags) = 0;
		virtual du_text_box* append_text_box(u32 x, u32 y, h_alignment ha, v_alignment va) = 0;
		virtual void draw(primitive_type pt, const Fvector3* pts, u32 count, u32 color, u32 flags) = 0;
		virtual void streamer_initialize(du_streamer_base& streamer) = 0;
		virtual void streamer_flush(du_streamer_base& streamer, bool clear) = 0;
		virtual font_ptr get_font() = 0;
		virtual font_ptr get_font_symbol() = 0;
		virtual shader_ptr get_shader_nxf() = 0;
		virtual void set_nearest(float dist) = 0;
		virtual void reset_nearest() = 0;
	};
	static_assert(sizeof(debug_renderer) == 8, "urender::debug_renderer must be 8 bytes");

	// 106 vtable slots (matches ??_7crender@@6B@).
	class URENDER_API server
	{
	public:
		enum presentation_mode : int
		{
			rm_normal            = 0,
			rm_normal_without_gi = 1,
			rm_diffuse           = 2,
			rm_diffuse_ao        = 3,
			rm_accumulator       = 4,
			rm_accum_diffuse     = 5,
			rm_accum_gi          = 6,
			rm_accum_specular    = 7,
			rm_accum_overdraw    = 8,
			rm_normals_only      = 9,
			rm_gloss_only        = 10,
			rm_materials         = 11,
			rm_ao_full           = 12,
			rm_ao_static         = 13,
			rm_ao_ssao           = 14,
			rm_show_skin         = 15,
			rm_show_vels         = 16,
			rm_show_distort      = 17,
			rm_pps               = 18,
			rm_last              = 19,
			rm_editor            = 20,
			rm_max               = -1,
		};

		struct cloth_memstats
		{
			u32 allocated_memory = 0;
			u32 used_memory_aligned = 0;
			u32 used_memory_unaligned = 0;
		};
		static_assert(sizeof(cloth_memstats) == 12, "urender::server::cloth_memstats must be 12 bytes");

		// Slot 0..63
		virtual int create() = 0;
		virtual void destroy() = 0;
		virtual void reset_deffered() = 0;
		virtual void level_load(gtl::intrusive_ptr<vfs::ireader> reader) = 0;
		virtual void level_postload() = 0;
		virtual void level_unload() = 0;
		virtual void unload_dynamic() = 0;
		virtual void add_water(u16 sector, Fvector3* verts, water_config& cfg) = 0;
		virtual int quality_level() = 0;
		virtual void add_model(gather_context& ctx, const Fmatrix43* xform, const model_ptr& mdl, bool dynamic, bool hud, renderable* rnd) = 0;
		virtual int add_decal(const model_ptr& mdl) = 0;
		virtual void load_decals(const gtl::intrusive_ptr<vfs::ireader>& reader) = 0;
		virtual void add_bulletmark(u16 sector, const _vector& pos, const _vector& dir, float size, bool wall, const gtl::weak_ptr<uobject>& obj, u16 bone, float ttl, const _vector& normal) = 0;
		virtual void ui_model(const _aabb3& box, const Fmatrix& xform, float fov, bool ortho, const model_ptr& mdl, const shader_ptr& sh, const _vector& light_dir, const Fvector4& color, float alpha) = 0;
		virtual int rsg_render_single_system(const Fmatrix43* xform, model_ptr& mdl) = 0;
		virtual light_ptr create_light() = 0;
		virtual font_ptr create_font(const str_shared& name) = 0;
		virtual font_ptr create_font_ext(const str_shared& name, const str_shared& path) = 0;
		virtual void reload_fonts() = 0;
		virtual void unload_fonts_ext() = 0;
		virtual void set_player_light(const light_ptr& l) = 0;
		virtual shader_ptr create_particles_shader(const str_shared& s, const str_shared& t) = 0;
		virtual shader_ptr create_shader(const char* s, const char* t, const char* c, u32 variation, const char* args) = 0;
		virtual texture_ptr create_texture_as_file(const char* name) = 0;
		virtual texture_ptr create_texture_as_array(const char* name, pformat::type fmt, u32 w, u32 h, u32 slices, const void* data) = 0;
		virtual texture_ptr create_texture_as_rt(const char* name, pformat::type fmt, u32 w, u32 h, u32 flags) = 0;
		virtual gtl::intrusive_ptr<flares::instance> create_flares(const str_shared& name) = 0;
		virtual flares::manager* create_flares_manager() = 0;
		virtual float fps_measure(int* frames) = 0;
		virtual float fps_current() = 0;
		virtual void mega_uber_update() = 0;
		virtual void switch_to_2d(Fmatrix* out_prev) = 0;
		virtual void get_2d_matrix(Fmatrix& out) = 0;
		virtual const u_vector<enum_roption, allocator_t, u16>& enumerate_options() = 0;
		virtual void get_resolution_options(uconsole::cmd_integer*& width_opt, uconsole::cmd_integer*& height_opt) = 0;
		virtual model_ptr model_create_particles(const str_shared& name) = 0;
		virtual model_ptr model_create(const str_shared& name, gtl::intrusive_ptr<vfs::ireader> reader, u32 flags) = 0;
		virtual void model_destroy(model* mdl) = 0;
		virtual env_effect_base* create_env_effect(u32 type) = 0;
		virtual void set_envmap(const str_shared& name, const Fvector4& params) = 0;
		virtual void get_envmap(str_shared& name, Fvector4& params) const = 0;
		virtual void set_dao_base(float value) = 0;
		virtual void set_color_cube(const str_shared& name, u32 index) = 0;
		virtual u32 sectors_count() const = 0;
		virtual u32 get_level_portals(u_vector<portal_def, allocator_t, u16>& out) const = 0;
		virtual int portals_linked() const = 0;
		virtual void portal_throughput(u32 portal_id, float value) = 0;
		virtual u16 get_sector_at_position(uspatial::collider& col, const _vector& pos) = 0;
		virtual void update() = 0;
		virtual void update_viewentity(bool reset) = 0;
		virtual void update_sync() = 0;
		virtual void serialize() = 0;
		virtual void render(presentation_mode mode) = 0;
		virtual void play_video(const char* name) = 0;
		virtual void stop_video() = 0;
		virtual void skip_video() = 0;
		virtual bool is_video_playing() = 0;
		virtual bool is_video_async() = 0;
		virtual int is_stereo() = 0;
		virtual void threadcontrol(bool enable) = 0;
		virtual void release_context() = 0;
		virtual void capture_context() = 0;
		virtual void* alloc_shared_memory(u32 size, u32 align) = 0;
		virtual void free_shared_memory(void* ptr) = 0;

		// Slot 64
		virtual ~server() = default;

		// Slot 65..105
		virtual float cur_ssaa() const = 0;
		virtual model_ptr e_model_create_p_system(const str_shared& name, bool flag) = 0;
		virtual model_ptr e_model_create_p_effect(const str_shared& name) = 0;
		virtual const hash_asset_container<texture_handle_ptr, 53>& e_texture_handles() const = 0;
		virtual const texture_handle_ptr& e_texture(const str_shared& name) const = 0;
		virtual const texture_handle_ptr& e_texture_aliased(const str_shared& name) const = 0;
		virtual const str_shared& e_texture_alias(const str_shared& name) const = 0;
		virtual void e_set_texture_alias(const str_shared& name, const str_shared& target) const = 0;
		virtual const texture_handle_ptr& e_add_texture(const str_shared& name) const = 0;
		virtual int e_save_texture(const texture_handle_ptr& tex, int flags) const = 0;
		virtual void e_delete_texture(const texture_handle_ptr& tex) const = 0;
		virtual const u_vector<textures::alias, allocator_t, u16>& e_texture_aliases() const = 0;
		virtual void e_enum_fonts(u_vector16<str_shared, allocator_t, u16>& out) = 0;
		virtual void e_fill_shaders(u_vector<choose::item, allocator_t, u16>& out, bool a, bool b) = 0;
		virtual void e_clear_meshes() = 0;
		virtual void e_discard_cache(const str_shared& name) = 0;
		virtual void e_discard_ed_cache() = 0;
		virtual void e_reset_scripts() = 0;
		virtual u16 e_camera_sector() const = 0;
		virtual void e_set_sector_visible(u16 sector, bool visible) = 0;
		virtual void e_enable_trace() = 0;
		virtual u32 e_query_lights(const _vector& pos, u_vector<gtl::weak_ptr<uobject>, allocator_t, u16>& out, bool flag) = 0;
		virtual void e_rsg_objects(u_vector<editable*, allocator_t, u16>& out) = 0;
		virtual void e_get_clothmem_stats(cloth_memstats& out) = 0;
		virtual model_ptr e_sector_model(u32 sector) = 0;
		virtual void e_decals_clear(u_vector<model_ptr, allocator_t, u16>* out) = 0;
		virtual int e_decals_append(const model_ptr& mdl) = 0;
		virtual void e_decals_remove(const str_shared& name, bool flag) = 0;
		virtual model_ptr e_decals_link(const str_shared& a, const str_shared& b) = 0;
		virtual void e_draw_utils_update() = 0;
		virtual void e_dao_calculate(renderable* rnd) = 0;
		virtual void e_reload_texture(const str_shared& name) = 0;
		virtual void e_unload_texture(const str_shared& name) = 0;
		virtual void e_save_snapshot(const char* name, vfs::reader_base& reader) = 0;
		virtual bool e_pps_enabled(bool value) = 0;
		virtual bool e_pps_get_object(u32 x, u32 y, editable** out_ed, float* out_dist, model** out_mdl) = 0;
		virtual void e_pps_reset(int value) = 0;
		virtual const vformat::v_XYZ* e_sphere_vertices() const = 0;
		virtual const u16* e_sphere_faces() const = 0;
		virtual u32 e_sphere_vertices_count() const = 0;
		virtual u32 e_sphere_faces_count() const = 0;
	};
	static_assert(sizeof(server) == 8, "urender::server must be 8 bytes");
}
