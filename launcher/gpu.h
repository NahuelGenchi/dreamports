/*
 * Console-agnostic 3D draw-list model, PS2 GS draw-list decoder, and reference
 * C11 software rasterizer for Dreamports 3D games. Zero SDL3 or OpenGL headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_GPU_H
#define DREAMPORTS_LAUNCHER_GPU_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** User or automatic 3D GPU backend choice (`--gpu <mode>`). */
typedef enum dp_gpu_mode {
  DP_GPU_MODE_AUTO = 0,
  DP_GPU_MODE_SDL3 = 1,
  DP_GPU_MODE_GLES2 = 2,
  DP_GPU_MODE_SOFTWARE = 3
} dp_gpu_mode;

/** Clear bitflags applied before executing a 3D frame's draw calls. */
enum {
  DP_GPU_CLEAR_COLOR = 1u << 0,
  DP_GPU_CLEAR_DEPTH = 1u << 1
};

/** Primitive topologies produced by consoles and 3D draw lists. */
typedef enum dp_gpu_topology {
  DP_GPU_TOPOLOGY_POINTS = 0,
  DP_GPU_TOPOLOGY_LINES = 1,
  DP_GPU_TOPOLOGY_LINE_STRIP = 2,
  DP_GPU_TOPOLOGY_TRIANGLES = 3,
  DP_GPU_TOPOLOGY_TRIANGLE_STRIP = 4,
  DP_GPU_TOPOLOGY_TRIANGLE_FAN = 5,
  DP_GPU_TOPOLOGY_SPRITES = 6
} dp_gpu_topology;

/** Texture sampling filter mode. */
typedef enum dp_gpu_filter {
  DP_GPU_FILTER_NEAREST = 0,
  DP_GPU_FILTER_LINEAR = 1
} dp_gpu_filter;

/** Texture coordinate wrap mode. */
typedef enum dp_gpu_wrap {
  DP_GPU_WRAP_REPEAT = 0,
  DP_GPU_WRAP_CLAMP = 1
} dp_gpu_wrap;

/** Texture color combiner mode. */
typedef enum dp_gpu_tex_func {
  DP_GPU_TEX_MODULATE = 0,
  DP_GPU_TEX_DECAL = 1
} dp_gpu_tex_func;

/** Depth comparison test function (all normalized depths in [0.0, 1.0]). */
typedef enum dp_gpu_depth_func {
  DP_GPU_DEPTH_OFF = 0,
  DP_GPU_DEPTH_ALWAYS = 1,
  DP_GPU_DEPTH_GEQUAL = 2,
  DP_GPU_DEPTH_GREATER = 3,
  DP_GPU_DEPTH_LEQUAL = 4,
  DP_GPU_DEPTH_LESS = 5
} dp_gpu_depth_func;

/** Alpha comparison test function matching PS2 GS ATST codes. */
typedef enum dp_gpu_alpha_func {
  DP_GPU_ALPHA_ALWAYS = 0,
  DP_GPU_ALPHA_NEVER = 1,
  DP_GPU_ALPHA_LESS = 2,
  DP_GPU_ALPHA_LEQUAL = 3,
  DP_GPU_ALPHA_EQUAL = 4,
  DP_GPU_ALPHA_GEQUAL = 5,
  DP_GPU_ALPHA_GREATER = 6,
  DP_GPU_ALPHA_NOTEQUAL = 7
} dp_gpu_alpha_func;

/** Standard hardware-friendly blend modes plus PS2 general equation `((A - B) * C) / scale + D`. */
typedef enum dp_gpu_blend_mode {
  DP_GPU_BLEND_OPAQUE = 0,
  DP_GPU_BLEND_ALPHA = 1,
  DP_GPU_BLEND_ADDITIVE = 2,
  DP_GPU_BLEND_SUBTRACTIVE = 3,
  DP_GPU_BLEND_GENERAL = 4
} dp_gpu_blend_mode;

/** Screen-space 3D vertex (48 bytes): top-left pixels `(x, y)`, `[0, 1]` depth `z`, perspective `q = 1 / w`. */
typedef struct dp_gpu_vertex {
  float x;
  float y;
  float z;
  float q;
  float r;
  float g;
  float b;
  float a;
  float u;
  float v;
  float fog;
  float pad;
} dp_gpu_vertex;

/** RGBA8 (R in lowest byte) texture image referenced by `dp_gpu_state::texture_id`. */
typedef struct dp_gpu_texture_desc {
  uint32_t id;
  int width;
  int height;
  const uint32_t *rgba;
} dp_gpu_texture_desc;

/** Graphics pipeline and fixed-function state for one draw batch. */
typedef struct dp_gpu_state {
  dp_gpu_topology topology;
  int textured;
  uint32_t texture_id;
  dp_gpu_filter filter;
  dp_gpu_wrap wrap_u;
  dp_gpu_wrap wrap_v;
  dp_gpu_tex_func tex_func;

  int scissor_enable;
  int scissor_x;
  int scissor_y;
  int scissor_w;
  int scissor_h;

  dp_gpu_depth_func depth_func;
  int depth_write;

  dp_gpu_alpha_func alpha_func;
  float alpha_ref;

  dp_gpu_blend_mode blend_mode;
  uint8_t blend_a;     /* 0 = src, 1 = dst, 2 = 0 */
  uint8_t blend_b;     /* 0 = src, 1 = dst, 2 = 0 */
  uint8_t blend_c;     /* 0 = src alpha, 1 = dst alpha, 2 = blend_fix */
  uint8_t blend_d;     /* 0 = src, 1 = dst, 2 = 0 */
  uint8_t blend_fix;   /* 0..255 */
  uint8_t blend_scale; /* divisor in steps (default 128 for PS2 GS, or 255) */

  int fog_enable;
  uint32_t fog_rgba;   /* R in lowest byte, G<<8, B<<16, A<<24 */

  int gouraud;
} dp_gpu_state;

