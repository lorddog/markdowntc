:: MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
::
:: Copyright (c) 2026 LordDog
:: Open source — feel free to use, modify, and distribute.
:: Credits are appreciated but not required.

@echo off
setlocal

set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Release

set ROOT=%~dp0
set DIST=%ROOT%dist

if not exist "%DIST%" mkdir "%DIST%"

echo === x64 ===
cmake -B "%ROOT%build64" -A x64 "%ROOT%"
if errorlevel 1 goto :fail
cmake --build "%ROOT%build64" --config %CONFIG%
if errorlevel 1 goto :fail

echo.
echo === x86 ===
cmake -B "%ROOT%build32" -A Win32 "%ROOT%"
if errorlevel 1 goto :fail
cmake --build "%ROOT%build32" --config %CONFIG%
if errorlevel 1 goto :fail

echo.
echo === Ausgabe in %DIST% ===
dir "%DIST%\markdowntc.*"
goto :end

:fail
echo Build fehlgeschlagen.
exit /b 1

:end
endlocal
