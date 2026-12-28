// Minimal fake JavaVM and JNIEnv for AArch64 guest code.
// Guest code calls JNI through the function pointer tables inside JavaVM and
// JNIEnv. Every slot holds a synthetic unmapped address registered via
// runtime.AddImport so dispatch routes back to host bridges.
//
// Surface data (known classes and static methods) comes from docs/jni.md.
#include "jni.h"

#include "format.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace hunt {
namespace {

using recomp::MakeBridge;

// Standard JNI constants (from Android NDK jni.h).
constexpr int32_t kJniOk = 0;
constexpr int32_t kJniEVersion = -3;
constexpr int32_t kJniVersion1_2 = 0x00010002;
constexpr int32_t kJniVersion1_4 = 0x00010004;
constexpr int32_t kJniVersion1_6 = 0x00010006;

constexpr uint8_t kJniFalse = 0;
constexpr uint8_t kJniTrue = 1;

constexpr int32_t kJniInvalidRefType = 0;
constexpr int32_t kJniLocalRefType = 1;
constexpr int32_t kJniGlobalRefType = 2;
constexpr int32_t kJniWeakGlobalRefType = 3;

// Unmapped address ranges for synthetic JNI function tables and handles.
// Chosen far from kBase (0x80000000), kImports (0x70000000), and kReturn (0x1000).
constexpr addr_t kInvokeTableBase = 0x71000000;  // JNIInvokeInterface_ slots
constexpr addr_t kEnvTableBase = 0x71010000;     // JNINativeInterface_ slots
constexpr addr_t kMethodIdBase = 0x72000000;     // synthetic jmethodID handles
constexpr addr_t kRefHandleBase = 0x73000000;    // synthetic jobject/jclass/jstring handles

constexpr size_t kInvokeTableCount = 8;
constexpr size_t kEnvTableCount = 233;

// Guest-visible function pointer tables and wrapper structs.
// A JavaVM* points to a pointer to JNIInvokeInterface_.
// A JNIEnv* points to a pointer to JNINativeInterface_.
addr_t g_invoke_table[kInvokeTableCount] = {};
addr_t g_env_table[kEnvTableCount] = {};
addr_t g_java_vm_object = 0;
addr_t g_jni_env_object = 0;
bool g_initialized = false;

enum class ObjectKind {
  Class,
  Object,  // text is its class name
  String,
  Exception,
};

struct ObjectData {
  ObjectKind kind;
  std::string text;  // class name, UTF-8 string, or exception message
};

struct RefEntry {
  std::shared_ptr<ObjectData> object;
  int32_t ref_type = kJniInvalidRefType;
};

struct JniState {
  std::mutex lock;
  uint64_t next_ref_id = 1;
  std::map<addr_t, RefEntry> refs;
  std::map<std::string, std::shared_ptr<ObjectData>> classes;
  std::vector<std::vector<addr_t>> local_frames;
  addr_t pending_exception = 0;
  std::string pending_exception_desc;
};

JniState &GetState() {
  static JniState state;
  return state;
}

// Known classes from docs/jni.md (both "Java class names found in the library"
// and class headings under "Methods" that have static calls or native stubs).
const char *const kKnownClasses[] = {
    "android/content/Context",
    "java/lang/ClassLoader",
    "kakarodJavaLibs/data/KKJAdsAdmob",
    "kakarodJavaLibs/data/KKJAdsAppLovin",
    "kakarodJavaLibs/data/KKJAdsPolicy",
    "kakarodJavaLibs/data/KKJAdsUnity",
    "kakarodJavaLibs/data/KKJGameServiceGoogle",
    "kakarodJavaLibs/data/KKJPaymentGoogle",
    "kakarodJavaLibs/utils/KKJSystemUtils",
    "org/cocos2dx/lib/Cocos2dxAccelerometer",
    "org/cocos2dx/lib/Cocos2dxActivity",
    "org/cocos2dx/lib/Cocos2dxAudioFocusManager",
    "org/cocos2dx/lib/Cocos2dxBitmap",
    "org/cocos2dx/lib/Cocos2dxDataManager",
    "org/cocos2dx/lib/Cocos2dxDownloader",
    "org/cocos2dx/lib/Cocos2dxEditBoxHelper",
    "org/cocos2dx/lib/Cocos2dxHelper",
    "org/cocos2dx/lib/Cocos2dxJavascriptJavaBridge",
    "org/cocos2dx/lib/Cocos2dxLuaJavaBridge",
    "org/cocos2dx/lib/Cocos2dxRenderer",
    "org/cocos2dx/lib/Cocos2dxVideoHelper",
    "org/cocos2dx/lib/Cocos2dxWebViewHelper",
    "org/cocos2dx/lib/GameControllerAdapter",
};

struct JniMethodInfo {
  const char *class_name, *method_name, *signature;
};

// Static Java methods listed as "called" in docs/jni.md.
const JniMethodInfo kKnownStaticMethods[] = {
    // kakarodJavaLibs/data/KKJAdsAdmob
    {"kakarodJavaLibs/data/KKJAdsAdmob", "destroyInterstitial", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "getAdsNameInterstitial", "()Ljava/lang/String;"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "getAdsNameReward", "()Ljava/lang/String;"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "getIsLoading", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "getIsLoadingReward", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "getIsReady", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "getIsReadyReward", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "hide", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "preload", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "preloadReward", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "preloadRewardWithDelay", "(F)V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "preloadWithDelay", "(F)V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "setup", "(Ljava/lang/String;Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "show", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAdmob", "showWithReward", "()V"},

    // kakarodJavaLibs/data/KKJAdsAppLovin
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "destroyInterstitial", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "getIsLoading", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "getIsLoadingReward", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "getIsReady", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "getIsReadyReward", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "hide", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "preload", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "preloadReward", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "preloadRewardWithDelay", "(F)V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "preloadWithDelay", "(F)V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "setup", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "show", "()V"},
    {"kakarodJavaLibs/data/KKJAdsAppLovin", "showWithReward", "()V"},

    // kakarodJavaLibs/data/KKJAdsPolicy
    {"kakarodJavaLibs/data/KKJAdsPolicy", "checkPrivacy", "()V"},
    {"kakarodJavaLibs/data/KKJAdsPolicy", "getIsAllowIDFA", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsPolicy", "getIsCanRequestAds", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsPolicy", "getIsPrivacyConsentRequired", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsPolicy", "getIsPrivacyOptionsRequired", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsPolicy", "showIDFAWith", "()V"},
    {"kakarodJavaLibs/data/KKJAdsPolicy", "showPrivacyConsentForm", "()V"},
    {"kakarodJavaLibs/data/KKJAdsPolicy", "showPrivacyOptionsForm", "()V"},

