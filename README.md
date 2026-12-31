# DeskLock — 多分辨率桌面布局守护

**DeskLock** 是一款轻量、零广告的 Windows 桌面图标布局守护工具，专为**多显示器 / 不同分辨率与 DPI 缩放（如 4K@150% 外接屏与 1080p@100% 笔记本屏）来回切换**场景打造。

---

## 核心能力

- **按显示器拓扑指纹分档锁定**：同时识别主副屏物理分辨率、DPI 缩放与排布，各存各的完美布局。
- **官方 `IFolderView` COM 主引擎**：零跨进程内存注入，原生适配 Windows 11，支持批量无闪烁归位与「自动排列图标」冲突检测及一键关闭。
- **扩展 / 复制 / 单屏两级智能匹配**：精确识别 `[单屏]` / `[扩展]` / `[复制]` 模式，优先匹配完整拓扑、缺省时按同主屏分辨率+DPI 兜底归位；支持保留扩展副屏（含负坐标）图标位置与跨电脑按图标名精准导入还原。
- **全屏免打扰 & 唤醒静默巡检**：全屏游戏/演示期间不建垃圾档、不弹窗；休眠唤醒与锁屏解锁后自动静默巡检，被 DP 断连挤乱即刻归位；切屏 2 秒后静默二次校对。
- **可视化微缩预览画布（Minimap）**：按真实屏幕比例绘制图标位置与文件夹区分色块，悬停即可查看名称与坐标。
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

1. 前往 Releases 页面下载 `DeskLock-Setup-1.3.0.exe`。
2. **Windows SmartScreen 提示处理**：由于个人开源软件未购买商业代码签名证书，首次运行时 Windows Defender SmartScreen 可能弹出蓝色保护框，请点击 **「更多信息」 -> 「仍要运行」**。
3. **SHA-256 完整性校验**：可在 PowerShell 中运行以下命令比对官网公布的校验值：
   ```powershell
   Get-FileHash .\DeskLock-Setup-1.3.0.exe -Algorithm SHA256
   ```

---

## 已归档版本一览

| 版本 | 安装包文件名 | 体积 | SHA-256 |
| :--- | :--- | :--- | :--- |
| `v1.3.0` | `DeskLock-Setup-1.3.0.exe` | 8.53 MB | `ed5db7511a5871053e0e2e735e57c12b16384eda5e82dac0af3f83d172886e27` |
| `v1.2.2` | `DeskLock-Setup-1.2.2.exe` | 8.53 MB | `9c0817c4615b728c2053775d8f9e2ce72e2594637ff29c2f592c1e1c5f36b36d` |
| `v1.2.1` | `DeskLock-Setup-1.2.1.exe` | 8.51 MB | `9eba602778341807c25eddb7dbbee4093be1cc133d4c55e9de275c9ab4476366` |
| `v1.2.0` | `DeskLock-Setup-1.2.0.exe` | 8.50 MB | `2da46bfe156a51299d4143f6045850bd021fc710dd38eb00fc5da79b47741615` |
| `v1.1.1` | `DeskLock-Setup-1.1.1.exe` | 8.51 MB | `9724bf38f6c5316efb1402188442d42e7c6cfcebce556a93d43e6eb1534cadb4` |
| `v1.1.0` | `DeskLock-Setup-1.1.0.exe` | 8.50 MB | `9837d55fbb6656c7dda8aa2241262ddbe0158d8171e4edebe77dcf42ef63e926` |
| `v1.0.0` | `DeskLock-Setup-1.0.0.exe` | 8.51 MB | `aa5e6294d99d5f1685c01e251cb73f9c22693b58276ae66eeae985b661a5ea21` |

---

## 从源码构建与测试

构建脚本通过环境变量或自动探测发现依赖（零硬编码路径），支持 `DESKLOCK_QT_PREFIX`、`DESKLOCK_MSVC_SETUP`、`DESKLOCK_CMAKE_BIN`、`DESKLOCK_NINJA_BIN`、`DESKLOCK_MAKENSIS`。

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
