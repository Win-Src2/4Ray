#pragma once

class du_graph_impl;
class du_text_box_impl;

// Debug primitive/text renderer (sizeof == 1704 / 0x6a8).
class cdebug_renderer : public urender::debug_renderer, public threading::mutex
{
public:
	struct primitive { u8 data[32]{}; };  // orig: cdebug_renderer::primitive (32 bytes)
	struct dp_item { u8 data[80]{}; };    // orig: cdebug_renderer::dp_item (80 bytes)
	struct axis { u8 data[80]{}; };       // orig: cdebug_renderer::axis (80 bytes)
	struct du_model { u8 data[64]{}; };   // orig: cdebug_renderer::du_model (64 bytes)
	struct text_item { u8 data[72]{}; };  // orig: cdebug_renderer::text_item (72 bytes)
	struct blink_item { u8 data[144]{}; }; // orig: cdebug_renderer::blink_item (144 bytes)
	struct cache_item_storage { u8 data[128]{}; }; // orig: cdebug_renderer::cache_item

	u_vector<primitive, allocator_t, u16> m_primitives;
	u_vector<dp_item, allocator_t, u16> _dp_cache_o;
	u_vector<dp_item, allocator_t, u16> _dp_cache_t;
	u_vector<dp_item, allocator_t, u16> _dp_cache_z;
	u_vector<dp_item, allocator_t, u16> _dp_cache_o_l;
	u_vector<dp_item, allocator_t, u16> _dp_cache_t_l;
	u_vector<dp_item, allocator_t, u16> _dp_cache_z_l;
	u_vector<dp_item, allocator_t, u16> _dp_cache_pps;
	cache_item_storage _cache[8]{};
	u_vector<axis, allocator_t, u16> _axes;
	u_vector<du_model, allocator_t, u16> _models;
	u_vector<urender::light*, allocator_t, u16> _lights;
	urender::font_ptr _font_console;
	urender::font_ptr _font_small;
	urender::font_ptr _font_symbol;
	urender::shader_ptr _shader_nxf;
	urender::shader_ptr _shader_xf;
	urender::shader_ptr _shader_l;
	u_vector<text_item, allocator_t, u16> _text_items;
	u_vector<text_item, allocator_t, u16> _text_items_ss;
	u_vector<text_item, allocator_t, u16> _text_items_pp;
	const coloranim* _blink_color_ca = nullptr;
	u_vector<blink_item, allocator_t, u16> _blink_items;
	u_vector<du_graph_impl*, allocator_t, u16> _graphs;
	u_vector<du_text_box_impl*, allocator_t, u16> _text_boxes;
	u32 _vlock_count = 0;
	u32 _vlock_base = 0;
	volatile void* _vlock_ptr = nullptr;
	float _save_project_z = 0.0f;
	u8 _tail_pad[4]{};

	cdebug_renderer();
	~cdebug_renderer() override = default;