    // kakarodJavaLibs/data/KKJAdsUnity
    {"kakarodJavaLibs/data/KKJAdsUnity", "getIsLoading", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "getIsLoadingReward", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "getIsReady", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "getIsReadyReward", "()Z"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "hide", "()V"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "preload", "()V"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "preloadReward", "()V"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "preloadRewardWithDelay", "(F)V"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "preloadWithDelay", "(F)V"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "setup", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "show", "()V"},
    {"kakarodJavaLibs/data/KKJAdsUnity", "showWithReward", "()V"},

    // kakarodJavaLibs/data/KKJGameServiceGoogle
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "connect", "()V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "deleteGameData", "()V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "loadAchievement", "()V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "loadGameData", "()V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "loadRank", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "loadScore", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "saveAchievement", "(FLjava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "saveGameData", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "saveScore", "(ILjava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "setEnableConnectErrorMessage", "()V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "showAchievement", "()V"},
    {"kakarodJavaLibs/data/KKJGameServiceGoogle", "showLeaderboard", "()V"},

    // kakarodJavaLibs/data/KKJPaymentGoogle
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "addAndSaveUserPurchasedKey", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "addProductWithKey", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z)V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "buyProductWithKey", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "deleteUserPurchasedKey", "()V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "getPriceWithKey", "(Ljava/lang/String;)Ljava/lang/String;"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "getUserPurchasedKey", "()Ljava/lang/String;"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "notifyPendingCanceledProducts", "()V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "removeUserPurchasedKey", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "requestProductsInfo", "()V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "resetAllPurchasedProducts", "()V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "restorePendingCompleteProducts", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "restoreProducts", "()V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "setLicenseKey", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/data/KKJPaymentGoogle", "setPayKey", "(Ljava/lang/String;)V"},

    // kakarodJavaLibs/utils/KKJSystemUtils
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getAppDocumentPath", "()Ljava/lang/String;"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getBuildVersion", "()Ljava/lang/String;"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getBuildVersionCode", "()I"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getGlobalAbsoluteTime", "()I"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getLocalGMT", "()I"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getSystemCountryCode", "()Ljava/lang/String;"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getSystemLanguageCode", "()Ljava/lang/String;"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "getSystemVersion", "()F"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "linkFacebookPage", "(Ljava/lang/String;Ljava/lang/String;)V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "playDeviceVibrate", "()V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "playDeviceVibrateCancelled", "()V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "playDeviceVibratePeek", "()V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "playDeviceVibratePop", "()V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "setEnableLog", "()V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "setEnableTestMode", "()V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "setSystemLanguageCode", "(Ljava/lang/String;)V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "sharePost", "(Ljava/lang/String;Ljava/lang/String;)V"},
    {"kakarodJavaLibs/utils/KKJSystemUtils", "showAlertWithNativeCallback", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V"},

    // org/cocos2dx/lib/Cocos2dxDataManager
    {"org/cocos2dx/lib/Cocos2dxDataManager", "onSceneLoaderBegin", "()V"},
    {"org/cocos2dx/lib/Cocos2dxDataManager", "onSceneLoaderEnd", "()V"},
    {"org/cocos2dx/lib/Cocos2dxDataManager", "onShaderLoaderBegin", "()V"},
    {"org/cocos2dx/lib/Cocos2dxDataManager", "onShaderLoaderEnd", "()V"},
    {"org/cocos2dx/lib/Cocos2dxDataManager", "setFrameSize", "(II)V"},
    {"org/cocos2dx/lib/Cocos2dxDataManager", "setProcessID", "(I)V"},

    // org/cocos2dx/lib/Cocos2dxDownloader
    {"org/cocos2dx/lib/Cocos2dxDownloader", "cancelAllRequests", "(Lorg/cocos2dx/lib/Cocos2dxDownloader;)V"},
    {"org/cocos2dx/lib/Cocos2dxDownloader", "createDownloader", "(IILjava/lang/String;I)Lorg/cocos2dx/lib/Cocos2dxDownloader;"},
    {"org/cocos2dx/lib/Cocos2dxDownloader", "createTask", "(Lorg/cocos2dx/lib/Cocos2dxDownloader;ILjava/lang/String;Ljava/lang/String;)V"},

    // org/cocos2dx/lib/Cocos2dxHelper
    {"org/cocos2dx/lib/Cocos2dxHelper", "conversionEncoding", "([BLjava/lang/String;Ljava/lang/String;)[B"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "deleteValueForKey", "(Ljava/lang/String;)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "disableAccelerometer", "()V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "enableAccelerometer", "()V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getAssetsPath", "()Ljava/lang/String;"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getBoolForKey", "(Ljava/lang/String;Z)Z"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getCocos2dxPackageName", "()Ljava/lang/String;"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getCocos2dxWritablePath", "()Ljava/lang/String;"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getCurrentLanguage", "()Ljava/lang/String;"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getDoubleForKey", "(Ljava/lang/String;D)D"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getFloatForKey", "(Ljava/lang/String;F)F"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getIntegerForKey", "(Ljava/lang/String;I)I"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getObbAssetFileDescriptor", "(Ljava/lang/String;)[J"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getSDKVersion", "()I"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getSafeInsets", "()[I"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getStringForKey", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "getVersion", "()Ljava/lang/String;"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "hasSoftKeys", "()Z"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "init", "(Landroid/app/Activity;)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "isCutoutEnabled", "()Z"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "isScreenRound", "()Z"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "setAccelerometerInterval", "(F)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "setBoolForKey", "(Ljava/lang/String;Z)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "setDoubleForKey", "(Ljava/lang/String;D)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "setFloatForKey", "(Ljava/lang/String;F)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "setIntegerForKey", "(Ljava/lang/String;I)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "setKeepScreenOn", "(Z)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "setStringForKey", "(Ljava/lang/String;Ljava/lang/String;)V"},
    {"org/cocos2dx/lib/Cocos2dxHelper", "terminateProcess", "()V"},

    // org/cocos2dx/lib/Cocos2dxRenderer
    {"org/cocos2dx/lib/Cocos2dxRenderer", "setAnimationInterval", "(F)V"},
};

constexpr size_t kKnownStaticMethodCount = sizeof(kKnownStaticMethods) / sizeof(kKnownStaticMethods[0]);

// Must be called with state.lock held.
addr_t AddRefLocked(JniState &state, std::shared_ptr<ObjectData> object, int32_t ref_type) {
  if (!object) return 0;
  const addr_t handle = kRefHandleBase + 8 * state.next_ref_id++;
  state.refs[handle] = RefEntry{std::move(object), ref_type};
  if (ref_type == kJniLocalRefType && !state.local_frames.empty()) {
    state.local_frames.back().push_back(handle);
  }
  return handle;
}

