#include <jni.h>
#include "file_boot.hpp"
extern "C" JNIEXPORT jstring JNICALL Java_org_twinswitch_ExecutableDiagnostic_runNative(JNIEnv* env,jclass,jbyteArray bytes){
 if(!bytes)return env->NewStringUTF("No executable data");
 const auto n=env->GetArrayLength(bytes);
 if(n<0||static_cast<size_t>(n)>kodama::fileBootMax)return env->NewStringUTF("File exceeds diagnostic size limit");
 try{
  std::vector<uint8_t> f(static_cast<size_t>(n));
  if(n)env->GetByteArrayRegion(bytes,0,n,reinterpret_cast<jbyte*>(f.data()));
  if(env->ExceptionCheck())return nullptr;
  auto report=kodama::fileBootReport(f);return env->NewStringUTF(report.c_str());
 }catch(const std::exception&){return env->NewStringUTF("Native diagnostic failed to allocate or process data");}
}
// Explicit opt-in path: returns a committed blob only after a clean guest halt.
extern "C" JNIEXPORT jstring JNICALL Java_org_twinswitch_ExecutableDiagnostic_runWithSave(JNIEnv* env,jclass,jbyteArray bytes,jbyteArray initial,jobjectArray output){
 if(!bytes||!initial||!output||env->GetArrayLength(output)!=1)return env->NewStringUTF("Invalid save diagnostic arguments");
 env->SetObjectArrayElement(output,0,nullptr);
 if(env->ExceptionCheck())return nullptr;
 const auto n=env->GetArrayLength(bytes),m=env->GetArrayLength(initial);
 if(n<0||m<0||size_t(n)>kodama::fileBootMax||size_t(m)>GuestSave::maxBytes)return env->NewStringUTF("Diagnostic input exceeds size limit");
 try{
  std::vector<uint8_t> f(static_cast<size_t>(n)),seed(static_cast<size_t>(m)),updated;
  if(n)env->GetByteArrayRegion(bytes,0,n,reinterpret_cast<jbyte*>(f.data()));
  if(m)env->GetByteArrayRegion(initial,0,m,reinterpret_cast<jbyte*>(seed.data()));
  if(env->ExceptionCheck())return nullptr;
  auto report=kodama::formatBootReport(kodama::runFileBoot(f,kodama::fileBootBudget,&seed,&updated));
  if(!updated.empty()){
   jbyteArray result=env->NewByteArray(static_cast<jsize>(updated.size()));if(!result)return nullptr;
   env->SetByteArrayRegion(result,0,static_cast<jsize>(updated.size()),reinterpret_cast<const jbyte*>(updated.data()));
   if(env->ExceptionCheck())return nullptr;
   env->SetObjectArrayElement(output,0,result);if(env->ExceptionCheck())return nullptr;
  }
  return env->NewStringUTF(report.c_str());
 }catch(const std::exception&){return env->NewStringUTF("Native save diagnostic failed to allocate or process data");}
}
