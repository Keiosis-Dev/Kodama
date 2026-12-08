#include <jni.h>
#include "core.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_MainActivity_cpuTest(JNIEnv*,jobject){return selftest();}
#include "vulkan_probe.hpp"
extern "C" JNIEXPORT jstring JNICALL Java_org_twinswitch_MainActivity_gpuProbe(JNIEnv* env,jobject,jstring path){
 try{std::string cachePath;if(path){const char* chars=env->GetStringUTFChars(path,nullptr);if(!chars)return nullptr;
 struct Guard{JNIEnv* e;jstring s;const char* p;~Guard(){e->ReleaseStringUTFChars(s,p);}} guard{env,path,chars};cachePath=chars;}
 auto result=probeVulkan(cachePath);return env->NewStringUTF(result.c_str());}
 catch(const std::exception&){return env->NewStringUTF("GPU diagnostic failed to process data");}
}
#include "texture_layout.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_MainActivity_textureTest(JNIEnv*,jobject){return kodama::texture::diagnostic()?JNI_TRUE:JNI_FALSE;}
#include "shader_ir.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_MainActivity_shaderTest(JNIEnv*,jobject){return kodama::shader::diagnostic()?JNI_TRUE:JNI_FALSE;}
#include "boot_diagnostic.hpp"
extern "C" JNIEXPORT jstring JNICALL Java_org_twinswitch_MainActivity_bootDiagnostic(JNIEnv* env,jobject){auto result=kodama::bootDiagnostic();return env->NewStringUTF(result.c_str());}
