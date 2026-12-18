# Temporary Phase 1 / Phase 2 Bridges in `uRender`

> **IMPORTANT ARCHITECTURAL NOTE**  
> Until the remaining modules (`uShader`, `uTexture`, and `uEngine` import library / `cwindow`) are decompiled and linked, several functions belonging to those modules are temporarily hosted/stubbed inside `uRender`.  
> **This is a temporary workaround and MUST be cleaned up** once Phase 3 (`uShader`/`uTexture`/scene renderer) and `uEngine` linkage are complete.

## Temporary Locations to Remove/Move in Phase 3

1. **`stubs.cpp`** (`cdebug_renderer`, `crender`, `ushader_manager`, `textures::server`, `play_video`):
   - `ushader_manager` (`hw_initialize`, `hw_destroy`, `cleanup`, `create_shader`, `gres_shader()`) -> move to `uShader` implementation.
   - `textures::server` (`create_texture`, `hw_initialize`, `hw_destroy`, `reset_begin`, `reset_end`, `cleanup`, `gres_texture()`) -> move to `uTexture` implementation.
   - `play_video()` -> move to `uEngine` / video module.
   - `crender` & `cdebug_renderer` Phase-1 stubs -> replace with full ported implementations in Phase 3+.

2. **`uEngine_compat.h` / `uEngine_compat.cpp`** (`engine_window_*`, `get_safe_thread`, `set_safe_thread`, `uconsole::cmd_mask`, `g_backend`, `g_commonflags`, `r_view_distance*`):
   - Temporarily bridged in `uRender` until `uEngine` builds as a proper import library and exports `cwindow::resize`, `cwindow::update_supersampling`, and thread-safety helpers.

3. **External SDKs (`3rd-party/FX11` & `NVSDK_TESSLIB`)**:
   - `3rd-party/FX11` (`Effects11_2022_Win10.vcxproj`) is added to `uEngine.slnx`; `D3DX11CreateEffectFromMemory` in `uBackend_DX11_effects.cpp` remains stubbed (`E_NOTIMPL`) until `FX11` is patched with Metro Redux's `ID3DX11EffectPass::State()` / `ApplyResources()` extension and linked.
   - `_draw_indexed_tess` in `uBackend_DX11_streams.cpp` falls back to `ID3D11DeviceContext::DrawIndexed` because `NVSDK_TESSLIB` is NVIDIA's closed-source SDK library.

4. **`cvar_sceneglobals::update` / `ambient_normal` / `ambient_envlit`** (`uBackend_DX11_cbuffers.cpp`):
   - Temporarily no-op Phase-3 bridges waiting on `rimpl.camera`, `light_server`, and `textures::server`.
