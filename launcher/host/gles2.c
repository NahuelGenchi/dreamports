/*
 * OpenGL ES 2.0 / older-handheld 3D draw-list backend. Compiles GLSL ES 1.00
 * shaders, uploads per-frame textures/vertices, renders to an offscreen FBO
 * matching top-down RGBA8 output, and cleans up every GL handle deterministically.
 *
 * SPDX-License-Identifier: MIT
 */

#include "gles2.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char gles2_vs_src[] =
  "#version 100\n"
  "attribute vec4 a_pos;\n"
  "attribute vec4 a_color;\n"
  "attribute vec4 a_uv_fog;\n"
  "uniform vec4 u_viewport;\n"
  "varying vec4 v_color;\n"
  "varying vec4 v_uv_fog;\n"
  "void main() {\n"
  "  float inv_q = a_pos.w > 1e-6 ? (1.0 / a_pos.w) : 1.0;\n"
  "  float ndc_x = a_pos.x * u_viewport.x - 1.0;\n"
  "  float ndc_y = 1.0 - a_pos.y * u_viewport.y;\n"
  "  float ndc_z = a_pos.z * 2.0 - 1.0;\n"
  "  gl_Position = vec4(ndc_x * inv_q, ndc_y * inv_q, ndc_z * inv_q, inv_q);\n"
  "  v_color = a_color;\n"
  "  v_uv_fog = a_uv_fog;\n"
  "}\n";

static const char gles2_fs_src[] =
  "#version 100\n"
  "precision mediump float;\n"
  "uniform sampler2D u_tex;\n"
  "uniform vec4 u_params0;\n"
  "uniform vec4 u_params1;\n"
  "uniform vec4 u_fog_color;\n"
  "varying vec4 v_color;\n"
  "varying vec4 v_uv_fog;\n"
  "void main() {\n"
  "  vec4 col = v_color;\n"
  "  if (u_params0.x > 0.5) {\n"
  "    vec4 tex = texture2D(u_tex, v_uv_fog.xy);\n"
  "    if (u_params0.y > 0.5) {\n"
  "      col = vec4(tex.rgb, col.a * tex.a);\n"
  "    } else {\n"
  "      col = col * tex;\n"
  "    }\n"
  "  }\n"
  "  int afunc = int(u_params0.w + 0.5);\n"
  "  int qa = int(clamp(col.a, 0.0, 1.0) * 255.0 + 0.5);\n"
  "  int qref = int(clamp(u_params1.x, 0.0, 1.0) * 255.0 + 0.5);\n"
  "  bool pass = true;\n"
  "  if (afunc == 1) pass = false;\n"
  "  else if (afunc == 2) pass = (qa < qref);\n"
  "  else if (afunc == 3) pass = (qa <= qref);\n"
  "  else if (afunc == 4) pass = (qa == qref);\n"
  "  else if (afunc == 5) pass = (qa >= qref);\n"
  "  else if (afunc == 6) pass = (qa > qref);\n"
  "  else if (afunc == 7) pass = (qa != qref);\n"
  "  if (!pass) discard;\n"
  "  if (u_params0.z > 0.5) {\n"
  "    float f = clamp(v_uv_fog.z, 0.0, 1.0);\n"
  "    col.rgb = mix(u_fog_color.rgb, col.rgb, f);\n"
  "  }\n"
  "  gl_FragColor = col;\n"
  "}\n";

typedef struct gles2_impl {
  dp_gles2_procs gl;
  dp_gl_uint vs;
  dp_gl_uint fs;
  dp_gl_uint program;
  dp_gl_uint vbo;
  dp_gl_uint white_tex;
  dp_gl_uint fbo;
  dp_gl_uint color_tex;
  dp_gl_uint depth_rb;
  int fb_w;
  int fb_h;
  dp_gl_int loc_pos;
  dp_gl_int loc_color;
  dp_gl_int loc_uv_fog;
  dp_gl_int loc_viewport;
  dp_gl_int loc_tex;
  dp_gl_int loc_params0;
  dp_gl_int loc_params1;
  dp_gl_int loc_fog_color;
  dp_gpu_vertex *scratch_verts;
  uint32_t scratch_cap;
  uint32_t *readback_row;
} gles2_impl;

