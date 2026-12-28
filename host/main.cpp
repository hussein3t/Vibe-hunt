// Load libMyGame.so at a fixed address, bind its imports and run its initializers.
#include <elf.h>
#include <sys/mman.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <vector>

#include "common.h"
#include "jni.h"

extern const recomp::Trace kTraces[];
extern const size_t kTraceCount;

namespace hunt {
void AddAssets(Imports &);
recomp::Runtime runtime;

namespace {
constexpr addr_t kBase = 0x80000000;     // must match the translation bias
constexpr addr_t kImports = 0x70000000;  // never mapped: calls here are host bridges
constexpr addr_t kReturn = 0x1000;       // link register of an outermost guest call
constexpr size_t kStack = 8u << 20;

struct Thread {
  std::vector<uint8_t> stack = std::vector<uint8_t>(kStack);
  alignas(16) uint8_t tls[1024] = {};
  Thread() { *reinterpret_cast<uint64_t *>(tls + 0x28) = 0x5a17c0de0badf00d; }  // stack guard
};

[[noreturn]] void Die(const std::string &why) {
  std::fprintf(stderr, "vibehunt: %s\n", why.c_str());
  std::exit(1);
}
}  // namespace

namespace {
std::map<std::string, addr_t> exports;
}

addr_t Export(const std::string &name) {
  const auto found = exports.find(name);
  return found == exports.end() ? 0 : found->second;
}

uint64_t CallGuest(addr_t address, uint64_t x0, uint64_t x1, uint64_t x2, uint64_t x3, uint64_t x4) {
  thread_local std::unique_ptr<Thread> thread = std::make_unique<Thread>();
  auto state = std::make_unique<State>();
  std::memset(state.get(), 0, sizeof(State));
  auto *outer = recomp::CurrentExecutionState();
  state->gpr.sp.qword = outer ? (outer->gpr.sp.qword - 4096) & ~uint64_t(15)
                              : (reinterpret_cast<addr_t>(thread->stack.data()) + kStack - 64) & ~uint64_t(15);
  state->sr.tpidr_el0.qword = reinterpret_cast<addr_t>(thread->tls);
  state->gpr.x0.qword = x0;
  state->gpr.x1.qword = x1;
  state->gpr.x2.qword = x2;
  state->gpr.x3.qword = x3;
  state->gpr.x4.qword = x4;
  state->gpr.x30.qword = kReturn;
  runtime.Run(*state, address);
  return state->gpr.x0.qword;
}
}  // namespace hunt

