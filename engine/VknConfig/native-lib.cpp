
/*
#include <jni.h>
#include <string>

extern "C" JNIEXPORT jstring JNICALL
Java_com_nathanielmoehring_vknconfig_MainActivity_stringFromJNI(
        JNIEnv* env,
        jobject ) { // this
    std::string hello = "Hello from C++";
    return env->NewStringUTF(hello.c_str());
}
*/

// In app/src/main/cpp/native-lib.cpp
#include <jni.h>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <android/native_window_jni.h> // For ANativeWindow
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>

// Adjust path if VknApp.hpp is not directly in VknConfig/include
#include "include/VknApp.hpp"

#if GTEST_ENABLED
// For GTest
#include "gtest/gtest.h"
#endif

#define LOG_TAG "VknConfigTestJNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// The engine lives exactly as long as the Android surface does. Rotating the phone or
// leaving the app destroys the surface, so everything is rebuilt when a new one arrives.
static std::mutex g_mutex; // The UI thread starts and stops; the render thread draws
static std::unique_ptr<vkn::VknApp> g_app;
static ANativeWindow *g_nativeWindow = nullptr;
static jobject g_assetManagerRef = nullptr; // Keeps the Java object alive while we use it
static std::string g_status = "Starting";
static bool g_failed = false; // After an error the engine can't be restarted in this process
static uint64_t g_frames = 0;
static std::chrono::steady_clock::time_point g_startTime;
AAssetManager *g_assetManager = nullptr; // Not static: VknData.cpp reads shaders through it

static void fail(const char *where, const char *what)
{
    LOGE("%s: %s", where, what);
    g_status = std::string("Error while ") + where + ":\n" + what +
               "\n\nForce stop the app before trying again.";
    g_failed = true;
}

#if GTEST_ENABLED
// Helper to redirect GTest output to Logcat
class LogcatPrinter : public ::testing::EmptyTestEventListener
{
    void OnTestProgramStart(const ::testing::UnitTest & /*unit_test*/) override
    {
        LOGI("GTest: Test program starting.");
    }
    void OnTestProgramEnd(const ::testing::UnitTest &unit_test) override
    {
        LOGI("GTest: Test program ending. %d tests from %d test suites ran.",
             unit_test.total_test_count(), unit_test.total_test_suite_count());
        LOGI("GTest: PASSED: %d", unit_test.successful_test_count());
        LOGI("GTest: FAILED: %d", unit_test.failed_test_count());
        LOGI("GTest: DISABLED: %d", unit_test.disabled_test_count());
    }
    void OnTestStart(const ::testing::TestInfo &test_info) override
    {
        LOGI("GTest: [ RUN      ] %s.%s", test_info.test_suite_name(), test_info.name());
    }
    void OnTestEnd(const ::testing::TestInfo &test_info) override
    {
        if (test_info.result()->Passed())
        {
            LOGI("GTest: [       OK ] %s.%s (%lld ms)", test_info.test_suite_name(), test_info.name(), test_info.result()->elapsed_time());
        }
        else
        {
            LOGE("GTest: [  FAILED  ] %s.%s (%lld ms)", test_info.test_suite_name(), test_info.name(), test_info.result()->elapsed_time());
            const ::testing::TestPartResultArray &results = test_info.result()->test_part_results();
            for (int i = 0; i < results.size(); ++i)
            {
                const ::testing::TestPartResult &result = results.GetTestPartResult(i);
                if (result.failed())
                {
                    LOGE("GTest: %s:%d: Failure: %s", result.file_name(), result.line_number(), result.summary());
                }
            }
        }
    }
    // You can override other OnTestSuiteStart, OnTestSuiteEnd, etc. if needed.
};
#endif // VKNCONFIG_WITH_GTEST

