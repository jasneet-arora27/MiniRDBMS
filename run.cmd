@echo off
setlocal
cd /d "%~dp0" || exit /b 1

set "compiler=g++.exe"
if exist "C:\msys64\ucrt64\bin\g++.exe" (
    set "compiler=C:\msys64\ucrt64\bin\g++.exe"
    set "PATH=C:\msys64\ucrt64\bin;%PATH%"
) else (
    where.exe g++.exe >nul 2>&1
    if errorlevel 1 (
        echo g++ was not found. Add your MinGW-w64 bin directory to PATH.
        exit /b 1
    )
)

set "build=%TEMP%\MiniRDBMS-%RANDOM%-%RANDOM%"
mkdir "%build%" || exit /b 1
set "log=%build%\build.log"
echo Building MiniRDBMS with "%compiler%"...
"%compiler%" -std=c++17 -Wall -Wextra -I"%~dp0include" "%~dp0src\database.cpp" "%~dp0src\globals.cpp" "%~dp0src\join.cpp" "%~dp0src\main.cpp" "%~dp0src\sqlparser.cpp" "%~dp0src\table.cpp" -o "%build%\MiniRDBMS.exe" >"%log%" 2>&1
set "result=%errorlevel%"
type "%log%"
if not "%result%"=="0" (
    echo Compiler exit code: %result%
    echo Build log: "%log%"
    exit /b %result%
)

"%build%\MiniRDBMS.exe"
set "result=%errorlevel%"
del "%build%\MiniRDBMS.exe" "%log%"
rd "%build%"
exit /b %result%
