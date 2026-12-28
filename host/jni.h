#pragma once

#include <cstdint>
#include <string>

#include "common.h"

namespace hunt {

// Register the fake JavaVM and JNIEnv function tables with `runtime`.
// The Imports map is accepted to match the AddLibc/AddThreads convention.
void AddJni(Imports &imports);

// Guest-visible addresses of the fake JavaVM* and JNIEnv* objects.
// Valid after AddJni() has been called.
addr_t GetJniJavaVm();
addr_t GetJniEnv();

// Create a local jstring reference in the fake JNI environment.
// Useful when the host calls exported Java_* native methods.
addr_t JniNewLocalString(const std::string &utf8);

// Return the UTF-8 contents of a jstring handle, or false if invalid.
bool JniGetStringUTF(addr_t handle, std::string &out);

// Metadata for a static method ID returned by GetStaticMethodID.
struct JniMethodInfo {
  const char *class_name;
  const char *method_name;
  const char *signature;
};
const JniMethodInfo *JniGetMethodInfo(addr_t method_id);

}  // namespace hunt
