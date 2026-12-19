@echo off
setlocal

set "root=%~dp0.."
set "eve=%root%\..\eve"

if not defined WHATDBG_BIN set "WHATDBG_BIN=%root%\Builds\Release\whatdbg.exe"
bun "%root%\benchmark\exit-windows.ts" "%eve%\Builds\Release\EVE_artefacts\Release\Standalone\EVE.exe" "%eve%"
set exitCode=%errorlevel%

type nul > "%~dp1exit-windows-samples.md"
exit /b %exitCode%
