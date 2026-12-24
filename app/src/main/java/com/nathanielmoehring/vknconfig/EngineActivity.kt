package com.nathanielmoehring.vknconfig

import android.os.Bundle
import android.view.SurfaceHolder
import android.view.SurfaceView
import androidx.activity.compose.setContent
import androidx.appcompat.app.AppCompatActivity
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Button
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import kotlinx.coroutines.delay

/** The engine by itself, drawing with Vulkan: a cake, and a triangle. Hold the app's icon to get here. */
class EngineActivity : AppCompatActivity(), SurfaceHolder.Callback {
    private val voxels = 0
    private val triangle = 1

    private var scene = voxels
    private var holder: SurfaceHolder? = null // Set only while the surface exists
    private var renderThread: Thread? = null

    @Volatile
    private var rendering = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        supportActionBar?.hide()
        setContent {
            MaterialTheme {
                Surface(modifier = Modifier.fillMaxSize()) { Screen() }
            }
        }
    }

    @Composable
    private fun Screen() {
        var status by remember { mutableStateOf("Starting") }
        LaunchedEffect(Unit) {
            while (true) {
                status = NativeBridge.nativeStatus()
                delay(500)
            }
        }

        Column(modifier = Modifier.fillMaxSize()) {
            AndroidView(
                factory = { context ->
                    SurfaceView(context).also { it.holder.addCallback(this@EngineActivity) }
                },
                modifier = Modifier.weight(1f).fillMaxWidth()
            )
            Text(
                "Powered by Voxigen",
                style = MaterialTheme.typography.titleMedium,
                modifier = Modifier.padding(start = 16.dp, top = 16.dp, end = 16.dp)
            )
            Text(status, modifier = Modifier.padding(16.dp))
            Row(
                modifier = Modifier.fillMaxWidth().navigationBarsPadding()
                    .padding(start = 16.dp, end = 16.dp, bottom = 24.dp),
                horizontalArrangement = Arrangement.spacedBy(16.dp)
            ) {
                Button(onClick = { show(voxels) }, modifier = Modifier.weight(1f)) { Text("Voxels") }
                Button(onClick = { show(triangle) }, modifier = Modifier.weight(1f)) { Text("Triangle") }
            }
        }
    }

    private fun show(newScene: Int) {
        scene = newScene
        if (holder != null) {
            stopEngine()
            startEngine()
        }
    }

    // Leaving the app destroys the surface, so these three calls cover pausing as well.
    override fun surfaceCreated(newHolder: SurfaceHolder) {
        holder = newHolder
    }

    override fun surfaceChanged(newHolder: SurfaceHolder, format: Int, width: Int, height: Int) {
        // Always follows surfaceCreated, and again whenever the size changes.
        stopEngine()
        startEngine()
    }

    override fun surfaceDestroyed(oldHolder: SurfaceHolder) {
        stopEngine()
        holder = null
    }

    private fun startEngine() {
        val surface = holder?.surface ?: return
        NativeBridge.nativeStart(assets, surface, scene)
        rendering = true
        renderThread = Thread({
            // Presenting waits for the screen, which sets the pace. The short sleep lets
            // the other threads in when there is nothing to draw.
            while (rendering) {
                NativeBridge.nativeRender()
                Thread.sleep(1)
            }
        }, "VulkanRenderThread").also { it.start() }
    }

    private fun stopEngine() {
        rendering = false
        renderThread?.join()
        renderThread = null
        NativeBridge.nativeStop()
    }
}
