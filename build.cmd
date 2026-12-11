@echo off
setlocal
pushd "%~dp0"
where x86_64-w64-mingw32-clang.exe >nul 2>&1
if errorlevel 1 goto mingw
set "ROOK_CC=x86_64-w64-mingw32-clang.exe"
set "ROOK_RC=x86_64-w64-mingw32-windres.exe"
goto build
:mingw
where x86_64-w64-mingw32-gcc.exe >nul 2>&1
if errorlevel 1 goto missing
set "ROOK_CC=x86_64-w64-mingw32-gcc.exe"
set "ROOK_RC=x86_64-w64-mingw32-windres.exe"
:build
if not exist build mkdir build
"%ROOK_RC%" rook.rc -O coff -o build\cards.o
if errorlevel 1 goto failed
"%ROOK_CC%" -std=c11 -Wall -Wextra -O2 -static -s -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=NTDDI_WIN10_CO -mwindows -o build\Rook-Windows11-x64.exe rook.c game.c table.c build\cards.o -lgdiplus -lole32 -lgdi32 -luser32
if errorlevel 1 goto failed
echo Built %CD%\build\Rook-Windows11-x64.exe
popd
exit /b 0
:missing
echo Add the bin folder from LLVM-MinGW or an x86_64-prefixed MinGW-w64 toolchain to PATH and run build.cmd again.
:failed
popd
exit /b 1
