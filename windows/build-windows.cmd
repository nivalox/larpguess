@echo off
rem build-windows.cmd - build larpguess.exe natively on Windows, no autotools.
rem
rem   build-windows.cmd [msvc|gcc|clang] [debug]
rem
rem Picks the first compiler found when none is named:
rem   msvc   Visual Studio: run it from a "Developer Command Prompt"
rem   gcc    MinGW-w64 (MSYS2 UCRT64/MINGW64, w64devkit, ...)
rem   clang  clang in MinGW or MSVC-compatible mode
rem
rem The result is build\larpguess.exe. The libjpeg sources are compiled in, so
rem there is nothing else to install. Run windows\run-tests.cmd afterwards.
rem
rem This file is under the same license as the rest of the project.

setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0.."

set "CC="
set "DEBUG="
for %%A in (%*) do (
    if /i "%%A"=="msvc" set "CC=msvc"
    if /i "%%A"=="gcc" set "CC=gcc"
    if /i "%%A"=="clang" set "CC=clang"
    if /i "%%A"=="debug" set "DEBUG=1"
)
if not defined CC (
    where cl >nul 2>&1 && set "CC=msvc"
)
if not defined CC (
    where gcc >nul 2>&1 && set "CC=gcc"
)
if not defined CC (
    where clang >nul 2>&1 && set "CC=clang"
)
if not defined CC (
    echo error: no C compiler found. Open a Visual Studio "Developer Command Prompt"
    echo        or install MinGW-w64, for example: winget install MSYS2.MSYS2
    exit /b 1
)

set "JD=src\jpeg-6b-steg"
if not exist "%JD%\jconfig.h" (
    copy /y "%JD%\jconfig.cfg" "%JD%\jconfig.h" >nul || (
        echo error: could not create %JD%\jconfig.h
        exit /b 1
    )
)
if not exist build mkdir build

rem the version lives in version.txt only; hand it to the compiler as a header
set "VER="
set /p VER=<version.txt
if not defined VER (
    echo error: version.txt is missing or empty
    exit /b 1
)
> build\version.h echo #define VERSION "%VER%"

set "SRC=src\larpguess.c src\carriers\blob.c src\carriers\jpg.c src\carriers\png.c src\carriers\pnm.c src\cli\args.c src\cli\cmd_blob.c src\cli\cmd_clean.c src\cli\cmd_info.c src\cli\cmd_keys.c src\cli\cmd_wipe.c src\cli\help.c src\cli\menu.c src\cli\options.c src\cli\update.c src\core\datacodec.c src\core\embed.c src\core\extract.c src\core\golay.c src\core\handlers.c src\core\iterator.c src\core\memory.c src\core\payload.c src\crypto\arc.c src\crypto\ed25519.c src\crypto\larp.c src\crypto\md5.c src\crypto\sig.c src\crypto\strong.c src\util\compat.c src\util\files.c src\util\ui.c"
set "JPEG=%JD%\jcapimin.c %JD%\jcapistd.c %JD%\jccoefct.c %JD%\jccolor.c %JD%\jcdctmgr.c %JD%\jchuff.c %JD%\jcinit.c %JD%\jcmainct.c %JD%\jcmarker.c %JD%\jcmaster.c %JD%\jcomapi.c %JD%\jcparam.c %JD%\jcphuff.c %JD%\jcprepct.c %JD%\jcsample.c %JD%\jctrans.c"
set "JPEG=%JPEG% %JD%\jdapimin.c %JD%\jdapistd.c %JD%\jdatadst.c %JD%\jdatasrc.c %JD%\jdcoefct.c %JD%\jdcolor.c %JD%\jddctmgr.c %JD%\jdhuff.c %JD%\jdinput.c %JD%\jdmainct.c %JD%\jdmarker.c %JD%\jdmaster.c %JD%\jdmerge.c %JD%\jdphuff.c %JD%\jdpostct.c %JD%\jdsample.c %JD%\jdtrans.c"
set "JPEG=%JPEG% %JD%\jerror.c %JD%\jfdctflt.c %JD%\jfdctfst.c %JD%\jfdctint.c %JD%\jidctflt.c %JD%\jidctfst.c %JD%\jidctint.c %JD%\jidctred.c %JD%\jmemmgr.c %JD%\jmemnobs.c %JD%\jquant1.c %JD%\jquant2.c %JD%\jutils.c"

set "DEFS=-DHAVE_CONFIG_H -DHAVE_STDC_HEADERS -D_CRT_SECURE_NO_WARNINGS -D_CRT_NONSTDC_NO_WARNINGS"
set "INCS=-Ibuild -Iwindows -Isrc -Isrc\carriers -Isrc\crypto -Isrc\core -Isrc\util -I%JD%"

echo Building LarpGuess %VER% (build\larpguess.exe) with %CC% ...

if "%CC%"=="msvc" goto :msvc

rem ---- gcc / clang (MinGW style) ----------------------------------------
set "OPT=-O2"
if defined DEBUG set "OPT=-O0 -g"
if "%CC%"=="clang" (set "CCEXE=clang") else (set "CCEXE=gcc")
%CCEXE% %OPT% -static -w %DEFS% %INCS% -o build\larpguess.exe %SRC% %JPEG% -lm
if errorlevel 1 goto :failed
goto :done

rem ---- Visual Studio ---------------------------------------------------
:msvc
rem /MT: static runtime, so the exe runs without the VC++ redistributable.
rem setargv.obj: expand wildcards such as *.jpg like Unix shells do.
set "OPT=/O2"
if defined DEBUG set "OPT=/Od /Zi"
cl /nologo /std:c11 %OPT% /MT /W1 %DEFS:-D=/D% %INCS:-I=/I% /DLARP_NEED_GETOPT /Fobuild\ /Febuild\larpguess.exe %SRC% src\util\getopt_compat.c %JPEG% /link setargv.obj
if errorlevel 1 goto :failed
goto :done

:failed
echo.
echo BUILD FAILED
exit /b 1

:done
echo.
echo OK: build\larpguess.exe
copy /y build\larpguess.exe build\larp.exe >nul
build\larpguess.exe --version
exit /b 0
