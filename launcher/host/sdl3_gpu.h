/*
 * SDL3 GPU API 3D draw-list backend (Vulkan SPIR-V and Metal MSL), isolated
 * inside launcher/host/ so launcher core stays backend-agnostic.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_HOST_SDL3_GPU_H
#define DREAMPORTS_LAUNCHER_HOST_SDL3_GPU_H

#include <stddef.h>
#include <stdint.h>
#include "../gpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Validates the embedded SPIR-V binaries (header magic, version, bound, word
 * alignment, entrypoints, execution modes) and Metal MSL shader sources.
 */
int dp_gpu_sdl3_validate_shaders(char *err, size_t err_size);

/**
 * Creates an SDL3 GPU API 3D backend (`Vulkan` / `Metal` / `D3D12`), optionally
 * associating an `SDL_Window *` if non-NULL. Returns NULL with a message in
 * `err` when no compatible SDL3 GPU driver or shader format is available.
 */
dp_gpu_backend *dp_gpu_sdl3_create(void *sdl_window_opt, char *err, size_t err_size);

#ifdef __cplusplus
}
#endif

#endif
