#include <jni.h>
#include "network_bridge.hpp"
extern "C" JNIEXPORT jbyteArray JNICALL Java_org_twinswitch_GuestRoomDiagnostic_guestPacket(JNIEnv* env,jclass,jbyteArray input,jint sender){
 if(!input||sender<0)return nullptr;
 auto n=env->GetArrayLength(input);if(n<=0||n>jint(GuestNetwork::maxPayload))return nullptr;
 std::array<jbyte,GuestNetwork::maxPayload> in{},out{};
 env->GetByteArrayRegion(input,0,n,in.data());if(env->ExceptionCheck())return nullptr;
 try{if(sender==0){GuestNetwork::Packet p;if(!guestSend(reinterpret_cast<const uint8_t*>(in.data()),size_t(n),p))return nullptr;std::copy_n(p.data.begin(),n,reinterpret_cast<uint8_t*>(out.data()));}else if(!guestReceive(uint32_t(sender),reinterpret_cast<const uint8_t*>(in.data()),size_t(n),reinterpret_cast<uint8_t*>(out.data())))return nullptr;}catch(...){return nullptr;}
 auto result=env->NewByteArray(n);if(!result)return nullptr;env->SetByteArrayRegion(result,0,n,out.data());return env->ExceptionCheck()?nullptr:result;
}
