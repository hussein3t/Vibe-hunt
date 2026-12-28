#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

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

// Create a local reference to an object of the given class.
addr_t JniNewLocalObject(const std::string &class_name);
// A local jclass for a known class, or 0.
addr_t JniFindClass(const std::string &name);

// What a Java method receives and returns: `d` for float and double, `i` for
// everything else (objects and strings are handles).
struct JavaValue {
  int64_t i = 0;
  double d = 0;
};
using JavaMethod = std::function<JavaValue(const std::vector<JavaValue> &)>;
struct JavaMethodName {
  std::string class_name, method_name, signature;
};

// Provide the Java method `class_name.method`, static or not.
void DefineJava(const std::string &class_name, const std::string &method, JavaMethod body);

}  // namespace hunt
