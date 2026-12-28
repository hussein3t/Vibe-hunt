// Bionic pthread objects stay opaque guest memory; the host keeps the real ones.
#include <pthread.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <thread>

#include "common.h"

namespace hunt {
namespace {
std::mutex table_lock;
template <typename T> T &Host(const void *guest) {
  static std::map<const void *, std::unique_ptr<T>> table;
  std::lock_guard lock(table_lock);
  auto &slot = table[guest];
  if (!slot) slot = std::make_unique<T>();
  return *slot;
}
using Mutex = std::recursive_timed_mutex;
using Condition = std::condition_variable_any;

struct Start { addr_t entry; uint64_t argument; };
void *Trampoline(void *raw) {
  std::unique_ptr<Start> start(static_cast<Start *>(raw));
  return reinterpret_cast<void *>(CallGuest(start->entry, start->argument));
}
}  // namespace

void AddThreads(Imports &imports) {
  auto ok = [&](const char *name) { imports[name] = [](State &s) { s.gpr.x0.qword = 0; }; };
  for (const char *name : {"pthread_mutex_init", "pthread_mutex_destroy", "pthread_cond_init", "pthread_cond_destroy",
                           "pthread_mutexattr_init", "pthread_mutexattr_destroy", "pthread_mutexattr_settype",
                           "__register_atfork", "__cxa_atexit", "__cxa_finalize"})
    ok(name);
  using recomp::MakeBridge;
  imports["pthread_mutex_lock"] = MakeBridge<int(void *)>([](void *m) { Host<Mutex>(m).lock(); return 0; });
  imports["pthread_mutex_trylock"] = MakeBridge<int(void *)>([](void *m) { return Host<Mutex>(m).try_lock() ? 0 : EBUSY; });
  imports["pthread_mutex_unlock"] = MakeBridge<int(void *)>([](void *m) { Host<Mutex>(m).unlock(); return 0; });
  imports["pthread_cond_signal"] = MakeBridge<int(void *)>([](void *c) { Host<Condition>(c).notify_one(); return 0; });
  imports["pthread_cond_broadcast"] = MakeBridge<int(void *)>([](void *c) { Host<Condition>(c).notify_all(); return 0; });
  imports["pthread_cond_wait"] = MakeBridge<int(void *, void *)>([](void *c, void *m) {
    Host<Condition>(c).wait(Host<Mutex>(m));
    return 0;
  });
  imports["pthread_cond_timedwait"] = MakeBridge<int(void *, void *, const timespec *)>(
      [](void *c, void *m, const timespec *t) {
        const auto until = std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(
            std::chrono::seconds(t->tv_sec) + std::chrono::nanoseconds(t->tv_nsec)));
        return Host<Condition>(c).wait_until(Host<Mutex>(m), until) == std::cv_status::timeout ? ETIMEDOUT : 0;
      });
  imports["pthread_rwlock_rdlock"] = MakeBridge<int(void *)>([](void *l) { Host<Mutex>(l).lock(); return 0; });
  imports["pthread_rwlock_wrlock"] = imports["pthread_rwlock_rdlock"];
  imports["pthread_rwlock_unlock"] = MakeBridge<int(void *)>([](void *l) { Host<Mutex>(l).unlock(); return 0; });
  imports["pthread_once"] = MakeBridge<int(int *, uint64_t)>([](int *control, uint64_t entry) {
    std::lock_guard lock(Host<Mutex>(control));
    if (!*control) { CallGuest(entry); *control = 1; }
    return 0;
  });
  // Key destructors are guest functions; thread-exit cleanup is not done yet.
  imports["pthread_key_create"] = MakeBridge<int(uint32_t *, uint64_t)>([](uint32_t *key, uint64_t) {
    pthread_key_t host;
    const int result = pthread_key_create(&host, nullptr);
    if (!result) *key = host;
    return result;
  });
  imports["pthread_key_delete"] = MakeBridge<int(uint32_t)>([](uint32_t k) { return pthread_key_delete(k); });
  imports["pthread_getspecific"] = MakeBridge<void *(uint32_t)>([](uint32_t k) { return pthread_getspecific(k); });
  imports["pthread_setspecific"] = MakeBridge<int(uint32_t, void *)>([](uint32_t k, void *v) { return pthread_setspecific(k, v); });
  imports["pthread_self"] = MakeBridge<uint64_t()>([] { return uint64_t(pthread_self()); });
  imports["pthread_join"] = MakeBridge<int(uint64_t, void **)>([](uint64_t t, void **r) { return pthread_join(t, r); });
  imports["pthread_detach"] = MakeBridge<int(uint64_t)>([](uint64_t t) { return pthread_detach(t); });
  imports["pthread_create"] = MakeBridge<int(uint64_t *, void *, uint64_t, uint64_t)>(
      [](uint64_t *thread, void *, uint64_t entry, uint64_t argument) {
        pthread_t host;
        auto *start = new Start{entry, argument};
        const int result = pthread_create(&host, nullptr, Trampoline, start);
        if (result) delete start; else *thread = host;
        return result;
      });
}
}  // namespace hunt
