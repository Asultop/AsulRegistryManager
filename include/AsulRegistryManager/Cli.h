#pragma once
#include "RegistryManager.h"
namespace asul {
// When supplied, the first profile is the default for --apply.
int runCLI(int argc, wchar_t **argv, const std::vector<Profile> &profiles = {});
int runCLI(int argc, char **argv, const std::vector<Profile> &profiles = {});
} // namespace asul
