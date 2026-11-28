#include "AsulRegistryManager/RegistryManager.h"
#include <map>
#include <set>
#include <stdexcept>
using namespace asul;
void require(bool ok) {
  if (!ok)
    throw std::logic_error("Test failed");
}
template <class F> void rejects(F test) {
  try {
    test();
  } catch (const std::runtime_error &) {
    return;
  } catch (const std::invalid_argument &) {
    return;
  }
  throw std::logic_error("Expected rejection");
}
struct MemoryStore : Store {
  std::map<Setting, Value> values;
  int commits = 0;
  Value read(Setting s) const override {
    auto it = values.find(s);
    return it == values.end() ? Value{} : it->second;
  }
  void commit(const std::vector<Change> &changes) override {
    ++commits;
    for (auto &c : changes)
      if (read(c.setting) != c.before)
        throw std::runtime_error("stale");
    for (auto &c : changes)
      values[c.setting] = c.after;
  }
};
int main() {
  MemoryStore mem;
  RegistryManager m(mem);
  using S = Setting;
  std::set<std::string> ids;
  for (auto s : list()) {
    auto &e = describe(s);
    require(ids.insert(e.id).second && identify(e.id) == s &&
            !e.detail.empty() && !e.choices.empty());
    for (auto c : e.choices)
      m.run({{s, c.value}});
  }
  require(list(OptionFlag::Gaming | OptionFlag::Browser).size() == 3);
  require(mem.commits == 0);
  auto plan = m.run({{S::Capture, 0}, {S::Peers, 1}});
  require(!plan.front().before && mem.values.empty());
  m.applyPreview(plan);
  require(m.get(S::Capture) == 0u && m.get(S::Peers) == 1u);
  rejects([&] { m.applyPreview(plan); });
  auto same = m.run({{S::Capture, 0}});
  require(same[0].before == same[0].after);
  m.run({{S::Capture, {}}}, Mode::Apply);
  require(!m.get(S::Capture));
  int count = mem.commits;
  rejects([&] { m.run({{S::Peers, 0}, {S::Peers, 1}}, Mode::Apply); });
  rejects([&] { m.run({{S::Peers, 2}}, Mode::Apply); });
  rejects([&] { identify("arbitrary.path"); });
  require(mem.commits == count);
}

