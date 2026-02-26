-keep class dev.prismgl.plugin.** { *; }
-keepclassmembers class dev.prismgl.plugin.PrismGLNative {
    native <methods>;
}
-dontwarn dev.prismgl.plugin.**
