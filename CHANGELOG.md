# Changelog

All notable changes to **DeskMoor** (formerly *DeskLock*) will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.4.0] - 2026-12-31

### Changed
- **正式更名为 DeskMoor（避免开源项目重名）**：
  - 全链路品牌与工程标识重塑：`DeskLock` → `DeskMoor`（可执行文件 `DeskMoor.exe`、安装包 `DeskMoor-Setup-1.4.0.exe`、C++ 命名空间 `deskmoor`、独立安装目录 `\DeskMoor`、全新应用图标 `assets/deskmoor.ico` 与安装向导插图）。
  - **旧版配置自动无痛迁移**：首次启动 `DeskMoor` 时，若 `%LOCALAPPDATA%\DeskMoor\config.json` 尚不存在且同级存在旧版 `%LOCALAPPDATA%\DeskLock\config.json`，自动无损读取并迁移所有设置与已保存屏幕布局（保留旧文件不删除）。

## [1.3.1] - 2026-12-31

### Added
- **按分辨率自动命名导出与专用 `Exports` 文件夹**：
  - 导出配置时自动生成规范化的分辨率文件名（如 `3840x2160@150%+1920x1080@100%_扩展_20261231_165510.json`、`1920x1080@100%_单屏_20261231_165510.json`），支持「导出当前选中布局」「导出全部布局备份」及「打开导出文件夹」。
  - 默认自动使用程序安装目录下的专用 `Exports` 文件夹（如不可写则回退到 `Documents\DeskLock\Exports` 或配置目录），与程序 DLL 完全隔离，并可在「设置 → 配置导出专用文件夹」中自定义路径或一键恢复默认。

### Improved
- **全面优化通透浅色 UI 与高 DPI 视觉细节**：
  - 修复高 DPI 下左侧「另存 / 导入 / 导出」按钮文字裁切问题，改为独立等宽工具栏行与对称菜单按钮。
  - 引入自定义矢量 `DeskLockLightStyle`（`QProxyStyle`），彻底修复勾选框无白色对勾 ✓、下拉框无向下箭头 ⌄ 的问题。
  - 左侧布局列表升级为三行自定义卡片代理（完整换行标题、彩色类型/数量胶囊、分辨率详情），零省略号截断。
  - 右侧新增胶囊分段切换器与分层主/次/辅助操作按钮，微缩图升级扩展双屏虚线分区、网格参考线、文件夹折耳/文件折角造型及不遮挡桌面图标的任务栏内嵌图例。

## [1.3.0] - 2026-12-31

### Added
- **扩展 / 复制 / 单屏智能两级匹配**：基于 `QueryDisplayConfig` 精确识别 `[单屏]` / `[扩展]` / `[复制]` 模式。复制模式按实际逻辑分辨率与 DPI 匹配，扩展模式按完整多屏拓扑匹配；当切换至未记录的新拓扑（如从“扩展 4K+1080p”切到“仅 4K 单屏”）时，自动进行同主屏规格二线兜底归位，稳定 15 秒后再为新拓扑独立建档。
- **全屏游戏 / 演示免打扰**：通过 `SHQueryUserNotificationState` 检测 D3D 全屏游戏、独占演示与勿扰模式，期间跳过自动建档与系统通知，防止游戏分辨率污染布局。
- **锁屏解锁 & 休眠唤醒静默巡检**：监听 `WM_WTSSESSION_CHANGE`（解锁）与 `WM_POWERBROADCAST`（唤醒），1.2 秒后静默检查桌面是否被息屏/DP 断连挤乱，仅在确实移位时自动归位。
- **切屏 2 秒静默二次校对 + 自启路径自愈**：切屏归位 2 秒后静默复查一次防止 Explorer 延迟重排；程序启动时自动校正已开启的开机自启注册表路径。

### Fixed
- **多屏扩展副屏坐标保留与跨电脑按名匹配**：重构 `LayoutPlacement` 支持全活动显示器联合工作区校验（含负坐标左侧副屏），摆在副屏的图标不再被拉回主屏；副屏拔掉后自动放回主屏空位。修复 `savedByName` 跨容器迭代器比较，跨电脑导入 100% 按图标名精准匹配。
- **`LVM_SETITEMPOSITION32` 远程传参 & 0 图标空保护**：兜底引擎改用远程 `VirtualAllocEx` 传递 `POINT`（兼容副屏负坐标）；`explorer.exe` 刚重启读到 0 个图标时禁止覆盖保存空配置。

## [1.2.2] - 2026-12-31

### Fixed & Hardened
- **防外设广播锁死过渡锁**：修复 `WM_DEVICECHANGE`（如插拔 U 盘）触发过渡锁后若屏幕指纹未变化不会解锁的问题，新增 `displayTransitionCancelled()` 信号闭环解锁。
- **异步微秒级系统回调**：`DisplayMonitor::broadcastWndProc` 与 `DesktopChangeWatcher::winEventProc` 全部改为 `Qt::QueuedConnection` 异步入队，微秒级返回给 Windows，绝不阻塞系统广播链或其他软件。
- **防挂死超时保护**：`DesktopListViewBackend` 全部 `SendMessageW` 替换为 `SendMessageTimeoutW(..., SMTO_ABORTIFHUNG, 1500)`；`DesktopComBackend::applyPositions` 跳过已处于目标位置的图标减少桌面重绘。
- **UI 生命周期清理与压力测试**：修复 `TrayController` 菜单析构、`MainWindow` 销毁路径与图标缓存；新增 300 次切屏 + 30 次窗口生命周期压测与 `scripts/stress-test.ps1` 60 秒真实驻留监控。

