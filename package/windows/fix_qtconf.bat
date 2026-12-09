@echo off
chcp 65001 >nul
REM Reset qt.conf after windeployqt: it writes the dev build dir absolute path
REM into [Paths] QmlImports, which is meaningless and misleading inside a release.
REM Usage: fix_qtconf.bat [target dir, default = <repo>/build/Output]
setlocal

set "HERE=%~dp0"
set "TARGET=%~1"
if "%TARGET%"=="" set "TARGET=%HERE%..\..\build\Output"

if not exist "%TARGET%" (
    echo [fix_qtconf] error: missing dir %TARGET%
    exit /b 1
)

set "CANON=%HERE%qt.conf"
if not exist "%CANON%" (
    echo [fix_qtconf] error: missing template %CANON%
    exit /b 1
)

copy /y "%CANON%" "%TARGET%\qt.conf" >nul
if errorlevel 1 (
    echo [fix_qtconf] error: cannot write %TARGET%\qt.conf
    exit /b 1
)

echo [fix_qtconf] ok: %TARGET%\qt.conf
endlocal
