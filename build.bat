@echo off
rem build.bat        out\AmongVisual.exe + out\AmongVisual.dll
rem build.bat test   the same, then builds and runs every check
setlocal
cd /d "%~dp0"

set VC=
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
    for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VC=%%I
)
if not defined VC (
    for %%P in (
        "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
        "C:\Program Files\Microsoft Visual Studio\18\Community"
        "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
        "C:\Program Files\Microsoft Visual Studio\2022\Community"
        "C:\Program Files\Microsoft Visual Studio\2022\Professional"
        "C:\Program Files\Microsoft Visual Studio\2022\Enterprise"
    ) do if not defined VC if exist "%%~P\VC\Auxiliary\Build\vcvars64.bat" set VC=%%~P
)
if not defined VC (
    echo [ERROR] Visual Studio C++ Build Tools not found.
    exit /b 1
)

call "%VC%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
if not exist out mkdir out

fxc /nologo /O3 /T vs_4_0 /E vs /Vn g_vs /Fh out\overlay_vs.h src\overlay.hlsl >nul || exit /b 1
fxc /nologo /O3 /T ps_4_0 /E ps /Vn g_ps /Fh out\overlay_ps.h src\overlay.hlsl >nul || exit /b 1
fxc /nologo /O3 /T vs_4_0 /E vs /Vn g_fvs /Fh out\filter_vs.h src\filter.hlsl >nul || exit /b 1
fxc /nologo /O3 /T ps_4_0 /E ps /Vn g_fps /Fh out\filter_ps.h src\filter.hlsl >nul || exit /b 1

set F=/nologo /utf-8 /O2 /MT /MP /std:c++17 /EHa /W3 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /I.
set L=user32.lib gdi32.lib gdiplus.lib dwmapi.lib ole32.lib shell32.lib advapi32.lib
set N=ws2_32.lib secur32.lib crypt32.lib bcrypt.lib
for %%D in (dll exe test ltest) do if not exist out\%%D mkdir out\%%D

rc /nologo /i src /DMENU /fo out\menu.res src\assets.rc >nul || exit /b 1

set SHARED=src\look.cpp src\net_crypto.cpp
set MODULE=src\menu.cpp src\overlay.cpp src\cosmetics.cpp src\skin.cpp src\texture.cpp src\world.cpp src\configs.cpp src\codes.cpp src\engine.cpp src\others.cpp %SHARED%

cl %F% /LD /Foout\dll\ src\main.cpp %MODULE% /Feout\AmongVisual.dll out\menu.res /link %L% bcrypt.lib || exit /b 1
rc /nologo /i src /i . /DEMBED_DLL /fo out\launcher.res src\assets.rc >nul || exit /b 1
cl %F% /Foout\exe\ src\launcher.cpp src\net_host.cpp %SHARED% /Feout\AmongVisual.exe out\launcher.res /link /SUBSYSTEM:WINDOWS %L% %N% || exit /b 1
echo [OK] out\AmongVisual.exe (standalone) + out\AmongVisual.dll

if not "%1"=="test" exit /b 0
rc /nologo /i src /fo out\ltest.res src\assets.rc >nul || exit /b 1
cl %F% /DMENU_TEST /Foout\test\ src\test.cpp src\net_host.cpp %MODULE% /Feout\test.exe out\menu.res /link %L% %N% || exit /b 1
cl %F% /DLAUNCHER_TEST /Foout\ltest\ src\launcher.cpp src\net_host.cpp %SHARED% /Feout\launcher_test.exe out\ltest.res /link /SUBSYSTEM:WINDOWS %L% %N% || exit /b 1

rem The game folder can be given as the second argument.
set GAME=%~2
if not defined GAME set GAME=%ProgramFiles(x86)%\Steam\steamapps\common\Among Us
set BAD=0
if exist "%GAME%\GameAssembly.dll" (
    out\test.exe engine "%GAME%" || set BAD=1
) else echo [SKIP] engine: no game in "%GAME%"
out\test.exe net || set BAD=1
out\test.exe configs .\tmp_shots || set BAD=1
out\test.exe overlay .\tmp_shots || set BAD=1
out\test.exe menu .\docs .\tmp_shots || set BAD=1
start /wait "" out\launcher_test.exe .\docs .\tmp_shots || set BAD=1
if "%BAD%"=="1" ( echo [FAILED] some checks did not pass & exit /b 1 )
echo [OK] all checks passed, pictures are in docs and tmp_shots
exit /b 0
