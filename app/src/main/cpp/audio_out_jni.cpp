#include <jni.h>
#include "audio_out_bridge.hpp"
extern "C" JNIEXPORT jboolean JNICALL Java_org_twinswitch_AudioOutputDiagnostic_guestAudioRoundTrip(JNIEnv* env,jclass,jshortArray input,jshortArray output,jint frames){
 if(!input||!output||frames<=0||frames>jint(GuestAudioOut::maxWrite)||frames*2>env->GetArrayLength(input)||frames*2>env->GetArrayLength(output))return JNI_FALSE;
 std::array<jshort,GuestAudioOut::maxWrite*2> in{},out{};
 env->GetShortArrayRegion(input,0,frames*2,in.data());if(env->ExceptionCheck())return JNI_FALSE;
 bool ok=false;try{ok=audioRoundTrip(in.data(),out.data(),size_t(frames));}catch(...){return JNI_FALSE;}
 if(!ok)return JNI_FALSE;
 env->SetShortArrayRegion(output,0,frames*2,out.data());return env->ExceptionCheck()?JNI_FALSE:JNI_TRUE;
}
