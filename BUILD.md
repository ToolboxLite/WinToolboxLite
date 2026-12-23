# 构建与发布

本文适用于 [ToolboxLite](https://github.com/ToolboxLite) 组织下的所有仓库。各仓库的 README 只介绍功能，构建、打包、发布和接入基座的说明统一放在这里。

## 环境

- [MSYS2](https://www.msys2.org/)，在 UCRT64 终端安装 gcc 和 make：

  ```sh
  pacman -S --needed mingw-w64-ucrt-x86_64-gcc make
  ```

- 打安装包需要 [Inno Setup](https://jrsoftware.org/isinfo.php) 6.3 或更高版本（6 和 7 都可以）。

## 构建

每个仓库根目录都有 `build.sh`，本地和 GitHub Actions 用的是同一个脚本。在 MSYS2 UCRT64 终端执行：

```sh
./build.sh                # 清理后重新构建，发布文件放到 dist/
./build.sh --package      # 同时打安装包（WinToolboxLite、WinImageViewer）
./build.sh --tag v0.1.0   # 同时检查标签与版本号一致
./build.sh --help
```

在 Windows 命令行可以运行 `build.bat`，参数与 `build.sh` 相同。它优先使用 PATH 里的 gcc、windres、make 和 sh（MSYS2 UCRT64、w64devkit 等均可），找不到时从注册表读取 MSYS2 的安装目录。

找不到 Inno Setup 时，用 `ISCC=/c/path/to/ISCC.exe ./build.sh --package` 指定。

| 仓库 | exe | 版本号位置 | Release 资源（`dist/`） |
| --- | --- | --- | --- |
| [WinToolboxLite](https://github.com/ToolboxLite/WinToolboxLite) | `build/WinToolboxLite.exe`、`build/tools.ini` | `src/version.h` 的 `APP_VERSION` | `WinToolboxLite-Setup-<版本>.exe` |
| [CNLaunch](https://github.com/ToolboxLite/CNLaunch) | `build/cnlaunch.exe` | `src/version.h` 的 `APP_VERSION`、`APP_VERSION_NUM` | `CNLaunch-<版本>-portable.exe` |
| [WinKeepScreen](https://github.com/ToolboxLite/WinKeepScreen) | `build/KeepScreen.exe` | `res/app.rc` 的 `FILEVERSION` | `KeepScreen.exe` |
| [WinImageViewer](https://github.com/ToolboxLite/WinImageViewer) | `build/WinImageViewer.exe` | `src/version.h` 的 `WIV_VERSION_*` | `WinImageViewer-<版本>-windows-x64-setup.exe` |

CNLaunch 的拼音表 `src/pytab.h` 由脚本生成。需要更新时，把 [mozillazg/pinyin-data](https://github.com/mozillazg/pinyin-data) 的 `pinyin.txt` 保存为 `tools/pinyin.txt`，然后运行：

```powershell
powershell -File tools/genpy.ps1
```

## 发布

1. 修改版本号（见上表）。
2. 推送与版本号一致的标签：

   ```powershell
   git tag -a v0.1.0 -m "v0.1.0"
   git push origin main
   git push origin v0.1.0
   ```

GitHub Actions 在推送到 `main` / `master`、拉取请求和手动运行时执行 `build.sh`，在 Actions 页面的 Artifacts 里可以下载 exe 和安装包。推送 `v*` 标签时还会检查标签与版本号一致，然后把 `dist/` 中的文件上传到 Release。同名 Release 已存在时，文件会上传到这个 Release。WinImageViewer 的 Release 说明取自 `CHANGELOG.md`。

## 测试（WinImageViewer）

```sh
make test               # 图片处理自检，结果写入 build/test-output/selftest.txt
```

```powershell
.\tests\ui-smoke.ps1    # 界面冒烟测试
```

在 GitHub Actions 手动运行时勾选 `run_tests` 也会执行这两项测试。手动检查项见 [tests/manual.md](https://github.com/ToolboxLite/WinImageViewer/blob/main/tests/manual.md)。

## 接入基座

基座从程序目录下的 `tools.ini` 读取工具列表，文件使用 UTF-8 编码，修改后重启基座生效：

```ini
[toolbox]
tools=cnlaunch,keepscreen          ; 工具 id，按显示顺序排列
repo=ToolboxLite/WinToolboxLite    ; 基座自己的发布仓库（检查基座更新用）
asset_prefix=WinToolboxLite-Setup-
asset_suffix=.exe

[keepscreen]                       ; 每个工具一个以 id 命名的分节
name=KeepScreen
desc=...
repo=ToolboxLite/WinKeepScreen
asset_name=KeepScreen.exe          ; 按完整资源名匹配，也可以用 asset_prefix + asset_suffix
exe=KeepScreen.exe                 ; 安装后的文件名
main_class=KeepScreenHiddenWindowClass
action1_label=暂停 / 恢复微移       ; 托盘菜单里的动作，最多 4 个
action1_message=WinToolboxLite.Pause
```

工具需要满足：

- 支持启动参数 `--embedded`，此时不创建托盘图标。
- 主窗口是顶层窗口，窗口类名与 `main_class` 一致，收到 `WM_CLOSE` 时退出。
- 注册消息 `WinToolboxLite.Open`（打开窗口）和 `tools.ini` 中列出的动作消息。
- 每个 Release 包含可直接运行的 exe，资源名与 `tools.ini` 的匹配规则一致。

工具安装在 `%LOCALAPPDATA%\Programs\WinToolboxLite\tools\<id>\`，基座的用户设置保存在 `%APPDATA%\WinToolboxLite\toolbox.ini`。
