#define WIN32_LEAN_AND_MEAN
#include "AsulRegistryManager/PerfOptions.h"
#include "AsulRegistryManager/RegistryManager.h"
#include <algorithm>
#include <filesystem>
#include <windows.h>

#include <ktmw32.h>
#include <stdexcept>

namespace asul {
void validatePerfValue(PerfField field, Value value);
namespace {
struct Key {
  HKEY handle{};
  ~Key() {
    if (handle)
      RegCloseKey(handle);
  }
};
struct Transaction {
  HANDLE handle = CreateTransaction(nullptr, nullptr, 0, 0, 0, 0, nullptr);
  ~Transaction() {
    if (handle != INVALID_HANDLE_VALUE)
      CloseHandle(handle);
  }
};
void check(LONG status, const std::string &action) {
  if (status != ERROR_SUCCESS)
    throw std::runtime_error(
        action + " (Win32 " + std::to_string(status) + ")" +
        (status == ERROR_ACCESS_DENIED ? "; administrator permissions required"
                                       : ""));
}
bool missing(LONG status) {
  return status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
}
struct Address {
  std::wstring key, name;
  std::string id;
};
Address address(const std::string &path, const std::string &name) {
  return {std::filesystem::u8path(path).wstring(),
          std::wstring(name.begin(), name.end()), path + "/" + name};
}
Address address(Setting s) {
  const auto &e = describe(s);
  return address(e.key, e.name);
}
Address address(const PerfTarget &t) {
  return address(perfKey(t.image), fieldName(t.field));
}
Value readValue(const Address &e, HANDLE tx = nullptr) {
  Key key;
  const auto access = KEY_QUERY_VALUE | KEY_WOW64_64KEY;
  LONG result = tx ? RegOpenKeyTransactedW(HKEY_LOCAL_MACHINE, e.key.c_str(), 0,
                                           access, &key.handle, tx, nullptr)
                   : RegOpenKeyExW(HKEY_LOCAL_MACHINE, e.key.c_str(), 0, access,
                                   &key.handle);
  if (missing(result))
    return {};
  check(result, "Read " + e.id);
  DWORD type{}, bytes = sizeof(DWORD), value{};
  result = RegQueryValueExW(key.handle, e.name.c_str(), nullptr, &type,
                            reinterpret_cast<BYTE *>(&value), &bytes);
  if (missing(result))
    return {};
  check(result, "Query " + e.id);
  if (type != REG_DWORD || bytes != sizeof(DWORD))
    throw std::runtime_error("Expected REG_DWORD: " + e.id);
  return value;
}
void writeChecked(const Address &e, Value before, Value after, HANDLE tx) {
  if (readValue(e, tx) != before)
    throw std::runtime_error("Setting changed; preview again: " + e.id);
  if (before == after)
    return;
  Key key;
  const auto access = KEY_SET_VALUE | KEY_WOW64_64KEY;
  if (after) {
    check(RegCreateKeyTransactedW(HKEY_LOCAL_MACHINE, e.key.c_str(), 0, nullptr,
                                  0, access, nullptr, &key.handle, nullptr, tx,
                                  nullptr),
          "Open for writing " + e.id);
    DWORD value = *after;
    check(RegSetValueExW(key.handle, e.name.c_str(), 0, REG_DWORD,
                         reinterpret_cast<const BYTE *>(&value), sizeof(value)),
          "Write " + e.id);
  } else {
    check(RegOpenKeyTransactedW(HKEY_LOCAL_MACHINE, e.key.c_str(), 0, access,
                                &key.handle, tx, nullptr),
          "Open for reset " + e.id);
    check(RegDeleteValueW(key.handle, e.name.c_str()), "Reset " + e.id);
  }
}
template <class F> void transact(F write) {
  Transaction tx;
  if (tx.handle == INVALID_HANDLE_VALUE)
    check(GetLastError(), "Create registry transaction");
  write(tx.handle);
  if (!CommitTransaction(tx.handle))
    check(GetLastError(), "Commit registry changes");
}
class WindowsStore final : public Store {
public:
  Value read(Setting s) const override { return readValue(address(s)); }
  void commit(const std::vector<Change> &changes) override {
    transact([&](HANDLE tx) {
      for (const auto &c : changes)
        writeChecked(address(c.setting), c.before, c.after, tx);
    });
  }
};
} // namespace
Value readPerf(const PerfTarget &t) { return readValue(address(t)); }
void applyPerf(const PerfChange &c) {
  validatePerfValue(c.target.field, c.after);
  auto e = address(c.target);
  transact([&](HANDLE tx) { writeChecked(e, c.before, c.after, tx); });
}
std::vector<std::string> scanImages() {
  Key root;
  auto status = RegOpenKeyExW(
      HKEY_LOCAL_MACHINE, std::filesystem::u8path(ifeoRoot).c_str(), 0,
      KEY_ENUMERATE_SUB_KEYS | KEY_WOW64_64KEY, &root.handle);
  if (missing(status))
    return {};
  check(status, "Scan IFEO");
  std::vector<std::string> images;
  for (DWORD index = 0;; ++index) {
    wchar_t name[256];
    DWORD size = 256;
    status = RegEnumKeyExW(root.handle, index, name, &size, nullptr, nullptr,
                           nullptr, nullptr);
    if (status == ERROR_NO_MORE_ITEMS)
      break;
    check(status, "Enumerate IFEO");
    auto image = std::filesystem::path(std::wstring(name, size)).u8string();
    try {
      perfKey(image);
    } catch (const std::invalid_argument &) {
      continue;
    }
    images.push_back(image);
  }
  std::sort(images.begin(), images.end());
  return images;
}
Store &windowsStore() {
  static WindowsStore store;
  return store;
}
} // namespace asul
