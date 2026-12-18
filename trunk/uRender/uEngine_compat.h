#pragma once

// Phase-1 compatibility bridge for symbols imported by urender_m.dll from uengine_m.exe.
// Replace with direct uEngine linkage once uEngine builds as an import library.

namespace urender { class backend; }

extern urender::backend* g_backend;
extern flags32 g_commonflags;
extern float r_view_distance;
extern float r_view_distance_target;
extern float r_view_distance_speed;

namespace uconsole
{
	// Console bitmask command bound to a flags32 variable (ported from uengine_m import).
	class cmd_mask : public command
	{
	public:
		flags32* _flags = nullptr;
		u32 _mask = 0;

		cmd_mask(const char* name, flags32* flags, u32 mask, bool save);
		~cmd_mask() override = default;

		void execute(const char* args) override;
		void info(char(&buf)[260]) override;
		void status(char(&buf)[260]) override;
	};
}

inline void r_console_add(uconsole::command* cmd)
{
	console().register_cmd(cmd);
}

// Offsets verified against 2014 SDKRedux cengine (92864B) and u_platform in IDA.
inline bool engine_flags_rendering()
{
	return *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(&engine) + 0x15a);
}

inline u32 engine_flags_mapstate()
{
	return *reinterpret_cast<const volatile u32*>(reinterpret_cast<const u8*>(&engine) + 0x170);
}

inline threading::taskpool& engine_mtrpc()
{
	return *reinterpret_cast<threading::taskpool*>(reinterpret_cast<u8*>(&engine) + 0x38e8);
}

inline u32 platform_cpucount()
{
	return (*reinterpret_cast<const u32*>(&platform) >> 2) & 0xFFu;
}

inline void engine_set_aspect_ratio_hardware(float aspect)
{
	*reinterpret_cast<float*>(reinterpret_cast<u8*>(&engine) + 0xCC) = aspect;
}

inline void engine_set_flags_rendering(bool val)
{
	*reinterpret_cast<bool*>(reinterpret_cast<u8*>(&engine) + 0x15a) = val;
}

inline u32 engine_window_width()      { return *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(&engine) + 0xB4); }
inline u32 engine_window_height()     { return *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(&engine) + 0xB8); }
inline u32 engine_window_width_out()  { return *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(&engine) + 0xBC); }
inline u32 engine_window_height_out() { return *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(&engine) + 0xC0); }
inline void engine_window_set_width(u32 w)
{
	*reinterpret_cast<u32*>(reinterpret_cast<u8*>(&engine) + 0xB4) = w;
}
inline void engine_window_set_size(u32 w, u32 h)
{
	*reinterpret_cast<u32*>(reinterpret_cast<u8*>(&engine) + 0xB4) = w;
	*reinterpret_cast<u32*>(reinterpret_cast<u8*>(&engine) + 0xB8) = h;
}
inline float engine_window_aspect_ratio() { return *reinterpret_cast<const float*>(reinterpret_cast<const u8*>(&engine) + 0xD0); }
inline bool engine_window_b_active()   { return *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(&engine) + 0xD8); }
inline bool engine_window_b_windowed() { return *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(&engine) + 0xD9); }
inline u32 engine_window_construction_thread() { return *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(&engine) + 0xDC); }
inline HWND engine_window_hwnd()                 { return *reinterpret_cast<HWND const*>(reinterpret_cast<const u8*>(&engine) + 0x110); }
inline HWND engine_window_hwnd_render()          { return *reinterpret_cast<HWND const*>(reinterpret_cast<const u8*>(&engine) + 0x118); }
inline HWND engine_window_hwnd_render_override() { return *reinterpret_cast<HWND const*>(reinterpret_cast<const u8*>(&engine) + 0x120); }
inline u32 engine_warmup_frame() { return *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(&engine) + 0x12C); }
inline void engine_set_warmup_frame(u32 v) { *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&engine) + 0x12C) = v; }
void engine_window_resize(u32 w, u32 h, bool windowed);
void engine_window_update_supersampling();

u32 get_safe_thread();
void set_safe_thread(bool val);