static void set_gl_err(char *err, size_t err_size, const char *msg) {
  if (!err || err_size == 0u) return;
  snprintf(err, err_size, "%s", msg ? msg : "OpenGL ES 2 error");
}

void dp_gpu_gles2_shader_sources(const char **out_vs, const char **out_fs) {
  if (out_vs) *out_vs = gles2_vs_src;
  if (out_fs) *out_fs = gles2_fs_src;
}

static int procs_complete(const dp_gles2_procs *gl) {
  return gl &&
    gl->glCreateShader && gl->glShaderSource && gl->glCompileShader &&
    gl->glGetShaderiv && gl->glGetShaderInfoLog && gl->glDeleteShader &&
    gl->glCreateProgram && gl->glAttachShader && gl->glLinkProgram &&
    gl->glGetProgramiv && gl->glGetProgramInfoLog && gl->glUseProgram &&
    gl->glDeleteProgram && gl->glGetUniformLocation && gl->glGetAttribLocation &&
    gl->glUniform1i && gl->glUniform4f && gl->glGenBuffers && gl->glBindBuffer &&
    gl->glBufferData && gl->glDeleteBuffers && gl->glEnableVertexAttribArray &&
    gl->glDisableVertexAttribArray && gl->glVertexAttribPointer &&
    gl->glGenTextures && gl->glBindTexture && gl->glActiveTexture &&
    gl->glTexImage2D && gl->glTexParameteri && gl->glPixelStorei &&
    gl->glDeleteTextures && gl->glGenFramebuffers && gl->glBindFramebuffer &&
    gl->glFramebufferTexture2D && gl->glCheckFramebufferStatus &&
    gl->glDeleteFramebuffers && gl->glGenRenderbuffers && gl->glBindRenderbuffer &&
    gl->glRenderbufferStorage && gl->glFramebufferRenderbuffer &&
    gl->glDeleteRenderbuffers && gl->glViewport && gl->glEnable &&
    gl->glDisable && gl->glScissor && gl->glDepthFunc && gl->glDepthMask &&
    gl->glBlendFuncSeparate && gl->glBlendEquationSeparate &&
    gl->glClearColor && gl->glClearDepthf && gl->glClear &&
    gl->glDrawArrays && gl->glReadPixels;
}

