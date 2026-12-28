// The start-up calls that Android's Java side makes into the game, in the order
// Cocos2dxActivity makes them. Drawing (nativeInit and later) is not here yet.
#include <cstdio>
#include <cstdlib>

#include "common.h"
#include "jni.h"

namespace hunt {
namespace {
addr_t Need(const char *name) {
  if (const addr_t at = Export(name)) return at;
  std::fprintf(stderr, "vibehunt: the library does not export %s\n", name);
  std::exit(1);
}

// The Java methods the game calls while starting.
void DefineStartupMethods() {
  DefineJava("android/content/Context", "getClassLoader", [](const auto &) {
    return JavaValue{static_cast<int64_t>(JniNewLocalObject("java/lang/ClassLoader"))};
  });
  DefineJava("java/lang/ClassLoader", "loadClass", [](const auto &arguments) {
    std::string name;
    JniGetStringUTF(arguments.at(0).i, name);
    for (char &c : name)
      if (c == '.') c = '/';
    return JavaValue{static_cast<int64_t>(JniFindClass(name))};
  });
}
}  // namespace

void StartApp() {
  DefineStartupMethods();
  const addr_t env = GetJniEnv();
  const auto version = static_cast<int32_t>(CallGuest(Need("JNI_OnLoad"), GetJniJavaVm()));
  std::fprintf(stderr, "vibehunt: JNI_OnLoad returned %#x\n", version);
  const addr_t context = JniNewLocalObject("android/content/Context");
  const addr_t asset_manager = JniNewLocalObject("android/content/res/AssetManager");
  CallGuest(Need("Java_org_cocos2dx_lib_Cocos2dxHelper_nativeSetContext"), env, 0, context, asset_manager);
  std::fprintf(stderr, "vibehunt: context set\n");
  CallGuest(Need("Java_org_cocos2dx_lib_Cocos2dxHelper_nativeSetAudioDeviceInfo"), env, 0,
            /*low latency=*/0, /*sample rate=*/44100, /*frames per buffer=*/192);
  std::fprintf(stderr, "vibehunt: audio device set\n");
}
}  // namespace hunt
