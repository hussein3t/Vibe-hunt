// C library imports. Bionic AArch64 and glibc x86-64 agree on most types; the
// ones that differ (stat, open flags, sysconf, va_list) are converted here.
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <locale.h>
#include <malloc.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <random>

#include "common.h"
#include "format.h"

namespace hunt {
namespace {
using recomp::MakeBridge;
using recomp::bridge_detail::Arguments;
using recomp::bridge_detail::Return;

uint8_t standard_files[3 * 152];  // bionic's __sF
FILE *File(void *guest) {
  auto *p = static_cast<uint8_t *>(guest);
  if (p >= standard_files && p < standard_files + sizeof(standard_files)) {
    const auto i = (p - standard_files) / 152;
    return i == 0 ? stdin : i == 1 ? stdout : stderr;
  }
  return static_cast<FILE *>(guest);
}

int OpenFlags(int guest) {
  int host = guest & ~(040000 | 0100000 | 0200000 | 0400000);
  if (guest & 040000) host |= O_DIRECTORY;
  if (guest & 0100000) host |= O_NOFOLLOW;
  return host;
}

struct GuestStat {
  uint64_t dev, ino;
  uint32_t mode, nlink, uid, gid;
  uint64_t rdev, pad1;
  int64_t size;
  int32_t blksize, pad2;
  int64_t blocks, atime, atime_ns, mtime, mtime_ns, ctime, ctime_ns;
  uint32_t unused[2];
};
static_assert(sizeof(GuestStat) == 128);
int Convert(int result, const struct stat &h, GuestStat *g) {
  if (result) return result;
  *g = {h.st_dev, h.st_ino, h.st_mode, uint32_t(h.st_nlink), h.st_uid, h.st_gid, h.st_rdev, 0, h.st_size,
        int32_t(h.st_blksize), 0, h.st_blocks, h.st_atim.tv_sec, h.st_atim.tv_nsec, h.st_mtim.tv_sec,
        h.st_mtim.tv_nsec, h.st_ctim.tv_sec, h.st_ctim.tv_nsec, {}};
  return 0;
}

int Copy(char *out, size_t size, const std::string &text) {
  if (size) {
    const size_t n = std::min(size - 1, text.size());
    std::memcpy(out, text.data(), n);
    out[n] = 0;
  }
  return int(text.size());
}

void AddFormatted(Imports &imports) {
  imports["snprintf"] = [](State &s) {
    Arguments a(s);
    auto *out = a.Read<char *>(); auto n = a.Read<size_t>(); auto *f = a.Read<const char *>();
    Return(s, Copy(out, n, recomp::Format(f, a)));
  };
  imports["sprintf"] = [](State &s) {
    Arguments a(s);
    auto *out = a.Read<char *>(); auto *f = a.Read<const char *>();
    Return(s, Copy(out, SIZE_MAX, recomp::Format(f, a)));
  };
  imports["printf"] = [](State &s) {
    Arguments a(s);
    auto *f = a.Read<const char *>();
    Return(s, int(std::fputs(recomp::Format(f, a).c_str(), stdout)));
  };
  imports["fprintf"] = [](State &s) {
    Arguments a(s);
    auto *file = a.Read<void *>(); auto *f = a.Read<const char *>();
    Return(s, int(std::fputs(recomp::Format(f, a).c_str(), File(file))));
  };
  imports["__android_log_print"] = [](State &s) {
    Arguments a(s);
    a.Read<int>(); auto *tag = a.Read<const char *>(); auto *f = a.Read<const char *>();
    std::fprintf(stderr, "[%s] %s\n", tag ? tag : "", recomp::Format(f, a).c_str());
    Return(s, 1);
  };
  imports["vsnprintf"] = MakeBridge<int(char *, size_t, const char *, const void *)>(
      [](char *out, size_t n, const char *f, const void *list) {
        recomp::VaArguments a(list);
        return Copy(out, n, recomp::Format(f, a));
      });
  imports["__vsnprintf_chk"] = MakeBridge<int(char *, size_t, int, size_t, const char *, const void *)>(
      [](char *out, size_t n, int, size_t, const char *f, const void *list) {
        recomp::VaArguments a(list);
        return Copy(out, n, recomp::Format(f, a));
      });
  imports["__vsprintf_chk"] = MakeBridge<int(char *, int, size_t, const char *, const void *)>(
      [](char *out, int, size_t n, const char *f, const void *list) {
        recomp::VaArguments a(list);
        return Copy(out, n, recomp::Format(f, a));
      });
}
}  // namespace

addr_t DataImport(const std::string &name) {
  static FILE *out = stdout, *err = stderr;
  if (name == "__sF") return reinterpret_cast<addr_t>(standard_files);
  if (name == "stdout") return reinterpret_cast<addr_t>(&out);
  if (name == "stderr") return reinterpret_cast<addr_t>(&err);
  return 0;
}

#define BIND(name, ...) imports[#name] = MakeBridge<__VA_ARGS__>(static_cast<std::add_pointer_t<__VA_ARGS__>>(&::name))

void AddLibc(Imports &imports) {
  AddFormatted(imports);
  BIND(malloc, void *(size_t)); BIND(calloc, void *(size_t, size_t)); BIND(realloc, void *(void *, size_t));
  BIND(free, void(void *)); BIND(memalign, void *(size_t, size_t)); BIND(posix_memalign, int(void **, size_t, size_t));
  BIND(memcpy, void *(void *, const void *, size_t)); BIND(memmove, void *(void *, const void *, size_t));
  BIND(memset, void *(void *, int, size_t)); BIND(memcmp, int(const void *, const void *, size_t));
  imports["memchr"] = MakeBridge<const void *(const void *, int, size_t)>(
      [](const void *p, int c, size_t n) { return static_cast<const void *>(std::memchr(p, c, n)); });
  BIND(strlen, size_t(const char *)); BIND(strcmp, int(const char *, const char *));
  BIND(strncmp, int(const char *, const char *, size_t)); BIND(strcpy, char *(char *, const char *));
  BIND(strncpy, char *(char *, const char *, size_t)); BIND(strcat, char *(char *, const char *));
  imports["strchr"] = MakeBridge<char *(char *, int)>([](char *p, int c) { return std::strchr(p, c); });
  imports["strrchr"] = MakeBridge<char *(char *, int)>([](char *p, int c) { return std::strrchr(p, c); });
  imports["strstr"] = MakeBridge<char *(char *, char *)>([](char *a, char *b) { return std::strstr(a, b); });
  imports["__strlen_chk"] = MakeBridge<size_t(const char *, size_t)>([](const char *p, size_t) { return std::strlen(p); });
  imports["__strcpy_chk"] = MakeBridge<char *(char *, const char *, size_t)>([](char *a, const char *b, size_t) { return std::strcpy(a, b); });
  imports["__strcat_chk"] = MakeBridge<char *(char *, const char *, size_t)>([](char *a, const char *b, size_t) { return std::strcat(a, b); });
  imports["__strchr_chk"] = MakeBridge<char *(char *, int, size_t)>([](char *p, int c, size_t) { return std::strchr(p, c); });
  imports["__strrchr_chk"] = MakeBridge<char *(char *, int, size_t)>([](char *p, int c, size_t) { return std::strrchr(p, c); });
  imports["__memcpy_chk"] = MakeBridge<void *(void *, const void *, size_t, size_t)>([](void *a, const void *b, size_t n, size_t) { return std::memcpy(a, b, n); });
  imports["__memset_chk"] = MakeBridge<void *(void *, int, size_t, size_t)>([](void *a, int c, size_t n, size_t) { return std::memset(a, c, n); });
  BIND(atoi, int(const char *)); BIND(atol, long(const char *)); BIND(atof, double(const char *));
  BIND(strtod, double(const char *, char **)); BIND(strtof, float(const char *, char **));
  BIND(strtol, long(const char *, char **, int)); BIND(strtoll, long long(const char *, char **, int));
  BIND(strtoul, unsigned long(const char *, char **, int)); BIND(strtoull, unsigned long long(const char *, char **, int));
  BIND(getenv, char *(const char *)); BIND(rand, int()); BIND(srand, void(unsigned));
  BIND(abort, void()); BIND(exit, void(int)); BIND(time, time_t(time_t *)); BIND(usleep, int(useconds_t));
  BIND(clock_gettime, int(clockid_t, timespec *)); BIND(nanosleep, int(const timespec *, timespec *));
  imports["gettimeofday"] = MakeBridge<int(timeval *, void *)>([](timeval *t, void *) { return gettimeofday(t, nullptr); });
  BIND(getpid, pid_t()); BIND(strerror, char *(int)); BIND(setlocale, char *(int, const char *));

#define MATH1(n) imports[#n] = MakeBridge<double(double)>([](double x) { return std::n(x); }); \
  imports[#n "f"] = MakeBridge<float(float)>([](float x) { return std::n(x); })
  MATH1(sin); MATH1(cos); MATH1(tan); MATH1(acos); MATH1(asin); MATH1(sqrt);
  MATH1(exp); MATH1(log);
#undef MATH1
  BIND(exp2f, float(float)); BIND(log10f, float(float));
  BIND(atan2, double(double, double)); BIND(atan2f, float(float, float));
  BIND(pow, double(double, double)); BIND(powf, float(float, float));
  BIND(fmod, double(double, double)); BIND(fmodf, float(float, float));
  BIND(ldexpf, float(float, int)); BIND(frexp, double(double, int *)); BIND(frexpf, float(float, int *));
  BIND(modf, double(double, double *));
  BIND(sincos, void(double, double *, double *)); BIND(sincosf, void(float, float *, float *));
  imports["arc4random"] = MakeBridge<uint32_t()>([] { static std::random_device r; return uint32_t(r()); });

  // Locales: the game only ever gets the C locale.
  static int c_locale;
  imports["newlocale"] = MakeBridge<void *(int, const char *, void *)>([](int, const char *, void *) { return static_cast<void *>(&c_locale); });
  imports["uselocale"] = MakeBridge<void *(void *)>([](void *) { return static_cast<void *>(&c_locale); });
  imports["freelocale"] = MakeBridge<void(void *)>([](void *) {});
  imports["localeconv"] = MakeBridge<void *()>([] { return static_cast<void *>(localeconv()); });
#define WIDE(n) imports[#n "_l"] = MakeBridge<int(wint_t, void *)>([](wint_t c, void *) { return int(n(c)); })
  WIDE(iswalpha); WIDE(iswblank); WIDE(iswcntrl); WIDE(iswdigit); WIDE(iswlower); WIDE(iswprint);
  WIDE(iswpunct); WIDE(iswspace); WIDE(iswupper); WIDE(iswxdigit); WIDE(towlower); WIDE(towupper);
#undef WIDE
  BIND(btowc, wint_t(int)); BIND(wctob, int(wint_t)); BIND(wcslen, size_t(const wchar_t *));
  BIND(mbrlen, size_t(const char *, size_t, mbstate_t *));
  BIND(mbrtowc, size_t(wchar_t *, const char *, size_t, mbstate_t *));
  BIND(mbtowc, int(wchar_t *, const char *, size_t));
  BIND(wcrtomb, size_t(char *, wchar_t, mbstate_t *));
  BIND(mbsrtowcs, size_t(wchar_t *, const char **, size_t, mbstate_t *));
  BIND(mbsnrtowcs, size_t(wchar_t *, const char **, size_t, size_t, mbstate_t *));
  BIND(wcsnrtombs, size_t(char *, const wchar_t **, size_t, size_t, mbstate_t *));
  imports["wmemchr"] = MakeBridge<const wchar_t *(const wchar_t *, wchar_t, size_t)>(
      [](const wchar_t *p, wchar_t c, size_t n) { return static_cast<const wchar_t *>(std::wmemchr(p, c, n)); });
  BIND(wmemcmp, int(const wchar_t *, const wchar_t *, size_t));
  imports["strcoll_l"] = MakeBridge<int(const char *, const char *, void *)>([](const char *a, const char *b, void *) { return std::strcmp(a, b); });
  imports["strxfrm_l"] = MakeBridge<size_t(char *, const char *, size_t, void *)>([](char *a, const char *b, size_t n, void *) { return std::strxfrm(a, b, n); });
  imports["wcscoll_l"] = MakeBridge<int(const wchar_t *, const wchar_t *, void *)>([](const wchar_t *a, const wchar_t *b, void *) { return std::wcscmp(a, b); });
  imports["wcsxfrm_l"] = MakeBridge<size_t(wchar_t *, const wchar_t *, size_t, void *)>([](wchar_t *a, const wchar_t *b, size_t n, void *) { return std::wcsxfrm(a, b, n); });

  imports["__errno"] = MakeBridge<int *()>([] { return &errno; });
  imports["__stack_chk_fail"] = MakeBridge<void()>([] { std::fputs("vibehunt: guest stack check failed\n", stderr); std::abort(); });
  imports["__system_property_get"] = MakeBridge<int(const char *, char *)>([](const char *, char *value) { *value = 0; return 0; });
  imports["android_set_abort_message"] = MakeBridge<void(const char *)>([](const char *m) { std::fprintf(stderr, "abort: %s\n", m ? m : ""); });
  imports["getauxval"] = MakeBridge<uint64_t(uint64_t)>([](uint64_t) { return uint64_t(0); });  // no optional CPU features
  imports["sysconf"] = MakeBridge<long(int)>([](int name) -> long {
    if (name == 39 || name == 40) return sysconf(_SC_PAGESIZE);
    if (name == 96 || name == 97) return sysconf(_SC_NPROCESSORS_ONLN);
    errno = EINVAL;
    return -1;
  });
  imports["syscall"] = MakeBridge<long(long)>([](long number) -> long {
    if (number == 178) return syscall(SYS_gettid);
    std::fprintf(stderr, "vibehunt: unhandled guest syscall %ld\n", number);
    errno = ENOSYS;
    return -1;
  });

  imports["fopen"] = MakeBridge<void *(const char *, const char *)>([](const char *p, const char *m) { return static_cast<void *>(std::fopen(p, m)); });
  imports["fclose"] = MakeBridge<int(void *)>([](void *f) { return std::fclose(File(f)); });
  imports["fflush"] = MakeBridge<int(void *)>([](void *f) { return std::fflush(f ? File(f) : nullptr); });
  imports["ferror"] = MakeBridge<int(void *)>([](void *f) { return std::ferror(File(f)); });
  imports["fread"] = MakeBridge<size_t(void *, size_t, size_t, void *)>([](void *p, size_t s, size_t n, void *f) { return std::fread(p, s, n, File(f)); });
  imports["fwrite"] = MakeBridge<size_t(const void *, size_t, size_t, void *)>([](const void *p, size_t s, size_t n, void *f) { return std::fwrite(p, s, n, File(f)); });
  imports["fputc"] = MakeBridge<int(int, void *)>([](int c, void *f) { return std::fputc(c, File(f)); });
  imports["fputs"] = MakeBridge<int(const char *, void *)>([](const char *s, void *f) { return std::fputs(s, File(f)); });
  imports["getc"] = MakeBridge<int(void *)>([](void *f) { return std::getc(File(f)); });
  imports["ungetc"] = MakeBridge<int(int, void *)>([](int c, void *f) { return std::ungetc(c, File(f)); });
  imports["fseek"] = MakeBridge<int(void *, long, int)>([](void *f, long o, int w) { return std::fseek(File(f), o, w); });
  imports["fseeko"] = imports["fseek"];
  imports["ftell"] = MakeBridge<long(void *)>([](void *f) { return std::ftell(File(f)); });
  imports["ftello"] = imports["ftell"];
  BIND(puts, int(const char *)); BIND(putchar, int(int)); BIND(remove, int(const char *));
  BIND(rename, int(const char *, const char *)); BIND(mkdir, int(const char *, mode_t));
  imports["open"] = MakeBridge<int(const char *, int, int)>([](const char *p, int f, int m) { return open(p, OpenFlags(f), m); });
  BIND(close, int(int)); BIND(read, ssize_t(int, void *, size_t)); BIND(write, ssize_t(int, const void *, size_t));
  BIND(lseek, off_t(int, off_t, int));
  BIND(mmap, void *(void *, size_t, int, int, int, off_t)); BIND(munmap, int(void *, size_t));
  imports["stat"] = MakeBridge<int(const char *, GuestStat *)>([](const char *p, GuestStat *g) { struct stat h; return Convert(stat(p, &h), h, g); });
  imports["fstat"] = MakeBridge<int(int, GuestStat *)>([](int fd, GuestStat *g) { struct stat h; return Convert(fstat(fd, &h), h, g); });
  imports["opendir"] = MakeBridge<void *(const char *)>([](const char *p) { return static_cast<void *>(opendir(p)); });
  imports["readdir"] = MakeBridge<void *(void *)>([](void *d) { return static_cast<void *>(readdir(static_cast<DIR *>(d))); });
  imports["closedir"] = MakeBridge<int(void *)>([](void *d) { return closedir(static_cast<DIR *>(d)); });
}
}  // namespace hunt