int dp_gles2_load_procs(dp_gles2_procs *out, void *(*get_proc)(const char *name)) {
  if (!out || !get_proc) return 0;
  memset(out, 0, sizeof *out);

#define LOAD_GL(field, sym) \
  do { \
    void *fn = get_proc(sym); \
    memcpy(&out->field, &fn, sizeof fn); \
  } while (0)

  LOAD_GL(glCreateShader, "glCreateShader");
  LOAD_GL(glShaderSource, "glShaderSource");
  LOAD_GL(glCompileShader, "glCompileShader");
  LOAD_GL(glGetShaderiv, "glGetShaderiv");
  LOAD_GL(glGetShaderInfoLog, "glGetShaderInfoLog");
  LOAD_GL(glDeleteShader, "glDeleteShader");
  LOAD_GL(glCreateProgram, "glCreateProgram");
  LOAD_GL(glAttachShader, "glAttachShader");
  LOAD_GL(glLinkProgram, "glLinkProgram");
  LOAD_GL(glGetProgramiv, "glGetProgramiv");
  LOAD_GL(glGetProgramInfoLog, "glGetProgramInfoLog");
  LOAD_GL(glUseProgram, "glUseProgram");
  LOAD_GL(glDeleteProgram, "glDeleteProgram");
  LOAD_GL(glGetUniformLocation, "glGetUniformLocation");
  LOAD_GL(glGetAttribLocation, "glGetAttribLocation");
  LOAD_GL(glUniform1i, "glUniform1i");
  LOAD_GL(glUniform4f, "glUniform4f");
  LOAD_GL(glGenBuffers, "glGenBuffers");
  LOAD_GL(glBindBuffer, "glBindBuffer");
  LOAD_GL(glBufferData, "glBufferData");
  LOAD_GL(glDeleteBuffers, "glDeleteBuffers");
  LOAD_GL(glEnableVertexAttribArray, "glEnableVertexAttribArray");
  LOAD_GL(glDisableVertexAttribArray, "glDisableVertexAttribArray");
  LOAD_GL(glVertexAttribPointer, "glVertexAttribPointer");
  LOAD_GL(glGenTextures, "glGenTextures");
  LOAD_GL(glBindTexture, "glBindTexture");
  LOAD_GL(glActiveTexture, "glActiveTexture");
  LOAD_GL(glTexImage2D, "glTexImage2D");
  LOAD_GL(glTexParameteri, "glTexParameteri");
  LOAD_GL(glPixelStorei, "glPixelStorei");
  LOAD_GL(glDeleteTextures, "glDeleteTextures");
  LOAD_GL(glGenFramebuffers, "glGenFramebuffers");
  LOAD_GL(glBindFramebuffer, "glBindFramebuffer");
  LOAD_GL(glFramebufferTexture2D, "glFramebufferTexture2D");
  LOAD_GL(glCheckFramebufferStatus, "glCheckFramebufferStatus");
  LOAD_GL(glDeleteFramebuffers, "glDeleteFramebuffers");
  LOAD_GL(glGenRenderbuffers, "glGenRenderbuffers");
  LOAD_GL(glBindRenderbuffer, "glBindRenderbuffer");
  LOAD_GL(glRenderbufferStorage, "glRenderbufferStorage");
  LOAD_GL(glFramebufferRenderbuffer, "glFramebufferRenderbuffer");
  LOAD_GL(glDeleteRenderbuffers, "glDeleteRenderbuffers");
  LOAD_GL(glViewport, "glViewport");
  LOAD_GL(glEnable, "glEnable");
  LOAD_GL(glDisable, "glDisable");
  LOAD_GL(glScissor, "glScissor");
  LOAD_GL(glDepthFunc, "glDepthFunc");
  LOAD_GL(glDepthMask, "glDepthMask");
  LOAD_GL(glBlendFuncSeparate, "glBlendFuncSeparate");
  LOAD_GL(glBlendEquationSeparate, "glBlendEquationSeparate");
  LOAD_GL(glClearColor, "glClearColor");
  LOAD_GL(glClearDepthf, "glClearDepthf");
  LOAD_GL(glClear, "glClear");
  LOAD_GL(glDrawArrays, "glDrawArrays");
  LOAD_GL(glReadPixels, "glReadPixels");
  LOAD_GL(glGetError, "glGetError");
#undef LOAD_GL

  return procs_complete(out);
}

static dp_gl_uint compile_shader(const dp_gles2_procs *gl, dp_gl_enum type, const char *src,
                                 char *err, size_t err_size) {
  dp_gl_uint sh = gl->glCreateShader(type);
  if (!sh) {
    set_gl_err(err, err_size, "glCreateShader failed");
    return 0u;
  }
  gl->glShaderSource(sh, 1, &src, NULL);
  gl->glCompileShader(sh);
  dp_gl_int status = 0;
  gl->glGetShaderiv(sh, DP_GL_COMPILE_STATUS, &status);
  if (!status) {
    char log[256];
    dp_gl_sizei len = 0;
    memset(log, 0, sizeof log);
    gl->glGetShaderInfoLog(sh, (dp_gl_sizei)(sizeof log - 1u), &len, log);
    gl->glDeleteShader(sh);
    if (err && err_size) {
      snprintf(err, err_size, "GLES2 shader compile failed: %s", log[0] ? log : "unknown error");
    }
    return 0u;
  }
  return sh;
}

static void free_targets(gles2_impl *g) {
  if (g->fbo) {
    g->gl.glDeleteFramebuffers(1, &g->fbo);
    g->fbo = 0u;
  }
  if (g->color_tex) {
    g->gl.glDeleteTextures(1, &g->color_tex);
    g->color_tex = 0u;
  }
  if (g->depth_rb) {
    g->gl.glDeleteRenderbuffers(1, &g->depth_rb);
    g->depth_rb = 0u;
  }
  free(g->readback_row);
  g->readback_row = NULL;
  g->fb_w = 0;
  g->fb_h = 0;
}

