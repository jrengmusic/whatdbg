#!/usr/bin/env bash

root="$(cd "$(dirname "$0")/.." && pwd)"

WHATDBG_BIN="${WHATDBG_BIN:-$root/Builds/Release/whatdbg}" bun test "$root/tests/mcp/mcp.test.ts"
exitCode=$?

: > "$(dirname "$1")/mcp-samples.md"
exit $exitCode
