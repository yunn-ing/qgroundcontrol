@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44
echo VS Environment setup complete
"C:\Qt\6.8.3\msvc2022_64\bin\qt-cmake.bat" -S C:\code\desktop_develop\qgroundcontrol -B C:\code\desktop_develop\qgroundcontrol\build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DQGC_STABLE_BUILD=ON -DQGC_ZEROCONF_ENABLED=OFF -DQGC_BUILD_TESTING=OFF -DQGC_VIEWER3D=OFF
echo Exit code: %ERRORLEVEL%
