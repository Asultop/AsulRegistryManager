#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace asul {
enum class Setting {
  Capture,
  Peers,
  CacheSize,
  CacheAge,
  StorageSense,
  Cadence,
  TemporaryFiles,
  Downloads,
  EdgeStartup,
  EdgeBackground
};
enum class OptionFlag : unsigned {
  Gaming = 1,
  Network = 2,
  Storage = 4,
  Browser = 8,
  All = 15
};
constexpr OptionFlag operator|(OptionFlag a, OptionFlag b) {
  return static_cast<OptionFlag>(static_cast<unsigned>(a) |
                                 static_cast<unsigned>(b));
}
enum class Mode { DryRun, Apply };
using Value = std::optional<std::uint32_t>; // nullopt = unconfigured (delete
                                            // this value only)
struct Choice {
  std::uint32_t value;
  std::string label;
};
struct Entry {
  Setting setting;
  OptionFlag flag;
  std::string id, displayName, detail, key, name, source;
  std::vector<Choice> choices;
};
const Entry &describe(Setting setting);
Setting identify(const std::string &id);
std::vector<Setting> list(OptionFlag flags = OptionFlag::All);
std::string groupName(OptionFlag flag);
struct Edit {
  Setting setting;
  Value value;
};
struct Change {
  Setting setting;
  Value before, after;
};
struct Profile {
  std::string name, detail;
  std::vector<Edit> edits;
};
class Store {
public:
  virtual ~Store() = default;
  virtual Value read(Setting) const = 0;
  // Commit atomically, checking the expected old values.
  virtual void commit(const std::vector<Change> &) = 0;
};
class RegistryManager {
public:
  explicit RegistryManager(Store &store) : store_(store) {}
  Value get(Setting setting) const;
  std::vector<Change> run(const std::vector<Edit> &edits,
                          Mode mode = Mode::DryRun) const;
  void applyPreview(const std::vector<Change> &preview) const;

private:
  Store &store_;
};
Store &windowsStore();
} // namespace asul
