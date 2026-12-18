#pragma once

// Renderer console variables and initialization (ported from 0x1800409cc).

enum r_flag_bits : u32
{
	rf_sun       = 1u << 0, // 1
	rf_sun_focus = 1u << 1, // 2
	rf_sun_tsm   = 1u << 2, // 4
	rf_props     = 1u << 5, // 32
	rf_clouds    = 1u << 6, // 64
};

extern flags32 r_flags;
extern float r_tf_mipbias;
extern float r_sun_tsm_projection;
extern float r_sun_tsm_bias;
extern float r_sun_depth_far_scale;
extern float r_sun_depth_far_bias;
extern float r_sun_depth_near_scale;
extern float r_sun_depth_near_bias;
extern float r_lumscale_sun;
extern float r_lumscale_ao;
extern float r_lumscale_ambient;
extern float r_smap_depth_scale;
extern float r_smap_depth_bias;
extern uconsole::c_int r_dbg_disable_occq;
extern uconsole::c_fp r_gamma;

void u_render_initconsole();