// Must be called with state.lock held.
void SetExceptionLocked(JniState &state, const std::string &class_name, const std::string &message) {
  if (state.pending_exception) {
    state.refs.erase(state.pending_exception);
  }
  const std::string desc = message.empty() ? class_name : class_name + ": " + message;
  auto ex = std::make_shared<ObjectData>(ObjectData{ObjectKind::Exception, desc});
  state.pending_exception = AddRefLocked(state, std::move(ex), kJniGlobalRefType);
  state.pending_exception_desc = desc;
}

// Must be called with state.lock held.
void ClearExceptionLocked(JniState &state) {
  if (state.pending_exception) {
    state.refs.erase(state.pending_exception);
    state.pending_exception = 0;
  }
  state.pending_exception_desc.clear();
}

// Must be called with state.lock held.
std::shared_ptr<ObjectData> LookupObjectLocked(JniState &state, addr_t handle) {
  if (!handle) return nullptr;
  auto it = state.refs.find(handle);
  if (it == state.refs.end()) return nullptr;
  return it->second.object;
}

// UTF-8 <-> UTF-16 helpers for JNI string functions.
std::vector<uint16_t> Utf8ToUtf16(const std::string &utf8) {
  std::vector<uint16_t> out;
  size_t i = 0;
  while (i < utf8.size()) {
    const uint8_t b0 = static_cast<uint8_t>(utf8[i]);
    uint32_t cp = 0;
    if ((b0 & 0x80) == 0) {
      cp = b0;
      i += 1;
    } else if ((b0 & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
      cp = ((b0 & 0x1F) << 6) | (static_cast<uint8_t>(utf8[i + 1]) & 0x3F);
      i += 2;
    } else if ((b0 & 0xF0) == 0xE0 && i + 2 < utf8.size()) {
      cp = ((b0 & 0x0F) << 12) | ((static_cast<uint8_t>(utf8[i + 1]) & 0x3F) << 6) |
           (static_cast<uint8_t>(utf8[i + 2]) & 0x3F);
      i += 3;
    } else if ((b0 & 0xF8) == 0xF0 && i + 3 < utf8.size()) {
      cp = ((b0 & 0x07) << 18) | ((static_cast<uint8_t>(utf8[i + 1]) & 0x3F) << 12) |
           ((static_cast<uint8_t>(utf8[i + 2]) & 0x3F) << 6) |
           (static_cast<uint8_t>(utf8[i + 3]) & 0x3F);
      i += 4;
    } else {
      cp = 0xFFFD;
      i += 1;
    }
    if (cp <= 0xFFFF) {
      out.push_back(static_cast<uint16_t>(cp));
    } else {
      cp -= 0x10000;
      out.push_back(static_cast<uint16_t>(0xD800 + (cp >> 10)));
      out.push_back(static_cast<uint16_t>(0xDC00 + (cp & 0x3FF)));
    }
  }
  return out;
}

std::string Utf16ToUtf8(const uint16_t *chars, size_t len) {
  std::string out;
  out.reserve(len);
  for (size_t i = 0; i < len; ++i) {
    uint32_t cp = chars[i];
    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < len) {
      const uint32_t low = chars[i + 1];
      if (low >= 0xDC00 && low <= 0xDFFF) {
        cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
        ++i;
      }
    }
    if (cp < 0x80) {
      out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }
  return out;
}

// Every method ID handed out; the ID is kMethodIdBase + 8 * index.
std::vector<std::unique_ptr<JavaMethodName>> g_methods;
std::map<std::string, JavaMethod> g_java;
std::mutex g_methods_lock;

addr_t MethodId(const std::string &class_name, const char *name, const char *sig) {
  std::lock_guard lock(g_methods_lock);
  for (size_t i = 0; i < g_methods.size(); ++i) {
    const auto &m = *g_methods[i];
    if (m.class_name == class_name && m.method_name == name && m.signature == sig) return kMethodIdBase + 8 * i;
  }
  g_methods.push_back(std::make_unique<JavaMethodName>(JavaMethodName{class_name, name, sig}));
  return kMethodIdBase + 8 * (g_methods.size() - 1);
}

addr_t EnvFindClass(addr_t env, const char *name);

std::string ClassOf(addr_t handle) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto obj = LookupObjectLocked(state, handle);
  if (!obj) return "";
  if (obj->kind == ObjectKind::String) return "java/lang/String";
  return obj->text;
}

addr_t EnvGetObjectClass(addr_t env, addr_t object) {
  const std::string name = ClassOf(object);
  if (name.empty()) return 0;
  return EnvFindClass(env, name.c_str());
}

addr_t EnvGetMethodID(addr_t /*env*/, addr_t clazz, const char *name, const char *sig) {
  const std::string class_name = ClassOf(clazz);
  if (class_name.empty() || !name || !sig) return 0;
  return MethodId(class_name, name, sig);
}

// Where the arguments of a Java call come from.
enum class Source { Registers, VaList, Array };

JavaValue Invoke(State &state, Source source) {
  recomp::bridge_detail::Arguments registers(state);
  registers.Read<addr_t>();  // env
  registers.Read<addr_t>();  // class or object
  const addr_t id = registers.Read<addr_t>();
  const JavaMethodName *method = nullptr;
  {
    std::lock_guard lock(g_methods_lock);
    const size_t index = (id - kMethodIdBase) / 8;
    if (id >= kMethodIdBase && index < g_methods.size()) method = g_methods[index].get();
  }
  if (!method) {
    std::fprintf(stderr, "vibehunt: Java call with a bad method ID\n");
    std::exit(2);
  }
  const auto found = g_java.find(method->class_name + "." + method->method_name);
  if (found == g_java.end()) {
    std::fprintf(stderr, "vibehunt: Java method not provided: %s.%s%s (called from %#llx)\n",
                 method->class_name.c_str(), method->method_name.c_str(), method->signature.c_str(),
                 static_cast<unsigned long long>(state.gpr.x30.qword));
    std::exit(2);
  }

  const void *pointer = nullptr;
  if (source != Source::Registers) pointer = reinterpret_cast<const void *>(registers.Read<addr_t>());
  std::unique_ptr<recomp::VaArguments> list;
  if (source == Source::VaList) list = std::make_unique<recomp::VaArguments>(pointer);
  const auto *array = static_cast<const uint64_t *>(pointer);  // jvalue[]

  std::vector<JavaValue> arguments;
  const std::string &sig = method->signature;
  for (size_t i = 1; i < sig.size() && sig[i] != ')'; ++i) {
    const char type = sig[i];
    while (sig[i] == '[') ++i;
    if (sig[i] == 'L') i = sig.find(';', i);
    JavaValue value;
    if (type == 'F' || type == 'D') {
      if (source == Source::Array) {
        if (type == 'F') {
          float f;
          std::memcpy(&f, array++, sizeof(f));
          value.d = f;
        } else {
          std::memcpy(&value.d, array++, sizeof(value.d));
        }
      } else {
        value.d = list ? list->Floating() : registers.Read<double>();
      }
    } else {
      const uint64_t raw = source == Source::Array ? *array++ : list ? list->Integer() : registers.Read<uint64_t>();
      // Only the low bits of a narrow argument are meaningful.
      if (type == 'Z' || type == 'B') value.i = raw & 0xff;
      else if (type == 'I') value.i = static_cast<int32_t>(raw);
      else value.i = static_cast<int64_t>(raw);
    }
    arguments.push_back(value);
  }
  return found->second(arguments);
}

