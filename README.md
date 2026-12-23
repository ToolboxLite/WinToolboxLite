# WinToolboxLite

轻量 Windows 工具箱基座，负责工具的下载、安装、更新和运行。纯 C 编写。

## 主要功能

- 主界面以图标网格显示所有工具，选中后可以启动、停止、打开、打开文件目录、更新、卸载，执行工具提供的动作。
- 托盘图标只提供打开主界面和退出。
- 工具面板显示每个工具的状态和版本，可安装、更新或卸载。
- 只在手动检查更新时访问 GitHub。
- 工具列表由 `tools.ini` 配置，新增工具不需要改代码。
- 主界面的“开源工具”里有常用开源软件的链接。

## 工具

| 工具 | 说明 |
| --- | --- |
| [WinDock](https://github.com/ToolboxLite/WinDock) | 仿 macOS 的 Dock，带 Spotlight 风格搜索和桌面整理 |
| [KeepScreen](https://github.com/ToolboxLite/WinKeepScreen) | 防休眠防锁屏 |

## 下载

在 [Releases](https://github.com/ToolboxLite/WinToolboxLite/releases) 下载 `WinToolboxLite-Setup-<版本>.exe`，安装到当前用户目录，不需要管理员权限。

## 构建

见 [BUILD.md](BUILD.md)。
