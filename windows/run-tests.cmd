@echo off
rem run-tests.cmd - smoke tests for build\larpguess.exe (the Windows counterpart
rem of the tests\*.sh scripts, which need a Unix shell).
rem
rem This file is under the same license as the rest of the project.

setlocal EnableExtensions DisableDelayedExpansion
set "L=%~dp0..\build\larpguess.exe"
if not exist "%L%" (
    echo build\larpguess.exe not found: run windows\build-windows.cmd first
    exit /b 2
)
cd /d "%~dp0..\tests"
set "FAILED=0"
set "KEY=secret-key-001"

set "VER="
set /p VER=<..\version.txt
"%L%" --version | findstr /c:"LarpGuess %VER% " >nul || call :fail "--version does not match version.txt"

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
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" (
    call :fail "stdin/stdout filter, exit code %RC%"
    type win-err1.txt
) else (
    "%L%" -k %KEY% -r win-filter.ppm win-filter.txt >nul 2>win-err2.txt
    findstr /c:"inside of the image" win-filter.txt >nul || (
        call :fail "filter output extraction"
        for %%S in (win-filter.ppm) do echo filter output was %%~zS bytes
        type win-err1.txt
        type win-err2.txt
    )
)

echo.
echo == signatures
> win-clean.txt echo a b c d e f
"%L%" hide --public hello win-clean.txt win-hidden.txt >nul 2>&1
"%L%" clean -o win-cleaned.txt win-hidden.txt >nul 2>&1
fc /b win-clean.txt win-cleaned.txt >nul 2>&1 && (echo ok   clean restores text) || call :fail "clean text"
del win-clean.txt win-hidden.txt win-cleaned.txt >nul 2>&1
"%L%" selftest >nul 2>&1 && (echo ok   crypto self-test) || call :fail "crypto self-test"
"%L%" keygen win-alice >nul 2>&1 || call :fail "keygen alice"
"%L%" keygen win-bob >nul 2>&1 || call :fail "keygen bob"
"%L%" -k %KEY% -d message.txt --signature=Alice --sign win-alice.key test.png win-sig.png >nul 2>&1 || call :fail "embed signed"
"%L%" -k %KEY% --verify win-alice.pub -r win-sig.png win-sigmsg.txt >nul 2>win-sigerr.txt && (
    findstr /c:"inside of the image" win-sigmsg.txt >nul && findstr /c:"Stamp: Alice" win-sigerr.txt >nul && (echo ok   sign and verify) || call :fail "signed message or stamp lost"
) || call :fail "verify with the right key"
del /q win-sigmsg.txt 2>nul
"%L%" -k %KEY% --verify win-bob.pub -r win-sig.png win-sigmsg.txt >nul 2>&1 && call :fail "wrong key accepted"
if exist win-sigmsg.txt call :fail "message written despite failed verification"
"%L%" -k %KEY% --signature test.png win-stamp.png >nul 2>&1 || call :fail "stamp only"
"%L%" -k %KEY% -r win-stamp.png win-stampmsg.txt >nul 2>win-stamperr.txt
findstr /c:"Stamp: larpguess" win-stamperr.txt >nul && (echo ok   stamp only) || call :fail "default stamp"

echo.
echo == public payloads
"%L%" --public -k %KEY% -d message.txt test.png win-pubx.png >nul 2>&1 && call :fail "--public with -k accepted"
"%L%" --public --sign win-alice.key --signature=Alice -d message.txt test.png win-pub.png >nul 2>&1 || call :fail "embed public"
"%L%" --verify win-alice.pub -r win-pub.png win-pubmsg.txt >nul 2>win-puberr.txt && (
    findstr /c:"inside of the image" win-pubmsg.txt >nul && findstr /c:"Payload: public" win-puberr.txt >nul && (echo ok   public payload, no passphrase) || call :fail "public message or label lost"
) || call :fail "verify public payload without -k"
del /q win-pubmsg.txt 2>nul
"%L%" --verify win-bob.pub -r win-pub.png win-pubmsg.txt >nul 2>&1 && call :fail "wrong key accepted for public payload"
if exist win-pubmsg.txt call :fail "public message written despite failed verification"
"%L%" -r win-pub.png win-pubmsg.txt >nul 2>win-puberr.txt
findstr /c:"author NOT verified" win-puberr.txt >nul && (echo ok   unpinned key not trusted) || call :fail "embedded key presented as proof"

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
