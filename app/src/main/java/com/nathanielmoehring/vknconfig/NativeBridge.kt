package com.nathanielmoehring.vknconfig

import android.content.res.AssetManager
import android.view.Surface

object NativeBridge { // Using an object for a singleton-like utility
    init {
        // Must match the library name in app/src/main/cpp/CMakeLists.txt
        System.loadLibrary("voxigen")
    }

    /** Builds the engine for this surface. scene: 0 = voxels, 1 = test triangle. */
    external fun nativeStart(assets: AssetManager, surface: Surface, scene: Int)

    /** Draws one frame. */
    external fun nativeRender()

    /** Tears the engine down. Call before the surface goes away. */
    external fun nativeStop()

    /** Text to show on screen: the GPU and frame rate, or what went wrong. */
    external fun nativeStatus(): String
}
