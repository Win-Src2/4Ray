#pragma once

// ABI-exact shader, texture, and render-options layouts needed by uBackend_DX11.
// Full shader/texture managers will be ported in Phase 3.

template <typename T, u32 N>
using rh_vector = u_hvector<T, N, rmem_alloc, u16>;

class utextureset;

struct utechnique
{
	union _flags
	{
		struct
		{
			u32 wmark      : 1;
			u32 instancing : 1;
			u32 reserved   : 30;
		};
		u32 _storage = 0;
	};
	static_assert(sizeof(_flags) == 4, "utechnique::_flags must be 4 bytes");

	_flags flags{};
	u32 technique_hash = 0;
	str_shared technique_name;
	const void* technique = nullptr;
	gtl::intrusive_ptr<utextureset> textures_set;
	u32 textures_hash = 0;
};
static_assert(sizeof(utechnique) == 40, "utechnique must be 40 bytes");

struct utexture_loader
{
	const void* loader = nullptr;
	urender::texture_ptr texture;
};
static_assert(sizeof(utexture_loader) == 16, "utexture_loader must be 16 bytes");

class utextureset : public gtl::intrusive_base, public rh_vector<utexture_loader, 8>
{
public:
	_vec4<float> surf_params{};
	_vec4<float> surf_color{};
	u_identifier id;
	urender::shader_ptr base;
};
static_assert(sizeof(utextureset) == 224, "utextureset must be 224 bytes");
static_assert(offsetof(utextureset, surf_params) == 176, "utextureset::surf_params offset mismatch");
static_assert(offsetof(utextureset, surf_color) == 192, "utextureset::surf_color offset mismatch");
static_assert(offsetof(utextureset, id) == 208, "utextureset::id offset mismatch");
static_assert(offsetof(utextureset, base) == 216, "utextureset::base offset mismatch");

struct rshader_data
{
	str_shared effect_name;
	u32 effect_hash = 0;
	urender::com_unknown_ptr effect;
	str_shared creation_tset;
	rh_vector<utechnique, 6> techniques;
	char shortcut_zpass = -1;
	char shortcut_normal = -1;
	char shortcut_simple = -1;
	char shortcut_reflected = -1;
	char shortcut_shadow_D = -1;
	char shortcut_rsm = -1;
	char shortcut_forward = -1;
	char shortcut_distort = -1;
	char shortcut_postblur = -1;
	urender::texture_ptr _pps_base_texture;
	urender::texture_ptr _pps_bump_texture;
	bool _pps_force_parr = false;
	bool _pps_force_no_parr = false;
	str_shared original_tset;
	str_shared original_def;
	str_shared original_specialization;
};
static_assert(sizeof(rshader_data) == 368, "rshader_data must be 368 bytes");
static_assert(offsetof(rshader_data, effect) == 16, "rshader_data::effect offset mismatch");
static_assert(offsetof(rshader_data, techniques) == 32, "rshader_data::techniques offset mismatch");
static_assert(offsetof(rshader_data, shortcut_zpass) == 304, "rshader_data::shortcut_zpass offset mismatch");

class alignas(16) rshader : public urender::shader, public rshader_data
{
public:
	static constexpr u32 technique_limit = 18;

	// Ported from rshader::get_tech_id (0x180081670)
	char get_tech_id(const char* name)
	{
		const u32 count = techniques.size();
		for (u32 i = 0; i < count; ++i)
		{
			const utechnique& tech = techniques[i];
			if (tech.technique_name.size() && std::strcmp(tech.technique_name.c_str(), name) == 0)
				return static_cast<char>(i);
		}
		return -1;
	}
};
static_assert(sizeof(rshader) == 400, "rshader must be 400 bytes");

struct rtexture_flags // orig: rtexture::<unnamed_type__flags>
{
	u32 loaded           : 1;
	u32 usermanaged      : 1;
	u32 complextex       : 1;
	u32 seq_cycles       : 1;
	u32 stat_nonstreamable : 1;
	u32 seq_mspf         : 7;
	u32 memory_kb        : 14;
	u32 depth            : 5;
	u32 own_handle       : 1;
};
static_assert(sizeof(rtexture_flags) == 4, "rtexture_flags must be 4 bytes");

class rtexture : public urender::texture
{
public:
	urender::texture_handle_ptr _handle;
	textures::cslot* _cslot = nullptr;
	urender::com_unknown_ptr _srview;
	urender::com_unknown_ptr _rtview;
	fastdelegate::FastDelegate<void(float)> _bind;
	float last_priority = 0.0f;
	u32 last_time = 0;
	rtexture_flags _flags{};
	str_shared __name;
	_vec4<float> _surf_params{};
	_vec4<float> _surf_color{};
	r_vector<urender::texture_ptr> _seq_data;
	u32 _creation_order = 0;
	threading::spin_lock _seq_lock;
};
static_assert(sizeof(rtexture) == 168, "rtexture must be 168 bytes");
static_assert(offsetof(rtexture, _srview) == 40, "rtexture::_srview offset mismatch");
static_assert(offsetof(rtexture, _rtview) == 48, "rtexture::_rtview offset mismatch");
static_assert(offsetof(rtexture, _flags) == 80, "rtexture::_flags offset mismatch");
static_assert(offsetof(rtexture, _surf_params) == 96, "rtexture::_surf_params offset mismatch");

struct rsbuffer
{
	urender::com_unknown_ptr _uavview;
	u32 _uav_slot = 0;
};
static_assert(sizeof(rsbuffer) == 16, "rsbuffer must be 16 bytes");

// Phase-3 manager bridges called by cbackend_DX11 lifecycle & effects.
class ushader_manager
{
public:
	ushader_manager();
	void hw_initialize();
	void hw_destroy();
	void cleanup(int a, int b);
	urender::shader_ptr create_shader(const char* effect, const char* textures, const char* constants, u32 base_variation, const char* dbg_info);
};

namespace textures
{
	class server
	{
	public:
		urender::texture_ptr create_texture(const char* name);
		void hw_initialize();
		void hw_destroy();
		void reset_begin();
		void reset_end();
		void cleanup();
	};
}

ushader_manager* gres_shader();
textures::server* gres_texture();
void play_video();