int main(int argc, char **argv) {
  using namespace hunt;
  if (argc != 2) Die("usage: vibehunt path/to/libMyGame.so");
  std::ifstream in(argv[1], std::ios::binary);
  std::vector<char> file((std::istreambuf_iterator<char>(in)), {});
  if (file.size() < sizeof(Elf64_Ehdr)) Die("cannot read the library");
  const auto *header = reinterpret_cast<const Elf64_Ehdr *>(file.data());
  const auto *program = reinterpret_cast<const Elf64_Phdr *>(file.data() + header->e_phoff);

  size_t size = 0;
  for (int i = 0; i < header->e_phnum; ++i)
    if (program[i].p_type == PT_LOAD) size = std::max<size_t>(size, program[i].p_vaddr + program[i].p_memsz);
  if (mmap(reinterpret_cast<void *>(kBase), size, PROT_READ | PROT_WRITE,
           MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != reinterpret_cast<void *>(kBase))
    Die("cannot map the library at its fixed address");
  const Elf64_Dyn *dynamic = nullptr;
  for (int i = 0; i < header->e_phnum; ++i) {
    const auto &p = program[i];
    if (p.p_type == PT_LOAD) std::memcpy(reinterpret_cast<void *>(kBase + p.p_vaddr), file.data() + p.p_offset, p.p_filesz);
    if (p.p_type == PT_DYNAMIC) dynamic = reinterpret_cast<const Elf64_Dyn *>(kBase + p.p_vaddr);
  }
  if (!dynamic) Die("no dynamic section");
  std::map<int64_t, uint64_t> tag;
  for (auto *d = dynamic; d->d_tag != DT_NULL; ++d) tag[d->d_tag] = d->d_un.d_val;

  Imports imports;
  AddLibc(imports);
  AddThreads(imports);
  AddJni(imports);
  AddAssets(imports);
  const auto *symbols = reinterpret_cast<const Elf64_Sym *>(kBase + tag[DT_SYMTAB]);
  const auto *strings = reinterpret_cast<const char *>(kBase + tag[DT_STRTAB]);
  std::map<std::string, addr_t> bound;
  size_t missing = 0;
  auto resolve = [&](uint32_t index) -> addr_t {
    const auto &symbol = symbols[index];
    if (symbol.st_shndx != SHN_UNDEF) return kBase + symbol.st_value;
    const std::string name = strings + symbol.st_name;
    if (auto at = DataImport(name)) return at;
    if (auto found = bound.find(name); found != bound.end()) return found->second;
    if (ELF64_ST_BIND(symbol.st_info) == STB_WEAK && !imports.count(name)) return 0;
    const addr_t at = kImports + 8 * bound.size();
    if (auto host = imports.find(name); host != imports.end()) {
      runtime.AddImport(at, host->second);
    } else {
      ++missing;
      runtime.AddImport(at, [name](State &s) {
        std::fprintf(stderr, "vibehunt: missing import %s (called from %#llx)\n", name.c_str(),
                     static_cast<unsigned long long>(s.gpr.x30.qword));
        std::exit(2);
      });
    }
    return bound[name] = at;
  };
  auto relocate = [&](uint64_t table, uint64_t bytes) {
    const auto *r = reinterpret_cast<const Elf64_Rela *>(kBase + table);
    for (size_t i = 0; i < bytes / sizeof(*r); ++i) {
      auto *where = reinterpret_cast<uint64_t *>(kBase + r[i].r_offset);
      switch (ELF64_R_TYPE(r[i].r_info)) {
        case R_AARCH64_RELATIVE: *where = kBase + r[i].r_addend; break;
        case R_AARCH64_ABS64:
        case R_AARCH64_GLOB_DAT:
        case R_AARCH64_JUMP_SLOT: {
          const addr_t value = resolve(ELF64_R_SYM(r[i].r_info));
          *where = value ? value + r[i].r_addend : 0;
          break;
        }
        default: Die("unknown relocation type " + std::to_string(ELF64_R_TYPE(r[i].r_info)));
      }
    }
  };
  const auto *sections = reinterpret_cast<const Elf64_Shdr *>(file.data() + header->e_shoff);
  for (int i = 0; i < header->e_shnum; ++i) {
    if (sections[i].sh_type != SHT_DYNSYM) continue;
    for (size_t n = 0; n < sections[i].sh_size / sizeof(Elf64_Sym); ++n)
      if (symbols[n].st_shndx != SHN_UNDEF && symbols[n].st_value) exports[strings + symbols[n].st_name] = kBase + symbols[n].st_value;
  }
  relocate(tag[DT_RELA], tag[DT_RELASZ]);
  relocate(tag[DT_JMPREL], tag[DT_PLTRELSZ]);
  runtime.AddTraces(kTraces, kTraceCount);
  std::fprintf(stderr, "vibehunt: %zu functions, %zu function imports (%zu not provided yet)\n",
               kTraceCount, bound.size(), missing);

  const auto *init = reinterpret_cast<const uint64_t *>(kBase + tag[DT_INIT_ARRAY]);
  const size_t count = tag[DT_INIT_ARRAYSZ] / 8;
  for (size_t i = 0; i < count; ++i)
    if (init[i] && init[i] != ~uint64_t(0)) CallGuest(init[i]);
  std::fprintf(stderr, "vibehunt: ran %zu initializers\n", count);
  StartApp();
  return 0;
}
