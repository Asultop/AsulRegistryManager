#include "AsulRegistryManager/RegistryManager.h"
#include <algorithm>
#include <set>
#include <stdexcept>
namespace asul {
namespace {
void validate(Setting setting, Value v, std::set<Setting> &seen) {
  const auto &e = describe(setting);
  if (!seen.insert(setting).second)
    throw std::invalid_argument("Duplicate edit: " + e.id);
  if (v && std::none_of(e.choices.begin(), e.choices.end(),
                        [&](const Choice &c) { return c.value == *v; }))
    throw std::invalid_argument("Unsupported value for " + e.id);
}
} // namespace
Value RegistryManager::get(Setting s) const {
  describe(s);
  return store_.read(s);
}
std::vector<Change> RegistryManager::run(const std::vector<Edit> &edits,
                                         Mode mode) const {
  std::set<Setting> seen;
  std::vector<Change> plan;
  for (const auto &e : edits) {
    validate(e.setting, e.value, seen);
    plan.push_back({e.setting, store_.read(e.setting), e.value});
  }
  if (mode == Mode::Apply)
    store_.commit(plan);
  return plan;
}
void RegistryManager::applyPreview(const std::vector<Change> &plan) const {
  std::set<Setting> seen;
  for (const auto &c : plan)
    validate(c.setting, c.after, seen);
  store_.commit(plan);
}
} // namespace asul
