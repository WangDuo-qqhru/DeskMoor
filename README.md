# DeskMoor — 多分辨率桌面布局守护

> 原名 `DeskLock`，为避免与既有开源项目重名，自 `v1.4.0` 起正式更名为 **DeskMoor**（已保留自动迁移旧版 `DeskLock` 配置）。  
> 开源仓库：[https://github.com/WangDuo-qqhru/DeskMoor](https://github.com/WangDuo-qqhru/DeskMoor)  
> 轻量、零广告、原生 C++20 / Qt 6 实现的 Windows 桌面图标布局守护工具（后台常驻私有内存约 4.4 MB，待机 0% CPU），专为笔记本与外接多分辨率显示器来回切换场景打造。

---

## 界面预览

| 主界面 · 可视化布局微缩预览与双轨配置列表 |
| :---: |
| ![DeskMoor 主界面预览](docs/screenshots/main-window.png) |

| 设置与快捷键中心（含未保存修改高亮提醒） | 首次启动通透引导 |
| :---: | :---: |
| ![DeskMoor 设置中心](docs/screenshots/settings-dialog.png) | ![DeskMoor 新手引导](docs/screenshots/onboarding-guide.png) |

---

## 典型多屏切换场景示例

| 切换场景 | DeskMoor 自动行为 | 说明 |
| :--- | :--- | :--- |
| **笔记本单屏 → 外接 4K 扩展双屏** | **600ms 内优先恢复** `4K + 1080p` 默认布局，2 秒后静默二次校对 | 摆在扩展副屏上的图标原样保留在副屏，绝不拉回主屏 |
| **扩展双屏 → 仅 4K 单屏（未曾单独保存）** | **两级兜底**先借用 `4K` 主屏布局归位，稳定 15 秒后再为单屏独立建档 | 原本在副屏的图标自动放回主屏空位，不掉出屏幕外 |
| **外接投影仪「复制模式」** | 自动识别 `[复制]`，按当前实际生效逻辑分辨率与 DPI 匹配布局 | 不重复创建多余配置 |
| **全屏游戏 / PPT 演示临时改分辨率** | 检测全屏独占/勿扰态，**跳过自动建档与通知弹窗** | 防止游戏拉伸分辨率污染桌面布局 |
| **稳定使用 30 秒后小幅整理 vs 系统异常挤乱** | 小幅整理自动更新当前屏幕默认配置并保留上一版备份；**≥40% 图标同时乱移直接熔断** | 支持随时点击「回退上一版保存」还原 |
| **导入或「另存」个人专属布局** | 生成独立 `custom::` 配置，与系统按分辨率记忆的默认配置**完全隔离** | 支持自由重命名与一键切换 |

---

## 脱敏配置结构示例

配置文件以原子写入方式持久化在 `%LOCALAPPDATA%\DeskMoor\config.json`（首次启动自动兼容迁移旧版 `%LOCALAPPDATA%\DeskLock\config.json`；以下为虚构示例）：

```json
{
  "schemaVersion": 1,
  "app": "DeskMoor",
  "settings": {
    "autoRestoreOnDisplayChange": true,
    "autoSaveOnNewDisplay": true,
    "autoSaveOnDesktopChange": true,
    "debounceMs": 600,
    "newIconPolicy": 0
  },
  "profiles": [
    {
      "profileId": "default::P_3840x2160@144__S_1920x1080@96",
      "isCustom": false,
      "alias": "办公外接 4K 双屏",
      "readableLabel": "3840×2160 (150%) + 1920×1080 (100%)",
      "icons": [
        { "id": "sample::work", "name": "工作文档", "isFolder": true, "x": 36, "y": 36 },
        { "id": "sample::sec1", "name": "副屏参考文档", "isFolder": true, "x": 3980, "y": 48 }
      ]
    }
  ]
}
```

---

## 核心能力

- **按显示器拓扑指纹分档锁定**：同时识别主副屏物理分辨率、DPI 缩放与排布，各存各的完美布局。
- **官方 `IFolderView` COM 主引擎**：零跨进程内存注入，原生适配 Windows 11，支持批量无闪烁归位与「自动排列图标」冲突检测及一键关闭。
- **扩展 / 复制 / 单屏两级智能匹配**：精确识别 `[单屏]` / `[扩展]` / `[复制]` 模式，优先匹配完整拓扑、缺省时按同主屏分辨率+DPI 兜底归位；支持保留扩展副屏（含负坐标）图标位置与跨电脑按图标名精准导入还原。
- **全屏免打扰 & 唤醒静默巡检**：全屏游戏/演示期间不建垃圾档、不弹窗；休眠唤醒与锁屏解锁后自动静默巡检，被 DP 断连挤乱即刻归位；切屏 2 秒后静默二次校对。
- **可视化微缩预览画布（Minimap）**：按真实屏幕与扩展双屏联合比例绘制主副屏虚线分区、网格参考线及文件夹/文件图标色块，悬停即可查看名称与坐标。
- **按分辨率命名导出与专用 `Exports` 目录**：支持导出单套或全部布局，默认按分辨率+模式+时间戳自动命名并存放在独立的 `Exports` 专用文件夹中（可在设置中自定义路径）。
- **新增文件避让 & 撤销保护**：新放到桌面的文件自动扫描空白网格避让重叠；每次恢复前保留内存快照，支持一键「撤销上次恢复」。
- **极致低资源后台守护**：纯 C++20 原生实现、零高频轮询；`--autostart` 开机零窗体懒加载 + 关闭窗口销毁回收，事件钩子仅绑定桌面 `explorer.exe` PID（实测常驻物理工作集仅 **0.83 MB**）。

---

## 默认全局快捷键

可在「设置」中自由修改所有全局快捷键（支持实时冲突检测、搜索筛选与一键恢复默认）：

| 功能 | 默认快捷键 |
| :--- | :--- |
| 保存当前屏幕布局 | `Ctrl + Alt + S` |
| 立即恢复当前布局 | `Ctrl + Alt + R` |
| 显示 / 隐藏主界面 | `Ctrl + Alt + D` |

---

## 下载与安装（Windows SmartScreen 说明）

1. 前往 Releases 页面下载 `DeskMoor-Setup-1.4.0.exe`。
2. **Windows SmartScreen 提示处理**：由于个人开源软件未购买商业代码签名证书，首次运行时 Windows Defender SmartScreen 可能弹出蓝色保护框，请点击 **「更多信息」 -> 「仍要运行」**。
3. **SHA-256 完整性校验**：可在 PowerShell 中运行以下命令比对官网公布的校验值：
   ```powershell
   Get-FileHash .\DeskMoor-Setup-1.4.0.exe -Algorithm SHA256
   ```

---

## 已归档版本一览

> 每次版本发布均严格保留历史安装包（`v1.0.0` ~ `v1.3.1` 原名 `DeskLock-Setup-*.exe`，`v1.4.0` 起为 `DeskMoor-Setup-*.exe`），[release/SHA256SUMS.txt](release/SHA256SUMS.txt) 自动汇总所有留存版本的 SHA-256 校验值；Git 仓库中每个正式版本均保留对应的 Annotated Tag。

| 版本 | 发布日期 | 核心变更摘要 | 安装包产物 |
| :--- | :--- | :--- | :--- |
| `v1.4.0` | 2026-12-31 | **正式更名为 DeskMoor 与旧配置自动无痛迁移**：全链路品牌、可执行程序（`DeskMoor.exe`）、安装包（`DeskMoor-Setup-1.4.0.exe`）、C++ 命名空间与注册表更名为 `DeskMoor`；首次启动自动无损迁移旧版 `DeskLock/config.json`（保留旧文件不删除），重绘图标与向导插图 | `release/DeskMoor-Setup-1.4.0.exe` |
| `v1.3.1` | 2026-12-31 | **按分辨率命名导出、专用导出目录与 UI 全面升级**：新增按分辨率+模式+时间戳自动命名导出与独立 `Exports` 文件夹（支持设置页自定义路径）；引入矢量自绘修复勾选框对勾 `✓` 与下拉框箭头 `⌄`；重构左侧等宽工具栏与三行卡片代理消除文字裁切与省略号；微缩图支持扩展双屏虚线分区及任务栏内嵌图例 | `release/DeskLock-Setup-1.3.1.exe` |
| `v1.3.0` | 2026-12-31 | **扩展 / 复制 / 单屏智能两级匹配与全屏免打扰**：基于 `QueryDisplayConfig` 识别 `[单屏]` / `[扩展]` / `[复制]`，未知新拓扑先按同主屏规格兜底归位、15s 稳定后再建档；支持保留扩展副屏（含负坐标）坐标与跨电脑按名精准导入；新增 D3D 全屏/PPT 勿扰检测、锁屏解锁 & 休眠唤醒静默巡检、切屏 2s 二次校对、自启路径自愈与 0 图标空保护 | `release/DeskLock-Setup-1.3.0.exe` |
| `v1.2.2` | 2026-12-31 | **防死锁加固与 60s 驻留稳定性验证**：修复 `WM_DEVICECHANGE` 外设广播锁死过渡锁，新增 `displayTransitionCancelled()` 闭环解锁；系统回调全部改 `Qt::QueuedConnection` 异步入队；`DesktopListViewBackend` 全量改 `1500ms` 超时保护；修复托盘菜单与图标缓存生命周期，通过 300 次切屏压测与 60s 常驻监控 | `release/DeskLock-Setup-1.2.2.exe` |
| `v1.2.1` | 2026-12-31 | **大面积乱排熔断与双轨独立配置**：切屏后需稳定停留满 30 秒才监听小幅改动更新；检测到 `>=40%`（或 `>=8` 个且 `>=30%`）图标同时移位自动熔断拒绝覆盖；配置主键拆分为 `default::` 与 `custom::`，用户导入/另存布局完全独立不重合；左侧列表启用 `Qt::ElideNone` 消除重命名省略号 | `release/DeskLock-Setup-1.2.1.exe` |
| `v1.2.0` | 2026-12-31 | **彻底根治切屏时序竞态与误覆盖**：新增不可见顶层广播窗口解决无主窗体漏收 `WM_DISPLAYCHANGE`；引入切屏过渡锁与指纹强校验门禁，默认防抖缩至 `600ms`，切屏优先恢复旧布局、新屏延迟 `15s` 建档；新增 `previousIcons` 上一版备份与主界面「回退上一版保存」 | `release/DeskLock-Setup-1.2.0.exe` |
| `v1.1.1` | 2026-12-31 | **极低后台占用与开机零窗体懒加载**：抽离无界面守护控制器 `GuardianController`，`--autostart` 启动不创建 `MainWindow`、关闭退回托盘主动销毁窗口并回收工作集；`DesktopChangeWatcher` 钩子收窄为仅绑定桌面 `explorer.exe` PID（实测常驻物理工作集仅 `0.83 MB`） | `release/DeskLock-Setup-1.1.1.exe` |
| `v1.1.0` | 2026-12-31 | **新分辨率自动建档与系统通知乱码修复**：切换到未记录新分辨率自动保存初始布局；新增事件驱动 `DesktopChangeWatcher` 在稳定期自动保存小幅变动并带切屏保护窗；`version.rc` 加 `#pragma code_page(65001)` 修复系统通知栏中文乱码 | `release/DeskLock-Setup-1.1.0.exe` |
| `v1.0.0` | 2026-12-31 | **DeskLock 首发版本**：多屏拓扑指纹识别（Per-Monitor DPI V2）；官方 `IFolderView` COM 主引擎 + `SysListView32` 备用引擎；切屏防抖只读恢复、新增文件空闲网格避让、内存快照撤销、通透浅色玻璃 UI（Minimap / 坐标表 / 新手引导 / 全局快捷键）与 NSIS 白名单安全安装包 | `release/DeskLock-Setup-1.0.0.exe` |

> 最新版本 `v1.4.0` 安装包 SHA-256：`4470CDB59D0160B2189915AB8B2A1AFA65740FB0FC01DF30FBA8BA2DC355FEC3`（完整历史版本校验值见 [release/SHA256SUMS.txt](release/SHA256SUMS.txt)）。

---

## 从源码构建与测试

构建脚本通过环境变量或自动探测发现依赖（零硬编码路径），支持 `DESKMOOR_QT_PREFIX`、`DESKMOOR_MSVC_SETUP`、`DESKMOOR_CMAKE_BIN`、`DESKMOOR_NINJA_BIN`、`DESKMOOR_MAKENSIS`。

```powershell
# 1. 编译 Release、部署 dist/ 并打包 NSIS 安装包
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-installer.ps1 -Reconfigure

# 2. 运行核心单元测试与离屏 UI 冒烟测试
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\run-tests.ps1

# 3. 运行安装包三用例端到端门禁测试（自动追加目录 / 白名单安全卸载 / 防套娃）
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\test-installer.ps1
```

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源；附带组件协议详见 [NOTICE](NOTICE) 与 [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md)。
