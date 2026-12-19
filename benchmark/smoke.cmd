@echo off
setlocal

set "root=%~dp0.."
if not defined WHATDBG_BIN set "WHATDBG_BIN=%root%\Builds\Release\whatdbg.exe"

bun test "%root%\tests\smoke\smoke.test.ts"
set exitCode=%errorlevel%

type nul > "%~dp1smoke-samples.md"
exit /b %exitCode%
