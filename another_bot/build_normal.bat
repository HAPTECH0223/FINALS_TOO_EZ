@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set "MSVC=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207"
set "SDK=C:\Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.26100.0"


cl.exe /nologo /O2 /EHsc /std:c++17 ^
  /I"%MSVC%\include" ^
  /I"%SDK%\Include\%SDKVER%\ucrt" ^
  /I"%SDK%\Include\%SDKVER%\um" ^
  /I"%SDK%\Include\%SDKVER%\shared" ^
  /Fe:main_norecoil.exe main_dd_alone.cpp ^
  /link ^
  /LIBPATH:"%MSVC%\lib\x64" ^
  /LIBPATH:"%SDK%\Lib\%SDKVER%\ucrt\x64" ^
  /LIBPATH:"%SDK%\Lib\%SDKVER%\um\x64" ^
  user32.lib

if errorlevel 1 (
    echo Build FAILED
    exit /b 1
)

del /q main.obj 2>nul
echo Build OK
