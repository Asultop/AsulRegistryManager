# AsulRegistryManager

供 Windows x64 桌面工具使用的 C++17 注册表 SDK。参考 [AsulPowerSettingsAPI](https://github.com/AsulTop/AsulPowerSettingsAPI) 的 include、src/sdk、src/cli、tests 分层。目录只收录 10 个已知 REG_DWORD 策略值，按 gaming、network、storage、browser 过滤。每项都提供稳定 ID、中文显示名、Detail、可选值、当前值与来源。

## 构建与验证

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cd build/src/cli/Release
.\AsulRegistryManager_CLI.exe --list --option-flag gaming,network --format json
.\AsulRegistryManager_CLI.exe --get storage.cadence
.\AsulRegistryManager_CLI.exe --set storage.cadence 7 --dry-run
.\AsulRegistryManager_CLI.exe --disable game.capture --dry-run
.\AsulRegistryManager_CLI.exe --reset storage.cadence --dry-run --format json
```

`--help` 列出所有命令。`--set` 接受 `--get` 展示的十进制选值。`--enable` / `--disable` 仅用于布尔策略。`--reset` 将单个值恢复为未配置，既往自定义值可按预演中的 `before` 单独记录。JSON 用 `null` 表示未配置，成功退出码为 0，错误返回非零且输出 JSON 错误对象。

## SDK

项目通过 `add_subdirectory` 引入后链接 `Asul::RegistryManager`。可注入 Store 以进行内存测试，Windows 后端使用 HKLM 的 64 位注册表视图。

```cpp
#include <AsulRegistryManager/RegistryManager.h>
using namespace asul;
RegistryManager registry(windowsStore());
auto options = list(OptionFlag::Storage | OptionFlag::Network);
auto label = describe(options.front()).displayName;
auto plan = registry.run({{Setting::Cadence, 7}}); // 默认只读
// 用户确认后调用 registry.applyPreview(plan)。
```

读取和预演只打开查询句柄。显式写入通常需要管理员权限。正式应用使用 Windows 注册表事务，校验预览中的旧值，任一项失败则放弃整批修改。测试的写入场景只使用内存后端。策略是否生效取决于 Windows 版本、版本类型、域或 MDM 管理和应用状态，写入成功仅表示本机策略值已保存。

## 目录依据

| 分组 | 收录项 | 依据 |
|---|---|---|
| 游戏 | `game.capture`，控制游戏录制权限 | [BoosterX Game Bar](https://wiki.boosterx.org/en/settings/basic/game-bar/)、[微软 AllowGameDVR](https://learn.microsoft.com/windows/client-management/mdm/policy-csp-applicationmanagement#allowgamedvr) |
| 网络 | `delivery.peers`、`delivery.cache-gb`、`delivery.cache-age` | [BoosterX 传递优化](https://wiki.boosterx.org/en/settings/basic/delivery-optimization/)、[微软策略参考](https://learn.microsoft.com/windows/deployment/do/waas-delivery-optimization-reference) |
| 存储 | `storage.sense`、`storage.cadence`、`storage.temporary`、`storage.downloads` | [微软 Storage CSP](https://learn.microsoft.com/windows/client-management/mdm/policy-csp-storage) |
| 浏览器 | `edge.startup`、`edge.background` | [BoosterX Edge](https://wiki.boosterx.org/en/settings/basic/edge-background-mode/)、[启动增强](https://learn.microsoft.com/deployedge/microsoft-edge-browser-policies/startupboostenabled)、[后台模式](https://learn.microsoft.com/deployedge/microsoft-edge-browser-policies/backgroundmodeenabled) |

显示名与说明按具体策略重新编写。游戏录制策略由微软标注为仅在 Windows 10 桌面版强制执行。存储感知适用于支持这些策略的 Windows 10 1903 及更新版本。组织管理的设备应以管理员分配的策略为准。

