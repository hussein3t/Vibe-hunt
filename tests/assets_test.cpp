// Host-side test for host/assets.cpp using temporary made-up files.
#include <unistd.h>

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "common.h"

namespace hunt {
recomp::Runtime runtime;
uint64_t CallGuest(addr_t, uint64_t, uint64_t, uint64_t) { return 0; }
void AddAssets(Imports &);
}  // namespace hunt

namespace {

namespace fs = std::filesystem;

uint64_t Invoke(const hunt::Imports &imports, const char *name,
                uint64_t x0 = 0, uint64_t x1 = 0, uint64_t x2 = 0) {
  auto it = imports.find(name);
  assert(it != imports.end());
  State s{};
  s.gpr.x0.qword = x0;
  s.gpr.x1.qword = x1;
  s.gpr.x2.qword = x2;
  it->second(s);
  return s.gpr.x0.qword;
}

void WriteFile(const fs::path &path, const std::string &content) {
  fs::create_directories(path.parent_path());
  std::ofstream out(path, std::ios::binary);
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  assert(out.good());
}

}  // namespace

int main() {
  char tmpl[] = "/tmp/vibehunt_assets_test_XXXXXX";
  char *base_cstr = mkdtemp(tmpl);
  assert(base_cstr != nullptr);
  fs::path base(base_cstr);
  fs::path assets = base / "assets";
  fs::path outside = base / "secret.txt";

  WriteFile(assets / "hello.txt", "Hello, Big Hunter!");
  WriteFile(assets / "b.bin", "12345");
  WriteFile(assets / "sub" / "nested.txt", "nested data");
  WriteFile(outside, "top secret");

  std::error_code ec;
  fs::create_symlink(outside, assets / "escape.txt", ec);
  const bool have_symlink = !ec;

  hunt::Imports imports;
  hunt::AddAssets(imports);

  // Unset VIBEHUNT_ASSETS rejects opens.
  unsetenv("VIBEHUNT_ASSETS");
  uint64_t mgr = Invoke(imports, "AAssetManager_fromJava", 0, 0);
  assert(mgr != 0);
  assert(Invoke(imports, "AAssetManager_open", mgr,
                reinterpret_cast<uint64_t>("hello.txt"), 0) == 0);
  assert(Invoke(imports, "AAssetManager_openDir", mgr,
                reinterpret_cast<uint64_t>("")) == 0);

  setenv("VIBEHUNT_ASSETS", assets.c_str(), 1);

  // Traversal, absolute paths, directories, and missing files are rejected.
  assert(Invoke(imports, "AAssetManager_open", mgr,
                reinterpret_cast<uint64_t>("../secret.txt"), 0) == 0);
  assert(Invoke(imports, "AAssetManager_open", mgr,
                reinterpret_cast<uint64_t>("sub/../../secret.txt"), 0) == 0);
  assert(Invoke(imports, "AAssetManager_open", mgr,
                reinterpret_cast<uint64_t>(outside.c_str()), 0) == 0);
  assert(Invoke(imports, "AAssetManager_open", mgr,
                reinterpret_cast<uint64_t>("sub"), 0) == 0);
  assert(Invoke(imports, "AAssetManager_open", mgr,
                reinterpret_cast<uint64_t>("missing.txt"), 0) == 0);
  assert(Invoke(imports, "AAssetManager_open", mgr,
                reinterpret_cast<uint64_t>(""), 0) == 0);
  if (have_symlink) {
    assert(Invoke(imports, "AAssetManager_open", mgr,
                  reinterpret_cast<uint64_t>("escape.txt"), 0) == 0);
  }

  // Open, length, partial read, EOF, and descriptor independence.
  const std::string expected = "Hello, Big Hunter!";
  uint64_t asset = Invoke(imports, "AAssetManager_open", mgr,
                          reinterpret_cast<uint64_t>("hello.txt"), 0);
  assert(asset != 0);
  assert(static_cast<int64_t>(Invoke(imports, "AAsset_getLength", asset)) ==
         static_cast<int64_t>(expected.size()));

  char buf[64] = {};
  assert(static_cast<int32_t>(Invoke(imports, "AAsset_read", asset,
                                     reinterpret_cast<uint64_t>(buf), 0)) == 0);
  assert(static_cast<int32_t>(Invoke(imports, "AAsset_read", asset, 0, 4)) == -1);
  assert(static_cast<int32_t>(Invoke(imports, "AAsset_read", asset,
                                     reinterpret_cast<uint64_t>(buf), 5)) == 5);
  assert(std::string(buf, 5) == "Hello");

  int64_t start = -1, length = -1;
  int32_t fd = static_cast<int32_t>(Invoke(
      imports, "AAsset_openFileDescriptor", asset,
      reinterpret_cast<uint64_t>(&start), reinterpret_cast<uint64_t>(&length)));
  assert(fd >= 0);
  assert(start == 0);
  assert(length == static_cast<int64_t>(expected.size()));

  char fd_buf[64] = {};
  assert(lseek(fd, 7, SEEK_SET) == 7);
  ssize_t fn = read(fd, fd_buf, 11);
  assert(fn == 11 && std::string(fd_buf, 11) == "Big Hunter!");
  close(fd);

  // Reading via AAsset_read continues from byte 5 regardless of fd seek.
  assert(static_cast<int32_t>(Invoke(imports, "AAsset_read", asset,
                                     reinterpret_cast<uint64_t>(buf + 5), 64)) ==
         static_cast<int32_t>(expected.size() - 5));
  assert(std::string(buf, expected.size()) == expected);
  assert(static_cast<int32_t>(Invoke(imports, "AAsset_read", asset,
                                     reinterpret_cast<uint64_t>(buf), 8)) == 0);
  Invoke(imports, "AAsset_close", asset);
  Invoke(imports, "AAsset_close", 0);

  // Nested file open.
  uint64_t nested = Invoke(imports, "AAssetManager_open", mgr,
                           reinterpret_cast<uint64_t>("sub/nested.txt"), 0);
  assert(nested != 0);
  assert(static_cast<int64_t>(Invoke(imports, "AAsset_getLength", nested)) == 11);
  Invoke(imports, "AAsset_close", nested);

  // Directory listing: files only, sorted; rejects traversal.
  assert(Invoke(imports, "AAssetManager_openDir", mgr,
                reinterpret_cast<uint64_t>("..")) == 0);
  assert(Invoke(imports, "AAssetManager_openDir", mgr,
                reinterpret_cast<uint64_t>("/tmp")) == 0);
  uint64_t dir = Invoke(imports, "AAssetManager_openDir", mgr,
                        reinterpret_cast<uint64_t>(""));
  assert(dir != 0);
  std::vector<std::string> names;
  while (const char *name = reinterpret_cast<const char *>(
             Invoke(imports, "AAssetDir_getNextFileName", dir))) {
    names.emplace_back(name);
  }
  Invoke(imports, "AAssetDir_close", dir);
  Invoke(imports, "AAssetDir_close", 0);
  assert((names == std::vector<std::string>{"b.bin", "hello.txt"}));

  uint64_t subdir = Invoke(imports, "AAssetManager_openDir", mgr,
                           reinterpret_cast<uint64_t>("sub"));
  assert(subdir != 0);
  const char *sub_name = reinterpret_cast<const char *>(
      Invoke(imports, "AAssetDir_getNextFileName", subdir));
  assert(sub_name != nullptr && std::string(sub_name) == "nested.txt");
  assert(Invoke(imports, "AAssetDir_getNextFileName", subdir) == 0);
  Invoke(imports, "AAssetDir_close", subdir);

  fs::remove_all(base, ec);
  std::puts("assets_test: all checks passed");
  return 0;
}
