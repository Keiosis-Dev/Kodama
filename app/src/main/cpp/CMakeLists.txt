cmake_minimum_required(VERSION 3.22.1)
project(twinswitch)
add_library(twinswitch SHARED native.cpp mic_jni.cpp audio_out_jni.cpp network_jni.cpp file_boot_jni.cpp)
target_link_libraries(twinswitch PRIVATE vulkan)

target_compile_options(twinswitch PRIVATE -frounding-math -fno-fast-math)