static int ensure_targets(gles2_impl *g, int w, int h, char *err, size_t err_size) {
  if (g->fbo && g->fb_w == w && g->fb_h == h) return 1;
  free_targets(g);

  g->readback_row = (uint32_t *)malloc((size_t)w * sizeof(uint32_t));
  if (!g->readback_row) {
    set_gl_err(err, err_size, "out of memory allocating GLES2 row buffer");
    return 0;
  }

  g->gl.glGenTextures(1, &g->color_tex);
  g->gl.glBindTexture(DP_GL_TEXTURE_2D, g->color_tex);
  g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_MIN_FILTER, (dp_gl_int)DP_GL_NEAREST);
  g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_MAG_FILTER, (dp_gl_int)DP_GL_NEAREST);
  g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_WRAP_S, (dp_gl_int)DP_GL_CLAMP_TO_EDGE);
  g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_WRAP_T, (dp_gl_int)DP_GL_CLAMP_TO_EDGE);
  g->gl.glTexImage2D(DP_GL_TEXTURE_2D, 0, (dp_gl_int)DP_GL_RGBA, w, h, 0,
                     DP_GL_RGBA, DP_GL_UNSIGNED_BYTE, NULL);

  g->gl.glGenRenderbuffers(1, &g->depth_rb);
  g->gl.glBindRenderbuffer(DP_GL_RENDERBUFFER, g->depth_rb);
  g->gl.glRenderbufferStorage(DP_GL_RENDERBUFFER, DP_GL_DEPTH_COMPONENT16, w, h);

  g->gl.glGenFramebuffers(1, &g->fbo);
  g->gl.glBindFramebuffer(DP_GL_FRAMEBUFFER, g->fbo);
  g->gl.glFramebufferTexture2D(DP_GL_FRAMEBUFFER, DP_GL_COLOR_ATTACHMENT0,
                               DP_GL_TEXTURE_2D, g->color_tex, 0);
  g->gl.glFramebufferRenderbuffer(DP_GL_FRAMEBUFFER, DP_GL_DEPTH_ATTACHMENT,
                                  DP_GL_RENDERBUFFER, g->depth_rb);

  dp_gl_enum st = g->gl.glCheckFramebufferStatus(DP_GL_FRAMEBUFFER);
  if (st != DP_GL_FRAMEBUFFER_COMPLETE) {
    free_targets(g);
    set_gl_err(err, err_size, "GLES2 offscreen framebuffer incomplete");
    return 0;
  }

  g->fb_w = w;
  g->fb_h = h;
  return 1;
}

static dp_gl_enum gl_depth_fn(dp_gpu_depth_func func) {
  switch (func) {
    case DP_GPU_DEPTH_GEQUAL: return DP_GL_GEQUAL;
    case DP_GPU_DEPTH_GREATER: return DP_GL_GREATER;
    case DP_GPU_DEPTH_LEQUAL: return DP_GL_LEQUAL;
    case DP_GPU_DEPTH_LESS: return DP_GL_LESS;
    case DP_GPU_DEPTH_ALWAYS:
    case DP_GPU_DEPTH_OFF:
    default: return DP_GL_ALWAYS;
  }
}

static const dp_gpu_texture_desc *find_tex_desc(const dp_gpu_frame *frame, uint32_t id) {
  if (!frame || !frame->textures) return NULL;
  for (uint32_t i = 0u; i < frame->texture_count; i++) {
    if (frame->textures[i].id == id && frame->textures[i].width > 0 &&
        frame->textures[i].height > 0 && frame->textures[i].rgba) {
      return &frame->textures[i];
    }
  }
  return NULL;
}