// Fill the slot for one return type: (...), V (va_list) and A (jvalue array).
void AddCalls(std::map<size_t, Bridge> &slots, size_t first, char type) {
  const Source sources[] = {Source::Registers, Source::VaList, Source::Array};
  for (size_t i = 0; i < 3; ++i) {
    slots[first + i] = [source = sources[i], type](State &state) {
      const JavaValue result = Invoke(state, source);
      using recomp::bridge_detail::Return;
      if (type == 'F') Return<float>(state, static_cast<float>(result.d));
      else if (type == 'D') Return<double>(state, result.d);
      else if (type != 'V') Return<int64_t>(state, result.i);
    };
  }
}

bool IsKnownClass(const std::string &name) {
  static const std::set<std::string> known(std::begin(kKnownClasses), std::end(kKnownClasses));
  return known.count(name) != 0;
}

Bridge UnhandledBridge(const char *table_name, const char *fn_name, size_t slot) {
  return [table_name, fn_name, slot](State &s) {
    std::fprintf(stderr, "vibehunt: unhandled %s.%s (slot %zu, called from %#llx)\n",
                 table_name, fn_name, slot, static_cast<unsigned long long>(s.gpr.x30.qword));
    std::exit(2);
  };
}

// --- JNIInvokeInterface_ implementations ---

int32_t InvokeAttachCurrentThread(addr_t /*vm*/, addr_t *penv, addr_t /*args*/) {
  if (!penv) return -1;
  *penv = g_jni_env_object;
  return kJniOk;
}

int32_t InvokeDetachCurrentThread(addr_t /*vm*/) {
  return kJniOk;
}

int32_t InvokeGetEnv(addr_t /*vm*/, addr_t *penv, int32_t version) {
  if (!penv) return -1;
  if (version == kJniVersion1_2 || version == kJniVersion1_4 || version == kJniVersion1_6) {
    *penv = g_jni_env_object;
    return kJniOk;
  }
  *penv = 0;
  return kJniEVersion;
}

// --- JNINativeInterface_ implementations ---

int32_t EnvGetVersion(addr_t /*env*/) {
  return kJniVersion1_6;
}

addr_t EnvFindClass(addr_t /*env*/, const char *name) {
  if (!name) return 0;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  if (!IsKnownClass(name)) {
    std::fprintf(stderr, "vibehunt: jni FindClass: unknown class '%s'\n", name);
    SetExceptionLocked(state, "java/lang/NoClassDefFoundError", name);
    return 0;
  }
  auto &slot = state.classes[name];
  if (!slot) slot = std::make_shared<ObjectData>(ObjectData{ObjectKind::Class, name});
  return AddRefLocked(state, slot, kJniLocalRefType);
}

addr_t EnvExceptionOccurred(addr_t /*env*/) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  if (!state.pending_exception) return 0;
  auto obj = LookupObjectLocked(state, state.pending_exception);
  return AddRefLocked(state, std::move(obj), kJniLocalRefType);
}

void EnvExceptionDescribe(addr_t /*env*/) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  if (state.pending_exception) {
    std::fprintf(stderr, "vibehunt: jni exception: %s\n", state.pending_exception_desc.c_str());
  }
}

void EnvExceptionClear(addr_t /*env*/) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  ClearExceptionLocked(state);
}

uint8_t EnvExceptionCheck(addr_t /*env*/) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  return state.pending_exception ? kJniTrue : kJniFalse;
}

int32_t EnvPushLocalFrame(addr_t /*env*/, int32_t /*capacity*/) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  state.local_frames.emplace_back();
  return kJniOk;
}

addr_t EnvPopLocalFrame(addr_t /*env*/, addr_t result) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  std::shared_ptr<ObjectData> keep;
  if (result) keep = LookupObjectLocked(state, result);
  if (!state.local_frames.empty()) {
    for (addr_t handle : state.local_frames.back()) {
      state.refs.erase(handle);
    }
    state.local_frames.pop_back();
  }
  return keep ? AddRefLocked(state, std::move(keep), kJniLocalRefType) : 0;
}

addr_t EnvNewGlobalRef(addr_t /*env*/, addr_t obj) {
  if (!obj) return 0;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto target = LookupObjectLocked(state, obj);
  if (!target) {
    std::fprintf(stderr, "vibehunt: jni NewGlobalRef: invalid handle %#llx\n",
                 static_cast<unsigned long long>(obj));
    std::exit(2);
  }
  return AddRefLocked(state, std::move(target), kJniGlobalRefType);
}

void EnvDeleteGlobalRef(addr_t /*env*/, addr_t ref) {
  if (!ref) return;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto it = state.refs.find(ref);
  if (it != state.refs.end() && it->second.ref_type == kJniGlobalRefType) {
    state.refs.erase(it);
  }
}

void EnvDeleteLocalRef(addr_t /*env*/, addr_t ref) {
  if (!ref) return;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto it = state.refs.find(ref);
  if (it != state.refs.end() && it->second.ref_type == kJniLocalRefType) {
    state.refs.erase(it);
  }
}

uint8_t EnvIsSameObject(addr_t /*env*/, addr_t ref1, addr_t ref2) {
  if (ref1 == ref2) return kJniTrue;
  if (!ref1 || !ref2) return kJniFalse;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto o1 = LookupObjectLocked(state, ref1);
  auto o2 = LookupObjectLocked(state, ref2);
  return (o1 && o1.get() == o2.get()) ? kJniTrue : kJniFalse;
}

