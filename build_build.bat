@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44
echo VS Environment setup complete
cmake --build C:\code\desktop_develop\qgroundcontrol\build --config Debug
echo Exit code: %ERRORLEVEL%
