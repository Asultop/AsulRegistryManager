#include "AsulRegistryManager/RegistryManager.h"
#include <algorithm>
#include <stdexcept>
namespace asul {
namespace {
using F = OptionFlag;
using S = Setting;
const std::string delivery =
    "SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization";
const std::string storage =
    "SOFTWARE\\Policies\\Microsoft\\Windows\\StorageSense";
const std::string edge = "SOFTWARE\\Policies\\Microsoft\\Edge";
const std::string doDoc = "https://learn.microsoft.com/windows/deployment/do/"
                          "waas-delivery-optimization-reference#";
const std::string storageDoc = "https://learn.microsoft.com/windows/"
                               "client-management/mdm/policy-csp-storage#";
const std::string edgeDoc =
    "https://learn.microsoft.com/deployedge/microsoft-edge-browser-policies/";
const std::vector<Choice> toggle = {{0, "关闭"}, {1, "启用"}};
const std::vector<Entry> entries = {
    {S::Capture,
     F::Gaming,
     "game.capture",
     "Windows 游戏录制",
     "禁止录制可避免误触录屏，也会失去游戏剪辑功能。允许录制仅开放权限。",
     "SOFTWARE\\Policies\\Microsoft\\Windows\\GameDVR",
     "AllowGameDVR",
     "https://learn.microsoft.com/windows/client-management/mdm/"
     "policy-csp-applicationmanagement#allowgamedvr",
     {{0, "禁止录制"}, {1, "允许录制"}}},
    {S::Peers,
     F::Network,
     "delivery.peers",
     "更新下载来源",
     "单机可仅从 HTTP "
     "源下载，减少对等上传。多台电脑共享网络时，局域网对等传输可节省外网流量。",
     delivery,
     "DODownloadMode",
     doDoc + "download-mode",
     {{0, "仅 HTTP"}, {1, "局域网对等传输"}}},
    {S::CacheSize,
     F::Network,
     "delivery.cache-gb",
     "更新缓存容量",
     "限制传递优化缓存占用的磁盘空间。较小的缓存会减少可供其他设备复用的更新。"
     "单位为 GB。",
     delivery,
     "DOAbsoluteMaxCacheSize",
     doDoc + "absolute-max-cache-size",
     {{1, "1 GB"}, {5, "5 GB"}, {10, "10 GB"}, {20, "20 GB"}}},
    {S::CacheAge,
     F::Network,
     "delivery.cache-age",
     "更新缓存保留时间",
     "限制更新内容可在传递优化缓存中保留的秒数。较短期限可更早释放空间。",
     delivery,
     "DOMaxCacheAge",
     doDoc + "max-cache-age",
     {{86400, "1 天"}, {259200, "3 天"}, {604800, "7 天"}}},
    {S::StorageSense, F::Storage, "storage.sense", "存储感知",
     "由 Windows 周期性清理选定内容。启用前请检查电脑上的清理规则。", storage,
     "AllowStorageSenseGlobal", storageDoc + "allowstoragesenseglobal", toggle},
    {S::Cadence,
     F::Storage,
     "storage.cadence",
     "存储感知运行频率",
     "仅在存储感知启用时生效。空间不足时运行可以减少定期清理。",
     storage,
     "ConfigStorageSenseGlobalCadence",
     storageDoc + "configstoragesenseglobalcadence",
     {{0, "空间不足时"}, {1, "每天"}, {7, "每周"}, {30, "每月"}}},
    {S::TemporaryFiles, F::Storage, "storage.temporary", "临时文件清理",
     "允许存储感知清理未使用的临时文件。清理后的文件可能无法恢复。", storage,
     "AllowStorageSenseTemporaryFilesCleanup",
     storageDoc + "allowstoragesensetemporaryfilescleanup", toggle},
    {S::Downloads,
     F::Storage,
     "storage.downloads",
     "下载目录保留期限",
     "控制存储感知是否清理长期未打开的下载文件。选择天数可能导致个人文件被删除"
     "。",
     storage,
     "ConfigStorageSenseDownloadsCleanupThreshold",
     storageDoc + "configstoragesensedownloadscleanupthreshold",
     {{0, "始终保留"}, {30, "30 天"}, {60, "60 天"}, {90, "90 天"}}},
    {S::EdgeStartup, F::Browser, "edge.startup", "Edge 启动增强",
     "关闭开机预加载以减少登录后的后台进程，首次打开浏览器可能较慢。", edge,
     "StartupBoostEnabled", edgeDoc + "startupboostenabled", toggle},
    {S::EdgeBackground, F::Browser, "edge.background", "Edge 后台运行",
     "关闭最后一个窗口后停止后台应用，依赖后台运行的扩展和通知可能中断。", edge,
     "BackgroundModeEnabled", edgeDoc + "backgroundmodeenabled", toggle}};
} // namespace
const Entry &describe(Setting setting) {
  for (const auto &e : entries)
    if (e.setting == setting)
      return e;
  throw std::invalid_argument("Unknown setting");
}
Setting identify(const std::string &id) {
  for (const auto &e : entries)
    if (e.id == id)
      return e.setting;
  throw std::invalid_argument("Unknown setting: " + id);
}
std::vector<Setting> list(OptionFlag flags) {
  std::vector<Setting> result;
  for (const auto &e : entries)
    if (static_cast<unsigned>(flags) & static_cast<unsigned>(e.flag))
      result.push_back(e.setting);
  return result;
}
std::string groupName(OptionFlag f) {
  switch (f) {
  case F::Gaming:
    return "gaming";
  case F::Network:
    return "network";
  case F::Storage:
    return "storage";
  case F::Browser:
    return "browser";
  default:
    throw std::invalid_argument("Expected one category");
  }
}
} // namespace asul