addr_t EnvNewLocalRef(addr_t /*env*/, addr_t obj) {
  if (!obj) return 0;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto target = LookupObjectLocked(state, obj);
  if (!target) {
    std::fprintf(stderr, "vibehunt: jni NewLocalRef: invalid handle %#llx\n",
                 static_cast<unsigned long long>(obj));
    std::exit(2);
  }
  return AddRefLocked(state, std::move(target), kJniLocalRefType);
}

int32_t EnvEnsureLocalCapacity(addr_t /*env*/, int32_t /*capacity*/) {
  return kJniOk;
}

addr_t EnvNewWeakGlobalRef(addr_t /*env*/, addr_t obj) {
  if (!obj) return 0;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto target = LookupObjectLocked(state, obj);
  if (!target) {
    std::fprintf(stderr, "vibehunt: jni NewWeakGlobalRef: invalid handle %#llx\n",
                 static_cast<unsigned long long>(obj));
    std::exit(2);
  }
  return AddRefLocked(state, std::move(target), kJniWeakGlobalRefType);
}

void EnvDeleteWeakGlobalRef(addr_t /*env*/, addr_t ref) {
  if (!ref) return;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto it = state.refs.find(ref);
  if (it != state.refs.end() && it->second.ref_type == kJniWeakGlobalRefType) {
    state.refs.erase(it);
  }
}

int32_t EnvGetObjectRefType(addr_t /*env*/, addr_t obj) {
  if (!obj) return kJniInvalidRefType;
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto it = state.refs.find(obj);
  return it != state.refs.end() ? it->second.ref_type : kJniInvalidRefType;
}

addr_t EnvGetStaticMethodID(addr_t /*env*/, addr_t clazz, const char *name, const char *sig) {
  if (!clazz || !name || !sig) return 0;
  std::string class_name;
  {
    auto &state = GetState();
    std::lock_guard lock(state.lock);
    auto obj = LookupObjectLocked(state, clazz);
    if (!obj || obj->kind != ObjectKind::Class) {
      std::fprintf(stderr, "vibehunt: jni GetStaticMethodID: invalid jclass %#llx\n",
                   static_cast<unsigned long long>(clazz));
      SetExceptionLocked(state, "java/lang/NoSuchMethodError", name);
      return 0;
    }
    class_name = obj->text;
  }
  for (const auto &m : kKnownStaticMethods) {
    if (class_name == m.class_name && std::strcmp(name, m.method_name) == 0 &&
        std::strcmp(sig, m.signature) == 0) {
      return MethodId(class_name, name, sig);
    }
  }
  std::fprintf(stderr, "vibehunt: jni GetStaticMethodID: unknown method %s.%s%s\n",
               class_name.c_str(), name, sig);
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  SetExceptionLocked(state, "java/lang/NoSuchMethodError", class_name + "." + name + sig);
  return 0;
}

addr_t EnvNewString(addr_t /*env*/, const uint16_t *unicode, int32_t len) {
  if (!unicode || len < 0) return 0;
  std::string utf8 = Utf16ToUtf8(unicode, static_cast<size_t>(len));
  return JniNewLocalString(utf8);
}

int32_t EnvGetStringLength(addr_t /*env*/, addr_t str) {
  std::string utf8;
  if (!JniGetStringUTF(str, utf8)) return 0;
  return static_cast<int32_t>(Utf8ToUtf16(utf8).size());
}

uint16_t *EnvGetStringChars(addr_t /*env*/, addr_t str, uint8_t *is_copy) {
  std::string utf8;
  if (!JniGetStringUTF(str, utf8)) return nullptr;
  auto utf16 = Utf8ToUtf16(utf8);
  const size_t bytes = (utf16.size() + 1) * sizeof(uint16_t);
  auto *buf = static_cast<uint16_t *>(std::malloc(bytes));
  if (!buf) return nullptr;
  if (!utf16.empty()) std::memcpy(buf, utf16.data(), utf16.size() * sizeof(uint16_t));
  buf[utf16.size()] = 0;
  if (is_copy) *is_copy = kJniTrue;
  return buf;
}

void EnvReleaseStringChars(addr_t /*env*/, addr_t /*str*/, const uint16_t *chars) {
  std::free(const_cast<uint16_t *>(chars));
}

addr_t EnvNewStringUTF(addr_t /*env*/, const char *utf) {
  if (!utf) return 0;
  return JniNewLocalString(std::string(utf));
}

int32_t EnvGetStringUTFLength(addr_t /*env*/, addr_t str) {
  std::string utf8;
  if (!JniGetStringUTF(str, utf8)) return 0;
  return static_cast<int32_t>(utf8.size());
}

char *EnvGetStringUTFChars(addr_t /*env*/, addr_t str, uint8_t *is_copy) {
  std::string utf8;
  if (!JniGetStringUTF(str, utf8)) return nullptr;
  auto *buf = static_cast<char *>(std::malloc(utf8.size() + 1));
  if (!buf) return nullptr;
  std::memcpy(buf, utf8.data(), utf8.size());
  buf[utf8.size()] = '\0';
  if (is_copy) *is_copy = kJniTrue;
  return buf;
}

void EnvReleaseStringUTFChars(addr_t /*env*/, addr_t /*str*/, const char *chars) {
  std::free(const_cast<char *>(chars));
}

void EnvGetStringRegion(addr_t /*env*/, addr_t str, int32_t start, int32_t len, uint16_t *buf) {
  std::string utf8;
  if (!JniGetStringUTF(str, utf8) || !buf) return;
  auto utf16 = Utf8ToUtf16(utf8);
  if (start < 0 || len < 0 || static_cast<size_t>(start) + static_cast<size_t>(len) > utf16.size()) {
    auto &state = GetState();
    std::lock_guard lock(state.lock);
    SetExceptionLocked(state, "java/lang/StringIndexOutOfBoundsException", "GetStringRegion");
    return;
  }
  if (len > 0) std::memcpy(buf, utf16.data() + start, static_cast<size_t>(len) * sizeof(uint16_t));
}

void EnvGetStringUTFRegion(addr_t /*env*/, addr_t str, int32_t start, int32_t len, char *buf) {
  std::string utf8;
  if (!JniGetStringUTF(str, utf8) || !buf) return;
  auto utf16 = Utf8ToUtf16(utf8);
  if (start < 0 || len < 0 || static_cast<size_t>(start) + static_cast<size_t>(len) > utf16.size()) {
    auto &state = GetState();
    std::lock_guard lock(state.lock);
    SetExceptionLocked(state, "java/lang/StringIndexOutOfBoundsException", "GetStringUTFRegion");
    return;
  }
  std::string slice = Utf16ToUtf8(utf16.data() + start, static_cast<size_t>(len));
  if (!slice.empty()) std::memcpy(buf, slice.data(), slice.size());
}

