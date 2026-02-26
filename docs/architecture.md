# PrismGL 2.0 — Architecture

## Render Pipeline

```
Minecraft Java Edition (lwjgl/OpenGL calls)
              │
              ▼
    ┌─────────────────────┐
    │   PrismGL C API     │  prismgl.h
    │  prismgl_init()     │
    │  prismgl_begin/end_frame()
    │  prismgl_draw_instances()
    └────────┬────────────┘
             │
    ┌────────▼────────────┐
    │   GL Wrapper        │  gl_wrapper.cpp
    │  EGL context        │
    │  GLES3 extension    │
    │  probing (ANGLE)    │
    └────────┬────────────┘
             │
     ┌───────┴──────────┐
     │                  │
┌────▼─────┐    ┌───────▼──────┐
│ Instancing│    │ Shader Cache │
│ instancing│    │ shader_cache │
│ .cpp      │    │ .cpp         │
│ VAO+VBO   │    │ FNV1a key    │
│ divisor=1 │    │ disk binary  │
└────┬──────┘    └───────┬──────┘
     │                  │
     └────────┬──────────┘
              │
    ┌─────────▼────────────┐
    │   Off-screen FBO     │  upscaler.cpp
    │  Render @ low res    │
    │  (e.g. 720p → 1080p) │
    └─────────┬────────────┘
              │
    ┌─────────▼────────────┐
    │  Upscale Pass        │
    │  Bilinear or         │
    │  FSR1 EASU + RCAS    │
    └─────────┬────────────┘
              │
    ┌─────────▼────────────┐
    │  Display (EGL swap)  │
    └──────────────────────┘
```

## Adaptive FPS

Every frame, elapsed time is measured and an EMA is computed:

```
fps_ema = fps_ema * (1 - α) + fps_measured * α   (α = 0.1)
```

If `fps_ema < target * 0.85` → lower upscale factor by 0.05  
If `fps_ema ≥ target * 0.97` → raise upscale factor by 0.02

This creates a fast-drop / slow-recover hysteresis that prevents oscillation.

## Shader Cache

Shaders are keyed by **FNV-1a 64-bit hash** of `(vert_src || frag_src)`.

1. First lookup in in-memory table (`ShaderCacheEntry[256]`)
2. If miss, try `$cache_dir/<hex_key>.bin` (GL program binary)
3. If binary is stale (link fails), recompile and write new binary
4. Hot path: **zero allocations**, single integer comparison

## Instancing

`InstanceBatch` holds up to 4096 `PrismGLInstanceData` structs (model matrix 4×4, tint RGBA, texture index). A secondary VBO with `glVertexAttribDivisor(loc, 1)` feeds per-instance data. Batches are flushed with `glDrawElementsInstanced`, reducing draw calls from N → 1 per mesh type.

## Vulkan via ANGLE/Zink

On devices with ANGLE installed, `gl_wrapper.cpp` probes for `EGL_ANGLE_platform_angle_vulkan`. If detected, the EGL surface is created against the Vulkan backend, which routes GLES3 calls through ANGLE's translation layer for lower CPU overhead and better pipeline caching.
