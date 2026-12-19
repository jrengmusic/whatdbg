#!/usr/bin/env bash

root="$(cd "$(dirname "$0")/.." && pwd)"

WHATDBG_BIN="${WHATDBG_BIN:-$root/Builds/Release/whatdbg}" bun test "$root/tests/smoke/smoke.test.ts"
exitCode=$?

: > "$(dirname "$1")/smoke-samples.md"
exit $exitCode