int32_t EnvGetJavaVM(addr_t /*env*/, addr_t *vm) {
  if (!vm) return -1;
  *vm = g_java_vm_object;
  return kJniOk;
}

// Standard JNIInvokeInterface_ slot names (indices 0..7).
constexpr std::array<const char *, kInvokeTableCount> kInvokeNames = {
    "reserved0",
    "reserved1",
    "reserved2",
    "DestroyJavaVM",
    "AttachCurrentThread",
    "DetachCurrentThread",
    "GetEnv",
    "AttachCurrentThreadAsDaemon",
};

// Standard Android JNI 1.6 JNINativeInterface_ slot names (indices 0..232).
constexpr std::array<const char *, kEnvTableCount> kEnvNames = {
    "reserved0",                      // 0
    "reserved1",                      // 1
    "reserved2",                      // 2
    "reserved3",                      // 3
    "GetVersion",                     // 4
    "DefineClass",                    // 5
    "FindClass",                      // 6
    "FromReflectedMethod",            // 7
    "FromReflectedField",             // 8
    "ToReflectedMethod",              // 9
    "GetSuperclass",                  // 10
    "IsAssignableFrom",               // 11
    "ToReflectedField",               // 12
    "Throw",                          // 13
    "ThrowNew",                       // 14
    "ExceptionOccurred",              // 15
    "ExceptionDescribe",              // 16
    "ExceptionClear",                 // 17
    "FatalError",                     // 18
    "PushLocalFrame",                 // 19
    "PopLocalFrame",                  // 20
    "NewGlobalRef",                   // 21
    "DeleteGlobalRef",                // 22
    "DeleteLocalRef",                 // 23
    "IsSameObject",                   // 24
    "NewLocalRef",                    // 25
    "EnsureLocalCapacity",            // 26
    "AllocObject",                    // 27
    "NewObject",                      // 28
    "NewObjectV",                     // 29
    "NewObjectA",                     // 30
    "GetObjectClass",                 // 31
    "IsInstanceOf",                   // 32
    "GetMethodID",                    // 33
    "CallObjectMethod",               // 34
    "CallObjectMethodV",              // 35
    "CallObjectMethodA",              // 36
    "CallBooleanMethod",              // 37
    "CallBooleanMethodV",             // 38
    "CallBooleanMethodA",             // 39
    "CallByteMethod",                 // 40
    "CallByteMethodV",                // 41
    "CallByteMethodA",                // 42
    "CallCharMethod",                 // 43
    "CallCharMethodV",                // 44
    "CallCharMethodA",                // 45
    "CallShortMethod",                // 46
    "CallShortMethodV",               // 47
    "CallShortMethodA",               // 48
    "CallIntMethod",                  // 49
    "CallIntMethodV",                 // 50
    "CallIntMethodA",                 // 51
    "CallLongMethod",                 // 52
    "CallLongMethodV",                // 53
    "CallLongMethodA",                // 54
    "CallFloatMethod",                // 55
    "CallFloatMethodV",               // 56
    "CallFloatMethodA",               // 57
    "CallDoubleMethod",               // 58
    "CallDoubleMethodV",              // 59
    "CallDoubleMethodA",              // 60
    "CallVoidMethod",                 // 61
    "CallVoidMethodV",                // 62
    "CallVoidMethodA",                // 63
    "CallNonvirtualObjectMethod",     // 64
    "CallNonvirtualObjectMethodV",    // 65
    "CallNonvirtualObjectMethodA",    // 66
    "CallNonvirtualBooleanMethod",    // 67
    "CallNonvirtualBooleanMethodV",   // 68
    "CallNonvirtualBooleanMethodA",   // 69
    "CallNonvirtualByteMethod",       // 70
    "CallNonvirtualByteMethodV",      // 71
    "CallNonvirtualByteMethodA",      // 72
    "CallNonvirtualCharMethod",       // 73
    "CallNonvirtualCharMethodV",      // 74
    "CallNonvirtualCharMethodA",      // 75
    "CallNonvirtualShortMethod",      // 76
    "CallNonvirtualShortMethodV",     // 77
    "CallNonvirtualShortMethodA",     // 78
    "CallNonvirtualIntMethod",        // 79
    "CallNonvirtualIntMethodV",       // 80
    "CallNonvirtualIntMethodA",       // 81
    "CallNonvirtualLongMethod",       // 82
    "CallNonvirtualLongMethodV",      // 83
    "CallNonvirtualLongMethodA",      // 84
    "CallNonvirtualFloatMethod",      // 85
    "CallNonvirtualFloatMethodV",     // 86
    "CallNonvirtualFloatMethodA",     // 87
    "CallNonvirtualDoubleMethod",     // 88
    "CallNonvirtualDoubleMethodV",    // 89
    "CallNonvirtualDoubleMethodA",    // 90
    "CallNonvirtualVoidMethod",       // 91
    "CallNonvirtualVoidMethodV",      // 92
    "CallNonvirtualVoidMethodA",      // 93
    "GetFieldID",                     // 94
    "GetObjectField",                 // 95
    "GetBooleanField",                // 96
    "GetByteField",                   // 97
    "GetCharField",                   // 98
    "GetShortField",                  // 99
    "GetIntField",                    // 100
    "GetLongField",                   // 101
    "GetFloatField",                  // 102
    "GetDoubleField",                 // 103
    "SetObjectField",                 // 104
    "SetBooleanField",                // 105
    "SetByteField",                   // 106
    "SetCharField",                   // 107
    "SetShortField",                  // 108
    "SetIntField",                    // 109
    "SetLongField",                   // 110
    "SetFloatField",                  // 111
    "SetDoubleField",                 // 112
    "GetStaticMethodID",              // 113
    "CallStaticObjectMethod",         // 114
    "CallStaticObjectMethodV",        // 115
    "CallStaticObjectMethodA",        // 116
    "CallStaticBooleanMethod",        // 117
    "CallStaticBooleanMethodV",       // 118
    "CallStaticBooleanMethodA",       // 119
    "CallStaticByteMethod",           // 120
    "CallStaticByteMethodV",          // 121
    "CallStaticByteMethodA",          // 122
    "CallStaticCharMethod",           // 123
    "CallStaticCharMethodV",          // 124
    "CallStaticCharMethodA",          // 125
    "CallStaticShortMethod",          // 126
    "CallStaticShortMethodV",         // 127
    "CallStaticShortMethodA",         // 128
    "CallStaticIntMethod",            // 129
    "CallStaticIntMethodV",           // 130
    "CallStaticIntMethodA",           // 131
    "CallStaticLongMethod",           // 132
    "CallStaticLongMethodV",          // 133
    "CallStaticLongMethodA",          // 134
    "CallStaticFloatMethod",          // 135
    "CallStaticFloatMethodV",         // 136
    "CallStaticFloatMethodA",         // 137
    "CallStaticDoubleMethod",         // 138
    "CallStaticDoubleMethodV",        // 139
    "CallStaticDoubleMethodA",        // 140
    "CallStaticVoidMethod",           // 141
    "CallStaticVoidMethodV",          // 142
    "CallStaticVoidMethodA",          // 143
    "GetStaticFieldID",               // 144
    "GetStaticObjectField",           // 145
    "GetStaticBooleanField",          // 146
    "GetStaticByteField",             // 147
    "GetStaticCharField",             // 148
    "GetStaticShortField",            // 149
    "GetStaticIntField",              // 150
    "GetStaticLongField",             // 151
    "GetStaticFloatField",            // 152
    "GetStaticDoubleField",           // 153
    "SetStaticObjectField",           // 154
    "SetStaticBooleanField",          // 155
    "SetStaticByteField",             // 156
    "SetStaticCharField",             // 157
    "SetStaticShortField",            // 158
    "SetStaticIntField",              // 159
    "SetStaticLongField",             // 160
    "SetStaticFloatField",            // 161
    "SetStaticDoubleField",           // 162
    "NewString",                      // 163
    "GetStringLength",                // 164
    "GetStringChars",                 // 165
    "ReleaseStringChars",             // 166
    "NewStringUTF",                   // 167
    "GetStringUTFLength",             // 168
    "GetStringUTFChars",              // 169
    "ReleaseStringUTFChars",          // 170
    "GetArrayLength",                 // 171
    "NewObjectArray",                 // 172
    "GetObjectArrayElement",          // 173
    "SetObjectArrayElement",          // 174
    "NewBooleanArray",                // 175
    "NewByteArray",                   // 176
    "NewCharArray",                   // 177
    "NewShortArray",                  // 178
    "NewIntArray",                    // 179
    "NewLongArray",                   // 180
    "NewFloatArray",                  // 181
    "NewDoubleArray",                 // 182
    "GetBooleanArrayElements",        // 183
    "GetByteArrayElements",           // 184
    "GetCharArrayElements",           // 185
    "GetShortArrayElements",          // 186
    "GetIntArrayElements",            // 187
    "GetLongArrayElements",           // 188
    "GetFloatArrayElements",          // 189
    "GetDoubleArrayElements",         // 190
    "ReleaseBooleanArrayElements",    // 191
    "ReleaseByteArrayElements",       // 192
    "ReleaseCharArrayElements",       // 193
    "ReleaseShortArrayElements",      // 194
    "ReleaseIntArrayElements",        // 195
    "ReleaseLongArrayElements",       // 196
    "ReleaseFloatArrayElements",      // 197
    "ReleaseDoubleArrayElements",     // 198
    "GetBooleanArrayRegion",          // 199
    "GetByteArrayRegion",             // 200
    "GetCharArrayRegion",             // 201
    "GetShortArrayRegion",            // 202
    "GetIntArrayRegion",              // 203
    "GetLongArrayRegion",             // 204
    "GetFloatArrayRegion",            // 205
    "GetDoubleArrayRegion",           // 206
    "SetBooleanArrayRegion",          // 207
    "SetByteArrayRegion",             // 208
    "SetCharArrayRegion",             // 209
    "SetShortArrayRegion",            // 210
    "SetIntArrayRegion",              // 211
    "SetLongArrayRegion",             // 212
    "SetFloatArrayRegion",            // 213
    "SetDoubleArrayRegion",           // 214
    "RegisterNatives",                // 215
    "UnregisterNatives",              // 216
    "MonitorEnter",                   // 217
    "MonitorExit",                    // 218
    "GetJavaVM",                      // 219
    "GetStringRegion",                // 220
    "GetStringUTFRegion",             // 221
    "GetPrimitiveArrayCritical",      // 222
    "ReleasePrimitiveArrayCritical",  // 223
    "GetStringCritical",              // 224
    "ReleaseStringCritical",          // 225
    "NewWeakGlobalRef",               // 226
    "DeleteWeakGlobalRef",            // 227
    "ExceptionCheck",                 // 228
    "NewDirectByteBuffer",            // 229
    "GetDirectBufferAddress",         // 230
    "GetDirectBufferCapacity",        // 231
    "GetObjectRefType",               // 232
};

