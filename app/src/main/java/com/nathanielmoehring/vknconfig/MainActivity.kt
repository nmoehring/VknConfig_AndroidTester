package com.nathanielmoehring.vknconfig

import android.annotation.SuppressLint
import android.content.Intent
import android.content.pm.ApplicationInfo
import android.graphics.Color
import android.os.Bundle
import android.util.Log
import android.webkit.ConsoleMessage
import android.webkit.RenderProcessGoneDetail
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.FrameLayout
import androidx.activity.OnBackPressedCallback
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.webkit.WebViewAssetLoader

/**
 * The Graphilator. All of it is the page in web/, which is packed into the app, so nothing is
 * fetched and it works without a connection.
 */
class MainActivity : AppCompatActivity() {
    private val home = "https://appassets.androidplatform.net/web/index.html"
    private lateinit var frame: FrameLayout
    private var page: WebView? = null
    private val testing by lazy { applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE != 0 }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        supportActionBar?.hide()
        WindowCompat.setDecorFitsSystemWindows(window, false)
        frame = FrameLayout(this).apply { setBackgroundColor(Color.rgb(0xf5, 0xc3, 0xd3)) }
        setContentView(frame)
        // The whole screen, but clear of the camera
        ViewCompat.setOnApplyWindowInsetsListener(frame) { view, insets ->
            val camera = insets.getInsets(WindowInsetsCompat.Type.displayCutout())
            view.setPadding(camera.left, camera.top, camera.right, camera.bottom)
            WindowInsetsCompat.CONSUMED
        }
        open()

        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
                val web = page ?: return finish()
                web.evaluateJavascript("!!window.graphilator?.back()") { handled ->
                    if (handled != "true") moveTaskToBack(true)
                }
            }
        })
    }

    @SuppressLint("SetJavaScriptEnabled") // It is our own page
    private fun open() {
        val files = WebViewAssetLoader.Builder()
            .addPathHandler("/", WebViewAssetLoader.AssetsPathHandler(this))
            .build()
        val web = WebView(this)
        page = web
        web.setBackgroundColor(Color.TRANSPARENT)
        web.overScrollMode = WebView.OVER_SCROLL_NEVER
        web.settings.apply {
            javaScriptEnabled = true
            domStorageEnabled = true // Saved models and settings
            allowFileAccess = false
            allowContentAccess = false
            textZoom = 100 // The keys and the screen are drawn to fit
        }
        web.webViewClient = object : WebViewClient() {
            override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? =
                files.shouldInterceptRequest(request.url)

            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest) = true // Goes nowhere else

            // Android may take the page away to save memory. It remembers where it was.
            override fun onRenderProcessGone(view: WebView, detail: RenderProcessGoneDetail): Boolean {
                Log.w(TAG, "The page was taken away, crashed: ${detail.didCrash()}")
                frame.removeView(view)
                view.destroy()
                page = null
                open()
                return true
            }

            override fun onPageFinished(view: WebView, url: String) {
                if (testing) test(view)
            }
        }
        web.webChromeClient = object : WebChromeClient() {
            override fun onConsoleMessage(message: ConsoleMessage): Boolean {
                if (message.messageLevel() == ConsoleMessage.MessageLevel.ERROR) Log.e(TAG, "${message.message()} (${message.lineNumber()})")
                return true
            }
        }
        frame.addView(web, FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT))
        web.loadUrl(home)
    }

    // Only in test builds: presses the keys given as "keys", and logs what the screen says.
    private fun test(web: WebView) {
        val keys = intent.getStringExtra("keys")?.split(' ').orEmpty().filter { it.matches(Regex("[a-z0-9]+")) }
        keys.forEachIndexed { i, key ->
            web.postDelayed({ web.evaluateJavascript("document.querySelector('#keys [data-k=\"$key\"]').click()", null) }, 6000L + i * 900)
        }
        web.postDelayed(object : Runnable {
            override fun run() {
                if (page !== web) return
                web.evaluateJavascript("document.body.className + ' | ' + document.getElementById('mode').textContent + ' | ' + document.getElementById('say').textContent") { Log.i(TAG, "says $it") }
                web.evaluateJavascript(LOOK) { Log.i(TAG, "body $it") }
                web.postDelayed(this, 2000)
            }
        }, 2000)
    }

    // Only in test builds: runs what is given as "run" on the page, and logs the answer.
    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        val run = intent.getStringExtra("run")
        if (testing && run != null) page?.evaluateJavascript(run) { Log.i(TAG, "ran $it") }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (!hasFocus) return
        WindowInsetsControllerCompat(window, frame).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }
    }

    override fun onPause() {
        page?.onPause()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        page?.onResume()
    }

    override fun onDestroy() {
        page?.let { frame.removeView(it); it.destroy() }
        page = null
        super.onDestroy()
    }

    private companion object {
        const val TAG = "Graphilator"
        const val LOOK = "(() => { const c = document.getElementById('shell'), g = c?.getContext('webgl2'), s = c && getComputedStyle(c), r = c?.getBoundingClientRect(); return JSON.stringify([!!c, c?.width, c?.height, g?.isContextLost(), g?.getError(), s?.display, s?.visibility, s?.opacity, r && [r.x, r.y, r.width, r.height], document.body.className, document.documentElement.className, matchMedia('(prefers-reduced-motion:reduce)').matches, devicePixelRatio, innerWidth, innerHeight]) })()"
    }
}