## [1.2.1] - 2026-12-31

### Added
- **大面积乱排自动保存熔断保护 + 30 秒稳定门槛**：切屏后需稳定停留满 30 秒才会监听小幅图标调整并更新当前屏幕默认配置；一旦检测到 ≥40%（或 ≥8 个且 ≥30%）图标同时大幅移位，直接触发熔断拒绝自动保存，彻底守住默认布局。
- **用户自定义/导入配置完全独立**：配置主键拆分为「屏幕默认 (`default::<fp>`)」与「独立自定义/导入 (`custom::<uuid>`)」，导入的或点击「另存」创建的配置永远独立存在，哪怕与默认配置同分辨率也绝不重合覆盖，支持自由重命名与一键切换。

### Fixed
- **消除重命名后的 `...` 省略号**：左侧布局列表显式设置 `Qt::ElideNone` + 自动换行，重命名后的名称完整清晰显示。

## [1.2.0] - 2026-12-31

### Fixed
- **彻底修复切屏时序竞态与误覆盖 Bug**：
  - `DisplayMonitor` 新增不可见顶层广播窗口（`WS_EX_TOOLWINDOW`）+ `QGuiApplication`/`QScreen` 信号双保险，彻底解决无主窗体后台模式下漏收 `WM_DISPLAYCHANGE` / `WM_SETTINGCHANGE` 广播的问题。
  - `GuardianController` 引入切屏过渡锁（`m_transitionLocked`）与指纹强校验门禁：切屏瞬间无限期封锁自动保存，恢复已保存屏幕后自动开启 15 秒冷静保护窗；若稳定期回调发现实时屏幕指纹已变更，立即拦截保存并转为优先执行切屏恢复。
  - 默认切屏防抖缩短至 `600ms`，切到已记录显示器时第一时间优先恢复旧布局；切换到未记录的新分辨率则延迟 `15 秒` 确认稳定未切走后再建档，避免过渡分辨率闪烁误存。

### Added
- **上一版布局自动备份与一键回退**：每次更新保存某屏幕布局时，自动在 `config.json` 中保留覆盖前的 `previousIcons` 备份；主界面新增「回退上一版保存」按钮，若旧版被误覆盖可一键还原并应用到桌面。

## [1.1.1] - 2026-12-31

### Performance
- **开机零窗体懒加载**：抽离无界面后台守护控制器 `GuardianController`，`--autostart` 开机静默启动时完全不创建 `MainWindow`，仅驻留极简托盘与事件监听；关闭主窗口退回托盘后主动销毁窗口对象并触发工作集内存回收（实测 `--autostart` 物理工作集内存仅 `0.83 MB`，私有内存 `4.45 MB`）。
- **`explorer.exe` 专属事件钩子**：`DesktopChangeWatcher` 拖拽完成 WinEvent 钩子收窄为仅绑定桌面所属 `explorer.exe` PID（支持 `TaskbarCreated` 后自动重绑），游戏、浏览器与办公软件操作零跨进程唤醒。

## [1.1.0] - 2026-12-31

### Added
- **新分辨率首次自动保存**：切换到尚未记录的新屏幕分辨率/缩放配置时，自动保存该屏幕的初始桌面布局并弹出右下角系统提示。
- **稳定使用期变动自动更新**：新增事件驱动 `DesktopChangeWatcher`（桌面目录变更 + 轻量进程外拖拽完成 WinEvent），在稳定使用期间整理或增删桌面图标后防抖自动更新当前屏幕布局并提示；同时集成切屏防误存保护窗（切屏/恢复期间自动挂起），绝不因 Windows 临时挤压而覆盖已有配置。
- **设置项扩展**：设置中心新增「切换到未记录的新分辨率时自动保存初始布局」与「稳定使用期间桌面图标变动时自动更新当前布局」开关。

### Fixed
- **修复右下角系统通知顶栏中文乱码**：为 `version.rc` 添加 `#pragma code_page(65001)` 与 `/c65001` 编译参数，将 PE `FileDescription` 规范为 `DeskLock 桌面布局守护`。

## [1.0.0] - 2026-12-31

### Added
- **多屏拓扑指纹识别**：基于 `EnumDisplayMonitors` + `GetDpiForMonitor` 生成含主副屏分辨率与独立 DPI 缩放的确定性指纹（例如 `P_3840x2160@144__S_1920x1080@96`），支持 Per-Monitor DPI V2。
- **官方 `IFolderView` COM 主引擎 + `SysListView32` 备用引擎**：优先通过 Windows 原生 Shell COM 读取与批量定位桌面图标，零跨进程内存注入；自动检测系统「自动排列图标」状态并提供一键关闭入口。
- **切屏防抖与只读恢复**：事件驱动监听 `WM_DISPLAYCHANGE` / `WM_DPICHANGED` / `WM_SETTINGCHANGE`，默认 1.5s 防抖后按指纹只读恢复布局，绝不反向覆盖已保存配置。
- **防重叠与撤销保护**：恢复时为新增桌面文件提供空闲网格避让算法；每次恢复前自动记录内存快照，支持一键「撤销上次恢复」。
- **通透浅色液态玻璃 UI**：集成桌面布局实时微缩预览画布（Minimap）、坐标明细表、首次启动 3 步引导、独立设置中心（含未生效修改橙色高亮提醒、快捷键录制与冲突检测）、系统托盘与闲置工作集内存整理。
- **Windows NSIS 安全安装包**：强制独立 `\DeskLock` 子目录、防套娃、精确写入 `EstimatedSize`、白名单安全卸载保护用户个人文件。
