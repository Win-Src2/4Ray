#include "stdafx.h"

// WARNING: Temporary uEngine/uCore compatibility bridges!
// Until uEngine builds as an import library and exports these symbols, they are
// temporarily hosted here inside uRender. This MUST be removed once uEngine links
// directly (see PHASE3_TEMP_BRIDGES.md).

urender::backend* g_backend = nullptr;
flags32 g_commonflags{};
float r_view_distance = 100.0f;
float r_view_distance_target = 100.0f;
float r_view_distance_speed = 0.0f;

namespace uconsole
{
	cmd_mask::cmd_mask(const char* name, flags32* flags, u32 mask, bool save)
		: command(name, save, true)
		, _flags(flags)
		, _mask(mask)
	{
	}

	void cmd_mask::execute(const char* args)
	{
		if (!_flags || !args || !*args)
			return;
		const bool enable = (atoi(args) != 0) || (_stricmp(args, "on") == 0) || (_stricmp(args, "true") == 0);
		_flags->set(_mask, enable);
	}

	void cmd_mask::info(char(&buf)[260])
	{
		sprintf_s(buf, "on/off (mask 0x%X)", _mask);
	}

	void cmd_mask::status(char(&buf)[260])
	{
		const bool active = _flags && _flags->is(_mask);
		sprintf_s(buf, "%s", active ? "on" : "off");
	}
}

void engine_window_resize(u32 w, u32 h, bool windowed)
{
	// Bridged until uEngine builds an import library with cwindow::resize.
	*reinterpret_cast<u32*>(reinterpret_cast<u8*>(&engine) + 0xB4) = w;
	*reinterpret_cast<u32*>(reinterpret_cast<u8*>(&engine) + 0xB8) = h;
	*reinterpret_cast<bool*>(reinterpret_cast<u8*>(&engine) + 0xD9) = windowed;
}

void engine_window_update_supersampling()
{
	// Bridged until uEngine builds an import library with cwindow::update_supersampling.
}

u32 get_safe_thread()
{
	// Bridged until uEngine / uCore exports thread-safety toggle.
	return 0;
}

void set_safe_thread(bool)
{
	// Bridged until uEngine / uCore exports thread-safety toggle.
}