static void apply_gl_blend(const dp_gles2_procs *gl, dp_gpu_blend_mode mode) {
  if (mode == DP_GPU_BLEND_OPAQUE) {
    gl->glDisable(DP_GL_BLEND);
    return;
  }
  gl->glEnable(DP_GL_BLEND);
  if (mode == DP_GPU_BLEND_ADDITIVE) {
    gl->glBlendEquationSeparate(DP_GL_FUNC_ADD, DP_GL_FUNC_ADD);
    gl->glBlendFuncSeparate(DP_GL_SRC_ALPHA, DP_GL_ONE, DP_GL_ZERO, DP_GL_ONE);
  } else if (mode == DP_GPU_BLEND_SUBTRACTIVE) {
    gl->glBlendEquationSeparate(DP_GL_FUNC_REVERSE_SUBTRACT, DP_GL_FUNC_ADD);
    gl->glBlendFuncSeparate(DP_GL_SRC_ALPHA, DP_GL_ONE, DP_GL_ZERO, DP_GL_ONE);
  } else {
    gl->glBlendEquationSeparate(DP_GL_FUNC_ADD, DP_GL_FUNC_ADD);
    gl->glBlendFuncSeparate(DP_GL_SRC_ALPHA, DP_GL_ONE_MINUS_SRC_ALPHA,
                            DP_GL_ONE, DP_GL_ONE_MINUS_SRC_ALPHA);
  }
}

