#include <jni.h>
#include "mic_bridge.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_MicDiagnostic_guestMicRoundTrip(JNIEnv* env,jclass,jshortArray data,jint count){
 if(!data||count<=0||count>jint(GuestPcm::maxRead)||count>env->GetArrayLength(data))return JNI_FALSE;
 std::array<jshort,GuestPcm::maxRead> samples{};
 env->GetShortArrayRegion(data,0,count,samples.data());
 if(env->ExceptionCheck())return JNI_FALSE;
 bool ok=false;try{ok=micRoundTrip(samples.data(),size_t(count));}catch(...){ok=false;}
 samples.fill(0);return ok?JNI_TRUE:JNI_FALSE;
}