// Sanity checks for key JNI table offsets.
static_assert(std::string_view(kInvokeNames[6]) == "GetEnv");
static_assert(std::string_view(kEnvNames[4]) == "GetVersion");
static_assert(std::string_view(kEnvNames[6]) == "FindClass");
static_assert(std::string_view(kEnvNames[15]) == "ExceptionOccurred");
static_assert(std::string_view(kEnvNames[17]) == "ExceptionClear");
static_assert(std::string_view(kEnvNames[21]) == "NewGlobalRef");
static_assert(std::string_view(kEnvNames[22]) == "DeleteGlobalRef");
static_assert(std::string_view(kEnvNames[23]) == "DeleteLocalRef");
static_assert(std::string_view(kEnvNames[24]) == "IsSameObject");
static_assert(std::string_view(kEnvNames[25]) == "NewLocalRef");
static_assert(std::string_view(kEnvNames[113]) == "GetStaticMethodID");
static_assert(std::string_view(kEnvNames[163]) == "NewString");
static_assert(std::string_view(kEnvNames[167]) == "NewStringUTF");
static_assert(std::string_view(kEnvNames[169]) == "GetStringUTFChars");
static_assert(std::string_view(kEnvNames[170]) == "ReleaseStringUTFChars");
static_assert(std::string_view(kEnvNames[219]) == "GetJavaVM");
static_assert(std::string_view(kEnvNames[221]) == "GetStringUTFRegion");
static_assert(std::string_view(kEnvNames[226]) == "NewWeakGlobalRef");
static_assert(std::string_view(kEnvNames[228]) == "ExceptionCheck");
static_assert(std::string_view(kEnvNames[232]) == "GetObjectRefType");

// Wrapper structs whose first pointer is the function table, matching C JNI.
const addr_t *g_java_vm_functions_ptr = g_invoke_table;
const addr_t *g_jni_env_functions_ptr = g_env_table;

}  // namespace