/// scene: 0 draws the voxels, 1 draws the test triangle.
extern "C" JNIEXPORT void JNICALL
Java_com_nathanielmoehring_vknconfig_NativeBridge_nativeStart(
    JNIEnv *env, jobject /* this */, jobject assets, jobject surface, jint scene)
{
    std::lock_guard<std::mutex> lock{g_mutex};
    if (g_app || g_failed)
        return;

    if (!g_assetManagerRef)
    {
        g_assetManagerRef = env->NewGlobalRef(assets);
        g_assetManager = AAssetManager_fromJava(env, g_assetManagerRef);
    }
    g_nativeWindow = ANativeWindow_fromSurface(env, surface);
    if (!g_nativeWindow)
        return;

    try
    {
        vkn::Android_WindowJNI::setInitialWindow(g_nativeWindow);
        g_app = std::make_unique<vkn::VknApp>();
        g_app->configureWithPreset(scene == 1 ? vkn::noInputConfig : vkn::voxelConfig);

        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(
            *g_app->getConfig().getDevice(0)->getPhysicalDevice()->getVkPhysicalDevice(), &properties);
        g_status = std::string(scene == 1 ? "Triangle" : "Voxels") + " on " + properties.deviceName;
        g_frames = 0;
        g_startTime = std::chrono::steady_clock::now();
        LOGI("%s", g_status.c_str());
    }
    catch (const std::exception &e)
    {
        fail("starting Vulkan", e.what());
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_nathanielmoehring_vknconfig_NativeBridge_nativeRender(JNIEnv * /* env */, jobject /* this */)
{
    std::lock_guard<std::mutex> lock{g_mutex};
    if (!g_app || g_failed)
        return;
    try
    {
        if (g_app->cycleEngine())
            ++g_frames;
    }
    catch (const std::exception &e)
    {
        fail("drawing", e.what());
    }
}

/// Must finish before surfaceDestroyed returns, because the surface is invalid afterwards.
extern "C" JNIEXPORT void JNICALL
Java_com_nathanielmoehring_vknconfig_NativeBridge_nativeStop(JNIEnv * /* env */, jobject /* this */)
{
    std::lock_guard<std::mutex> lock{g_mutex};
    if (g_failed)
        return; // A half-built engine isn't safe to take apart
    try
    {
        if (g_app)
            g_app->exit();
        g_app.reset();
    }
    catch (const std::exception &e)
    {
        fail("stopping", e.what());
    }
    vkn::Android_WindowJNI::setInitialWindow(nullptr);
    if (g_nativeWindow)
        ANativeWindow_release(g_nativeWindow);
    g_nativeWindow = nullptr;
}

/// One or more lines of text to show on screen, so problems are visible without a computer.
extern "C" JNIEXPORT jstring JNICALL
Java_com_nathanielmoehring_vknconfig_NativeBridge_nativeStatus(JNIEnv *env, jobject /* this */)
{
    std::lock_guard<std::mutex> lock{g_mutex};
    std::string text = g_status;
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_startTime).count();
    if (g_app && !g_failed && seconds > 0.0)
        text += "\n" + std::to_string(g_frames) + " frames, " +
                std::to_string(static_cast<int>(g_frames / seconds)) + " per second";
    return env->NewStringUTF(text.c_str());
}

#if GTEST_ENABLED
extern "C" JNIEXPORT jint JNICALL
Java_com_nathanielmoehring_vknconfig_NativeBridge_nativeRunTests(JNIEnv *env, jobject /* this */)
{
    LOGI("Attempting to run GTests...");
    // It's important that GTest is initialized only once per process.
    // If this function can be called multiple times, consider a static flag.
    static bool gtest_initialized = false;
    if (!gtest_initialized)
    {
        // You might need to fake argc and argv for InitGoogleTest on Android
        int argc = 1;
        char appname[] = "VknConfigTests"; // Fake app name
        char *argv[] = {appname, nullptr};
        ::testing::InitGoogleTest(&argc, argv);
        gtest_initialized = true;

        // Add a Logcat printer to see test results in Android Studio's Logcat
        ::testing::TestEventListeners &listeners = ::testing::UnitTest::GetInstance()->listeners();
        delete listeners.Release(listeners.default_result_printer()); // Remove default printer
        listeners.Append(new LogcatPrinter);                          // Add custom Logcat printer
    }
    else
    {
        LOGI("GTest already initialized.");
    }

    // Ensure any previous test run's state is cleared if necessary.
    // This might involve re-initializing parts of your VknConfig or specific test fixtures
    // if they leave global state. For simple unit tests, this might not be an issue.

    LOGI("Running all GTests...");
    int result = RUN_ALL_TESTS(); // This will output to Logcat via LogcatPrinter
    LOGI("GTests finished with result code: %d", result);
    return result; // 0 for success
}
#else
// Provide a stub if GTest is not available, so JNI linkage doesn't break
extern "C" JNIEXPORT jint JNICALL
Java_com_nathanielmoehring_vknconfig_NativeBridge_nativeRunTests(JNIEnv *env, jobject /* this */)
{
    LOGE("GTest is not compiled into this build. nativeRunTests is a stub.");
    return -1; // Indicate GTest was not run
}
#endif // VKNCONFIG_WITH_GTEST
