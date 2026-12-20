@echo off
rem run-tests.cmd - smoke tests for build\larpguess.exe (the Windows counterpart
rem of the tests\*.sh scripts, which need a Unix shell).
rem
rem This file is under the same license as the rest of the project.

setlocal EnableExtensions DisableDelayedExpansion
set "L=%~dp0..\build\larpguess.exe"
if not exist "%L%" (
    echo build\larpguess.exe not found: run build-windows.cmd first
    exit /b 2
)
cd /d "%~dp0..\tests"
set "FAILED=0"
set "KEY=secret-key-001"

"%L%" --version | findstr /c:"LarpGuess" >nul || call :fail "--version"

for %%F in (test.jpg test.ppm test.pnm test.png test-adam7.png test-gray.png test-alpha.png test-graya.png test-palette.png test-gray4.png) do call :roundtrip %%F

rem other formats in, PNG out and the reverse
call :convert test.ppm png
call :convert test.png ppm
call :convert test.jpg png

rem friendly verbs, glob expansion and scan
"%L%" hide -k %KEY% message.txt test.png win-out.png >nul 2>&1 || call :fail "hide verb"
"%L%" read -k %KEY% win-out.png >win-read.txt 2>nul
findstr /c:"inside of the image" win-read.txt >nul || call :fail "read verb to stdout"
"%L%" scan -k %KEY% win-*.png 2>&1 | findstr /c:"FOUND" >nul || call :fail "scan with a wildcard"

rem 16-bit PNG must be refused
"%L%" -k %KEY% -d message.txt test-16bit.png win-16.png >nul 2>&1 && call :fail "16-bit PNG was accepted"

rem raw filter mode: PPM through stdin/stdout (binary pipes)
"%L%" -k %KEY% -d message.txt <test.ppm >win-filter.ppm 2>win-err1.txt
if errorlevel 1 (
    call :fail "stdin/stdout filter"
    type win-err1.txt
) else (
    "%L%" -k %KEY% -r win-filter.ppm win-filter.txt >nul 2>win-err2.txt
    findstr /c:"inside of the image" win-filter.txt >nul || (
        call :fail "filter output extraction"
        for %%S in (win-filter.ppm) do echo filter output was %%~zS bytes
        echo --- embed stderr:
        type win-err1.txt
        echo --- extract stderr:
        type win-err2.txt
    )
)

del /q win-* 2>nul
if "%FAILED%"=="0" (echo. & echo ALL WINDOWS TESTS PASSED) else (echo. & echo %FAILED% TEST^(S^) FAILED)
exit /b %FAILED%

:roundtrip
set "EXT=%~x1"
"%L%" -k %KEY% -d message.txt %1 win-out%EXT% >nul 2>&1 || (call :fail "embed %1" & exit /b)
"%L%" -k %KEY% -r win-out%EXT% win-msg.txt >nul 2>&1
findstr /c:"inside of the image" win-msg.txt >nul && (echo ok   %1) || call :fail "extract %1"
exit /b

:convert
"%L%" -k %KEY% -d message.txt %1 win-conv.%2 >nul 2>&1 || (call :fail "convert %1 to %2" & exit /b)
"%L%" -k %KEY% -r win-conv.%2 win-msg.txt >nul 2>&1
findstr /c:"inside of the image" win-msg.txt >nul && (echo ok   %1 to %2) || call :fail "convert %1 to %2: message lost"
exit /b

:fail
echo FAIL %~1
set /a FAILED+=1
exit /b
