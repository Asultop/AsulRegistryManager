#include "AsulRegistryManager/PerfOptions.h"
#include <algorithm>
#include <filesystem>
#include <stdexcept>
namespace asul {
const char *fieldName(PerfField f) {
  switch (f) {
  case PerfField::CpuPriorityClass:
    return "CpuPriorityClass";
  case PerfField::IoPriority:
    return "IoPriority";
  }
  throw std::invalid_argument("Unknown PerfOptions field");
}
const std::vector<Choice> &perfChoices(PerfField f) {
  static const std::vector<Choice> cpu = {{1, "空闲"}, {5, "低于正常"},
                                          {2, "正常"}, {6, "高于正常"},
                                          {3, "高"},   {4, "实时"}};
  static const std::vector<Choice> io = {{0, "很低"}, {1, "低"}, {2, "正常"}, {3, "高（原始值）"}};
  fieldName(f);
  return f == PerfField::CpuPriorityClass ? cpu : io;
}
std::string perfKey(const std::string &image) {
  if (image.size() <= 4 ||
      image.find_first_of(R"(\/:*?"<>|)") != std::string::npos ||
      std::any_of(image.begin(), image.end(),
                  [](unsigned char c) { return c < 32; }))
    throw std::invalid_argument(
        "Expected an executable basename, e.g. example.exe");
  auto suffix = image.substr(image.size() - 4);
  for (auto &c : suffix)
    if (c >= 'A' && c <= 'Z')
      c += 32;
  if (suffix != ".exe" || std::filesystem::u8path(image).native().size() > 255)
    throw std::invalid_argument("Invalid executable basename");
  return std::string(ifeoRoot) + "\\" + image + "\\PerfOptions";
}
void validatePerfValue(PerfField field, Value value) {
  const auto &choices = perfChoices(field);
  if (value && std::none_of(choices.begin(), choices.end(),
                            [&](const auto &c) { return c.value == *value; }))
    throw std::invalid_argument("Unsupported priority value");
}
PerfChange previewPerf(const PerfTarget &target, Value desired) {
  validatePerfValue(target.field, desired);
  return {target, readPerf(target), desired};
}
} // namespace asul
