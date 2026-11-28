#define WIN32_LEAN_AND_MEAN
#include "AsulRegistryManager/Cli.h"
#include "AsulRegistryManager/PerfOptions.h"
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <windows.h>
namespace asul {
namespace {
using Strings = std::vector<std::string>;
std::string quote(const std::string &s) {
  std::string out = "\"";
  const std::string hex = "0123456789abcdef";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += char(c);
    } else if (c < 32) {
      out += "\\u00";
      out += hex[c / 16];
      out += hex[c % 16];
    } else
      out += char(c);
  }
  return out + '"';
}
std::string number(Value v) { return v ? std::to_string(*v) : "null"; }
std::string join(const Strings &items, const std::string &separator) {
  std::ostringstream s;
  for (size_t i = 0; i < items.size(); ++i) {
    if (i)
      s << separator;
    s << items[i];
  }
  return s.str();
}
std::uint32_t parseNumber(const std::string &s) {
  std::uint32_t v{};
  auto parsed = std::from_chars(s.data(), s.data() + s.size(), v);
  if (parsed.ec != std::errc{} || parsed.ptr != s.data() + s.size())
    throw std::invalid_argument("Expected an unsigned decimal integer");
  return v;
}
OptionFlag parseFlags(const std::string &s) {
  OptionFlag result{};
  std::istringstream in(s);
  std::string part;
  if (s.empty() || s.back() == ',')
    throw std::invalid_argument("Empty option flag");
  while (std::getline(in, part, ',')) {
    if (part == "all")
      return part == s ? OptionFlag::All
                       : throw std::invalid_argument("Use all alone");
    bool found = false;
    for (auto f : {OptionFlag::Gaming, OptionFlag::Network, OptionFlag::Storage,
                   OptionFlag::Browser})
      if (groupName(f) == part) {
        result = result | f;
        found = true;
      }
    if (!found)
      throw std::invalid_argument("Unknown option flag: " + part);
  }
  return result;
}
struct Output {
  Strings rows, lines;
  void add(std::string json, std::string text) {
    rows.push_back(std::move(json));
    lines.push_back(std::move(text));
  }
};
void showEntry(Output &out, RegistryManager &manager, Setting s) {
  const auto &e = describe(s);
  auto v = number(manager.get(s));
  Strings choices, labels;
  for (const auto &c : e.choices) {
    auto n = std::to_string(c.value);
    choices.push_back("{\"value\":" + n + ",\"label\":" + quote(c.label) + "}");
    labels.push_back(n + "=" + c.label);
  }
  out.add("{\"id\":" + quote(e.id) + ",\"group\":" + quote(groupName(e.flag)) +
              ",\"displayName\":" + quote(e.displayName) + ",\"detail\":" +
              quote(e.detail) + ",\"path\":" + quote("HKLM\\" + e.key) +
              ",\"valueName\":" + quote(e.name) +
              ",\"type\":\"REG_DWORD\",\"source\":" + quote(e.source) +
              ",\"current\":" + v + ",\"choices\":[" + join(choices, ",") +
              "]}",
          e.id + "  " + e.displayName + "  [" + v + "]\n  " + e.detail +
              "\n  " + join(labels, ", "));
}
struct Options {
  Strings args;
  OptionFlag flags = OptionFlag::All;
  bool filtered = false, dry = false;
};
Options parse(int argc, char **argv) {
  Options o;
  bool formatted = false;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--format") {
      if (formatted || ++i >= argc ||
          (std::string(argv[i]) != "json" && std::string(argv[i]) != "text"))
        throw std::invalid_argument("Expected one --format json|text");
      formatted = true;
    } else if (a == "--option-flag" || a == "--OptionFlag") {
      if (o.filtered || ++i >= argc)
        throw std::invalid_argument("Expected one --option-flag group[,group]");
      o.flags = parseFlags(argv[i]);
      o.filtered = true;
    } else if (a == "--dry-run")
      o.dry = true;
    else
      o.args.push_back(a);
  }
  if (o.args.empty())
    o.args.push_back("--list");
  return o;
}
const Profile &lookup(const std::vector<Profile> &profiles,
                      const std::string &id) {
  for (const auto &p : profiles)
    if (p.name == id)
      return p;
  throw std::invalid_argument("Unknown profile: " + id);
}
Output execute(const Options &o, const std::vector<Profile> &profiles) {
  Output out;
  RegistryManager manager(windowsStore());
  const auto &a = o.args;
  const auto &cmd = a[0];
  if (o.filtered && cmd != "--list")
    throw std::invalid_argument("--option-flag applies to --list only");
  if (cmd == "--help" && a.size() == 1) {
    std::string help =
        "--list [--option-flag gaming,network,storage,browser|all] | --get ID "
        "| --set ID VALUE | --enable ID | --disable ID | --reset ID";
    help += " | --ifeo-scan | --ifeo-set IMAGE CpuPriorityClass|IoPriority "
            "VALUE | --ifeo-reset IMAGE FIELD";
    if (!profiles.empty())
      help += " | --profiles | --apply [PROFILE]";
    help += "   [--dry-run] [--format text|json]";
    out.add(quote(help), help);
    return out;
  }
  if (cmd == "--ifeo-scan" && a.size() == 1) {
    for (const auto &image : scanImages()) {
      Strings fields, summary;
      for (auto field : {PerfField::CpuPriorityClass, PerfField::IoPriority}) {
        auto name = std::string(fieldName(field));
        try {
          auto value = number(readPerf({image, field}));
          fields.push_back(quote(name) + ":" + value);
          summary.push_back(name + "=" + value);
        } catch (const std::exception &e) {
          fields.push_back(quote(name) + ":{\"error\":" + quote(e.what()) +
                           "}");
          summary.push_back(e.what());
        }
      }
      out.add("{\"image\":" + quote(image) + "," + join(fields, ",") + "}",
              image + "  " + join(summary, "  "));
    }
    return out;
  }
  if ((cmd == "--ifeo-set" && a.size() == 4) ||
      (cmd == "--ifeo-reset" && a.size() == 3)) {
    PerfField field;
    if (a[2] == "CpuPriorityClass")
      field = PerfField::CpuPriorityClass;
    else if (a[2] == "IoPriority")
      field = PerfField::IoPriority;
    else
      throw std::invalid_argument("Expected CpuPriorityClass or IoPriority");
    Value desired;
    if (cmd == "--ifeo-set")
      desired = parseNumber(a[3]);
    auto change = previewPerf({a[1], field}, desired);
    if (!o.dry)
      applyPerf(change);
    auto path = "HKLM\\" + perfKey(a[1]);
    auto before = number(change.before), after = number(change.after);
    out.add("{\"path\":" + quote(path) + ",\"valueName\":" + quote(a[2]) +
                ",\"before\":" + before + ",\"after\":" + after + "}",
            path + "\\" + a[2] + "  " + before + " -> " + after);
    return out;
  }
  if (cmd == "--list" && a.size() == 1) {
    for (auto s : list(o.flags))
      showEntry(out, manager, s);
    return out;
  }
  if (cmd == "--get" && a.size() == 2) {
    showEntry(out, manager, identify(a[1]));
    return out;
  }
  if (cmd == "--profiles" && !profiles.empty() && a.size() == 1) {
    for (const auto &p : profiles) {
      Strings edits, summary;
      for (const auto &e : p.edits) {
        auto id = describe(e.setting).id;
        edits.push_back("{\"id\":" + quote(id) +
                        ",\"value\":" + number(e.value) + "}");
        summary.push_back(id + "=" + number(e.value));
      }
      out.add("{\"name\":" + quote(p.name) + ",\"detail\":" + quote(p.detail) +
                  ",\"edits\":[" + join(edits, ",") + "]}",
              p.name + "  " + p.detail + "\n  " + join(summary, ", "));
    }
    return out;
  }
  std::vector<Edit> edits;
  if (cmd == "--apply" && !profiles.empty() && a.size() <= 2)
    edits = (a.size() == 1 ? profiles.front() : lookup(profiles, a[1])).edits;
  else if (cmd == "--set" && a.size() == 3)
    edits.push_back({identify(a[1]), parseNumber(a[2])});
  else if (cmd == "--reset" && a.size() == 2)
    edits.push_back({identify(a[1]), {}});
  else if ((cmd == "--enable" || cmd == "--disable") && a.size() == 2) {
    auto s = identify(a[1]);
    if (s != Setting::Capture && s != Setting::StorageSense &&
        s != Setting::TemporaryFiles && s != Setting::EdgeStartup &&
        s != Setting::EdgeBackground)
      throw std::invalid_argument("Use --set for non-boolean settings");
    edits.push_back({s, cmd == "--enable" ? 1u : 0u});
  } else
    throw std::invalid_argument("Invalid command or arguments; use --help");
  for (const auto &c : manager.run(edits, o.dry ? Mode::DryRun : Mode::Apply)) {
    auto id = describe(c.setting).id;
    auto before = number(c.before), after = number(c.after);
    out.add("{\"id\":" + quote(id) + ",\"before\":" + before +
                ",\"after\":" + after + ",\"changed\":" +
                (c.before == c.after ? "false" : "true") + "}",
            id + "  " + before + " -> " + after);
  }
  return out;
}
// Write UTF-16 to a console and plain UTF-8 to pipes/files without changing
// the shared console's code page.
void print(const std::string &text, bool error = false) {
  HANDLE handle = GetStdHandle(error ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
  DWORD mode = 0;
  if (GetConsoleMode(handle, &mode)) {
    const int length = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(length, L' ');
    if (length > 0 && MultiByteToWideChar(CP_UTF8, 0, text.data(),
                                          static_cast<int>(text.size()),
                                          wide.data(), length)) {
      DWORD written = 0;
      if (WriteConsoleW(handle, wide.data(), length, &written, nullptr))
        return;
    }
  }
  (error ? std::cerr : std::cout) << text;
}
} // namespace
int runCLI(int argc, char **argv, const std::vector<Profile> &profiles) {
  bool json = false;
  for (int i = 1; i + 1 < argc; i++)
    if (std::string(argv[i]) == "--format" &&
        std::string(argv[i + 1]) == "json")
      json = true;
  try {
    auto o = parse(argc, argv);
    auto out = execute(o, profiles);
    if (json)
      print("{\"ok\":true,\"command\":" + quote(o.args.front()) +
            ",\"dryRun\":" + (o.dry ? "true" : "false") + ",\"items\":[" +
            join(out.rows, ",") + "]}\n");
    else
      print((o.dry ? "DRY RUN\n" : "") + join(out.lines, "\n") + "\n");
    return 0;
  } catch (const std::exception &e) {
    if (json)
      print("{\"ok\":false,\"error\":" + quote(e.what()) + "}\n");
    else
      print(std::string(e.what()) + "\n", true);
    return 1;
  }
}
int runCLI(int argc, wchar_t **argv, const std::vector<Profile> &profiles) {
  std::vector<std::string> utf8;
  std::vector<char *> args;
  for (int i = 0; i < argc; ++i)
    utf8.push_back(std::filesystem::path(argv[i]).u8string());
  for (auto &arg : utf8)
    args.push_back(arg.data());
  return runCLI(argc, args.data(), profiles);
}
} // namespace asul