	// urender::debug_renderer overrides (60 vtable slots matching ??_7cdebug_renderer@@6B@)
	urender::du_graph* append_graph() override;                                            // TODO: port from 0x1800ecd30
	void create() override;                                                                // TODO: port from 0x1800d16ec
	void destroy() override;                                                               // TODO: port from 0x1800d2208
	void draw_model(dr_model* mdl, bool wire, float alpha, const Fvector3& color) override; // TODO: port from 0x1800d4804
	void remove_model(dr_model* mdl) override;                                             // TODO: port from 0x1800d4764
	void draw_blink_model(str_shared name, urender::model* mdl, icform* cf, const Fmatrix& xform, const _vector& color) override; // TODO: port from 0x1800d497c
	void draw_light(urender::light* l) override;                                           // TODO: port from 0x1800d4b50
	void draw_primitive(u32 id, const Fmatrix& xform, u32 color, u32 flags, const editable* ed) override; // TODO: port from 0x1800d12b8
	void draw_lines(const Fvector3* pts, u32 count, u32 color, u32 flags) override;        // TODO: port from 0x1800d4c8c
	void draw_tris(const Fvector3* pts, u32 count, u32 color, u32 flags) override;         // TODO: port from 0x1800d4d5c
	void draw_line(const Fvector3& p0, const Fvector3& p1, u32 color, u32 flags) override; // TODO: port from 0x1801a9970
	void draw_line2(const Fvector3& p0, const Fvector3& p1, u32 c0, u32 c1, u32 flags) override; // TODO: port from 0x1800d4e40
	void draw_tri(const Fvector3& p0, const Fvector3& p1, const Fvector3& p2, u32 color, u32 flags) override; // TODO: port from 0x1800d4f58
	int draw_flag(const Fvector3& pos, float w, float h, float s, float a, u32 color, u32 flags) override; // TODO: port from 0x1800d5084
	int draw_flag(const Fmatrix& xform, float w, float h, float s, u32 color, u32 flags) override; // TODO: port from 0x1800d51dc
	void draw_arrow(const Fvector3& p0, const Fvector3& p1, float r, u32 color, u32 flags) override; // TODO: port from 0x1800d541c
	void draw_arrow(const Fvector3& p0, const Fvector3& p1, float r, float tip, u32 color, u32 flags) override; // TODO: port from 0x1800d5610
	void draw_object_axis(const Fmatrix& xform, float scale, u32 cx, u32 cy, u32 cz, bool arrows, u32 flags) override; // TODO: port from 0x1800d56ac
	int gen_move_axis(const Fmatrix& xform, float scale, Fvector3& out_center, Fvector3* ox, Fvector3* oy, Fvector3* oz, Fvector3* oplane) override; // TODO: port from 0x1800d57d0
	void draw_move_axis(const Fmatrix& xform, float scale, u32 active_axis, const char* label, u32 flags) override; // TODO: port from 0x1800d5e64
	int gen_rotate_axis(const Fmatrix& xform, float scale, Fvector3* out_pts) override;    // TODO: port from 0x1800d6c1c
	void pick_rotate_axis(const Fmatrix& xform, float scale, const Fvector2& mouse, u32& axis, Fvector2& out_p0, Fvector2& out_p1) override; // TODO: port from 0x1800d6db4
	void draw_rotate_axis(const Fmatrix& xform, float scale, u32 active_axis, const char* label, const Fvector2* p0, const Fvector2* p1) override; // TODO: port from 0x1800d7158
	int gen_scale_axis(const Fmatrix& xform, float scale, Fvector3& out_center, Fvector3* ox, Fvector3* oy, Fvector3* oz, Fvector3* oplane) override; // TODO: port from 0x1800d76b4
	void draw_scale_axis(const Fmatrix& xform, float scale, u32 active_axis) override;     // TODO: port from 0x1800d7cec
	void draw_selection_rect(const _vec2<int>& p0, const _vec2<int>& p1) override;         // TODO: port from 0x1800d8624
	void draw_grid(float step, bool draw_axes, const Fmatrix* xform) override;             // TODO: port from 0x1800d86b0
	void draw_cross(const Fvector3& pos, float size, u32 color, bool diag, u32 flags) override; // TODO: port from 0x1800d8c68
	void draw_selection_box(const _aabb3& box, u32 color, const Fmatrix* xform, u32 flags) override; // TODO: port from 0x1800d8eac
	void draw_selection_box(const Fvector3& center, const Fvector3& half_extents, u32 color, const Fmatrix* xform, u32 flags) override; // TODO: port from 0x1800d8f9c
	void draw_aabb(const _aabb3& box, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800d9194
	void draw_aabb(const Fvector3& center, const Fvector3& half_extents, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800d92bc
	void draw_obb(const _obb& box, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800d95a0
	void draw_obb(const Fmatrix& obb_xform, const Fvector3& half_extents, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800d9704
	void draw_sphere(const _sphere& s, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800d9a60
	void draw_sphere(const Fvector3& center, float radius, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800d9b38
	void draw_sphere_line(const Fvector3& center, float radius, u32 color, u32 segs, u32 flags, const Fmatrix* xform, u32 flags2, const editable* ed) override; // TODO: port from 0x1800d9d04
	void draw_cylinder(const Fvector3& p0, const Fvector3& p1, float r, float h, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800d9f3c
	void draw_disc(const Fvector3& center, const Fvector3& normal, float r, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800da474
	void draw_sector(const Fmatrix& xform, float r, float a0, float a1, u8 segs, bool solid, bool wire, u32 color_s, u32 color_w, float y_off) override; // TODO: port from 0x1800da984
	void draw_cone(const Fvector3& pos, const Fvector3& dir, float r, float h, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800db5b4
	void draw_sphere_part(const Fvector3& p0, const Fvector3& p1, const Fvector3& p2, float r, float a, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800dbaec
	void draw_romboid(const Fvector3& center, const Fvector3& half_extents, bool solid, bool wire, u32 color_s, u32 color_w, const Fmatrix* xform, u32 flags, const editable* ed) override; // TODO: port from 0x1800dbee4
	void draw_text(const Fvector2& pos, const char* text, u32 color, u32 flags) override; // TODO: port from 0x1800dc10c
	void draw_text(const Fvector3& pos, const char* text, u32 color, bool center, u32 flags) override; // TODO: port from 0x1800dc4fc
	void draw_text_ex(const Fvector2& pos, const char* text, u32 color, urender::h_alignment ha, urender::v_alignment va, u32 flags) override; // TODO: port from 0x1800dc13c
	void draw_text_ex(const Fvector3& pos, const char* text, u32 color, bool center, bool bg, bool ztest, float s, float ox, float oy, urender::h_alignment ha, urender::v_alignment va, u32 flags) override; // TODO: port from 0x1800dc5c4
	void draw_symbols(const Fvector2& pos, const char* text, u32 color, urender::h_alignment ha, urender::v_alignment va, u32 flags) override; // TODO: port from 0x1800dc31c
	void draw_symbols(const Fvector3& pos, const char* text, u32 color, bool center, bool bg, bool ztest, float s, float ox, urender::h_alignment ha, urender::v_alignment va, u32 flags) override; // TODO: port from 0x1800dc8f4
	void draw_text_rc(const Fvector3& pos, const char* text, u32 color, bool center, float w, float h, u32 flags) override; // TODO: port from 0x1800dc558
	urender::du_text_box* append_text_box(u32 x, u32 y, urender::h_alignment ha, urender::v_alignment va) override; // TODO: port from 0x1800f03a0
	void draw(urender::primitive_type pt, const Fvector3* pts, u32 count, u32 color, u32 flags) override; // TODO: port from 0x1800dcbf0
	void streamer_initialize(urender::du_streamer_base& streamer) override;                // TODO: port from 0x1800dd1dc
	void streamer_flush(urender::du_streamer_base& streamer, bool clear) override;         // TODO: port from 0x1800dd248
	urender::font_ptr get_font() override;                                                 // TODO: port from 0x1801aa350
	urender::font_ptr get_font_symbol() override;                                          // TODO: port from 0x1801aa3b0
	urender::shader_ptr get_shader_nxf() override;                                         // TODO: port from 0x1801aa410
	void set_nearest(float dist) override;                                                 // TODO: port from 0x1800dd890
	void reset_nearest() override;                                                         // TODO: port from 0x1800dd924
};

static_assert(sizeof(cdebug_renderer) == 1704, "cdebug_renderer must be 1704 bytes");
static_assert(offsetof(cdebug_renderer, m_primitives) == 56, "cdebug_renderer::m_primitives offset mismatch");
static_assert(offsetof(cdebug_renderer, _cache) == 312, "cdebug_renderer::_cache offset mismatch");
static_assert(offsetof(cdebug_renderer, _axes) == 1336, "cdebug_renderer::_axes offset mismatch");
static_assert(offsetof(cdebug_renderer, _save_project_z) == 1696, "cdebug_renderer::_save_project_z offset mismatch");

extern cdebug_renderer* du_impl;
