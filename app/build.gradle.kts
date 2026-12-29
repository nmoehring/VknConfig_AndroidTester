plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.compose.compiler)
}

android {
    namespace = "com.nathanielmoehring.vknconfig"
    compileSdk = 36

    defaultConfig {
        // Permanent once uploaded to Google Play.
        applicationId = "com.chaoscake.graphilator"
        minSdk = 29
        targetSdk = 36 // Google Play requires at least this for new apps
        // Play needs a higher number on every upload, so GitHub passes its build number.
        versionCode = System.getenv("VERSION_CODE")?.toIntOrNull() ?: 1
        versionName = "0.1.$versionCode"

        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }

    // The key is never in the repository. GitHub supplies it from the repository's secrets;
    // without it the release bundle is still built, but unsigned.
    val uploadKey = System.getenv("UPLOAD_KEY_FILE")
    if (uploadKey != null) {
        signingConfigs.create("upload") {
            storeFile = file(uploadKey)
            storePassword = System.getenv("UPLOAD_KEY_PASSWORD")
            keyAlias = "upload"
            keyPassword = System.getenv("UPLOAD_KEY_PASSWORD")
        }
    }

    buildTypes {
        release {
            signingConfig = signingConfigs.findByName("upload")
            isMinifyEnabled = false // Set to true for production releases if desired
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
        }
        debug {
            applicationIdSuffix = ".debug"
            isMinifyEnabled = false // Typically false for debug builds
            isDebuggable = true
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }
    kotlinOptions {
        jvmTarget = "11"
    }
    buildFeatures {
        viewBinding = true // Or false, depending on your preference for UI interaction
        compose = true
    }
}

// The Graphilator itself: the page in web/, without what it is made from.
val copyPage by tasks.registering(Sync::class) {
    from("../web") { include("index.html", "*.js", "fonts/**", "cmu/**") }
    into(layout.buildDirectory.dir("generated/page/web"))
}
android.sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("generated/page"))
tasks.named("preBuild") { dependsOn(copyPage) }

dependencies {

    implementation(libs.androidx.core.ktx)
    implementation(libs.androidx.webkit)
    implementation(libs.androidx.appcompat)
    implementation(libs.material)
    implementation(libs.androidx.constraintlayout)
    implementation(libs.androidx.material3.android)
    testImplementation(libs.junit)
    androidTestImplementation(libs.androidx.junit)
    androidTestImplementation(libs.androidx.espresso.core)

    // Jetpack Compose dependencies
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.ui)
    implementation(libs.androidx.ui.graphics)
    implementation(libs.androidx.ui.tooling.preview)
    implementation(libs.androidx.material3)
    implementation(libs.androidx.activity.compose) // For ComponentActivity.setContent

}
