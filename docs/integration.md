# PrismGL 2.0 — Launcher Integration Guide

## Overview

PrismGL registers itself with Android launchers that can run Minecraft Java Edition. When the plugin APK is installed and opened, `LauncherRegistry` scans for known launcher packages and persists the registration in `SharedPreferences`.

## Supported Launchers

| Launcher | Package |
|---|---|
| PojavLauncher | `net.kdt.pojavlaunch` |
| PojavLauncher Debug | `net.kdt.pojavlaunch.debug` |
| MultiCraft | `com.multicraft.game` |
| PCL2/Mobile | `com.tbfly.pclauncher` |
| PVME Launcher | `dev.pvme.launcher` |

## Registration Flow

```
User installs PrismGL APK
        │
        ▼
PluginRegistrationActivity.onCreate()
        │
        ▼
LauncherRegistry.register(context)
        │ for each known launcher package
        ├── isPackageInstalled? ──NO──► skip
        │         │YES
        ▼
SharedPreferences["registered_<pkg>"] = true
SharedPreferences["prismgl_version"]  = "2.0.0"
        │
        ▼
Toast("PrismGL registered with: PojavLauncher, …")
```

## Intent Actions

You can trigger registration programmatically:

```kotlin
startActivity(Intent("dev.prismgl.plugin.REGISTER").apply {
    setPackage("dev.prismgl.plugin")
})
```

| Action | Effect |
|---|---|
| `dev.prismgl.plugin.REGISTER` | Re-register with all detected launchers |
| `dev.prismgl.plugin.UNREGISTER` | Clear all registrations |
| `dev.prismgl.plugin.STATUS` | Show current registration status toast |

## Adding a New Launcher

Edit `LauncherRegistry.kt`:

```kotlin
private val knownLaunchers = listOf(
    // … existing entries …
    "com.your.launcher" to "Your Launcher",
)
```

## Service Binding

To integrate PrismGL from your launcher:

```kotlin
val connection = object : ServiceConnection {
    override fun onServiceConnected(name: ComponentName, binder: IBinder) {
        val service = (binder as PrismGLService.LocalBinder).getService()
        service.attachRenderer(renderer)
    }
    override fun onServiceDisconnected(name: ComponentName) {}
}

bindService(
    Intent(context, PrismGLService::class.java),
    connection,
    Context.BIND_AUTO_CREATE
)
```
