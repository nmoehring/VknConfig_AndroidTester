package com.nathanielmoehring.vknconfig

import android.annotation.SuppressLint
import android.content.ActivityNotFoundException
import android.content.Intent
import android.content.pm.ApplicationInfo
import android.graphics.Color
import android.net.Uri
import android.os.Bundle
import android.util.Log
import android.webkit.ConsoleMessage
import android.webkit.ValueCallback
import android.webkit.RenderProcessGoneDetail
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.FrameLayout
import androidx.activity.OnBackPressedCallback
import androidx.activity.result.contract.ActivityResultContracts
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

    // Importing a model: Android asks which files, and the page gets those and no others
    private var asked: ValueCallback<Array<Uri>>? = null
    private val chooser = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        val data = result.data
        val many = data?.clipData
        val files = when {
            result.resultCode != RESULT_OK || data == null -> null
            many != null -> Array(many.itemCount) { many.getItemAt(it).uri }
            else -> data.data?.let { arrayOf(it) }
        }
        asked?.onReceiveValue(files)
        asked = null
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        supportActionBar?.hide()
        WindowCompat.setDecorFitsSystemWindows(window, false)
        frame = FrameLayout(this).apply { setBackgroundColor(Color.rgb(0xf5, 0xc3, 0xd3)) }
        setContentView(frame)
        // The whole screen, but clear of the keyboard while a recipe is written. The page is told where the
        // camera is, and keeps its words and buttons away from it.
        ViewCompat.setOnApplyWindowInsetsListener(frame) { view, insets ->
            val camera = insets.getInsets(WindowInsetsCompat.Type.displayCutout())
            val keyboard = insets.getInsets(WindowInsetsCompat.Type.ime())
            view.setPadding(0, 0, 0, keyboard.bottom)
            val k = resources.displayMetrics.density
            // Where Android listens for the way home, even while its bars are hidden
            strip = insets.getInsetsIgnoringVisibility(WindowInsetsCompat.Type.mandatorySystemGestures()).bottom / k
            clear = "[${camera.top / k},${camera.right / k},${camera.bottom / k},${camera.left / k}]"
            tellPage()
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

    /** Top, right, bottom and left, in the page's own pixels. The page may read it before or after it is ready. */
    private var clear = "[0,0,0,0]"
    private var strip = 0f
    private fun tellPage() { page?.evaluateJavascript("window.clearOf=$clear;window.gestureStrip=$strip;window.dispatchEvent(new Event('clearof'))", null) }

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
            allowContentAccess = true // For the files chosen to import. The page is our own, and goes nowhere.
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
                tellPage()
                if (testing) test(view)
            }
        }
        web.webChromeClient = object : WebChromeClient() {
            override fun onShowFileChooser(view: WebView, callback: ValueCallback<Array<Uri>>, params: FileChooserParams): Boolean {
                asked?.onReceiveValue(null) // One at a time
                asked = callback
                // Of any kind, as few phones know what a .glb is
                val ask = Intent(Intent.ACTION_GET_CONTENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*").putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true)
                try {
                    chooser.launch(ask)
                } catch (error: ActivityNotFoundException) {
                    Log.w(TAG, "Nothing here can choose files", error)
                    asked = null
                    return false
                }
                return true
            }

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
                web.postDelayed(this, 2000)
            }
        }, 2000)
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
    }
}