void AddJni(Imports & /*imports*/) {
  if (g_initialized) return;
  g_initialized = true;

  // Bind all JavaVM slots to unhandled by default, then override implemented ones.
  std::map<size_t, Bridge> invoke_impl = {
      {4, MakeBridge<int32_t(addr_t, addr_t *, addr_t)>(InvokeAttachCurrentThread)},
      {5, MakeBridge<int32_t(addr_t)>(InvokeDetachCurrentThread)},
      {6, MakeBridge<int32_t(addr_t, addr_t *, int32_t)>(InvokeGetEnv)},
  };
  for (size_t i = 0; i < kInvokeTableCount; ++i) {
    const addr_t at = kInvokeTableBase + 8 * i;
    g_invoke_table[i] = at;
    auto it = invoke_impl.find(i);
    if (it != invoke_impl.end()) {
      runtime.AddImport(at, it->second);
    } else {
      runtime.AddImport(at, UnhandledBridge("JavaVM", kInvokeNames[i], i));
    }
  }

  // Bind all JNIEnv slots to unhandled by default, then override implemented ones.
  std::map<size_t, Bridge> env_impl = {
      {4, MakeBridge<int32_t(addr_t)>(EnvGetVersion)},
      {6, MakeBridge<addr_t(addr_t, const char *)>(EnvFindClass)},
      {15, MakeBridge<addr_t(addr_t)>(EnvExceptionOccurred)},
      {16, MakeBridge<void(addr_t)>(EnvExceptionDescribe)},
      {17, MakeBridge<void(addr_t)>(EnvExceptionClear)},
      {19, MakeBridge<int32_t(addr_t, int32_t)>(EnvPushLocalFrame)},
      {20, MakeBridge<addr_t(addr_t, addr_t)>(EnvPopLocalFrame)},
      {21, MakeBridge<addr_t(addr_t, addr_t)>(EnvNewGlobalRef)},
      {22, MakeBridge<void(addr_t, addr_t)>(EnvDeleteGlobalRef)},
      {23, MakeBridge<void(addr_t, addr_t)>(EnvDeleteLocalRef)},
      {24, MakeBridge<uint8_t(addr_t, addr_t, addr_t)>(EnvIsSameObject)},
      {25, MakeBridge<addr_t(addr_t, addr_t)>(EnvNewLocalRef)},
      {31, MakeBridge<addr_t(addr_t, addr_t)>(EnvGetObjectClass)},
      {33, MakeBridge<addr_t(addr_t, addr_t, const char *, const char *)>(EnvGetMethodID)},
      {26, MakeBridge<int32_t(addr_t, int32_t)>(EnvEnsureLocalCapacity)},
      {113, MakeBridge<addr_t(addr_t, addr_t, const char *, const char *)>(EnvGetStaticMethodID)},
      {163, MakeBridge<addr_t(addr_t, const uint16_t *, int32_t)>(EnvNewString)},
      {164, MakeBridge<int32_t(addr_t, addr_t)>(EnvGetStringLength)},
      {165, MakeBridge<uint16_t *(addr_t, addr_t, uint8_t *)>(EnvGetStringChars)},
      {166, MakeBridge<void(addr_t, addr_t, const uint16_t *)>(EnvReleaseStringChars)},
      {167, MakeBridge<addr_t(addr_t, const char *)>(EnvNewStringUTF)},
      {168, MakeBridge<int32_t(addr_t, addr_t)>(EnvGetStringUTFLength)},
      {169, MakeBridge<char *(addr_t, addr_t, uint8_t *)>(EnvGetStringUTFChars)},
      {170, MakeBridge<void(addr_t, addr_t, const char *)>(EnvReleaseStringUTFChars)},
      {219, MakeBridge<int32_t(addr_t, addr_t *)>(EnvGetJavaVM)},
      {220, MakeBridge<void(addr_t, addr_t, int32_t, int32_t, uint16_t *)>(EnvGetStringRegion)},
      {221, MakeBridge<void(addr_t, addr_t, int32_t, int32_t, char *)>(EnvGetStringUTFRegion)},
      {224, MakeBridge<uint16_t *(addr_t, addr_t, uint8_t *)>(EnvGetStringChars)},
      {225, MakeBridge<void(addr_t, addr_t, const uint16_t *)>(EnvReleaseStringChars)},
      {226, MakeBridge<addr_t(addr_t, addr_t)>(EnvNewWeakGlobalRef)},
      {227, MakeBridge<void(addr_t, addr_t)>(EnvDeleteWeakGlobalRef)},
      {228, MakeBridge<uint8_t(addr_t)>(EnvExceptionCheck)},
      {232, MakeBridge<int32_t(addr_t, addr_t)>(EnvGetObjectRefType)},
  };
  // Instance methods, then static methods.
  for (const auto &[first, type] : {std::pair<size_t, char>{34, 'L'}, {37, 'Z'}, {49, 'I'}, {52, 'J'}, {55, 'F'}, {58, 'D'}, {61, 'V'},
                                    {114, 'L'}, {117, 'Z'}, {129, 'I'}, {132, 'J'}, {135, 'F'}, {138, 'D'}, {141, 'V'}})
    AddCalls(env_impl, first, type);
  for (size_t i = 0; i < kEnvTableCount; ++i) {
    const addr_t at = kEnvTableBase + 8 * i;
    g_env_table[i] = at;
    auto it = env_impl.find(i);
    if (it != env_impl.end()) {
      runtime.AddImport(at, it->second);
    } else {
      runtime.AddImport(at, UnhandledBridge("JNIEnv", kEnvNames[i], i));
    }
  }

  g_java_vm_object = reinterpret_cast<addr_t>(&g_java_vm_functions_ptr);
  g_jni_env_object = reinterpret_cast<addr_t>(&g_jni_env_functions_ptr);
}

addr_t GetJniJavaVm() {
  return g_java_vm_object;
}

addr_t GetJniEnv() {
  return g_jni_env_object;
}

addr_t JniNewLocalString(const std::string &utf8) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto obj = std::make_shared<ObjectData>(ObjectData{ObjectKind::String, utf8});
  return AddRefLocked(state, std::move(obj), kJniLocalRefType);
}

bool JniGetStringUTF(addr_t handle, std::string &out) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto obj = LookupObjectLocked(state, handle);
  if (!obj || obj->kind != ObjectKind::String) return false;
  out = obj->text;
  return true;
}

void DefineJava(const std::string &class_name, const std::string &method, JavaMethod body) {
  g_java[class_name + "." + method] = std::move(body);
}

addr_t JniNewLocalObject(const std::string &class_name) {
  auto &state = GetState();
  std::lock_guard lock(state.lock);
  auto obj = std::make_shared<ObjectData>(ObjectData{ObjectKind::Object, class_name});
  return AddRefLocked(state, std::move(obj), kJniLocalRefType);
}

addr_t JniFindClass(const std::string &name) {
  return EnvFindClass(GetJniEnv(), name.c_str());
}

}  // namespace hunt