static int gles2_render(
  dp_gpu_backend *self,
  const dp_gpu_frame *frame,
  uint32_t *out_rgba,
  int out_width,
  int out_height,
  char *err,
  size_t err_size
) {
  if (!self || !self->impl || !frame || !out_rgba || out_width <= 0 || out_height <= 0) {
    set_gl_err(err, err_size, "invalid arguments to GLES2 3D backend");
    return 0;
  }
  gles2_impl *g = (gles2_impl *)self->impl;
  int w = frame->width > 0 ? frame->width : out_width;
  int h = frame->height > 0 ? frame->height : out_height;
  if (w != out_width || h != out_height) {
    set_gl_err(err, err_size, "GLES2 3D frame size mismatch");
    return 0;
  }
  if (!ensure_targets(g, w, h, err, err_size)) return 0;

  dp_gl_uint *frame_tex_ids = NULL;
  uint32_t frame_tex_count = frame->texture_count;
  if (frame_tex_count > 0u && frame->textures) {
    frame_tex_ids = (dp_gl_uint *)calloc(frame_tex_count, sizeof(dp_gl_uint));
    if (!frame_tex_ids) {
      set_gl_err(err, err_size, "out of memory creating GLES2 texture table");
      return 0;
    }
    g->gl.glGenTextures((dp_gl_sizei)frame_tex_count, frame_tex_ids);
    g->gl.glPixelStorei(DP_GL_UNPACK_ALIGNMENT, 4);
    for (uint32_t i = 0u; i < frame_tex_count; i++) {
      const dp_gpu_texture_desc *td = &frame->textures[i];
      if (!td->rgba || td->width <= 0 || td->height <= 0) continue;
      g->gl.glBindTexture(DP_GL_TEXTURE_2D, frame_tex_ids[i]);
      g->gl.glTexImage2D(DP_GL_TEXTURE_2D, 0, (dp_gl_int)DP_GL_RGBA,
                         td->width, td->height, 0, DP_GL_RGBA, DP_GL_UNSIGNED_BYTE, td->rgba);
    }
  }

  g->gl.glBindFramebuffer(DP_GL_FRAMEBUFFER, g->fbo);
  g->gl.glViewport(0, 0, w, h);
  g->gl.glDisable(DP_GL_SCISSOR_TEST);
  g->gl.glDepthMask(1);

  dp_gl_enum clear_mask = 0u;
  if (frame->clear_flags & DP_GPU_CLEAR_COLOR) {
    float r = (float)(frame->clear_rgba & 0xFFu) / 255.0f;
    float gg = (float)((frame->clear_rgba >> 8) & 0xFFu) / 255.0f;
    float b = (float)((frame->clear_rgba >> 16) & 0xFFu) / 255.0f;
    float a = (float)((frame->clear_rgba >> 24) & 0xFFu) / 255.0f;
    g->gl.glClearColor(r, gg, b, a);
    clear_mask |= DP_GL_COLOR_BUFFER_BIT;
  }
  if (frame->clear_flags & DP_GPU_CLEAR_DEPTH) {
    g->gl.glClearDepthf(frame->clear_depth);
    clear_mask |= DP_GL_DEPTH_BUFFER_BIT;
  }
  if (clear_mask) g->gl.glClear(clear_mask);

  g->gl.glUseProgram(g->program);
  g->gl.glUniform4f(g->loc_viewport, 2.0f / (float)w, 2.0f / (float)h, 0.0f, 0.0f);
  g->gl.glUniform1i(g->loc_tex, 0);
  g->gl.glBindBuffer(DP_GL_ARRAY_BUFFER, g->vbo);

  dp_gl_sizei stride = (dp_gl_sizei)sizeof(dp_gpu_vertex);
  if (g->loc_pos >= 0) {
    g->gl.glEnableVertexAttribArray((dp_gl_uint)g->loc_pos);
    g->gl.glVertexAttribPointer((dp_gl_uint)g->loc_pos, 4, DP_GL_FLOAT, 0, stride,
                                (const void *)offsetof(dp_gpu_vertex, x));
  }
  if (g->loc_color >= 0) {
    g->gl.glEnableVertexAttribArray((dp_gl_uint)g->loc_color);
    g->gl.glVertexAttribPointer((dp_gl_uint)g->loc_color, 4, DP_GL_FLOAT, 0, stride,
                                (const void *)offsetof(dp_gpu_vertex, r));
  }
  if (g->loc_uv_fog >= 0) {
    g->gl.glEnableVertexAttribArray((dp_gl_uint)g->loc_uv_fog);
    g->gl.glVertexAttribPointer((dp_gl_uint)g->loc_uv_fog, 4, DP_GL_FLOAT, 0, stride,
                                (const void *)offsetof(dp_gpu_vertex, u));
  }

  for (uint32_t di = 0u; di < frame->draw_count; di++) {
    const dp_gpu_draw_call *draw = &frame->draws[di];
    dp_gpu_topology topo = DP_GPU_TOPOLOGY_TRIANGLES;
    uint32_t needed = dp_gpu_expand_draw(draw, frame->vertices, frame->vertex_count, NULL, 0u, &topo);
    if (needed == 0u) continue;
    if (needed > g->scratch_cap) {
      dp_gpu_vertex *nv = (dp_gpu_vertex *)realloc(g->scratch_verts, (size_t)needed * sizeof(dp_gpu_vertex));
      if (!nv) {
        if (frame_tex_ids) {
          g->gl.glDeleteTextures((dp_gl_sizei)frame_tex_count, frame_tex_ids);
          free(frame_tex_ids);
        }
        set_gl_err(err, err_size, "out of memory expanding GLES2 vertices");
        return 0;
      }
      g->scratch_verts = nv;
      g->scratch_cap = needed;
    }
    uint32_t vcount = dp_gpu_expand_draw(draw, frame->vertices, frame->vertex_count,
                                         g->scratch_verts, g->scratch_cap, &topo);
    const dp_gpu_state *st = &draw->state;

    if (st->scissor_enable) {
      int sx = st->scissor_x;
      int sy = h - (st->scissor_y + st->scissor_h);
      int sw = st->scissor_w;
      int sh = st->scissor_h;
      if (sw < 0) sw = 0;
      if (sh < 0) sh = 0;
      g->gl.glEnable(DP_GL_SCISSOR_TEST);
      g->gl.glScissor(sx, sy, sw, sh);
    } else {
      g->gl.glDisable(DP_GL_SCISSOR_TEST);
    }

    if (st->depth_func == DP_GPU_DEPTH_OFF) {
      g->gl.glDisable(DP_GL_DEPTH_TEST);
      g->gl.glDepthMask(0);
    } else {
      g->gl.glEnable(DP_GL_DEPTH_TEST);
      g->gl.glDepthFunc(gl_depth_fn(st->depth_func));
      g->gl.glDepthMask(st->depth_write ? 1 : 0);
    }

    apply_gl_blend(&g->gl, st->blend_mode);

    dp_gl_uint bound_tex = g->white_tex;
    if (st->textured && frame_tex_ids && find_tex_desc(frame, st->texture_id)) {
      for (uint32_t ti = 0u; ti < frame_tex_count; ti++) {
        if (frame->textures[ti].id == st->texture_id && frame_tex_ids[ti]) {
          bound_tex = frame_tex_ids[ti];
          break;
        }
      }
    }
    g->gl.glActiveTexture(DP_GL_TEXTURE0);
    g->gl.glBindTexture(DP_GL_TEXTURE_2D, bound_tex);
    dp_gl_int filter = st->filter == DP_GPU_FILTER_LINEAR ? (dp_gl_int)DP_GL_LINEAR : (dp_gl_int)DP_GL_NEAREST;
    dp_gl_int wrap_u = st->wrap_u == DP_GPU_WRAP_CLAMP ? (dp_gl_int)DP_GL_CLAMP_TO_EDGE : (dp_gl_int)DP_GL_REPEAT;
    dp_gl_int wrap_v = st->wrap_v == DP_GPU_WRAP_CLAMP ? (dp_gl_int)DP_GL_CLAMP_TO_EDGE : (dp_gl_int)DP_GL_REPEAT;
    g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_MIN_FILTER, filter);
    g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_MAG_FILTER, filter);
    g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_WRAP_S, wrap_u);
    g->gl.glTexParameteri(DP_GL_TEXTURE_2D, DP_GL_TEXTURE_WRAP_T, wrap_v);

    g->gl.glUniform4f(
      g->loc_params0,
      st->textured ? 1.0f : 0.0f,
      st->tex_func == DP_GPU_TEX_DECAL ? 1.0f : 0.0f,
      st->fog_enable ? 1.0f : 0.0f,
      (float)st->alpha_func
    );
    g->gl.glUniform4f(g->loc_params1, st->alpha_ref, 0.0f, 0.0f, 0.0f);
    g->gl.glUniform4f(
      g->loc_fog_color,
      (float)(st->fog_rgba & 0xFFu) / 255.0f,
      (float)((st->fog_rgba >> 8) & 0xFFu) / 255.0f,
      (float)((st->fog_rgba >> 16) & 0xFFu) / 255.0f,
      (float)((st->fog_rgba >> 24) & 0xFFu) / 255.0f
    );

    g->gl.glBufferData(DP_GL_ARRAY_BUFFER, (ptrdiff_t)((size_t)vcount * sizeof(dp_gpu_vertex)),
                       g->scratch_verts, DP_GL_DYNAMIC_DRAW);
    g->gl.glDrawArrays(topo == DP_GPU_TOPOLOGY_LINES ? DP_GL_LINES : DP_GL_TRIANGLES, 0,
                       (dp_gl_sizei)vcount);
  }

  g->gl.glDisable(DP_GL_SCISSOR_TEST);
  g->gl.glPixelStorei(DP_GL_UNPACK_ALIGNMENT, 4);
  g->gl.glReadPixels(0, 0, w, h, DP_GL_RGBA, DP_GL_UNSIGNED_BYTE, out_rgba);
  for (int y = 0; y < h / 2; y++) {
    uint32_t *top = out_rgba + (size_t)y * (size_t)w;
    uint32_t *bot = out_rgba + (size_t)(h - 1 - y) * (size_t)w;
    size_t row_bytes = (size_t)w * sizeof(uint32_t);
    memcpy(g->readback_row, top, row_bytes);
    memcpy(top, bot, row_bytes);
    memcpy(bot, g->readback_row, row_bytes);
  }

  if (g->loc_pos >= 0) g->gl.glDisableVertexAttribArray((dp_gl_uint)g->loc_pos);
  if (g->loc_color >= 0) g->gl.glDisableVertexAttribArray((dp_gl_uint)g->loc_color);
  if (g->loc_uv_fog >= 0) g->gl.glDisableVertexAttribArray((dp_gl_uint)g->loc_uv_fog);
  g->gl.glBindFramebuffer(DP_GL_FRAMEBUFFER, 0u);

  if (frame_tex_ids) {
    g->gl.glDeleteTextures((dp_gl_sizei)frame_tex_count, frame_tex_ids);
    free(frame_tex_ids);
  }
  return 1;
}

