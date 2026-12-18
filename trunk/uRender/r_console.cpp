#include "stdafx.h"
#include "r_console.h"
#include "rimpl.h"

// Initial values verified against urender_m.dll .data (0x180307324..0x180307350).
flags32 r_flags{ rf_sun | rf_sun_focus | rf_props | rf_clouds }; // 0x63
float r_tf_mipbias = 0.0f;
float r_sun_tsm_projection = 0.4f;
float r_sun_tsm_bias = -0.05f;
float r_sun_depth_far_scale = 1.0f;
float r_sun_depth_far_bias = -0.000001f;
float r_sun_depth_near_scale = 1.00001f;
float r_sun_depth_near_bias = -0.00004f;
float r_lumscale_sun = 1.0f;
float r_lumscale_ao = 1.0f;
float r_lumscale_ambient = 1.0f;
float r_smap_depth_scale = 1.00001f;
float r_smap_depth_bias = -0.0001f;
uconsole::c_int r_dbg_disable_occq("r_dbg_disable_occq", 0, 0, 1, true); // VA: 0x18031a820
uconsole::c_fp r_gamma("r_gamma", 1.0f, 0.5f, 1.5f, true);           // VA: 0x18031efd8

namespace
{
	// Helper to parse and clamp float console arguments until uCore::cmd_float exposes execute().
	void assign_float_arg(float* target, float min_val, float max_val, const char* args)
	{
		if (!target || !args || !*args)
			return;
		float parsed = static_cast<float>(atof(args));
		if (parsed < min_val) parsed = min_val;
		if (parsed > max_val) parsed = max_val;
		*target = parsed;
	}

	// Ported from cmd_reloadmodels (0x180041890).
	class cmd_reloadmodels final : public uconsole::command
	{
	public:
		cmd_reloadmodels() : uconsole::command("r_modelsrefresh", false, false) {}

		void execute(const char* /*args*/) override
		{
			// TODO: port mesh_server::refresh(&rimpl.meshes) and g_skeleton->clean(true)
		}
	};

	// Ported from cmd_reloadtextures (0x1800418b8).
	class cmd_reloadtextures final : public uconsole::command
	{
	public:
		cmd_reloadtextures() : uconsole::command("r_texreload", false, false) {}

		void execute(const char* /*args*/) override
		{
			// TODO: port textures::server::reload_textures(gres_texture()) and font_library::e_reload(&rimpl._fonts)
		}
	};

	// Ported from cmd_texdump (0x1800418dc).
	class cmd_texdump final : public uconsole::command
	{
	public:
		cmd_texdump() : uconsole::command("r_texdump", true, false) {}

		void execute(const char* /*args*/) override
		{
			// TODO: port textures::server::dump(gres_texture())
		}
	};

	// Ported from cmd_playvideo (0x180041884).
	class cmd_playvideo final : public uconsole::command
	{
	public:
		cmd_playvideo() : uconsole::command("r_video", false, false) {}

		void execute(const char* args) override
		{
			if (g_render)
				g_render->play_video(args);
		}
	};

	// Ported from cmd_bloom_kernel_scale (0x18004184c).
	class cmd_bloom_kernel_scale final : public uconsole::cmd_float
	{
	public:
		float bloom_scale_value = 1.0f; // orig: cmd_bloom_kernel_scale::_value

		cmd_bloom_kernel_scale()
			: uconsole::cmd_float("r_bloom_kernel_scale", &bloom_scale_value, 0.5f, 2.0f, false)
		{
		}

		void execute(const char* args) override
		{
			assign_float_arg(_value, _min, _max, args);
			// TODO: propagate bloom_scale_value to engine camera when uEngine linkage is active
		}
	};

	// Ported from cmd_vdistance (0x1800418f4).
	class cmd_vdistance final : public uconsole::cmd_float
	{
	public:
		cmd_vdistance()
			: uconsole::cmd_float("r_view_distance", &r_view_distance, 1.0f, 10000.0f, false)
		{
		}

		void execute(const char* args) override
		{
			assign_float_arg(_value, _min, _max, args);
			if (args && *args)
			{
				r_view_distance_target = r_view_distance;
				r_view_distance_speed = 0.0f;
			}
		}
	};

	// Ported from cmd_pfx_dump (0x18004187c).
	class cmd_pfx_dump final : public uconsole::command
	{
	public:
		cmd_pfx_dump() : uconsole::command("p_dbg_dump", true, false) {}

		void execute(const char* /*args*/) override
		{
			// TODO: port dbg_dump_particles()
		}
	};
}

