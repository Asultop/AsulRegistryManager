#pragma once
#include "RegistryManager.h"
namespace asul {
inline constexpr char ifeoRoot[] =
    R"(SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options)";
enum class PerfField { CpuPriorityClass, IoPriority };
struct PerfTarget {
  std::string image;
  PerfField field;
};
struct PerfChange {
  PerfTarget target;
  Value before, after;
};
const char *fieldName(PerfField field);
const std::vector<Choice> &perfChoices(PerfField field);
std::string perfKey(const std::string &image);
std::vector<std::string> scanImages();
Value readPerf(const PerfTarget &target);
PerfChange previewPerf(const PerfTarget &target, Value desired);
void applyPerf(const PerfChange &preview);
} // namespace asul
