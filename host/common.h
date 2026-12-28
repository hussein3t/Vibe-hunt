#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "bridge.h"
#include "runtime.h"

namespace hunt {
using Bridge = std::function<void(State &)>;
using Imports = std::map<std::string, Bridge>;
extern recomp::Runtime runtime;
// Run a guest function on the calling host thread and return X0.
uint64_t CallGuest(addr_t address, uint64_t x0 = 0, uint64_t x1 = 0, uint64_t x2 = 0,
                   uint64_t x3 = 0, uint64_t x4 = 0);
// Address of a function the library exports, or 0.
addr_t Export(const std::string &name);
// Call the start-up functions that Android's Java side would call.
void StartApp();
void AddLibc(Imports &);
void AddThreads(Imports &);
// Address of a guest data import such as __sF, or 0 if unknown.
addr_t DataImport(const std::string &name);
}  // namespace hunt
