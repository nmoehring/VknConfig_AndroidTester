# For more information about using CMake with Android Studio, read the
# documentation: https://d.android.com/studio/projects/add-native-code.html.
# For more examples on how to use CMake, see https://github.com/android/ndk-samples.
cmake_minimum_required(VERSION 3.22)

project("VknConfig" LANGUAGES CXX)

# Creates and names a library, sets it as either STATIC
# or SHARED, and provides the relative paths to its source code.
# You can define multiple libraries, and CMake builds them for you.
# Gradle automatically packages shared libraries with your APK.
#
# In this top level CMakeLists.txt, ${CMAKE_PROJECT_NAME} is used to define
# the target library name; in the sub-module's CMakeLists.txt, ${PROJECT_NAME}
# is preferred for the same purpose.
#
# In order to load a library into your app from Java/Kotlin, you must call
# System.loadLibrary() and pass the name of the library defined here;
# for GameActivity/NativeActivity derived applications, the same library name must be
# used in the AndroidManifest.xml file.

# The engine is a static library that ends up inside a shared one.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(ENABLE_TESTING OFF CACHE BOOL "The unit tests run on desktop" FORCE)

add_subdirectory(VknConfig_SubModule)

# This name must match System.loadLibrary() in NativeBridge.kt.
add_library(voxigen SHARED VknConfig_SubModule/VknConfig/native-lib.cpp)
# Newer phones use 16 KB memory pages, and Google Play requires support for them.
# NDK 28 and later do this by default.
target_link_options(voxigen PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,-z,common-page-size=16384")
target_link_libraries(voxigen PRIVATE VknConfig VknConfig_args Vulkan::Vulkan android log)
