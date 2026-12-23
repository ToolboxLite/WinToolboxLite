# AGENTS.md

给在 ToolboxLite 系列仓库里写代码的 agent 看的约定。基底是 WinToolboxLite（本仓库，目录名 ToolboxManager），各工具是独立仓库，既能被基底下载并以子进程运行，也能单独运行。

## 通用规则

- 纯 C（gnu11 / c11），Win32 API，Unicode（`-DUNICODE -D_UNICODE`，入口 `wWinMain`，链接 `-municode -mwindows`）。不引入 C++、第三方运行库或 CRT 之外的 DLL。
- 源文件和配置文件一律 UTF-8，不加 BOM。界面文字用中文。`.sh` 用 LF 换行（见 `.gitattributes`）。
- 工具链是 MSYS2 UCRT64 的 gcc、windres、make。构建只走 `./build.sh`，本地和 GitHub Actions 用同一份脚本。
- 版本号只写一处：基底、CNLaunch、WinImageViewer 在 `src/version.h` 的 `APP_VERSION`；WinKeepScreen 在 `res/app.rc` 的 `FILEVERSION`。`./build.sh --tag vX.Y.Z` 会校验标签与版本号一致。
- `.gitignore` 忽略 `build/`、`dist/`、`*.exe`、`*.o`、`*.res`。
- 提交前自动检查版本号：每个仓库克隆后执行一次 `git config core.hooksPath .githooks`。`.githooks/pre-commit` 调用 `scripts/check-version.sh`，检查暂存区里的版本号（`APP_VERSION`、`APP_VERSION_NUM`、`WIV_VERSION_*`、`res/app.rc` 的 `FILEVERSION`/`PRODUCTVERSION`）是否一致。检查不通过时禁止提交。紧急情况可用 `git commit --no-verify` 跳过，但不要习惯性跳过。

## 构建

在 MSYS2 UCRT64 终端执行：

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc make   # 首次
./build.sh                # 清理并构建，产物在 build/
./build.sh --package      # 基底和 WinImageViewer 额外生成安装包到 dist/（需要 Inno Setup 6.3+）
./build.sh --tag v0.1.0   # 同时校验标签
```

仓库标准文件：`build.sh`、`Makefile`、`BUILD.md`（只有基底仓库有，统一说明）、`README.md`、`.github/workflows/build.yml`、`res/app.rc`、`res/app.manifest`、`src/version.h`、`src/resource.h`。

## 数据目录

- 应用生成的数据（配置、缓存、日志、使用记录）统一放在 `%APPDATA%\WinToolboxLite\`。
- 基底的数据直接放在该目录下，如 `toolbox.ini`。
- 插件的数据放在该目录的子目录 `%APPDATA%\WinToolboxLite\<id>\`，`<id>` 与 `tools.ini` 的工具 id 相同，如 `windock`、`keepscreen`。插件独立运行时也使用同一位置。
- 不在 `%APPDATA%`、`%LOCALAPPDATA%`、`%USERPROFILE%` 下新建其他顶层文件夹，也不把设置写入注册表。开机自启的 `Run` 键除外。
- 工具程序安装到 `%LOCALAPPDATA%\Programs\WinToolboxLite\tools\<id>\`。工具独立运行并设置开机自启时，可以把自身副本安装到 `%LOCALAPPDATA%\<工具名>\`，不依赖底座。
- 改动数据目录时，要在首次运行时把旧目录的数据迁移过来。
- 用户自己的文件（如整理的桌面文件夹、保存的图片）不属于应用数据，不受此规则约束。

## 文档

- README 只写四部分：一句话简介、主要功能、构建与打包、运行环境。
- 不写源码结构、实现细节、长篇配置样例和限制清单。配置格式以 `tools.ini` 和 BUILD.md 为准。
- 每项一行，不重复描述同一件事。

## 工具与基底的约定

基底从 GitHub Release 下载工具 exe，放到 `%LOCALAPPDATA%\Programs\WinToolboxLite\tools\<id>\`，用 `--embedded` 启动。工具必须满足：

1. 支持命令行参数 `--embedded`。此时不创建托盘图标，由基底统一提供。
2. 有一个顶层主窗口（可以隐藏），窗口类名与 `tools.ini` 的 `main_class` 一致。收到 `WM_CLOSE` 时退出进程，基底最多等 3 秒，超时会 `TerminateProcess`。
3. 用 `RegisterWindowMessageW` 注册消息，并在主窗口处理：
   - `WinToolboxLite.Open`：基底面板的“打开”按钮发送，用来显示工具的主界面。
   - `tools.ini` 里 `actionN_message` 列出的其他消息（每个工具最多 4 个，显示在基底托盘菜单里）。
4. 单实例：用命名互斥体，第二次启动直接返回。
5. Release 里要有可直接运行的 exe，资源名能被 `tools.ini` 匹配（`asset_name`，或 `asset_prefix` + 版本 + `asset_suffix`）。

建议的代码结构（参考 WinKeepScreen）：功能放在库入口 `Xxx_Run(HINSTANCE, BOOL embedded)`，`src/winmain.c` 只解析 `--embedded` 后调用它。这样同一份代码既能独立运行也能嵌入。

`tools.ini` 条目示例：

```ini
[toolbox]
tools=keepscreen,windock

[windock]
name=WinDock
desc=仿 macOS 的 Dock，带 Spotlight 风格搜索（原 CNLaunch 已合并）和桌面整理，默认热键 Alt+Space
repo=ToolboxLite/WinDock
asset_name=WinDock.exe
exe=WinDock.exe
main_class=WinDockMainWnd
action1_label=搜索...
action1_message=WinToolboxLite.Open
action2_label=呼出快捷键...
action2_message=WinToolboxLite.Settings
action3_label=重新扫描应用
action3_message=WinToolboxLite.Rescan
action4_label=整理桌面...
action4_message=WinToolboxLite.Organize
```

CNLaunch 的搜索已合并进 WinDock，两者不要同时启用，否则会抢同一个 Alt+Space。

## 基底源码地图

- `src/main.c`：单实例、消息循环。
- `src/core/toolbox.c`：托盘图标、菜单、下载与更新调度，`toolbox.h` 是对外接口。
- `src/core/runner.c`：`CreateProcessW` 启动工具、按 `main_class` 查找主窗口、发 `WM_CLOSE`、按名字发注册消息。
- `src/core/config.c`：解析 `tools.ini`，结果放在 `g_toolSpecs`。
- `src/core/panel.c`：工具面板（ListView 加按钮）。
- `src/core/update.c`：WinHTTP 访问 GitHub Release。
- 用户状态保存在 `%APPDATA%\WinToolboxLite\toolbox.ini`。

## 修改时的注意点

- 基底只在用户手动操作时访问 GitHub，不要加后台轮询。
- 新增工具只改 `tools.ini` 即可，不需要改基底代码。
- 改动 `tools.ini` 的键名时，同步改 `config.c`、`tool.h` 和 `BUILD.md`。
