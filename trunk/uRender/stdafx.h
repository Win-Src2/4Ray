#pragma once

#define WIN32_LEAN_AND_MEAN
#include "../uCore/uCore.h"

#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>

#ifdef URENDER_EXPORTS
#define URENDER_API __declspec(dllexport)
#else
#define URENDER_API __declspec(dllimport)
#endif

#include "uEngine_compat.h"
#include "uRender_types.h"
#include "uRender.h"
#include "r_memory.h"
#include "d3dx11effect_abi.h"
#include "uShader_abi.h"
