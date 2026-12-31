# Changelog

All notable changes to **DeskLock** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-31

### Added
- **多屏拓扑指纹识别**：基于 `EnumDisplayMonitors` + `GetDpiForMonitor` 生成含主副屏分辨率与独立 DPI 缩放的确定性指纹（例如 `P_3840x2160@144__S_1920x1080@96`），支持 Per-Monitor DPI V2。
- **官方 `IFolderView` COM 主引擎 + `SysListView32` 备用引擎**：优先通过 Windows 原生 Shell COM 读取与批量定位桌面图标，零跨进程内存注入；自动检测系统「自动排列图标」状态并提供一键关闭入口。
- **切屏防抖与只读恢复**：事件驱动监听 `WM_DISPLAYCHANGE` / `WM_DPICHANGED` / `WM_SETTINGCHANGE`，默认 1.5s 防抖后按指纹只读恢复布局，绝不反向覆盖已保存配置。
- **防重叠与撤销保护**：恢复时为新增桌面文件提供空闲网格避让算法；每次恢复前自动记录内存快照，支持一键「撤销上次恢复」。
- **通透浅色液态玻璃 UI**：集成桌面布局实时微缩预览画布（Minimap）、坐标明细表、首次启动 3 步引导、独立设置中心（含未生效修改橙色高亮提醒、快捷键录制与冲突检测）、系统托盘与闲置工作集内存整理。
- **Windows NSIS 安全安装包**：强制独立 `\DeskLock` 子目录、防套娃、精确写入 `EstimatedSize`、白名单安全卸载保护用户个人文件。
