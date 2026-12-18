#include "stdafx.h"
#include "backend_mt_record.h"
#include "uBackend_DX11.h"
#include "draw_utils.h"
#include "rimpl.h"

// WARNING: Temporary Phase-1/2 bridges!
// Until uShader, uTexture, and uEngine are decompiled and linked, their functions
// are temporarily hosted/stubbed here inside uRender. This is NOT clean architecture
// and MUST be removed/moved to their proper modules in Phase 3 (see PHASE3_TEMP_BRIDGES.md).

// Minimal complete definitions for intrusive_ptr base casts in Phase 1.
class model_base : public urender::model {};
class light_proxy : public urender::light {};
namespace flares { class instance : public gtl::intrusive_base {}; }
namespace textures { class handle_def : public intrusive_base_pool { public: void destroy_me() override {} }; }

cdebug_renderer* du_impl = nullptr;
crender rimpl;

// ============================================================================
// cdebug_renderer Phase-1 stubs
// ============================================================================

cdebug_renderer::cdebug_renderer()
	: threading::mutex("cdebug_renderer")
{
}

urender::du_graph* cdebug_renderer::append_graph() { return nullptr; }
void cdebug_renderer::create() {}
void cdebug_renderer::destroy() {}
void cdebug_renderer::draw_model(dr_model*, bool, float, const Fvector3&) {}
void cdebug_renderer::remove_model(dr_model*) {}
void cdebug_renderer::draw_blink_model(str_shared, urender::model*, icform*, const Fmatrix&, const _vector&) {}
void cdebug_renderer::draw_light(urender::light*) {}
void cdebug_renderer::draw_primitive(u32, const Fmatrix&, u32, u32, const editable*) {}
void cdebug_renderer::draw_lines(const Fvector3*, u32, u32, u32) {}
void cdebug_renderer::draw_tris(const Fvector3*, u32, u32, u32) {}
void cdebug_renderer::draw_line(const Fvector3&, const Fvector3&, u32, u32) {}
void cdebug_renderer::draw_line2(const Fvector3&, const Fvector3&, u32, u32, u32) {}
void cdebug_renderer::draw_tri(const Fvector3&, const Fvector3&, const Fvector3&, u32, u32) {}
int cdebug_renderer::draw_flag(const Fvector3&, float, float, float, float, u32, u32) { return 0; }
int cdebug_renderer::draw_flag(const Fmatrix&, float, float, float, u32, u32) { return 0; }
void cdebug_renderer::draw_arrow(const Fvector3&, const Fvector3&, float, u32, u32) {}
void cdebug_renderer::draw_arrow(const Fvector3&, const Fvector3&, float, float, u32, u32) {}
void cdebug_renderer::draw_object_axis(const Fmatrix&, float, u32, u32, u32, bool, u32) {}
int cdebug_renderer::gen_move_axis(const Fmatrix&, float, Fvector3&, Fvector3*, Fvector3*, Fvector3*, Fvector3*) { return 0; }
void cdebug_renderer::draw_move_axis(const Fmatrix&, float, u32, const char*, u32) {}
int cdebug_renderer::gen_rotate_axis(const Fmatrix&, float, Fvector3*) { return 0; }
void cdebug_renderer::pick_rotate_axis(const Fmatrix&, float, const Fvector2&, u32&, Fvector2&, Fvector2&) {}
void cdebug_renderer::draw_rotate_axis(const Fmatrix&, float, u32, const char*, const Fvector2*, const Fvector2*) {}
int cdebug_renderer::gen_scale_axis(const Fmatrix&, float, Fvector3&, Fvector3*, Fvector3*, Fvector3*, Fvector3*) { return 0; }
void cdebug_renderer::draw_scale_axis(const Fmatrix&, float, u32) {}
void cdebug_renderer::draw_selection_rect(const _vec2<int>&, const _vec2<int>&) {}
void cdebug_renderer::draw_grid(float, bool, const Fmatrix*) {}
void cdebug_renderer::draw_cross(const Fvector3&, float, u32, bool, u32) {}
void cdebug_renderer::draw_selection_box(const _aabb3&, u32, const Fmatrix*, u32) {}
void cdebug_renderer::draw_selection_box(const Fvector3&, const Fvector3&, u32, const Fmatrix*, u32) {}
void cdebug_renderer::draw_aabb(const _aabb3&, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_aabb(const Fvector3&, const Fvector3&, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_obb(const _obb&, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_obb(const Fmatrix&, const Fvector3&, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_sphere(const _sphere&, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_sphere(const Fvector3&, float, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_sphere_line(const Fvector3&, float, u32, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_cylinder(const Fvector3&, const Fvector3&, float, float, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_disc(const Fvector3&, const Fvector3&, float, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_sector(const Fmatrix&, float, float, float, u8, bool, bool, u32, u32, float) {}
void cdebug_renderer::draw_cone(const Fvector3&, const Fvector3&, float, float, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_sphere_part(const Fvector3&, const Fvector3&, const Fvector3&, float, float, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_romboid(const Fvector3&, const Fvector3&, bool, bool, u32, u32, const Fmatrix*, u32, const editable*) {}
void cdebug_renderer::draw_text(const Fvector2&, const char*, u32, u32) {}
void cdebug_renderer::draw_text(const Fvector3&, const char*, u32, bool, u32) {}
void cdebug_renderer::draw_text_ex(const Fvector2&, const char*, u32, urender::h_alignment, urender::v_alignment, u32) {}
void cdebug_renderer::draw_text_ex(const Fvector3&, const char*, u32, bool, bool, bool, float, float, float, urender::h_alignment, urender::v_alignment, u32) {}
void cdebug_renderer::draw_symbols(const Fvector2&, const char*, u32, urender::h_alignment, urender::v_alignment, u32) {}
void cdebug_renderer::draw_symbols(const Fvector3&, const char*, u32, bool, bool, bool, float, float, urender::h_alignment, urender::v_alignment, u32) {}
void cdebug_renderer::draw_text_rc(const Fvector3&, const char*, u32, bool, float, float, u32) {}
urender::du_text_box* cdebug_renderer::append_text_box(u32, u32, urender::h_alignment, urender::v_alignment) { return nullptr; }
void cdebug_renderer::draw(urender::primitive_type, const Fvector3*, u32, u32, u32) {}
void cdebug_renderer::streamer_initialize(urender::du_streamer_base&) {}
void cdebug_renderer::streamer_flush(urender::du_streamer_base&, bool) {}
urender::font_ptr cdebug_renderer::get_font() { return {}; }
urender::font_ptr cdebug_renderer::get_font_symbol() { return {}; }
urender::shader_ptr cdebug_renderer::get_shader_nxf() { return {}; }
void cdebug_renderer::set_nearest(float) {}
void cdebug_renderer::reset_nearest() {}

// ============================================================================
// crender Phase-1 stubs
// ============================================================================

crender::crender()
{
	if (!du_impl)
		du_impl = new cdebug_renderer();
}

crender::~crender()
{
	if (du_impl)
	{
		delete du_impl;
		du_impl = nullptr;
	}
}

int crender::create() { return 0; }
void crender::destroy() {}
void crender::reset_deffered() {}
void crender::level_load(gtl::intrusive_ptr<vfs::ireader>) {}
void crender::level_postload() {}
void crender::level_unload() {}
void crender::unload_dynamic() {}
void crender::add_water(u16, Fvector3*, urender::water_config&) {}
int crender::quality_level() { return 0; }
void crender::add_model(gather_context&, const Fmatrix43*, const urender::model_ptr&, bool, bool, renderable*) {}
int crender::add_decal(const urender::model_ptr&) { return 0; }
void crender::load_decals(const gtl::intrusive_ptr<vfs::ireader>&) {}
void crender::add_bulletmark(u16, const _vector&, const _vector&, float, bool, const gtl::weak_ptr<uobject>&, u16, float, const _vector&) {}
void crender::ui_model(const _aabb3&, const Fmatrix&, float, bool, const urender::model_ptr&, const urender::shader_ptr&, const _vector&, const Fvector4&, float) {}
int crender::rsg_render_single_system(const Fmatrix43*, urender::model_ptr&) { return 0; }
urender::light_ptr crender::create_light() { return {}; }
urender::font_ptr crender::create_font(const str_shared&) { return {}; }
urender::font_ptr crender::create_font_ext(const str_shared&, const str_shared&) { return {}; }
void crender::reload_fonts() {}
void crender::unload_fonts_ext() {}
void crender::set_player_light(const urender::light_ptr&) {}
urender::shader_ptr crender::create_particles_shader(const str_shared&, const str_shared&) { return {}; }
urender::shader_ptr crender::create_shader(const char*, const char*, const char*, u32, const char*) { return {}; }
urender::texture_ptr crender::create_texture_as_file(const char*) { return {}; }
urender::texture_ptr crender::create_texture_as_array(const char*, pformat::type, u32, u32, u32, const void*) { return {}; }
urender::texture_ptr crender::create_texture_as_rt(const char*, pformat::type, u32, u32, u32) { return {}; }
gtl::intrusive_ptr<flares::instance> crender::create_flares(const str_shared&) { return {}; }
flares::manager* crender::create_flares_manager() { return nullptr; }
float crender::fps_measure(int*) { return 0.0f; }
float crender::fps_current() { return 0.0f; }
void crender::mega_uber_update() {}
void crender::switch_to_2d(Fmatrix*) {}
void crender::get_2d_matrix(Fmatrix&) {}
const u_vector<urender::enum_roption, allocator_t, u16>& crender::enumerate_options() { return enumerated_options; }
void crender::get_resolution_options(uconsole::cmd_integer*& width_opt, uconsole::cmd_integer*& height_opt) { width_opt = nullptr; height_opt = nullptr; }
urender::model_ptr crender::model_create_particles(const str_shared&) { return {}; }
urender::model_ptr crender::model_create(const str_shared&, gtl::intrusive_ptr<vfs::ireader>, u32) { return {}; }
void crender::model_destroy(urender::model*) {}
env_effect_base* crender::create_env_effect(u32) { return nullptr; }
void crender::set_envmap(const str_shared&, const Fvector4&) {}
void crender::get_envmap(str_shared&, Fvector4&) const {}
void crender::set_dao_base(float) {}
void crender::set_color_cube(const str_shared&, u32) {}
u32 crender::sectors_count() const { return 0; }
u32 crender::get_level_portals(u_vector<urender::portal_def, allocator_t, u16>&) const { return 0; }
int crender::portals_linked() const { return 0; }
void crender::portal_throughput(u32, float) {}
u16 crender::get_sector_at_position(uspatial::collider&, const _vector&) { return 0; }
void crender::update() {}
void crender::update_viewentity(bool) {}
void crender::update_sync() {}
void crender::serialize() {}
void crender::render(presentation_mode) {}
void crender::play_video(const char*) {}
void crender::stop_video() {}
void crender::skip_video() {}
bool crender::is_video_playing() { return false; }
bool crender::is_video_async() { return false; }
int crender::is_stereo() { return 0; }
void crender::threadcontrol(bool) {}
void crender::release_context() {}
void crender::capture_context() {}
void* crender::alloc_shared_memory(u32, u32) { return nullptr; }
void crender::free_shared_memory(void*) {}
float crender::cur_ssaa() const { return 1.0f; }
urender::model_ptr crender::e_model_create_p_system(const str_shared&, bool) { return {}; }
urender::model_ptr crender::e_model_create_p_effect(const str_shared&) { return {}; }
const hash_asset_container<urender::texture_handle_ptr, 53>& crender::e_texture_handles() const
{
	static const hash_asset_container<urender::texture_handle_ptr, 53>* dummy = nullptr;
	return *dummy;
}
const urender::texture_handle_ptr& crender::e_texture(const str_shared&) const { static urender::texture_handle_ptr empty; return empty; }
const urender::texture_handle_ptr& crender::e_texture_aliased(const str_shared&) const { static urender::texture_handle_ptr empty; return empty; }
const str_shared& crender::e_texture_alias(const str_shared&) const { static str_shared empty; return empty; }
void crender::e_set_texture_alias(const str_shared&, const str_shared&) const {}
const urender::texture_handle_ptr& crender::e_add_texture(const str_shared&) const { static urender::texture_handle_ptr empty; return empty; }
int crender::e_save_texture(const urender::texture_handle_ptr&, int) const { return 0; }
void crender::e_delete_texture(const urender::texture_handle_ptr&) const {}
const u_vector<textures::alias, allocator_t, u16>& crender::e_texture_aliases() const
{
	static const u_vector<textures::alias, allocator_t, u16>* dummy = nullptr;
	return *dummy;
}
void crender::e_enum_fonts(u_vector16<str_shared, allocator_t, u16>&) {}
void crender::e_fill_shaders(u_vector<choose::item, allocator_t, u16>&, bool, bool) {}
void crender::e_clear_meshes() {}
void crender::e_discard_cache(const str_shared&) {}
void crender::e_discard_ed_cache() {}
void crender::e_reset_scripts() {}
u16 crender::e_camera_sector() const { return 0; }
void crender::e_set_sector_visible(u16, bool) {}
void crender::e_enable_trace() {}
u32 crender::e_query_lights(const _vector&, u_vector<gtl::weak_ptr<uobject>, allocator_t, u16>&, bool) { return 0; }
void crender::e_rsg_objects(u_vector<editable*, allocator_t, u16>&) {}
void crender::e_get_clothmem_stats(cloth_memstats&) {}
urender::model_ptr crender::e_sector_model(u32) { return {}; }
void crender::e_decals_clear(u_vector<urender::model_ptr, allocator_t, u16>*) {}
int crender::e_decals_append(const urender::model_ptr&) { return 0; }
void crender::e_decals_remove(const str_shared&, bool) {}
urender::model_ptr crender::e_decals_link(const str_shared&, const str_shared&) { return {}; }
void crender::e_draw_utils_update() {}
void crender::e_dao_calculate(renderable*) {}
void crender::e_reload_texture(const str_shared&) {}
void crender::e_unload_texture(const str_shared&) {}
void crender::e_save_snapshot(const char*, vfs::reader_base&) {}
bool crender::e_pps_enabled(bool) { return false; }
bool crender::e_pps_get_object(u32, u32, editable**, float*, urender::model**) { return false; }
void crender::e_pps_reset(int) {}
const vformat::v_XYZ* crender::e_sphere_vertices() const { return nullptr; }
const u16* crender::e_sphere_faces() const { return nullptr; }
u32 crender::e_sphere_vertices_count() const { return 0; }
u32 crender::e_sphere_faces_count() const { return 0; }
void crender::ed_pps_on_reset_invoked() {}
void crender::reset_begin() {}
void crender::reset_end() {}

// ============================================================================
// Phase-3 manager temporary bridges (uShader / uTextures / video)
// ============================================================================

ushader_manager::ushader_manager() {}
void ushader_manager::hw_initialize() {}
void ushader_manager::hw_destroy() {}
void ushader_manager::cleanup(int, int) {}
urender::shader_ptr ushader_manager::create_shader(const char*, const char*, const char*, u32, const char*) { return {}; }

urender::texture_ptr textures::server::create_texture(const char*) { return {}; }
void textures::server::hw_initialize() {}
void textures::server::hw_destroy() {}
void textures::server::reset_begin() {}
void textures::server::reset_end() {}
void textures::server::cleanup() {}

ushader_manager* gres_shader() { static ushader_manager inst; return &inst; }
textures::server* gres_texture() { static textures::server inst; return &inst; }
void play_video() {}
