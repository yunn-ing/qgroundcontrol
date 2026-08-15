# 当前环境配置

> 本文件记录 QGC 集群地面站项目的开发/构建环境,以实际核验为准。

## 1. 平台

| 项 | 值 |
| --- | --- |
| OS | Windows 11 Home China 10.0.26200(x64) |
| Shell | Git Bash(bash) |
| 仓库路径 | `C:\code\desktop_develop\qgroundcontrol` |
| 构建目录 | `C:\code\desktop_develop\qgroundcontrol\build` |

## 2. 工具链(已核验)

| 组件 | 版本 / 路径 |
| --- | --- |
| Qt | 6.8.3(msvc2022_64),`C:\Qt\6.8.3\msvc2022_64` |
| MSVC / Visual Studio | `vcvars64.bat`: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat` |
| CMake | 3.30.5 |
| Ninja | 1.12.1 |
| Git | user: `云樱馨怡 <3102908245@qq.com>` |

> 注:环境上报工具集为 `MSVC v143 14.44`,但实际构建脚本走的是 `Visual Studio\18` 下的 `vcvars64.bat`(已确认存在且能成功编译)。以脚本实际使用的 `Visual Studio\18` 为准。

## 3. 仓库与分支

```text
swarm-qgc-base-5.0:  ... → c4695eb31 → eddb6f8e3 → 9b920cbf3 → b209ec168   (本地,领先 origin 4 commit)
feat/flrc-link:       ... → 9b920cbf3 → e653129fc                            (A02,冻结)
origin/swarm-qgc-base-5.0: 8bff9e5e3                                       (远端基线)
```

- 基线上游 commit:`8bff9e5e31ddf6fd8604a2266acd49cb39e638e2`
- A02 冻结 commit:`e653129fcc0e7183818699abb2e37fe5817949d5`(branch `feat/flrc-link`)
- 乱码 untracked 文件 `e -File -Include *.cmake,CMakeLists.txt` 按需保留,不提交。

## 4. 构建脚本

仓库根目录两个 bat(已提交到 base,`c4695eb31`):

### `build_configure.bat`(首次/CMake 变更时)

```bat
@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
echo VS Environment setup complete
"C:\Qt\6.8.3\msvc2022_64\bin\qt-cmake.bat" -S C:\code\desktop_develop\qgroundcontrol -B C:\code\desktop_develop\qgroundcontrol\build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DQGC_STABLE_BUILD=ON -DQGC_ZEROCONF_ENABLED=OFF -DQGC_BUILD_TESTING=OFF -DQGC_VIEWER3D=OFF
echo Exit code: %ERRORLEVEL%
```

### `build_build.bat`(增量构建)

```bat
@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
echo VS Environment setup complete
cmake --build C:\code\desktop_develop\qgroundcontrol\build --config Debug
echo Exit code: %ERRORLEVEL%
```

输出:`build\Debug\QGroundControl.exe`

> 从 Git Bash 里跑构建时,`cmd //c build_build.bat` 可能因工作目录/换行问题找不到文件。已验证可用方式(内联 vcvars + `&` 顺序执行,`&` 不能换成 `&&`,因为 vcvars 会吐一句良性的"系统找不到指定的路径"并返回非零):

```bash
MSYS_NO_PATHCONV=1 cmd /c 'call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1 & cmake --build C:\code\desktop_develop\qgroundcontrol\build --config Debug'
```

## 5. CMake configure 参数

| 参数 | 值 |
| --- | --- |
| Generator | Ninja |
| CMAKE_BUILD_TYPE | Debug |
| QGC_STABLE_BUILD | ON |
| QGC_ZEROCONF_ENABLED | OFF |
| QGC_BUILD_TESTING | OFF |
| QGC_VIEWER3D | OFF |

## 6. 依赖源镜像(Gitee,已提交到 base)

国内网络环境下,所有第三方依赖从 GitHub 换到 Gitee 镜像 `gitee.com/yunying-xinyi/`:

| 依赖 | 原始 | 镜像 |
| --- | --- | --- |
| ArduPilot-Parameter-Repository | github.com/ArduPilot/... | gitee.com/yunying-xinyi/ParameterRepository.git |
| MAVLink c_library_v2 | github.com/mavlink/c_library_v2 | gitee.com/yunying-xinyi/c_library_v2.git |
| ulog_cpp | github.com/PX4/ulog_cpp | gitee.com/yunying-xinyi/ulog_cpp.git |
| PX4-GPSDrivers | github.com/PX4/PX4-GPSDrivers | gitee.com/yunying-xinyi/px4-gpsdrivers.git |
| SDL_GameControllerDB | github.com/mdqinc/... | gitee.com/yunying-xinyi/sdl_gamecontrollerdb.git |
| SDL2 | github.com/libsdl-org/SDL | gitee.com/yunying-xinyi/sdl.git |
| libevents | github.com/mavlink/libevents | gitee.com/yunying-xinyi/libevents.git |
| zlib | github.com/madler/zlib | gitee.com/yunying-xinyi/zlib.git |
| xz-embedded | github.com/tukaani-project/... | gitee.com/yunying-xinyi/xz-embedded.git |
| geographiclib | github.com/geographiclib/... | gitee.com/yunying-xinyi/geographiclib.git |
| shapelib | github.com/OSGeo/shapelib | gitee.com/yunying-xinyi/shapelib.git |

改动文件:`.gitmodules`、`cmake/CustomOptions.cmake`、`src/{AnalyzeView,GPS,Joystick,MAVLink/LibEvents,Utilities/Compression,Utilities/Geo,Utilities/Shape}/CMakeLists.txt`

## 7. 从零恢复构建步骤

```text
1. git clone / 切到目标分支
2. 运行 build_configure.bat   (配置 CMake + Ninja)
3. 运行 build_build.bat        (增量/全量构建)
4. 启动 build\Debug\QGroundControl.exe
```

只有 CMakeLists.txt / 依赖源变化时才需要重新 configure;纯源码改动直接 `cmake --build build`。