// Ported from u_render_initconsole (0x1800409cc).
void u_render_initconsole()
{
	static cmd_reloadmodels cmd_models_refresh;                                                          // orig: ucmd_reloadmodels
	static cmd_reloadtextures cmd_textures_reload;                                                       // orig: ucmd_reloadtextures
	static cmd_texdump cmd_textures_dump;                                                                // orig: ucmd_texdump
	static cmd_playvideo cmd_video_play;                                                                 // orig: ucmd_playvideo
	static uconsole::cmd_float cmd_texmipbias("r_texmipbias", &r_tf_mipbias, -3.0f, 3.0f, false);        // orig: ucmd_float
	static cmd_bloom_kernel_scale cmd_bloom_scale;                                                       // orig: ucmd_bloom_kernel_scale
	static uconsole::cmd_mask cmd_props("r_props", &r_flags, rf_props, false);                           // orig: ucmd_mask
	static uconsole::cmd_mask cmd_vsync("r_vsync", &g_commonflags, 16u, true);                           // orig: ucmd_mask_0
	static uconsole::cmd_mask cmd_fullscreen("r_fullscreen", &g_commonflags, 4u, true);                  // orig: ucmd_mask_1
	static cmd_vdistance cmd_view_distance;                                                              // orig: ucmd_vdistance
	static uconsole::cmd_mask cmd_clouds("r_clouds", &r_flags, rf_clouds, false);                        // orig: ucmd_mask_2
	static uconsole::cmd_mask cmd_sun("r_sun", &r_flags, rf_sun, false);                                 // orig: ucmd_mask_3
	static uconsole::cmd_mask cmd_sun_focus("r_sun_focus", &r_flags, rf_sun_focus, false);               // orig: ucmd_mask_4
	static uconsole::cmd_mask cmd_sun_tsm("r_sun_tsm", &r_flags, rf_sun_tsm, false);                     // orig: ucmd_mask_5
	static uconsole::cmd_float cmd_sun_tsm_proj("r_sun_tsm_projection", &r_sun_tsm_projection, 0.001f, 0.8f, false); // orig: ucmd_float_0
	static uconsole::cmd_float cmd_sun_tsm_bias_var("r_sun_tsm_bias", &r_sun_tsm_bias, -0.5f, 0.5f, false);          // orig: ucmd_float_1
	static uconsole::cmd_float cmd_sun_far_scale("r_sun_depth_far_scale", &r_sun_depth_far_scale, 0.5f, 1.5f, false); // orig: ucmd_float_2
	static uconsole::cmd_float cmd_sun_far_bias("r_sun_depth_far_bias", &r_sun_depth_far_bias, -0.5f, 0.5f, false);   // orig: ucmd_float_3
	static uconsole::cmd_float cmd_sun_near_scale("r_sun_depth_near_scale", &r_sun_depth_near_scale, 0.5f, 1.5f, false); // orig: ucmd_float_4
	static uconsole::cmd_float cmd_sun_near_bias("r_sun_depth_near_bias", &r_sun_depth_near_bias, -0.5f, 0.5f, false);   // orig: ucmd_float_5
	static uconsole::cmd_float cmd_lum_sun("r_lumscale_sun", &r_lumscale_sun, -1.0f, 3.0f, false);       // orig: ucmd_float_6
	static uconsole::cmd_float cmd_lum_ao("r_lumscale_ao", &r_lumscale_ao, 0.0f, 3.0f, false);           // orig: ucmd_float_7
	static uconsole::cmd_float cmd_lum_amb("r_lumscale_amb", &r_lumscale_ambient, 0.0f, 3.0f, false);    // orig: ucmd_float_8
	static uconsole::cmd_float cmd_smap_scale("r_smap_depth_scale", &r_smap_depth_scale, 0.5f, 1.5f, false); // orig: ucmd_float_9
	static uconsole::cmd_float cmd_smap_bias_var("r_smap_bias", &r_smap_depth_bias, -0.5f, 0.5f, false);  // orig: ucmd_float_10
	static cmd_pfx_dump cmd_particles_dump;                                                              // orig: ucmd_pfx_dump

	r_console_add(&cmd_models_refresh);
	r_console_add(&cmd_textures_reload);
	r_console_add(&cmd_textures_dump);
	r_console_add(&cmd_video_play);
	r_console_add(&cmd_texmipbias);
	r_console_add(&cmd_bloom_scale);
	r_console_add(&cmd_props);
	r_console_add(&cmd_vsync);
	r_console_add(&cmd_fullscreen);
	r_console_add(&cmd_view_distance);
	r_console_add(&cmd_clouds);
	r_console_add(&cmd_sun);
	r_console_add(&cmd_sun_focus);
	r_console_add(&cmd_sun_tsm);
	r_console_add(&cmd_sun_tsm_proj);
	r_console_add(&cmd_sun_tsm_bias_var);
	r_console_add(&cmd_sun_far_scale);
	r_console_add(&cmd_sun_far_bias);
	r_console_add(&cmd_sun_near_scale);
	r_console_add(&cmd_sun_near_bias);
	r_console_add(&cmd_lum_sun);
	r_console_add(&cmd_lum_ao);
	r_console_add(&cmd_lum_amb);
	r_console_add(&cmd_smap_scale);
	r_console_add(&cmd_smap_bias_var);
	r_console_add(&cmd_particles_dump);
}