static void gles2_destroy(dp_gpu_backend *self) {
  if (!self) return;
  gles2_impl *g = (gles2_impl *)self->impl;
  if (g) {
    free_targets(g);
    if (g->vbo) g->gl.glDeleteBuffers(1, &g->vbo);
    if (g->white_tex) g->gl.glDeleteTextures(1, &g->white_tex);
    if (g->program) g->gl.glDeleteProgram(g->program);
    if (g->vs) g->gl.glDeleteShader(g->vs);
    if (g->fs) g->gl.glDeleteShader(g->fs);
    free(g->scratch_verts);
    free(g);
  }
  free(self);
}

dp_gpu_backend *dp_gpu_gles2_create(const dp_gles2_procs *procs, char *err, size_t err_size) {
  if (!procs_complete(procs)) {
    set_gl_err(err, err_size, "OpenGL ES 2 proc table is incomplete or no GL context is active");
    return NULL;
  }

  dp_gpu_backend *b = (dp_gpu_backend *)calloc(1u, sizeof *b);
  gles2_impl *g = (gles2_impl *)calloc(1u, sizeof *g);
  if (!b || !g) {
    free(b);
    free(g);
    set_gl_err(err, err_size, "out of memory initializing GLES2 backend");
    return NULL;
  }
  g->gl = *procs;

  g->vs = compile_shader(&g->gl, DP_GL_VERTEX_SHADER, gles2_vs_src, err, err_size);
  if (!g->vs) goto fail;
  g->fs = compile_shader(&g->gl, DP_GL_FRAGMENT_SHADER, gles2_fs_src, err, err_size);
  if (!g->fs) goto fail;

  g->program = g->gl.glCreateProgram();
  if (!g->program) {
    set_gl_err(err, err_size, "glCreateProgram failed");
    goto fail;
  }
  g->gl.glAttachShader(g->program, g->vs);
  g->gl.glAttachShader(g->program, g->fs);
  g->gl.glLinkProgram(g->program);

  dp_gl_int linked = 0;
  g->gl.glGetProgramiv(g->program, DP_GL_LINK_STATUS, &linked);
  if (!linked) {
    char log[256];
    dp_gl_sizei len = 0;
    memset(log, 0, sizeof log);
    g->gl.glGetProgramInfoLog(g->program, (dp_gl_sizei)(sizeof log - 1u), &len, log);
    if (err && err_size) {
      snprintf(err, err_size, "GLES2 program link failed: %s", log[0] ? log : "unknown error");
    }
    goto fail;
  }

  g->loc_pos = g->gl.glGetAttribLocation(g->program, "a_pos");
  g->loc_color = g->gl.glGetAttribLocation(g->program, "a_color");
  g->loc_uv_fog = g->gl.glGetAttribLocation(g->program, "a_uv_fog");
  g->loc_viewport = g->gl.glGetUniformLocation(g->program, "u_viewport");
  g->loc_tex = g->gl.glGetUniformLocation(g->program, "u_tex");
  g->loc_params0 = g->gl.glGetUniformLocation(g->program, "u_params0");
  g->loc_params1 = g->gl.glGetUniformLocation(g->program, "u_params1");
  g->loc_fog_color = g->gl.glGetUniformLocation(g->program, "u_fog_color");

  g->gl.glGenBuffers(1, &g->vbo);
  g->gl.glGenTextures(1, &g->white_tex);
  g->gl.glBindTexture(DP_GL_TEXTURE_2D, g->white_tex);
  uint32_t white = 0xFFFFFFFFu;
  g->gl.glTexImage2D(DP_GL_TEXTURE_2D, 0, (dp_gl_int)DP_GL_RGBA, 1, 1, 0,
                     DP_GL_RGBA, DP_GL_UNSIGNED_BYTE, &white);

  b->name = "gles2";
  b->kind = DP_GPU_MODE_GLES2;
  b->impl = g;
  b->render = gles2_render;
  b->destroy = gles2_destroy;
  return b;

fail:
  b->impl = g;
  gles2_destroy(b);
  return NULL;
}
