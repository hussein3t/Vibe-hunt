// Android NDK AAsset / AAssetDir imports backed by a normal host folder
// specified by the VIBEHUNT_ASSETS environment variable.
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "common.h"

namespace hunt {
namespace {

using recomp::MakeBridge;

namespace fs = std::filesystem;

struct FakeAssetManager {
  int dummy = 0;
};

struct FakeAsset {
  int fd = -1;
  int64_t length = 0;
  std::string path;
  ~FakeAsset() {
    if (fd >= 0) close(fd);
  }
};

struct FakeAssetDir {
  std::vector<std::string> files;
  size_t index = 0;
};

FakeAssetManager g_asset_manager;

bool IsInsideRoot(const fs::path &root, const fs::path &candidate) {
  auto root_it = root.begin();
  auto cand_it = candidate.begin();
  for (; root_it != root.end(); ++root_it, ++cand_it) {
    if (cand_it == candidate.end() || *root_it != *cand_it) return false;
  }
  return true;
}

// Resolve `relative` inside VIBEHUNT_ASSETS, rejecting empty/absolute paths
// and any symlink or `..` traversal that leaves the assets root.
bool ResolveAssetPath(const char *relative, bool allow_empty, fs::path &out) {
  if (!relative) return false;
  const char *env = std::getenv("VIBEHUNT_ASSETS");
  if (!env || !*env) return false;

  std::string rel_str(relative);
  if (rel_str.empty()) {
    if (!allow_empty) return false;
  } else if (rel_str[0] == '/') {
    return false;
  }

  std::error_code ec;
  fs::path root = fs::canonical(fs::path(env), ec);
  if (ec || !fs::is_directory(root, ec) || ec) return false;

  fs::path rel_path(rel_str);
  if (rel_path.is_absolute()) return false;
  for (const auto &part : rel_path) {
    if (part == "..") return false;
  }

  fs::path target = rel_str.empty() ? root : fs::canonical(root / rel_path, ec);
  if (ec) return false;
  if (!IsInsideRoot(root, target)) return false;

  out = std::move(target);
  return true;
}

void *AssetManagerFromJava(void * /*env*/, void * /*asset_manager*/) {
  return &g_asset_manager;
}

void *AssetManagerOpen(void * /*mgr*/, const char *filename, int /*mode*/) {
  fs::path target;
  if (!ResolveAssetPath(filename, /*allow_empty=*/false, target)) return nullptr;

  std::error_code ec;
  if (!fs::is_regular_file(target, ec) || ec) return nullptr;

  const std::string path_str = target.string();
  const int fd = open(path_str.c_str(), O_RDONLY);
  if (fd < 0) return nullptr;

  struct stat st {};
  if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
    close(fd);
    return nullptr;
  }

  auto asset = std::make_unique<FakeAsset>();
  asset->fd = fd;
  asset->length = static_cast<int64_t>(st.st_size);
  asset->path = path_str;
  return asset.release();
}

void AssetClose(void *raw) {
  delete static_cast<FakeAsset *>(raw);
}

int64_t AssetGetLength(void *raw) {
  auto *asset = static_cast<FakeAsset *>(raw);
  return asset ? asset->length : 0;
}

int32_t AssetRead(void *raw, void *buf, size_t count) {
  auto *asset = static_cast<FakeAsset *>(raw);
  if (!asset || asset->fd < 0) return -1;
  if (count == 0) return 0;
  if (!buf) return -1;

  const size_t want = std::min<size_t>(count, static_cast<size_t>(INT32_MAX));
  ssize_t n = 0;
  do {
    n = read(asset->fd, buf, want);
  } while (n < 0 && errno == EINTR);
  return n < 0 ? -1 : static_cast<int32_t>(n);
}

int32_t AssetOpenFileDescriptor(void *raw, int64_t *out_start, int64_t *out_length) {
  auto *asset = static_cast<FakeAsset *>(raw);
  if (!asset || asset->path.empty()) return -1;

  // Open an independent descriptor so caller lseek() does not affect AAsset_read().
  const int fd = open(asset->path.c_str(), O_RDONLY);
  if (fd < 0) return -1;

  if (out_start) *out_start = 0;
  if (out_length) *out_length = asset->length;
  return fd;
}

void *AssetManagerOpenDir(void * /*mgr*/, const char *dir_name) {
  fs::path target;
  if (!ResolveAssetPath(dir_name, /*allow_empty=*/true, target)) return nullptr;

  std::error_code ec;
  fs::path root = fs::canonical(fs::path(std::getenv("VIBEHUNT_ASSETS")), ec);
  if (ec || !fs::is_directory(target, ec) || ec) return nullptr;

  auto dir = std::make_unique<FakeAssetDir>();
  for (const auto &entry : fs::directory_iterator(target, ec)) {
    if (ec) break;
    // Android NDK AAssetDir_getNextFileName returns files only (not subdirectories).
    // Also skip any symlink whose target leaves the assets root.
    std::error_code type_ec;
    fs::path resolved = fs::canonical(entry.path(), type_ec);
    if (type_ec || !IsInsideRoot(root, resolved)) continue;
    if (fs::is_regular_file(resolved, type_ec) && !type_ec) {
      dir->files.push_back(entry.path().filename().string());
    }
  }
  if (ec) return nullptr;
  std::sort(dir->files.begin(), dir->files.end());
  return dir.release();
}

const char *AssetDirGetNextFileName(void *raw) {
  auto *dir = static_cast<FakeAssetDir *>(raw);
  if (!dir || dir->index >= dir->files.size()) return nullptr;
  return dir->files[dir->index++].c_str();
}

void AssetDirClose(void *raw) {
  delete static_cast<FakeAssetDir *>(raw);
}

}  // namespace

void AddAssets(Imports &imports) {
  imports["AAssetManager_fromJava"] =
      MakeBridge<void *(void *, void *)>(AssetManagerFromJava);
  imports["AAssetManager_open"] =
      MakeBridge<void *(void *, const char *, int32_t)>(AssetManagerOpen);
  imports["AAssetManager_openDir"] =
      MakeBridge<void *(void *, const char *)>(AssetManagerOpenDir);
  imports["AAsset_close"] = MakeBridge<void(void *)>(AssetClose);
  imports["AAsset_getLength"] = MakeBridge<int64_t(void *)>(AssetGetLength);
  imports["AAsset_openFileDescriptor"] =
      MakeBridge<int32_t(void *, int64_t *, int64_t *)>(AssetOpenFileDescriptor);
  imports["AAsset_read"] =
      MakeBridge<int32_t(void *, void *, size_t)>(AssetRead);
  imports["AAssetDir_close"] = MakeBridge<void(void *)>(AssetDirClose);
  imports["AAssetDir_getNextFileName"] =
      MakeBridge<const char *(void *)>(AssetDirGetNextFileName);
}

}  // namespace hunt
