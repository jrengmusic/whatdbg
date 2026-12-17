# whatdbg Specification v1.0
## Cross-Platform Debug Adapter

**Repository:** https://github.com/jrengmusic/whatdbg

## Overview

**Purpose:** whatdbg is a DAP debug adapter for C/C++ development with neovim. On Windows it uses Microsoft's dbgeng (the engine behind WinDbg). On macOS it uses LLVM's liblldb (the engine behind Xcode's debugger). Both backends are embedded as BinaryData and extracted at runtime into `~/.config/whatdbg` (sidecar pattern).
**Target End-User:** C/C++ developer using neovim + nvim-dap on Windows or macOS.
**Core Workflow:** Launch or attach to any native executable (standalone apps, DAW-hosted plugins, services), set breakpoints, step through code, inspect variables, evaluate expressions — all from nvim-dap.
**Other modes:** `whatdbg --mcp` serves debug sessions as Model Context Protocol tools on stdin and stdout. Each session is a child whatdbg process. `whatdbg --help` prints the help page.

---

## Technology Stack

- **Language:** C++17
- **Framework:** JAM (console application, no GUI, no JUCE dependency)
- **Debug Engine:** Microsoft dbgeng COM API (Windows) / LLVM liblldb SB API (macOS) — both sidecar, embedded via BinaryData
- **Protocol:** Debug Adapter Protocol (DAP) over stdin/stdout
- **DAP Client:** nvim-dap + nvim-dap-ui
- **Build:** CMake + Ninja, MSVC toolchain (Windows) / Xcode clang toolchain (macOS)
- **Platform:** Windows 10+ (x64, ARM64) / macOS 12+ Monterey (arm64, x86_64)

---

## Core Principles

1. **Three threads, one way:**

   | Thread | Owns | Never does |
   |---|---|---|
   | Message thread (the main thread, the `jam::MessageManager` loop) | `Whatdbg`, `WHATDBGModel`, `Processor::prepare`, `Processor::releaseResources`, the `isRunning` attachment | an engine call; a write to stdout |
   | Engine context (`Processor`, a `jam::SerialContext`) | `Session`, `BreakpointManager`, `VariableManager`, `StopManager`, the `commands` table, the stdout frames (`addMessage`) | a touch of the `jam::Properties` tree |
   | Stdin readiness context (Windows: the default context of the `jam::AsyncOutputStream` in `jam::StdioServer`; macOS: the message loop) | the read of stdin into the input ring; at the end of stdin, the release store of `Id::isInputClosed` | anything else |

   The data flows one way: stdin → readiness context → `jam::StdioServer` input ring → engine context (`drainPendingRequests`, `onRequest`, `onCommand`) → `addMessage` → `jam::StdioServer` output ring → stdout. Model parameters flow from the engine context to the message thread. The end of stdin flows one way too: readiness context → `Id::isInputClosed` in the Model → engine context (`drainInputClosed`) → `Id::isRunning` → message thread.
2. **Engine events:** the platform backend (COM callbacks on Windows, `pollEvents` on macOS) reports through `Session::events`, keyed by `Id::`:

   | Key | Owner | Effect |
   |---|---|---|
   | `initialBreak`, `pause`, `exception`, `breakpoint`, `step`, `breakIn`, `moduleLoad` | `StopManager` | stores `stopReason` and its payload in the Model; `process` then runs one stop drain |
   | `targetProcessId` | `Processor` | stores `targetProcessId` |
   | `exited`, `terminated` | `Processor` | `executionState = exited`; `process` then runs `drainProcessExited`: `exited` and `terminated` events |
   | `running` | `Processor` | `executionState = running` |
   | `breakpointLocationFound` | `Processor` | `BreakpointManager::onBreakpointLocationFound` events |
   | `console`, `standardOutput`, `standardError` | `Processor` | one `output` event for each report |
   | `runInTerminal` | `Processor` | calls `triggerAsyncUpdate`; `process` then reads the launch channel |
   | `didAttach` | `Processor` | stores the attached state and sends the successful `launch` response |
   | `error` | `Processor` | sends a failed `launch` response with the error text |

   The backend never writes to stdout.
3. **Sidecar Isolation:** Debug engine DLLs/dylibs are extracted from BinaryData at startup. On Windows, `LoadLibraryExW` loads the extracted `dbgeng.dll`. On macOS, the process re-execs itself with `DYLD_LIBRARY_PATH` set, and dyld loads the extracted `liblldb.dylib`.
4. **BLESSED Compliance:** All code follows Bound, Lean, Explicit, SSOT, Stateless, Encapsulation, Deterministic principles.
5. **Debug-Only Logging:** File logging via `jam::Logger` into `~/.config/whatdbg/whatdbg.log`, compiled out in Release builds (`#if JAM_DEBUG`).

---

## Features

### Feature 1: Launch Mode

**User Flow (Happy Path), Windows:**
1. User starts debug session in nvim-dap with launch configuration
2. whatdbg receives DAP `launch` request with program path
3. With `console` set to `internalConsole`, whatdbg calls `CreateProcessW` with `CREATE_SUSPENDED | CREATE_NO_WINDOW`, then `AttachProcess` on the suspended process. Any other `console` value sends the `runInTerminal` reverse request; `Launcher` (`whatdbg --comm-file … --launch-target …`) creates the suspended target in the terminal of the client, and the adapter attaches to it. When the client does not support `runInTerminal`, the `launch` request gets an error response
4. The program starts with captured stdout and stderr (`internalConsole`), or in the terminal of the client (`runInTerminal`)
5. whatdbg stores the process id in `Id::targetProcessId`
6. Initial `EXCEPTION_BREAKPOINT` (INT3) fires — whatdbg holds target stopped
7. User's DAP client sends `configurationDone`
8. whatdbg emits DAP `process` event with `name` (the program path), `systemProcessId`, `isLocalProcess: true`, and `startMethod: "launch"`
9. whatdbg resumes target, emits DAP `thread` event with `reason: "started"`
10. DAW loads normally, user works with it

**User Flow (Happy Path), macOS:**
1. User starts debug session in nvim-dap with launch configuration
2. whatdbg receives DAP `launch` request with program path
3. With `console` set to `internalConsole`, whatdbg builds an `SBLaunchInfo` with `eLaunchFlagDebug | eLaunchFlagInheritTCCFromParent | eLaunchFlagStopAtEntry` and calls `target.Launch`. The target inherits the environment of the adapter, without the two variables of the re-exec. Any other `console` value goes through `runInTerminal` and `Launcher`, as on Windows
4. whatdbg captures PID from the returned `SBProcess`
5. The target stops at entry (liblldb's own stop-at-entry, not an injected breakpoint)
6. User's DAP client sends `configurationDone`
7. whatdbg emits DAP `process` event with `name` (the program path), `systemProcessId`, `isLocalProcess: true`, and `startMethod: "launch"`
8. whatdbg resumes target, emits DAP `thread` event with `reason: "started"`
9. The program runs normally, user works with it

**Edge Cases:**
- Program path with spaces: quoted automatically (`"C:\Program Files\..."`) on Windows; macOS passes the path to `SBDebugger::CreateTarget` without quotes
- Program not found: `CreateProcessW` (Windows) fails, or `CreateTarget` or `target.Launch` (macOS) gives no valid process; whatdbg sends a DAP error response
- Target crashes during launch: exit is observed via the platform's own event path (Windows `ExitProcess` callback, macOS `onProcessStateExited`), DAP `exited` + `terminated` events emitted; no `process` event is sent — the session never reaches the initial-break resume, and there is no live process to identify

**Error Handling:**

| Condition | User Sees | System Action |
|-----------|-----------|---------------|
| Invalid program path | DAP error response | Launch call fails, logged |
| Launch failure | DAP error response | Error logged, session not started |
| Client without `runInTerminal`, `console` not `internalConsole` | DAP error response | Session not started |

---

### Feature 2: Attach Mode

**User Flow (Happy Path):**
1. User starts debug session with attach configuration including PID
2. whatdbg attaches to the running process — Windows: `AttachProcess(0, pid, 0)` (invasive attach); macOS: `SBTarget::AttachToProcessWithID`
3. PID stored in the Model parameter `Id::targetProcessId`
4. whatdbg emits DAP `process` event with `name` (`"pid <n>"`), `systemProcessId`, `isLocalProcess: true`, and `startMethod: "attach"`
5. Target stops at the current instruction
6. User continues from configurationDone

**Edge Cases:**
- Invalid PID: attach call returns failure on both platforms
- Process exits during attach: observed via the platform's own event path (Windows `ExitProcess` callback, macOS `onProcessStateExited`)

---

### Feature 3: Breakpoints

**User Flow (Happy Path):**
1. User sets breakpoint in a source file via nvim-dap
2. DAP `setBreakpoints` request received with source path and line numbers
3. whatdbg calls `Session::addBreakpointByLocation` — Windows: `GetSourceEntriesByLine`, then `addBreakpoint` at the returned offset; macOS: `target.BreakpointCreateByLocation`
4. If resolved: response has `verified: true`
5. If not resolved (module not loaded yet): the registry entry keeps `resolvedLine` 0, response has `verified: false`. On Windows `engineId` is also empty; on macOS it holds the pending liblldb breakpoint
6. When a module loads: pending BPs are retried — Windows via the `LoadModule` callback after a per-module `.reload /f`; macOS via `onBreakpointEvent` (locations resolved or added), which reports `Session::events (breakpointLocationFound)`; the `Processor` entry calls `BreakpointManager::onBreakpointLocationFound`
7. When a BP hits: DAP `stopped` event with `reason: "breakpoint"` — Windows via the `Breakpoint` callback, macOS via the `lldb::eStopReasonBreakpoint` entry of the `stopReasons` table (`onBreakpointStop`)

**Deferred Resolution:**
- BPs set before module load: `resolvedLine` is 0 (on Windows `engineId` is also empty), resolved once the owning module loads
- Windows: BPs set after module load call `forceReloadAllSymbols()` (global `.reload /f`) once, then retry
- Resolution strategy: Windows calls `GetSourceEntriesByLine` with `DEBUG_GSEL_ALLOW_HIGHER | DEBUG_GSEL_NEAREST_ONLY`, so dbgeng gives the nearest executable line at or after the requested line. macOS calls `target.BreakpointCreateByLocation`, and liblldb resolves the line in every loaded module.
- On Windows, `BreakpointManager::hasUnresolvedBreakpoints()` (private) is the one truth for unresolved work. It derives the answer from the registry. On macOS liblldb resolves pending breakpoints.

**Edge Cases:**
- BP on function signature line: resolves to first executable line inside body (PDB/MSVC behavior)
- BP on blank/comment line: the engine moves it to the next executable line
- Module with `!` in name (e.g., "JRENG! Filter Strip"): `jam::String::quoted()` handles dbgeng command parsing
- Plugin removed and re-added: whatdbg retries only the breakpoints that are still pending when the new `LoadModule` arrives. dbgeng owns each breakpoint that is already resolved
- BP removed while unresolved: `removeOrphanedBreakpoints` erases it from the registry

**Error Handling:**

| Condition | User Sees | System Action |
|-----------|-----------|---------------|
| Source file not in any loaded module | `verified: false`, pending message | Registry entry keeps `resolvedLine` 0; on Windows also an empty `engineId` |
| `GetSourceEntriesByLine` gives no entry | BP stays unresolved | Registry entry keeps an empty `engineId`, no crash |
| Module load storm (100+ modules) | Brief delay during startup | Per-module `.reload /f` (not global) |

---

### Feature 4: Stepping

**User Flow (Happy Path), Windows:**
1. Target stopped at breakpoint or after pause
2. User presses F10 (next), F11 (stepIn), or stepOut keybinding
3. whatdbg calls `SetExecutionStatus(STEP_OVER/STEP_INTO)` or `Execute("gu")` for stepOut
4. `SetCodeLevel(DEBUG_LEVEL_SOURCE)` ensures source-level stepping (not instruction-level)
5. `Session::pollEvents` sees `WaitForEvent` return `S_OK` while `Id::isStepPending` is set and reports `events (step)`; the `StopManager` entry sets `Id::stopReason` to `step` when no other stop set it
6. DAP `stopped` event emitted with `reason: "step"`

**User Flow (Happy Path), macOS:**
1. Target stopped at breakpoint or after pause
2. User presses F10 (next), F11 (stepIn), or stepOut keybinding
3. whatdbg calls `Session::stepOver` (`SBThread::StepOver`), `Session::stepInto` (`SBThread::StepInto`), or `Session::stepOut` (`SBThread::StepOutOfFrame`)
4. `session.pollEvents` dispatches the resulting stop to `onStepStop` on `lldb::eStopReasonTrace` or `lldb::eStopReasonPlanComplete`, which reports `events (step)`; the `StopManager` entry sets `Id::stopReason` to `step` when no other stop set it
5. DAP `stopped` event emitted with `reason: "step"`

**stepOut Detection (Windows only):**
stepOut (`gu`) uses an internal breakpoint at the return address. The `Breakpoint` callback fires with an `engineId` that no registry entry holds. `BreakpointManager::appendBreakpointStoppedEvent` then emits `reason: "step"` instead of `"breakpoint"`. macOS's `SBThread::StepOutOfFrame` reports its completion directly as `eStopReasonPlanComplete` — no internal breakpoint is needed on that platform.

**Edge Cases:**
- Step into system code (no source): cursor shows disassembly location in stack, no source mapping
- Step during module load: on Windows the module load does not stop the step. After the step, `onReload` retries the pending breakpoints

---

### Feature 5: Pause

**User Flow (Happy Path), Windows:**
1. Target running, user presses pause in nvim-dap
2. DAP `pause` request received
3. whatdbg calls `OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_CREATE_THREAD, FALSE, targetProcessId)` + `DebugBreakProcess(handle)` + `CloseHandle(handle)`
4. Injected `EXCEPTION_BREAKPOINT` arrives via `Exception` callback
5. `onBreakpoint` (`Source/debug/Callbacks.cpp`) sees `Id::isPausePending` and reports `events (pause)`; the `StopManager` entry sets `Id::stopReason` to `pause`
6. DAP `stopped` event emitted with `reason: "pause"`
7. Stack trace shows current location (typically system code, not plugin code)
8. User can continue, set breakpoints, step, or inspect variables

**User Flow (Happy Path), macOS:**
1. Target running, user presses pause in nvim-dap
2. DAP `pause` request received
3. whatdbg calls `Session::interrupt`, which calls `SBProcess::SendAsyncInterrupt()` on the bound process
4. `session.pollEvents` dispatches the resulting stop to `onInterruptStop` on `lldb::eStopReasonInterrupt`, which reports `events (pause)`; the `StopManager` entry sets `Id::stopReason` to `pause`. A stop while `Id::isPausePending` is set also goes to `onInterruptStop`
5. DAP `stopped` event emitted with `reason: "pause"`
6. User can continue, set breakpoints, step, or inspect variables

**PID Source:**
- Launch mode: captured from `CreateProcess` callback via `GetProcessId(handle)` (Windows), or the launched `SBProcess` (macOS)
- Attach mode: stored directly from the `attach` request's `pid` argument in `Processor::onAttach`

**Edge Cases:**
- Windows: pause shows `ntdll!DbgBreakPoint` in stack — expected, the injected break-in thread
- Pause before the target runs (initial break): the pause stays pending, and the target stops after the resume
- Continue after pause: resumes normally on both platforms (Windows: `SetExecutionStatus` with `DEBUG_STATUS_GO`, or `DEBUG_STATUS_STEP_INTO` first when a breakpoint is at the current instruction; macOS: `SBProcess::Continue` in `Session::resume`)
- Breakpoints after pause: work normally; on Windows, `setBreakpoints` runs `.reload /f` when a breakpoint is unresolved
- nvim-dap "No thread to stop": fixed by emitting DAP `thread` event with `reason: "started"` on target start

---

### Feature 6: Variable Inspection

**User Flow (Happy Path):**
1. Target stopped at breakpoint/step/pause
2. nvim-dap sends `scopes` request with `frameId`
3. whatdbg decodes frameId → (threadSystemId, frameIndex) from `frameIdMap`
4. Sets thread context via `setCurrentThreadBySystemId`
5. Returns "Locals" scope with `variablesReference`
6. nvim-dap sends `variables` request with `variablesReference`
7. whatdbg calls `applyToLocals (frameIndex, function)` or `applyToVariableChildren (frameIndex, symbolIndex, function)`
8. Variables displayed with name, value, type, expand triangle for composite types

**Symbol Group (Windows):**
- `IDebugSymbolGroup2` via `GetScopeSymbolGroup2(DEBUG_SCOPE_GROUP_ALL)`
- Cached per frame via `getOrCreateSymbolGroup`, discarded at each resume, each step and on a change of thread
- Expansion via `ExpandSymbol`. Each expansion can change the index of every symbol in the group, so no code reads a group index after an expansion
- `Session::variables` records each value that a stop gave out: the index of its parent record, and its position below that parent. `findVariable` finds the group index from the record, and `expandVariable` expands the path to it

**Variable Values (macOS):**
- `SBFrame::GetVariables` returns the frame's `SBValue`s directly; `applyToVariable` gives each one's name, `getDisplayValue` text and type to the callable. `applyToVariableChildren` reads `SBValue::GetChildAtIndex` for expandable variables
- `Session::variables` holds each value that a stop gave out and that has children
- A variable shows 1024 children at most

**Symbol index (both platforms):** the position in `Session::variables`. A reference at any level stays valid after a change of frame or thread. `resetSymbolGroupCache` clears the list

**Value Formatting (formatSymbolValue, Windows):**
- `0n877` → `877` (dbgeng decimal prefix stripped)
- `0x00000000\`10db01b0` → `0x0000000010db01b0` (backtick stripped)
- `0x... class Foo *` → `0x...` (trailing type stripped from pointers)
- `class jam::String` / `struct Foo` → empty (type column + triangle sufficient)

**Pretty-Printing (Windows, 4 types):**
- `jam::String`: the `storage` child, formatted as `std::basic_string<char>` → `"actual content"`
- `std::basic_string<char>`: SSO detection on `_Myres < 16` (the capacity) → `_Buf` if true, else `_Ptr` → `"content"`
- `std::unique_ptr<T>`: `_Mypair._Myval2` → address or `null`
- `std::vector<T>`: `_Myfirst`/`_Mylast` pointer diff / element type size → `size=N`

**Pretty-Printing (macOS):** `SessionPrettyPrint_mac.cpp` formats `jam::String` through the `SBValue` summary of its `storage` child. liblldb formats every other type. `Session_mac.cpp` applies the filtered symbols below.

**Filtered Symbols (both platforms, `debug::shouldSkipSymbol`, `Source/debug/PrettyPrint.h`):**
- Any name starting with `<` — covers MSVC range-for internals (`<begin>$L0`, `<end>$L0`, `<range>$L0`) and unavailable-value sentinels
- `leakDetectorNNN` — JUCE leak detector members
- `__vfptr` — vtable pointers
- `juce::compileUnitMismatchSentinel` and `jam::compileUnitMismatchSentinel` — per-TU compile-unit mismatch guards of JUCE and JAM targets

**variablesReference Scheme:**
- `nextVariablesRef` counter, resets at each resume and each step
- Scope ref: maps to (threadSystemId, frameIndex, -1) — top-level locals
- Child ref: maps to (threadSystemId, frameIndex, symbolIndex) — expanded variable's children
- `variablesRefMap: jam::HashMap<int, std::tuple<std::uint32_t, int, int>>`

**Frame ID Scheme:**
- `nextFrameId` counter, resets at each resume and each step
- `onStackTrace` assigns unique IDs per frame across all threads
- `frameIdMap: jam::HashMap<int, std::pair<std::uint32_t, int>>` — frameId → (threadSystemId, frameIndex)

**Edge Cases:**
- Windows: `static constexpr` members: `<Value unavailable error>` — compiler optimized out, no runtime address
- Variables in optimized frames: `<unavailable>` — register not live
- Windows: `GetSymbolValueText` E_FAIL displayed as `<unavailable>`

---

### Feature 7: Expression Evaluation

**User Flow (Happy Path), Windows:**
1. Target stopped, user types expression in nvim-dap REPL
2. DAP `evaluate` request received with expression string and optional frameId
3. `Session::evaluateExpression` sets the scope of the frame with `setScope (frameIndex)` and creates a symbol group with `CreateSymbolGroup2`
4. It adds `SYMOPT_NO_PUBLICS` to the symbol options. A scope guard restores the previous options.
5. `AddSymbol (expression)` adds the expression to the group. Success needs the result `S_OK`.
6. `getSymbolValue` reads the value through `formatSymbolValue` and `prettyPrint`. The group dies with the call.
7. An empty result gives the error response `Could not evaluate: <expr>` from `Processor::onEvaluate`
8. DAP evaluate response with formatted result

**User Flow (Happy Path), macOS:**
1. Target stopped, user types expression in nvim-dap REPL
2. DAP `evaluate` request received with expression string and optional frameId
3. whatdbg calls `Session::evaluateExpression`, which selects the requested frame and reads the expression as a variable path with `SBFrame::GetValueForVariablePath`. Only when that fails, and the request `context` is not `hover`, it calls `SBFrame::EvaluateExpression`
4. The resulting `SBValue` is formatted through the same `getDisplayValue` path used for variable inspection
5. DAP evaluate response with formatted result

**Supported Expressions:**
- Local variable names: `parameterID`, `this`, `newValue`
- Member access: `this->processor`, `p->paramID`
- Pointer dereference: `*ptr`
- Array subscript: `arr[i]`
- Arithmetic: `x + y`, `a * b`
- Type casts: `(int*)addr`, `static_cast<float>(x)`
- sizeof: `sizeof(MyStruct)`

**Not Supported, Windows:**
- Method calls: `str.toRawUTF8()`, `vec.size()` — `AddSymbol` does not run code in the target
- Error text returned for unsupported expressions

**macOS:** `SBFrame::EvaluateExpression` is Clang-based and can execute code in the
target, so method-call support differs from Windows — not independently verified
by this document's audit pass; treat as untested.

**Edge Cases:**
- Hover evaluation: `supportsEvaluateForHovers: true` in capabilities
- Empty result: DAP error response "Could not evaluate: expression"

---

### Feature 8: Debuggee Output Capture

**User Flow (Happy Path), Windows:**
1. Target calls `DBG("message")` or `OutputDebugString("message")`
2. dbgeng intercepts via `Output2` callback with `arg & DEBUG_OUTPUT_DEBUGGEE`
3. The callback reports `Session::events (console, text)`
4. The `Processor` entry emits one DAP `output` event with `category: "console"` for each report
5. Message appears in nvim-dap REPL panel
6. With `internalConsole`, `Session::sendOutput` reads the stdout and stderr pipes of the target, and whatdbg sends `output` events with category `stdout` or `stderr`

**User Flow (Happy Path), macOS:**
1. Target writes to stdout or stderr
2. After each `pollEvents`, `Processor::drainOutput` calls `Session::sendOutput`, which reads `SBProcess::GetSTDOUT` and the stderr FIFO. It reads once for each pass while the target runs, and until no bytes remain after the target stops
3. Each read reports `Session::events (standardOutput or standardError, text)`
4. The `Processor` entry emits one DAP `output` event with category `"stdout"`/`"stderr"` for each report
5. Message appears in nvim-dap REPL panel

**Output Mask (Windows):**
`SetOutputMask(DEBUG_OUTPUT_NORMAL | DEBUG_OUTPUT_WARNING | DEBUG_OUTPUT_ERROR | DEBUG_OUTPUT_DEBUGGEE)` configured at initialization.

**Edge Cases:**
- Windows: engine diagnostic output (`DEBUG_OUTPUT_NORMAL`) is filtered out — only `DEBUG_OUTPUT_DEBUGGEE` captured
- Output during module loading: captured normally
- DAP Console vs REPL routing: output events go to dap-repl (nvim-dap-ui limitation #306, not configurable)
- macOS has no `os_log` capture — only the debuggee's own stdout/stderr streams are drained

---

### Feature 9: Multi-Thread Support

**User Flow (Happy Path):**
1. Target stopped, nvim-dap sends `threads` request
2. whatdbg enumerates all threads — Windows: `IDebugSystemObjects::GetThreadIdsByIndex`; macOS: `SBProcess::GetThreadAtIndex`
3. Thread names resolved — Windows: `GetThreadDescription` (Win10 1607+), fallback to "Thread <TID>", and `appendUnreportedThreads` adds the threads that dbgeng does not report, from a Toolhelp snapshot; macOS: `SBThread::GetName()`, and an unnamed thread has an empty name
4. OS TID used as DAP threadId
5. nvim-dap shows thread list in stacks panel
6. User clicks different thread → `stackTrace` request with that threadId
7. whatdbg calls `setCurrentThreadBySystemId` before `appendStackFrames`

**Thread Context:**
- `VariableManager::onScopes` decodes frameId → threadSystemId, sets thread context
- `VariableManager::onVariables` restores the thread that the variables reference carries
- Stopped events use `getEventThreadSystemId()` for the real event thread's OS TID

---

### Feature 10: Terminate / Disconnect

**User Flow:**
- `terminate` command, or `disconnect` with `terminateDebuggee: true` — kills the target process. Windows: `terminateDebuggee` calls `TerminateProcesses`; `shutdown` uses `DEBUG_END_ACTIVE_TERMINATE` when the target is still alive. macOS: `process.Signal (SIGKILL)` followed by `resume()`, so the kill's exit event is observed through the normal `pollEvents` path rather than torn down blind (see the zombie-termination fix below).
- `disconnect` without `terminateDebuggee` — detaches, target continues running. Windows: `DEBUG_END_ACTIVE_DETACH`. macOS: `process.Detach()`.

**Two call sites, same `EndMode`:** `Processor::onDisconnect`, on the engine context,
sends the response. For a detach it sets `Id::isRunning` to 0, and `Session::shutdown`
detaches in `onReleaseResources`. For a kill it calls `terminateDebuggee`,
sets `executionState` to `running` and stores a 5 s terminate deadline, so the
engine context keeps polling for the debuggee's exit, also after a kill that the
engine reports first as a signal stop. The client receives `exited` and `terminated`
when the exit arrives, and no `stopped` event for the kill. `Session::shutdown (EndMode)` runs once more in
`Processor::onReleaseResources` (via `getEndModeForExit()`) to finish tearing down
the session — `EndMode::passive` if the debuggee has already exited,
`EndMode::terminate` if `shouldTerminateOnExit` was set, otherwise `EndMode::detach`.

**macOS zombie-termination fix:** Terminating a launched (not attached) macOS
debuggee previously left it as an unreapable zombie (`STAT=Z`, reparented to
`launchd`, which never reaps a zombie it inherits) — a raw `::kill()` was
followed immediately by `SBDebugger::Destroy()` with no reap of the debuggee's
exit status in between, severing `debugserver`'s ptrace connection before the
kernel collected the exit. The fix sends `SIGKILL` through `SBProcess::Signal`
and then calls `resume()` so the kill's resulting exit event is observed via
`pollEvents`/`onProcessStateExited` before the session is torn down. `Session::shutdown` also guards
`SBDebugger::Destroy`/`Terminate` behind `debugger.IsValid()`, making a second
`shutdown()` call (the destructor calls it unconditionally after
`onReleaseResources` already called it) a no-op instead of a double-terminate.

---

### Feature 11: Target Crash / Exception Info Surfacing

**Trigger, Windows:** Second-chance unhandled exception in the debuggee process (dbgeng `EXCEPTION` event with `firstChance == 0`).

**Trigger, macOS:** A POSIX signal or Mach exception stop (`lldb::eStopReasonSignal` or `lldb::eStopReasonException`) reported through `onProcessStateStopped`.

**Detection:**
- Windows: `onUnknownException` (`Source/debug/Callbacks.cpp`) reports `events (exception, code, address, 0)` on second-chance. `onBreakpoint` does the same for an int3 that is not the initial break, a pause or a break-in. Both return `DEBUG_STATUS_BREAK`
- macOS: `onSignalStop`/`onExceptionStop` (`Source/debug/Session_mac.cpp`) report the same event, with `isMach` 1 for a Mach exception and 0 for a POSIX signal
- The `StopManager` entry stores `Id::stopReason = exception`, `Id::exceptionCode`, `Id::exceptionAddress`, `Id::isMachException`, and `Id::executionState = stopped`

**DAP Surfacing (`StopManager::drainExceptionStopped` in `Source/debug/StopManager.cpp`):**
- Emits `stopped` event with `reason: "exception"`, `text: <exception name>`, `description: "0x<code> at 0x<address>"`, `threadId: <event thread system id>`, `allThreadsStopped: true`
- Emits `output` event with `category: "stderr"` containing formatted crash summary
- Sets `stopReason` to `none`; preserves `exceptionCode` and `exceptionAddress` for subsequent `exceptionInfo` request

**`exceptionInfo` DAP Request Handler (`Processor::onExceptionInfo`, `Source/Processor.cpp`):**
- Responds with `exceptionId` (name or hex fallback), `description`, `breakMode: "unhandled"`

**Capability:** `supportsExceptionInfoRequest: true` advertised in `Source/dap/Types.cpp`. `appendCapabilities` writes only the capabilities that whatdbg has; an absent capability is not supported.

**Exception-Name Lookup:**
- Windows: NTSTATUS/SEH codes mapped to short names in `Source/debug/Session.cpp`, accessed via `debug::getExceptionName`
- macOS: two tables in `Source/debug/Session_mac.cpp` — `machExceptionNames` (Mach exception types) and `signalNames` (POSIX signals, several entries reusing a Mach exception's name for the signal that maps to it), selected by `isMachException` and accessed via the same `debug::getExceptionName (code, isMachException)`
- Both platforms fall back to `"0x<hex>"` for an unrecognized code

---

## Architecture Constraints

- No bail-out guards — positive nested checks; result returns (the value determined at that point) are correct and preferred, per MANIFESTO **E**
- No raw owning pointers — `ComPtr<T>` for COM objects (Windows); liblldb SB API value types own their own lifetime (macOS)
- No magic numbers — named constants
- `not`/`and`/`or` — never `!`/`&&`/`||`
- Brace initialization everywhere
- `#include <jam.h>` — never individual JAM modules
- Agents never run git commands
- Ignore all LSP errors (module system false positives)

---

## Success Criteria

A user can, on both Windows and macOS unless noted:
- [x] Launch or attach to a target and debug it (REAPER + JUCE plugin on Windows; any native macOS binary)
- [x] Set breakpoints in source code before or after module load
- [x] Hit breakpoints and see correct source location + stack trace
- [x] Step through code (next, stepIn, stepOut) at source level
- [x] Pause a running target and see current location
- [x] Inspect local variables with values at any stack frame
- [x] Expand structs/classes to see member values
- [x] See human-readable values for jam::String, std::string (Windows), std::unique_ptr
- [x] Evaluate expressions in the REPL (member access, arithmetic, casts)
- [x] See debuggee stdout/OutputDebugString/DBG() output in nvim-dap
- [x] Switch between threads and inspect their stack traces
- [x] Terminate the debug session and kill the target process without leaving a zombie (macOS)
- [x] Continue after pause and breakpoints still work
- [x] Disconnect and leave the target running (both platforms)

The system:
- [ ] Windows: compiles with MSVC — the JUCE-free code (2026-12-17) is not yet compiled on Windows
- [x] macOS: compiles with Xcode clang
- [x] Follows BLESSED principles throughout
- [x] Header doxygen present across `Source/Whatdbg.h`, `WHATDBGModel.h`,
      `Processor.h`, `Launcher.h`, `ToolServer.h`, `Session.h`, `debug/State.h`,
      `debug/Session.h`, `debug/BreakpointManager.h`, `debug/VariableManager.h`,
      `debug/StopManager.h`, `debug/Callbacks.h`, `debug/Loader.h`,
      `debug/PrettyPrint.h`, `dap/Types.h`; the project doxygen run gives no warning
- [x] Has debug-only file logging (zero overhead in Release)
- [x] Handles module load storms without freezing (per-module reload, Windows)
- [x] Caches symbol groups for stepping performance (Windows; liblldb owns
      equivalent caching internally on macOS)
- [x] `tests/smoke/baseline/` — one DAP transcript for each of the 22 scenarios, on each platform

---

**End of SPEC v1.0**

**JRENG!**
