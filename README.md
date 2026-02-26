# PrismGL 2.0

A custom mobile renderer for Minecraft Java Edition with FPS optimizations, targeting Android via OpenGL ES 3.0 / Vulkan (ANGLE/Zink).

## Architecture

```
PrismGL 2.0
├── ndk/                    # C/C++ NDK core library (libprismgl.so)
│   ├── include/
│   │   ├── prismgl.h       # Public C API
│   │   ├── gl_wrapper.h    # GLES3 / EGL wrapper
│   │   ├── shader_cache.h  # Persistent binary shader cache
│   │   ├── upscaler.h      # Adaptive upscaling (Bilinear / FSR1)
│   │   └── instancing.h    # GPU instanced rendering
│   ├── src/
│   │   ├── prismgl.cpp     # Core renderer orchestration
│   │   ├── gl_wrapper.cpp  # EGL + GLES3 context management
│   │   ├── shader_cache.cpp# Shader compilation + binary cache
│   │   ├── upscaler.cpp    # Off-screen FBO + upscale passes
│   │   ├── instancing.cpp  # Instance batch management
│   │   └── jni_bridge.cpp  # JNI entry points
│   ├── shaders/            # GLSL ES 3.00 shader sources
│   └── CMakeLists.txt
│
├── android-plugin/         # Android plugin application
│   └── app/src/main/
│       ├── java/dev/prismgl/plugin/
│       │   ├── PrismGLNative.kt          # JNI declarations
│       │   ├── PrismGLConfig.kt          # Config + Stats data classes
│       │   ├── PrismGLRenderer.kt        # Kotlin render-loop wrapper
│       │   ├── LauncherRegistry.kt       # Launcher detection & registration
│       │   ├── PluginRegistrationActivity.kt
│       │   └── PrismGLService.kt         # Foreground service + stats
│       └── res/
│
└── .github/workflows/
    ├── ndk-build.yml       # CMake NDK matrix build (arm64, x86_64)
    ├── android-plugin.yml  # Gradle APK build + lint
    └── release.yml         # Tag-triggered release with artifacts
```

## Key Features

| Feature | Implementation |
|---|---|
| **GL → GLES3 wrapper** | `gl_wrapper.cpp` — EGL context, extension probing, buffer/VAO helpers |
| **Shader caching** | `shader_cache.cpp` — FNV1a keying, `GL_PROGRAM_BINARY_LENGTH`, disk persistence |
| **GPU instancing** | `instancing.cpp` — per-instance VBO (`glVertexAttribDivisor`), batch flush |
| **Adaptive upscaling** | `upscaler.cpp` — off-screen FBO → bilinear or FSR1 EASU+RCAS → display |
| **Adaptive FPS** | `prismgl.cpp` — EMA fps tracking, dynamic downscale/upscale stepping |
| **Vulkan via ANGLE** | `gl_wrapper.cpp` — `EGL_ANGLE_platform_angle_vulkan` probing |
| **Android plugin** | `PrismGLService` foreground service + `LauncherRegistry` auto-detection |
| **CI/CD** | GitHub Actions: NDK matrix build, APK build/lint, tag releases |

## Quick Start

### Build NDK library

```bash
cmake -B build/arm64 \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-26 \
  -DANDROID_STL=c++_shared \
  -DCMAKE_BUILD_TYPE=Release \
  ndk/

cmake --build build/arm64 --parallel
```

### Build Android APK

```bash
cd android-plugin
./gradlew assembleDebug
```

### Initialize renderer (Kotlin)

```kotlin
val config = PrismGLConfig(
    renderWidth        = 1280,
    renderHeight       = 720,
    displayWidth       = 1920,
    displayHeight      = 1080,
    backend            = PrismGLConfig.Backend.GLES3,
    upscaleMode        = PrismGLConfig.UpscaleMode.FSR,
    upscaleFactor      = 0.75f,
    shaderCacheEnabled = true,
    instancingEnabled  = true,
    adaptiveFpsEnabled = true,
    targetFps          = 60,
    cacheDir           = cacheDir.absolutePath,
)

val renderer = PrismGLRenderer(config)
renderer.init(surface)
renderer.startRenderLoop()
```

## Launcher Support

PrismGL automatically detects and registers with supported launchers:

- PojavLauncher
- MultiCraft
- PCL2/Mobile

## Requirements

- Android 8.0+ (API 26)
- OpenGL ES 3.0
- NDK r26+, CMake 3.22+

## License

MIT
