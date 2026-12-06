#include <jni.h>
#include "core.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_MainActivity_cpuTest(JNIEnv*,jobject){return selftest();}
#include "vulkan_probe.hpp"
extern "C" JNIEXPORT jstring JNICALL Java_org_twinswitch_MainActivity_gpuProbe(JNIEnv* env,jobject){auto result=probeVulkan();return env->NewStringUTF(result.c_str());}
#include "texture_layout.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_MainActivity_textureTest(JNIEnv*,jobject){return kodama::texture::diagnostic()?JNI_TRUE:JNI_FALSE;}
#include "shader_ir.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_MainActivity_shaderTest(JNIEnv*,jobject){return kodama::shader::diagnostic()?JNI_TRUE:JNI_FALSE;}
#include "boot_diagnostic.hpp"
extern "C" JNIEXPORT jstring JNICALL Java_org_twinswitch_MainActivity_bootDiagnostic(JNIEnv* env,jobject){auto result=kodama::bootDiagnostic();return env->NewStringUTF(result.c_str());}
