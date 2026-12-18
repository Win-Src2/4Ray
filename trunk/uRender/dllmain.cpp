#include "stdafx.h"
#include "backend_mt_record.h"
#include "draw_utils.h"
#include "rimpl.h"
#include "r_console.h"

// Ported from urender_libinit (0x1800407bc).
void urender_libinit()
{
	g_backend = &backend_mt;
	g_render = &rimpl;
	g_du = du_impl;
	u_render_initconsole();
}

// Ported from DllMain (0x1800407fc).
BOOL APIENTRY DllMain(HMODULE /*hinstDLL*/, DWORD fdwReason, LPVOID /*lpvReserved*/)
{
	if (fdwReason == DLL_PROCESS_ATTACH)
		urender_libinit();
	return TRUE;
}
