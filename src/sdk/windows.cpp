#define WIN32_LEAN_AND_MEAN
#include "AsulRegistryManager/RegistryManager.h"
#include <windows.h>

#include <ktmw32.h>
#include <stdexcept>

namespace asul {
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
Value readValue(const Entry &e, HANDLE tx = nullptr) {
  Key key;
  const auto access = KEY_QUERY_VALUE | KEY_WOW64_64KEY;
  LONG result = tx ? RegOpenKeyTransactedA(HKEY_LOCAL_MACHINE, e.key.c_str(), 0,
                                           access, &key.handle, tx, nullptr)
                   : RegOpenKeyExA(HKEY_LOCAL_MACHINE, e.key.c_str(), 0, access,
                                   &key.handle);
  if (missing(result))
    return {};
  check(result, "Read " + e.id);
  DWORD type{}, bytes = sizeof(DWORD), value{};
  result = RegQueryValueExA(key.handle, e.name.c_str(), nullptr, &type,
                            reinterpret_cast<BYTE *>(&value), &bytes);
  if (missing(result))
    return {};
  check(result, "Query " + e.id);
  if (type != REG_DWORD || bytes != sizeof(DWORD))
    throw std::runtime_error("Expected REG_DWORD: " + e.id);
  return value;
}
class WindowsStore final : public Store {
public:
  Value read(Setting s) const override { return readValue(describe(s)); }
  void commit(const std::vector<Change> &changes) override {
    Transaction tx;
    if (tx.handle == INVALID_HANDLE_VALUE)
      check(GetLastError(), "Create registry transaction");
    for (const auto &change : changes) {
      const auto &e = describe(change.setting);
      if (readValue(e, tx.handle) != change.before)
        throw std::runtime_error("Setting changed; preview again: " + e.id);
      if (change.before == change.after)
        continue;
      Key key;
      const auto access = KEY_SET_VALUE | KEY_WOW64_64KEY;
      if (change.after) {
        check(RegCreateKeyTransactedA(HKEY_LOCAL_MACHINE, e.key.c_str(), 0,
                                      nullptr, 0, access, nullptr, &key.handle,
                                      nullptr, tx.handle, nullptr),
              "Open for writing " + e.id);
        DWORD value = *change.after;
        check(RegSetValueExA(key.handle, e.name.c_str(), 0, REG_DWORD,
                             reinterpret_cast<const BYTE *>(&value),
                             sizeof(value)),
              "Write " + e.id);
      } else {
        check(RegOpenKeyTransactedA(HKEY_LOCAL_MACHINE, e.key.c_str(), 0,
                                    access, &key.handle, tx.handle, nullptr),
              "Open for reset " + e.id);
        check(RegDeleteValueA(key.handle, e.name.c_str()), "Reset " + e.id);
      }
    }
    if (!CommitTransaction(tx.handle))
      check(GetLastError(), "Commit registry changes");
  }
};
} // namespace
Store &windowsStore() {
  static WindowsStore store;
  return store;
}
} // namespace asul