/** Contiguous vertex slice sharing one `dp_gpu_state`. */
typedef struct dp_gpu_draw_call {
  dp_gpu_state state;
  uint32_t first_vertex;
  uint32_t vertex_count;
} dp_gpu_draw_call;

/** Complete 3D frame command list passed to a GPU backend. */
typedef struct dp_gpu_frame {
  int width;
  int height;
  uint32_t clear_flags;
  uint32_t clear_rgba;
  float clear_depth;
  const dp_gpu_texture_desc *textures;
  uint32_t texture_count;
  const dp_gpu_vertex *vertices;
  uint32_t vertex_count;
  const dp_gpu_draw_call *draws;
  uint32_t draw_count;
} dp_gpu_frame;

/** Mutable storage backing decoded `dp_gpu_frame` draw calls. */
typedef struct dp_gpu_frame_buf {
  int width;
  int height;
  uint32_t clear_flags;
  uint32_t clear_rgba;
  float clear_depth;
  dp_gpu_texture_desc *textures;
  uint32_t texture_count;
  uint32_t texture_cap;
  dp_gpu_vertex *vertices;
  uint32_t vertex_count;
  uint32_t vertex_cap;
  dp_gpu_draw_call *draws;
  uint32_t draw_count;
  uint32_t draw_cap;
} dp_gpu_frame_buf;

/** Abstract 3D backend interface implemented by SDL3 GPU, OpenGL ES 2, and Software. */
typedef struct dp_gpu_backend {
  const char *name;
  dp_gpu_mode kind;
  void *impl;
  int (*render)(
    struct dp_gpu_backend *self,
    const dp_gpu_frame *frame,
    uint32_t *out_rgba,
    int out_width,
    int out_height,
    char *err,
    size_t err_size
  );
  void (*destroy)(struct dp_gpu_backend *self);
} dp_gpu_backend;

/** Parses `--gpu` CLI strings (`auto`, `sdl3`, `gles2`, `software`). Returns 1 on success. */
int dp_gpu_parse_mode(const char *text, dp_gpu_mode *out_mode);

/** Returns lowercase canonical name (`"auto"`, `"sdl3"`, `"gles2"`, `"software"`). */
const char *dp_gpu_mode_name(dp_gpu_mode mode);

/** Initializes a mutable frame buffer cleanly. */
void dp_gpu_frame_buf_init(dp_gpu_frame_buf *buf);

/** Clears vertices, draws, and textures while retaining allocated heap capacity. */
void dp_gpu_frame_buf_reset(dp_gpu_frame_buf *buf);

/** Releases all heap memory owned by `buf`. */
void dp_gpu_frame_buf_free(dp_gpu_frame_buf *buf);

/** Appends one vertex to `buf`. Returns 1 on success, 0 on OOM or cap exceeded. */
int dp_gpu_frame_buf_add_vertex(dp_gpu_frame_buf *buf, const dp_gpu_vertex *v);

/** Appends one draw call to `buf` (merging with previous draw when states match cleanly). Returns 1 on success. */
int dp_gpu_frame_buf_add_draw(dp_gpu_frame_buf *buf, const dp_gpu_draw_call *draw);

/** Appends a texture descriptor to `buf`. Returns 1 on success. */
int dp_gpu_frame_buf_add_texture(dp_gpu_frame_buf *buf, const dp_gpu_texture_desc *tex);

/** Returns a read-only `dp_gpu_frame` view pointing into `buf`. */
dp_gpu_frame dp_gpu_frame_buf_view(const dp_gpu_frame_buf *buf);

/** Returns 1 if `a` and `b` represent identical pipeline & sampler state for their active features. */
int dp_gpu_state_equal(const dp_gpu_state *a, const dp_gpu_state *b);

/**
 * Expands `draw` (`POINTS`, `LINES`, `LINE_STRIP`, `TRIANGLES`, `TRIANGLE_STRIP`,
 * `TRIANGLE_FAN`, `SPRITES`) into flat-shading-resolved `LINELIST` or `TRIANGLELIST`
 * vertices. Writes output topology (`DP_GPU_TOPOLOGY_LINES` or `DP_GPU_TOPOLOGY_TRIANGLES`)
 * into `*out_topology` and returns vertex count written (or required if `out_verts == NULL`).
 */
uint32_t dp_gpu_expand_draw(
  const dp_gpu_draw_call *draw,
  const dp_gpu_vertex *src_verts,
  uint32_t src_vert_count,
  dp_gpu_vertex *out_verts,
  uint32_t out_cap,
  dp_gpu_topology *out_topology
);

/**
 * Decodes a raw Dreamports PS2 GS draw-list stream (`'R'`, `'S'`, `'I'`, `'P'`, `'F'`)
 * into normalized 3D commands inside `out_buf`. Returns 1 on valid complete/partial frame,
 * or 0 with a message in `err` on malformed or truncated input.
 */
int dp_gpu_decode_ps2_gs(
  const uint8_t *bytes,
  uint32_t byte_size,
  int width,
  int height,
  dp_gpu_frame_buf *out_buf,
  char *err,
  size_t err_size
);

/** Creates a deterministic pure-C11 reference 3D software rasterizer backend. */
dp_gpu_backend *dp_gpu_software_create(char *err, size_t err_size);

/** Destroys any `dp_gpu_backend` safely (no-op if NULL). */
void dp_gpu_backend_destroy(dp_gpu_backend *backend);

#ifdef __cplusplus
}
#endif

#endif
