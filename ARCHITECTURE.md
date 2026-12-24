# whatdbg - Architecture
## Cross-Platform DAP Debug Adapter (Windows dbgeng / macOS liblldb)

**Repository:** https://github.com/jrengmusic/whatdbg

**Purpose:** Single source of truth for project structure, patterns, and contracts.

**Status:** Active

**Last Updated:** 2026-12-18

**Version:** 0.0.1

---

## Project Overview

### Purpose

whatdbg is a cross-platform DAP (Debug Adapter Protocol) debug adapter for C/C++ development with neovim. On Windows it uses the dbgeng COM API (the engine behind WinDbg); on macOS it uses the liblldb SB API (LLVM's scriptable interface). Both backends bridge DAP requests from nvim-dap to native debug engine operations over stdin/stdout.

### Architecture Philosophy

- **JAM-native:** Use the infrastructure of JAM. whatdbg has no JUCE dependency. No hand-rolled abstractions, no manual callbacks, no manual threading primitives.
- **Audio processor shape:** `Whatdbg` is main. It owns the Model and the processor, and it listens on the message thread. `Processor` owns the stdio server (`jam::StdioServer`). `Processor` owns the engine atoms on its own serial context and runs each request and each stop there. The engine context is the hot path; the message thread is the traffic orchestrator.
- **SSOT:** `WHATDBGModel` (a `jam::Model`) holds every scalar of the session state. The registries live in the atom that owns them (`VariableManager`, `BreakpointManager`).
- **One-way data flow:** stdin → readiness context → `jam::StdioServer` input ring → engine context (`drainPendingRequests`, `onRequest`, `onCommand`) → `addMessage` → `jam::StdioServer` output ring → stdout. Model parameters flow from the engine context to the message thread.

### Technology Stack

- **Language:** C++17
- **Framework:** JAM. The program links `jam_core`, `jam_events`, `jam_data_structures`, `jam_terminal` and `jam_model_context_protocol` (`project-info.md`, `## modules`). The build tool that renders the help page also links the modules of `## help modules`. Each source file includes one framework header, `<jam.h>`.
- **Build System:** `cast` generates `CMakeLists.txt` and `Source/generated/*` from `project-info.md` and `cast/*.md`. CMake + Ninja underneath. Do not edit `CMakeLists.txt` or `Source/generated/*` by hand.
- **Platforms:**
  - Windows: MSVC via vcvarsall
  - macOS: Xcode clang, native architecture (CMake reads `uname -m`; the `liblldb/` chain stages the sidecar of that architecture into `Resources/macos/`)
- **Debug Engines:**
  - Windows: dbgeng COM API (sidecar DLLs embedded in BinaryData)
  - macOS: liblldb SB API (sidecar dylib embedded in BinaryData, per-arch)
- **Windows COM Pointers:** `Microsoft::WRL::ComPtr<T>` (RAII, no manual Release)
- **macOS SB API:** liblldb headers from `Resources/macos/include/lldb/API/`

---

## Threading Model

### Three Threads

| Thread | Owns | Never does |
|---|---|---|
| Message thread (the main thread, the `jam::MessageManager` loop) | `Whatdbg`, `WHATDBGModel`, `Processor::prepare` and `Processor::releaseResources` (each writes one request into the `requests` slot and calls `handleUpdateNow`), the `isRunning` attachment | an engine call; a write to stdout |
| Engine context (`Processor`, a `jam::SerialContext`) | `debug::Session`, `debug::BreakpointManager`, `debug::VariableManager`, `debug::StopManager`, the `commands` table, `drainPendingRequests`, `addMessage` | a touch of the `jam::Properties` tree |
| Stdin readiness context. Windows: the default context, `nullptr`, of the `jam::AsyncOutputStream` in `jam::StdioServer`. macOS: the message loop, because the program links no GUI module (`jam_gui_basics` is not linked) | the read of stdin into the input ring; at the end of stdin, the release store of `Id::isInputClosed` | anything else |

The engine context is a `jam::SerialContext`: a serial GCD queue on macOS, a thread pool with one thread on Windows. Each engine call, `Session::initialize` and `Session::shutdown` included, runs on it. DbgEng: "Clients are specific to the thread that created them. Calls from other threads fail immediately."

### The message loop

`Whatdbg` derives from `jam::ApplicationBase`. `runAdapter` (`Main.cpp`) sets `jam::ApplicationBase::createInstance` and calls `jam::ApplicationBase::main` with the sidecar path as the one parameter. `ApplicationBase::main` makes the calling thread the message thread, creates `Whatdbg`, calls `initialise`, and runs `jam::MessageManager::runDispatchLoop` until `quit` stops it. Then it calls `shutdown` and returns the application return value. `--help`, the launcher mode, `--mcp` and the macOS re-exec run in `main` before the adapter starts.

### The rings and the request slot

Each tick of the readiness context reads stdin straight into the input ring. `Processor` then calls `triggerAsyncUpdate` and `session.wake`, through the `onBytesReady` callback of `jam::StdioServer`. At the end of stdin the read result is -1. The callback then stores 1 to `Id::isInputClosed` with release order, before it notifies. The run ends when the engine context sets `Id::isRunning` to 0 (section End).

| Transport | Type | Capacity | Writer | Reader |
|---|---|---|---|---|
| input ring | `jam::ByteFIFO` in `jam::StdioServer` | `Processor::bufferSize` (1 MiB) | readiness context | engine context |
| output ring | `jam::ByteFIFO` in `jam::StdioServer` | 1 MiB | engine context | engine context (the flush drains it to stdout) |
| `requests` | `std::atomic<jam::JsonDocument*>` | one slot | message thread (`prepare`, `releaseResources`) | engine context (`process`) |
| Session rings | `jam::ByteFIFO`: `launcherBytes`, `standardErrorBytes` and `standardOutputBytes` | macOS: `launcherBytes` 4096, the two output rings 1024 each. Windows: 4096 each | engine context (`writeFromHandle (Handle)`; on macOS `writeFromDevice` for `standardOutputBytes`) | engine context (`applyPendingData`, `applyPendingText`) |

`process` first reads the input ring through `drainPendingRequests`. `jam::StdioProtocol::applyMessages` gives each complete `Content-Length` body as a view in the ring. `jam::JsonDocument::read` parses the body in place. The callback calls `onRequest`. `onRequest` runs the command at once, or, for a deferred command, interrupts the running target. Only `setBreakpoints` on Windows is deferred, while the target runs or launches. The callback returns `false` for a deferred request, so `applyMessages` stops at its frame. The deferred frame and every later frame stay in the ring, in arrival order, until the target stops. An incomplete frame also stays in the ring. `process` then runs `drainInputClosed` and the request in the `requests` slot.

`addMessage` writes the `Content-Length` header and the body into the output ring and flushes it to stdout. It never touches the `jam::Properties` tree. The readiness callbacks of the `Session` rings only notify: the stdout stream (Windows) and the stderr stream call `wake`, and the launcher stream reports `Id::runInTerminal`. The engine context fills and reads those rings.

### Thread Safety Rules

- The engine context makes every engine call, except `Session::wake`. The message thread writes no stdout.
- The readiness context calls `triggerAsyncUpdate` and `session.wake`. It calls no other `Processor` function. At the end of stdin it also stores `Id::isInputClosed` through `storeValue`, with release order. `drainInputClosed` loads it with acquire order, so the frames that came before the end of stdin are in the input ring when the engine reads it.
- `Session::wake` is the engine's own any-thread call: `SetInterrupt` "can be called at any time and from any thread"; on macOS a broadcast to the listener.
- `Model::storeValue` and `Parameters::load` are lock-free on any thread. `flush` and the `jam::Properties` tree are message-thread only.
- `Id::isRunning` reaches the message thread through `jam::Parameters::Attachment`. The attachment posts one async update, and its callback runs on the message thread.
- On Windows the COM callbacks fire synchronously inside `WaitForEvent`, on the engine context.

---

## Module Structure

### Module Map

```
Whatdbg (jam::ApplicationBase; main, message thread)
    |
    +-- WHATDBGModel (jam::Model; SESSION and EXCEPTION rows)
    +-- Processor (jam::SerialContext; engine context)
    |       +-- debug::Session (debug engine wrapper)
    |       |       [Windows]
    |       |       Session.cpp              — lifecycle: initialize, launch, attach, resume, shutdown,
    |       |                                  wake, stepping, thread control,
    |       |                                  symbol path, breakpoint API; variable inspection
    |       |       SessionPrettyPrint.cpp   — type formatters
    |       |       Callbacks.cpp            — COM callbacks, report through Session::events
    |       |       Loader.cpp               — sidecar DLL loader
    |       |       [macOS]
    |       |       Session_mac.cpp          — lifecycle, wake broadcaster, stepping, thread control,
    |       |                                  breakpoint API, variable inspection (SBValue tree)
    |       |       SessionPrettyPrint_mac.cpp — type formatters
    |       +-- debug::BreakpointManager (DAP-to-engine breakpoint registry)
    |       +-- debug::VariableManager (frameId and variablesReference registry)
    |       +-- debug::StopManager (the stops table and the stop drains)
    |       +-- std::atomic<jam::JsonDocument*> requests
    |       +-- jam::StdioServer stdio (input and output rings, stdin readiness; the last member)
dap::Types (DAP message builders over jam::JsonWriter)
Launcher (the --comm-file mode: starts the target in the terminal of the client)
ToolServer (jam::ApplicationBase; the --mcp mode)
    +-- Session (one MCP debug session; a child whatdbg process over stdio)
```

### Module Inventory

| Module | Location | Responsibility |
|--------|----------|----------------|
| Whatdbg | `Source/Whatdbg.h/.cpp` | Main. `jam::ApplicationBase`. Holds `model`, `processor`, and `isRunningAttachment`, in that order. The attachment callback: `Id::isRunning` at 0 sets the application return value from `Id::adapterExitCode` and calls `quit`. `initialise` calls `processor.prepare`. |
| WHATDBGModel | `Source/WHATDBGModel.h/.cpp` | `jam::Model` and `jam::Instance<WHATDBGModel>`. Root `Id::whatdbg`; rows `sessionTag` (`Id::session`) and `exceptionTag` (`Id::exception`). The constructor creates every parameter and stops the automatic flush. |
| Processor | `Source/Processor.h/.cpp` | `private jam::SerialContext`. Owns the atoms, the `requests` slot, and `stdio` (`jam::StdioServer`), the last member, so that its readiness callback stops before every member it touches. `prepare` and `releaseResources` write one request and wait in `handleUpdateNow`; `prepare` then opens `stdio`, and `releaseResources` first closes it. `process` reads the input ring through `drainPendingRequests`, runs the request, polls the engine, runs the stop drain, sends the end of the target, and checks the terminate deadline. `drainPendingRequests` frames, parses, and calls `onRequest`; it leaves a deferred frame in the ring. `addMessage` writes one frame to the output ring. Holds the DAP command bodies, `onPrepare`, `onReleaseResources`, `drainProcessExited`, `drainTerminateTimeout`, `getEndModeForExit`, and the engine `events` entries that are no stop. |
| debug::Session | `Source/debug/Session.h` | Cross-platform engine wrapper interface. `ComPtr<T>` (Windows) or SB API value types (macOS) behind one shared header. `events` is the `debug::Events` map through which the native code reports. |
| debug::Session (Win) | `Source/debug/Session.cpp` | initialize, launch, attach, resume, pollEvents, shutdown, wake (stores `isWakePending`, and calls `SetInterrupt (DEBUG_INTERRUPT_EXIT)` while `isWaiting`), stepping, thread ops, breakpoint API, symbol path, variable inspection, expression evaluation. |
| debug::Session pretty-print (Win) | `Source/debug/SessionPrettyPrint.cpp` | Formatters declared in `PrettyPrint.h`: prettyPrint, formatSymbolValue. The helpers stripDecimalPrefix, readTargetString, findChildByName and getChildValueText are local to the file. |
| debug::Session (mac) | `Source/debug/Session_mac.cpp` | liblldb SB API: initialize, launch, attach, resume, pollEvents, shutdown, wake (`broadcaster.BroadcastEventByType (wakeEventMask)`), stepping, thread ops, breakpoint API, variable inspection, expression evaluation. Each SB handle lives between `SBDebugger::Initialize` and `SBDebugger::Terminate`. |
| debug::Session pretty-print (mac) | `Source/debug/SessionPrettyPrint_mac.cpp` | Type formatter for `jam::String` via SB API. liblldb formats every other type. |
| debug::PrettyPrint | `Source/debug/PrettyPrint.h` | Declares the shared helpers `shouldSkipSymbol` and `isTypeNamed`, which `SessionPrettyPrint.cpp` defines for both platforms, and the type formatters of each platform. |
| State.h (namespace `debug`) | `Source/debug/State.h` | The enums `ExecutionState` and `StopReason`, and the alias `Events`. Holds no state. `Session.h` declares `getExceptionName`; each `Session[_mac].cpp` defines it. |
| debug::BreakpointManager | `Source/debug/BreakpointManager.h/.cpp` | DAP-to-engine breakpoint registry. `onSetBreakpoints`, `onModuleLoad`, `onReload`, `appendBreakpointStoppedEvent`, `onBreakpointLocationFound`. Private resolution machinery: `setBreakpointLocation`, `onSymbolsLoaded`, `hasUnresolvedBreakpoints`. |
| debug::VariableManager | `Source/debug/VariableManager.h/.cpp` | The frameId and variablesReference registry: `onStackTrace`, `onScopes`, `onVariables`, `selectFrameFromId`, `resetVariablesState`. |
| debug::StopManager | `Source/debug/StopManager.h/.cpp` | The `stops` table keyed by `StopReason`, the seven stop drains, and the stop `events` entries. `onStop ()` returns the DAP messages of the current stop, and none while a terminate deadline is pending. `resumeExecution ()` resumes the target and clears the registries of the last stop. |
| debug::Callbacks | `Source/debug/Callbacks.h/.cpp` | COM callback classes. Report through `Session::events` during `WaitForEvent`. [Windows only] |
| debug::Loader | `Source/debug/Loader.h/.cpp` | LoadLibraryExW from the sidecar path, with the sidecar folder as the first search folder of the dependent DLLs. Finds DebugCreate. [Windows only] |
| jam::StdioServer | `jam/jam_terminal/display/jam_StdioServer.h/.cpp` | A `jam::OutputStream` over two `jam::ByteFIFO` rings and one readiness source on stdin. `open (context, bufferSize, maximumPeriodMilliseconds)`, `applyPendingData`, `write`, `flush`. `onBytesReady` receives the read result. |
| jam::ByteFIFO | `jam/jam_core/containers/jam_ByteFIFO.h/.cpp` | The byte ring with one writer and one reader. `writeFromHandle (Handle)` and `writePendingData (Handle)` read and write a stdio handle. |
| dap::Types | `Source/dap/Types.h/.cpp` | DAP message builders over `jam::JsonWriter`: `appendResponse`, `appendErrorResponse`, `appendEvent`, `appendRequest`, `appendResponseMembers`, `appendEventMembers`, `appendRequestMembers`, `appendBreakpointChangedEvent`, `appendSource`, `appendCapabilities`, `appendRunInTerminalArguments`, `getRequest`, `getStoppedEvent`, `getExceptionStoppedEvent`, `getExceptionOutputEvent`, `getProcessEvent`, `getOutputEvent`, `getExceptionDescription`. `appendCapabilities` writes only the capabilities that whatdbg has. `nextSeq` reads and stores `Id::nextSequenceNumber`. |
| Launcher | `Source/Launcher.h/.cpp` | The `--comm-file` mode of whatdbg for `runInTerminal`. Creates the target suspended in the terminal of the client, sends its process id, waits for `didAttach`, and returns the exit code of the target. |
| ToolServer | `Source/ToolServer.h/.cpp` | The `--mcp` mode. `jam::ApplicationBase`, `jam::Properties::Listener` and `jam::AsyncUpdater`. Registers the MCP tools and sends each call to its `Session`. `closeSession` moves a session to `closedSessions`, and the next async update destroys it, because a session that ends is still on the call stack. |
| Session | `Source/Session.h/.cpp` | One MCP debug session: a child whatdbg process over stdio. Its state is a row of the `ToolServer` Model. A cancelled `launch` sends `terminate` to the child, and a cancelled `attach` sends `disconnect`. |
| Help page | `Source/HELP.md` | The build renders `HELP.md` to the terminal frame `HELP.frame` with a build tool that links the modules of `## help modules`. The frame is BinaryData. `whatdbg --help` writes its bytes to stdout. |

---

## Data Flow

### DAP Request (stdin to stdout)

```
stdin -> [readiness context] AsyncOutputStream tick (Windows) or message loop callback (macOS) -> StdioServer input ring
      -> onBytesReady -> triggerAsyncUpdate, session.wake
      -> [engine context] process -> drainPendingRequests -> stdio.applyPendingData -> StdioProtocol::applyMessages
      -> JsonDocument::read -> onRequest -> onCommand -> commands table -> on<Command>
      -> addMessage -> StdioServer output ring -> flush -> stdout
```

### Debug Event (engine to stdout)

```
[Windows] WaitForEvent -> COM callback (Callbacks.cpp) -> session.events.get (Id::...)
[macOS]   session.pollEvents -> onProcessEvent / onBreakpointEvent (Session_mac.cpp) -> session.events.get (Id::...)
                                       |
          StopManager entries: model.storeValue (stopReason, payload)
          Processor entries: exit and running store values; output, breakpoint location and launch results -> output ring
                                       |
          process: stopManager.onStop () -> one stop drain -> output ring
```

The `events` entries, by key:

| Key | Owner | Effect |
|---|---|---|
| `initialBreak` | StopManager | `stopReason = initialBreak`, `executionState = stopped` |
| `pause` | StopManager | `isPausePending = 0`, `stopReason = pause`, `executionState = stopped` |
| `exception` | StopManager | `stopReason = exception`, `exceptionCode`, `exceptionAddress`, `isMachException`, `executionState = stopped` |
| `breakpoint` | StopManager | `stopReason = breakpoint`, `breakpointEngineId`, `executionState = stopped` |
| `step` | StopManager | `isStepPending = 0`, `executionState = stopped`, `stopReason = step` when it is `none` |
| `breakIn` | StopManager | `isBreakInPending = 0`, `executionState = stopped`. `stopReason = breakIn`, and `drainBreakIn` resumes the target. While `isStepPending` is set, `stopReason = step`, so the step ends at the break-in |
| `moduleLoad` | StopManager | `stopReason = moduleLoad`; stores the image name in `Id::moduleLoad` |
| `targetProcessId` | Processor | stores `targetProcessId` |
| `exited` | Processor | `processExitCode`, `isStepPending = 0`, `executionState = exited`. After the poll, `drainOutput` sends the last output, then `drainProcessExited` sends the events |
| `terminated` | Processor | `isStepPending = 0`, `executionState = exited` |
| `running` | Processor | macOS only, because dbgeng reports no running state. `executionState = running`. While `isPausePending` is set, it calls `session.interrupt` again |
| `breakpointLocationFound` | Processor | `breakpointManager.onBreakpointLocationFound` messages |
| `console`, `standardOutput`, `standardError` | Processor | one `output` event for each report |
| `runInTerminal` | Processor | calls `triggerAsyncUpdate`; `process` then reads the launch channel |
| `didAttach` | Processor | stores the attached state and sends the successful `launch` response |
| `error` | Processor | sends a failed `launch` response with the error text |

### Breakpoint Resolution

```
setBreakpoints -> Processor::onSetBreakpoints -> BreakpointManager::onSetBreakpoints
    -> Session::addBreakpointByLocation, writes engineId/resolvedLine on success
       [Windows] IDebugSymbols3::GetSourceEntriesByLine, then Session::addBreakpoint
       [macOS]   SBTarget::BreakpointCreateByLocation
    -> response: verified or pending
    -> onReload () messages; it reloads symbols only when an entry is unresolved
    -> [Windows] pending entries resolve on module load: LoadModule -> stopReason moduleLoad
       -> StopManager::drainModuleLoaded -> BreakpointManager::onModuleLoad -> onSymbolsLoaded
    -> [macOS] liblldb resolves pending entries: onBreakpointEvent -> events (breakpointLocationFound)
       -> BreakpointManager::onBreakpointLocationFound
```

### Variable Inspection

```
stackTrace -> VariableManager::onStackTrace assigns unique frameIds (frameId -> threadSystemId, frameIndex)
scopes     -> VariableManager::onScopes allocates the variablesReference of the locals scope
variables  -> VariableManager::onVariables looks up (frameIndex, symbolIndex) in variablesRefMap
           [Windows] Session::applyToLocals / applyToVariableChildren via IDebugSymbolGroup2
           [macOS]   Session::applyToLocals / applyToVariableChildren via SBValue tree
           -> prettyPrint dispatches to per-type formatters
           -> child refs allocated for expandable variables
Each resume and each step calls resetVariablesState, so the ids of a stop end with that stop.
```

### Expression Evaluation

```
[Windows]
evaluate -> Session::evaluateExpression -> setScope (frameIndex) -> a symbol group of its own (CreateSymbolGroup2)
         -> AddSymbol (expression) with SYMOPT_NO_PUBLICS; success only when AddSymbol returns S_OK
         -> empty result: Processor::onEvaluate sends the error response "Could not evaluate: <expr>"

[macOS]
evaluate -> Session::evaluateExpression -> SBFrame::GetValueForVariablePath on the frame at frameIndex
         -> when that fails and the context is not hover: SBFrame::EvaluateExpression
         -> result formatted through the same prettyPrint dispatch as variable inspection
```

### Debuggee Output Capture

```
[Windows] OutputCallbacks::Output2 -> session.events.get (Id::console, text)
[Windows] internalConsole: the stdout and stderr of the target go to two named pipes
[macOS]   launch opens the FIFO whatdbg-stderr and redirects the target's stderr to it (AddOpenFileAction)

Processor::process -> session.pollEvents -> Processor::drainOutput -> Session::sendOutput
    sendOutput reads each stream once into its ring:
        [Windows] writeFromHandle on the stdout pipe and on the stderr pipe
        [macOS]   SBProcess::GetSTDOUT, and writeFromHandle on the stderr FIFO
    applyPendingText gives the complete UTF-8 characters -> session.events.get (Id::standardOutput or Id::standardError, text)
    while the target runs:  one sendOutput for each pass; more output wakes the next poll
    after the target stops: sendOutput until no stream has bytes
-> Processor entry -> one DAP output event for each report
```

### Exception Flow

```
[Windows] second-chance exception -> onUnknownException (Callbacks.cpp) -> events (exception)
[Windows] int3 with no pending pause or break-in -> onBreakpoint (Callbacks.cpp) -> events (exception)
[macOS]   signal or Mach exception stop -> onSignalStop / onExceptionStop (Session_mac.cpp) -> events (exception)
  -> StopManager entry stores stopReason, exceptionCode, exceptionAddress, isMachException
  -> process -> StopManager::drainExceptionStopped
      -- DAP stopped event (reason exception), then DAP output event (category stderr)
  -> nvim-dap requests stackTrace + exceptionInfo
  -> Processor::onStackTrace / onExceptionInfo respond
```

---

## The Engine Context

```
Processor::process ()
    1. drainPendingRequests ()                         // the input ring -> onRequest -> onCommand
    2. drainInputClosed ()                             // the end of stdin ends the run
    3. the request in the requests slot -> onCommand (request)
    4. when isPolling ():                              // isRunning is not 0, and the state is running or
                                                       // launching, or a terminate deadline is pending
           session.pollEvents (pollTimeoutMs)          // Windows: no time limit, 50 ms while a terminate deadline
                                                       // is pending, zero when a wake is pending.
                                                       // macOS: 50 ms rounds up to 1 s
           drainOutput ()                              // the output of the target
       otherwise:
           session.drainLauncherOutput ()
    5. when stopReason is initialBreak or breakIn: drainPendingRequests ()   // the drain resumes the target
    6. addMessages (stopManager.onStop ())             // one stop drain, by stopReason
    7. for each other stopReason but none: drainPendingRequests ()           // the client sees the stop first
    8. drainProcessExited ()                           // when executionState is exited
    9. drainTerminateTimeout ()
   10. when isRunning is not 0 and (isPolling () or the input is closed): triggerAsyncUpdate ()
```

`drainInputClosed` runs before the request of the slot. Thus in the `releaseResources` pass it runs before `onReleaseResources` shuts the session down.

While the target is stopped and no terminate is pending, statement 10 queues nothing, and the context has no work. The next request starts it. On macOS `Session::wake` ends a `pollEvents` wait at once when a request arrives while the target runs.

The stop entries, `exited`, `terminated`, `running` and `targetProcessId` store values. The entries for output, breakpoint locations and the launch channel send their messages at once. A DAP message of a stop or of the end of the target leaves after the poll, never inside an engine callback.

`stopReason` holds one stop cause at a time, so one drain runs per tick. `drainBreakpointHit` asks `BreakpointManager::appendBreakpointStoppedEvent` for the stopped event. That event has `reason: "step"` when no registry entry holds the engine id, as for the internal stepOut breakpoint.

### Start

1. `Whatdbg::initialise` calls `processor.prepare (sidecarDirectory)`.
2. `prepare` writes `dap::getRequest (prepare)` to the `requests` slot and waits in `handleUpdateNow`.
3. On the context, `onPrepare` calls `session.initialize`. On failure it stores `1` to `Id::adapterExitCode` and sets `Id::isRunning` to 0.
4. When `Id::isRunning` is not 0, `prepare` opens `stdio`. The readiness context then reads stdin, and the message loop runs.

### End

1. A drain (`drainProcessExited`, `drainTerminateTimeout`, `drainInputClosed`), `onDisconnect`, or `onPrepare` sets `Id::isRunning` to 0 on the context.
2. The attachment posts one async update. On the message thread its callback sets the return value and calls `quit`.
3. The members of `Whatdbg` die in reverse order: `isRunningAttachment`, `processor`, and `model`. Inside `Processor`, `stdio` dies first, so its readiness callback stops before every member it touches.
4. The end of stdin ends the run when no terminate is pending and no deferred request waits. `drainInputClosed` first applies the frames still in the input ring. Then, when `Id::terminateDeadlineMs` is 0, the target does not launch, and no break-in is pending for a running target, it sets `Id::isRunning` to 0. A pending terminate keeps the run until `drainProcessExited` or `drainTerminateTimeout`. When the exit event comes first, `drainProcessExited` sends the `exited` and `terminated` events. When the deadline comes first, `drainTerminateTimeout` ends the run and sends no event; `getEndModeForExit` then gives `EndMode::terminate`, so `Session::shutdown` kills the target. A pending break-in keeps the deferred frames in the ring until the target stops, and the next pass applies them.
5. `~Processor` calls `releaseResources`: `stdio.close`, `cancelPendingUpdate`, a `releaseResources` request, and `handleUpdateNow`. On the context `process` first runs the frames still in the input ring and `drainInputClosed`, then the request. `onReleaseResources` calls `session.shutdown (getEndModeForExit ())` and stores `ExecutionState::idle`.

---

## State Management

### WHATDBGModel

| Row | Parameter | Type | Default |
|---|---|---|---|
| SESSION | `Id::executionState` | int | `ExecutionState::idle` |
| SESSION | `Id::stopReason` | int | `StopReason::none` |
| SESSION | `Id::processExitCode` | int | 0 |
| SESSION | `Id::targetProcessId` | int64 | 0 |
| SESSION | `Id::terminateDeadlineMs` | int64 | 0 |
| SESSION | `Id::isRunning` | int | 1 |
| SESSION | `Id::shouldTerminateOnExit` | int | 0 |
| SESSION | `Id::isConfigurationDone` | int | 0 |
| SESSION | `Id::isStepPending` | int | 0 |
| SESSION | `Id::isPausePending` | int | 0 |
| SESSION | `Id::isBreakInPending` | int | 0 |
| SESSION | `Id::isRunInTerminalSupported` | int | 0 |
| SESSION | `Id::isInputClosed` | int | 0 |
| SESSION | `Id::launchSequenceNumber` | int | 0 |
| SESSION | `Id::breakpointEngineId` | int | 0 |
| SESSION | `Id::nextSequenceNumber` | int | 1 |
| SESSION | `Id::adapterExitCode` | int | 0 |
| SESSION | `Id::program` | text | empty |
| SESSION | `Id::moduleLoad` | text | empty |
| EXCEPTION | `Id::exceptionCode` | int64 | 0 |
| EXCEPTION | `Id::exceptionAddress` | int64 | 0 |
| EXCEPTION | `Id::isMachException` | int | 0 |

`addInt` creates each `int`, `bool` and enum parameter. `addInt64` creates each `uint32` and `uint64` parameter. `addText` creates each text parameter. `Id::program` is the launched program, and `Id::moduleLoad` is the image name of the last module load.

### The other homes

| State | Home |
|---|---|
| `nextVariablesRef`, `variablesRefMap`, `nextFrameId`, `frameIdMap` | members of `debug::VariableManager` |
| the breakpoint registry and `nextDapId` | members of `debug::BreakpointManager` |

---

## Key Design Decisions

### Decision: Audio processor shape — engine context, message loop, and Model

**Context:** The old record (version 0.6.0 of this document) held three threading decisions: two threads with no event-driven delivery, AbstractFifo stdin buffering, and no JUCE message loop. The first design had three threads (stdin, COM, message) with callAsync notifications. The record names four failure causes: COM thread isolation issues, callback flooding, message thread starvation, and timing bugs. The two-thread loop that replaced it polled the engine, slept 10 ms for each pass of a stopped target, and on macOS made a request wait for the poll to end, up to 1 s.

**Decision:** whatdbg has the shape of an audio processor. `Whatdbg` is main, a `jam::ApplicationBase` on the `jam::MessageManager` loop. It owns `WHATDBGModel` and `Processor`. `Processor` owns `jam::StdioServer` and the atoms on its `jam::SerialContext` and runs each request and each stop there. The threads, the rings, the request slot, and the one-way flow are those of section Threading Model.

**Rationale:**
- ARCHITECT, on the thread owner of the engine: *"crossplatform. lldb, dbgeng should be at its own hot path lock free path this is isomporhic to audio thread, which how we design eve, end with audio architecture discipline, the traffic orchestrator state machine with jam::Model is at message thread"*.
- ARCHITECT, on the shape: *"exactly. the shape, the principle, the contract, not derived. those layers are ENCAPSULATION."* and *"EVEProcessor is `main`, owner of all hot path"*.
- ARCHITECT, on event latency: *"Send at once"*. `Id::isRunning` reaches the message thread at once through `storeValue` and `jam::Parameters::Attachment`.
- The four failure causes, each answered:

| Cause | Answer |
|---|---|
| COM thread isolation issues | The engine context is one thread on Windows: minimum 1, maximum 1. Each engine call, `initialize` and `shutdown` included, runs on it. |
| callback flooding | `jam::SerialContext::triggerAsyncUpdate` queues one update while one is pending. One tick of the engine context reads each frame in the input ring. |
| message thread starvation | The message thread makes no engine call and no stdout write. It waits for the engine context only in `prepare` and `releaseResources`, outside the message loop. |
| timing bugs | One context writes the output ring, so it is the one author of the DAP order. |

- The timings of the smoke suite under scout, macOS, 22 scenarios: `epoch` median 4.7708e10 ns (±0.011%) against 4.7065e10 ns in the baseline; `user` 2.338e9 ns (±0.54%) against 1.993e9 ns; `system` 1.376e9 ns (±1.32%) against 1.120e9 ns. Reports: `benchmark/smoke-report.md`, `benchmark/smoke-report-baseline.md`. The sample report `benchmark/smoke-sample-report.md` puts the most samples in liblldb frames.

### Decision: Dispatch Table for DAP Commands

**Context:** An earlier revision used an else-if chain across DAP command names.

**Decision:** The `commands` table of `Processor` is a `jam::Function::Map<jam::Identifier, jam::Function::pointerCapacity, void (const jam::JsonDocument&)>`. The `Processor` constructor fills it with `.add (name, lambda)`: the DAP commands, plus `prepare` and `releaseResources`, the two tells of the lifecycle. `onCommand` does a single map lookup.

**Rationale:** O(1) dispatch, no branch cascade, new commands added by inserting one map entry.

### Decision: Session Split (two files per platform)

**Context:** A single Session file grows past the point where lifecycle, inspection, and type-formatting concerns stay separable.

**Decision:** Split per platform into `Session[_mac].cpp` and `SessionPrettyPrint[_mac].cpp`. `Session[_mac].cpp` holds the lifecycle and the variable inspection. `SessionPrettyPrint[_mac].cpp` holds the type formatters. ARCHITECT: "Merge only". `PrettyPrint.h` declares the type formatters that the Session files call, and the shared helpers.

**Rationale:** One object is one header and one `.cpp` (CODING.md). Each `Session[_mac].cpp` holds the whole Session object. `Session.h`'s interface is the same on both platforms — the split is implementation-only, selected by `#if JAM_WINDOWS` and `#if JAM_MAC` inside each file.

### Decision: Symbol Group Cache

**Context:** IDebugSymbolGroup2 is expensive to create. scopes and variables requests arrive sequentially for the same frame.

**Decision:** Windows caches the last created group by frameIndex. `Session::variables` holds each value that a stop gave out, and the symbol index is the position in that list. macOS keeps the `SBValue` of each value that has children. Windows keeps the parent record and the position below that parent, because dbgeng can change every group index at each expansion. `findVariable` finds the index from the record and never expands; `expandVariable` expands the path to a record. No code reads an index after an expansion. Both platforms discard the list through resetSymbolGroupCache() at each resume, each step and a terminate. On Windows a change of thread also discards the cached group. An expression gets a group of its own, so the cached group holds the scope only.

**Rationale:** Avoids a new `GetScopeSymbolGroup2` call for each variables request of the same frame.

### Decision: Terminate vs Disconnect

**Context:** DAP specifies separate `terminate` and `disconnect` commands with optional `terminateDebuggee`.

**Decision:** Both route to `Processor::onDisconnect`. `EndMode` (`Source/debug/Session.h`) selects the end. `Session::shutdown (EndMode)` dispatches on three cases:
- `terminate` — kills the debuggee; used when `terminate` arrives, or `disconnect` arrives with `terminateDebuggee: true`. Windows: `terminateDebuggee` calls `TerminateProcesses`; `shutdown` uses `DEBUG_END_ACTIVE_TERMINATE` when the target is still alive. macOS: `process.Signal (SIGKILL)` followed by `resume()`.
- `detach` — releases the debuggee, which keeps running. Windows: `DEBUG_END_ACTIVE_DETACH`. macOS: `process.Detach()`.
- `passive` — the target has already exited; releases session state only.

The readiness callback calls `session.wake ()` when a request arrives, so a running `WaitForEvent` returns and the engine context reads `disconnect` or `terminate`.

`onDisconnect` sends the response. For a kill it then calls `terminateDebuggee`. For a detach it sets `Id::isRunning` to 0, and `Session::shutdown (EndMode::detach)` detaches in `onReleaseResources`. While a terminate deadline is pending, a second request gets its response only. On the kill path `onDisconnect` sets `executionState` to `running` and stores a terminate deadline of 5 s, so the context keeps polling for the exit event. A kill that the engine reports first as a signal stop sets `executionState` to `stopped`; the pending deadline keeps the context polling, so the exit event that follows is observed. `StopManager::onStop` sends no message while the deadline is pending. Thus the client receives `exited` and `terminated`, and no `stopped` event for the kill. At the deadline, `drainTerminateTimeout` ends the session and sends no event, and `Session::shutdown` kills the target. `Session::shutdown` runs in `onReleaseResources`, via `getEndModeForExit()`. `~Session` calls it again, and the `debugger.IsValid()` test makes that second call a no-op.

**macOS zombie fix:** `Session::terminateDebuggee` sends `SIGKILL` via `process.Signal`, then calls `resume()` so the normal `pollEvents` path observes the debuggee's exit through liblldb's own state machine before anything tears the session down. `Session::shutdown`'s `EndMode::terminate` case does the same pair as a fallback. `shutdown` calls `SBDebugger::Destroy` only while `debugger.IsValid()`: `onReleaseResources` calls `shutdown`, and `~Session()` calls it again, so the second call is a no-op. The prior defect was a raw `::kill()` followed immediately by `SBDebugger::Destroy()` with no reap in between, which severed `debugserver`'s ptrace connection before the kernel collected the debuggee's exit status.

---

## Stepping Implementation

`Processor::onStep` makes the thread of the request current, and sets `Id::isStepPending` to 1 for each command on both platforms.

- `next` (step over):
  - Windows: `SetExecutionStatus(DEBUG_STATUS_STEP_OVER)`
  - macOS: `Session::stepOver` → `SBThread::StepOver(eOnlyDuringStepping)` on the selected thread
- `stepIn` (step into):
  - Windows: `SetExecutionStatus(DEBUG_STATUS_STEP_INTO)`
  - macOS: `Session::stepInto` → `SBThread::StepInto()`
- `stepOut` (step out):
  - Windows: `Execute("gu")` — runs until return; the stop at the resulting internal breakpoint gives `reason: "step"`, because `appendBreakpointStoppedEvent` finds no registry entry for its engine id
  - macOS: `Session::stepOut` → `SBThread::StepOutOfFrame(frame)`
- Step completion detection:
  - Windows: `Session::pollEvents` sees `WaitForEvent` return `S_OK` while `Id::isStepPending` is set, and reports `events (step)`
  - macOS: `lldb::eStopReasonTrace` and `lldb::eStopReasonPlanComplete` route to `onStepStop`, which reports `events (step)`
  - The `step` entry writes `stopReason = step` only when `stopReason` is `none`, on both platforms

## Pause Implementation

- `pause`:
  - Windows: `Session::interrupt` → `OpenProcess(pid)`, `DebugBreakProcess`; `Id::isPausePending` = 1
  - macOS: `Session::interrupt` → `SBProcess::SendAsyncInterrupt()`; `Id::isPausePending` = 1
  - The response reports the result of `Session::interrupt`. A target that is already stopped gives success
  - A pause during the initial break or a break-in stays pending until the target runs. On Windows the injected thread stops the target. On macOS the `running` entry sends the interrupt again
- Pause detection:
  - Windows: the injected int3 arrives at `onBreakpoint` (`Callbacks.cpp`), which reports `events (pause)` while `Id::isPausePending` is set
  - macOS: `lldb::eStopReasonInterrupt` routes to `onInterruptStop`. A stop while `Id::isPausePending` is set also goes to `onInterruptStop`
- Emits stopped/pause event with the current event thread's system ID

## Multi-Thread Support

- `appendThreads`:
  - Windows: `IDebugSystemObjects::GetThreadIdsByIndex`, `GetThreadDescription` per thread. Then `appendUnreportedThreads` adds the threads that dbgeng does not report, from a Toolhelp snapshot. `setScope` uses the thread context for such a thread
  - macOS: `SBProcess::GetThreadAtIndex`, `SBThread::GetName()` per thread; an unnamed thread has an empty name
- `getEventThreadSystemId()`: resolves the reporting thread's OS thread ID on both platforms
- `setCurrentThreadBySystemId()`: selects the given OS thread as current on both platforms
- Frame ID map: `VariableManager::onStackTrace` assigns unique IDs per frame, stores (threadSystemId, frameIndex)
- `scopes`/`variables` restore thread context via `setCurrentThreadBySystemId` before inspecting

---

## File Structure

```
whatdbg/
    project-info.md                     Build manifest — cast reads this
    cast/
        spell.md                        Output rows and toolchain wiring
        cmake.cast                      CMakeLists template
        identifiers.md                  Id:: vocabulary
        files.md                        files:: names: BinaryData, config folder, sidecar, FIFO and pipe names
        text.md                         text:: strings: diagnostics and tokens
        source.cast                     Templates of the generated headers
        signing.md                      Signing identities and entitlements
        installer.cast                  Installer templates: distribution.xml, installer.nsi, RELEASE.md
        installer/                      GENERATED mac/distribution.xml and win/installer.nsi; resources/ holds the artwork
    CMakeLists.txt                      GENERATED — do not edit
    entitlements.plist                  GENERATED — macOS codesign entitlements
    gh.cmake                            GENERATED — GitHub release upload
    liblldbBundle.cmake                 GENERATED — runs the liblldb/ project
    RELEASE.md                          GENERATED — release notes
    help/HelpFrames.cpp                 Build tool that renders HELP.md
    README.md, CLAUDE.md, DEBT.md, LICENSE
    ARCHITECTURE.md
    SPEC.md
    Source/
        Main.cpp                        Entry point: _NO_DEBUG_HEAP for each target (Windows), --help, runLauncher, runToolServer, sidecar extraction, re-exec trampoline (macOS), runAdapter
        HELP.md                         The --help page
        tools.json                      MCP tool list, BinaryData
        Whatdbg.h / .cpp                Main: jam::ApplicationBase, isRunning attachment, quit
        WHATDBGModel.h / .cpp           The Model: SESSION and EXCEPTION rows
        Processor.h / .cpp              Engine context: stdio rings, request slot, commands table, command bodies, process
        Launcher.h / .cpp               The --comm-file mode for runInTerminal
        ToolServer.h / .cpp             The --mcp mode: MCP tools
        Session.h / .cpp                One MCP debug session over a child whatdbg process
        generated/                      GENERATED — do not edit
            ProjectInfo.h, Generated.h / .cpp, Identifiers.h, Files.h, Text.h
        debug/
            State.h                     ExecutionState, StopReason, Events
            Session.h                   Debug engine wrapper interface (shared), BreakpointLocation, getExceptionName
            Session.cpp                 [Windows] Lifecycle, wake, stepping, thread ops, breakpoint API, inspection
            SessionPrettyPrint.cpp      [Windows] Type formatters
            Session_mac.cpp             [macOS] Lifecycle, wake broadcaster, stepping, thread ops, breakpoint API, inspection
            SessionPrettyPrint_mac.cpp  [macOS] Type formatters
            PrettyPrint.h               Shared helpers (shouldSkipSymbol, isTypeNamed) and the type formatters
            Loader.h / .cpp             [Windows] Sidecar DLL loader
            Callbacks.h / .cpp          [Windows] COM callbacks -> Session::events
            BreakpointManager.h / .cpp  DAP-to-engine breakpoint registry
            VariableManager.h / .cpp    frameId and variablesReference registry
            StopManager.h / .cpp        Stops table and stop drains
        dap/
            Types.h / .cpp              DAP message builders, nextSeq
    tests/
        smoke/
            spell.md                    cast builds the fixtures into tests/smoke/build/
            fixture.cpp                 Standard breakpoint/variables/evaluate fixture
            fixture_wait.cpp            Long-running fixture for attach/pause
            fixture_crash.cpp           Fixture that raises an unhandled exception
            fixture_module.cpp          Module that loads late (pending breakpoint)
            fixture_load.cpp            Loads fixture_module
            baseline/macos/, baseline/windows/   Transcript baselines
            *.ts                        Bun test runner (bun test) of the scenarios for benchmark/smoke.sh and smoke.cmd
        mcp/                            Bun test runner (bun test) of the MCP scenario for benchmark/mcp.sh
    benchmark/
        smoke.md, smoke.sh              scout manifest and launcher, macOS
        smoke-windows.md, smoke.cmd     scout manifest and launcher, Windows
        smoke-sample.md                 scout manifest with stack samples, macOS
        mcp.md, mcp.sh                  scout manifest and launcher of the MCP scenario
        exit-windows*.md, .cmd, .ts     scout manifests and launchers: close and exit under DAP, Windows
        smoke-report-baseline.md        Baseline timing, 2026-11-17
        smoke-report.md                 Timing, 2026-11-22
        *-report*.md, *-samples.md      The other reports
    Resources/
        windows/
            x64/, arm64/
                dbgeng.dll, dbghelp.dll, dbgcore.dll, symsrv.dll
        macos/                          (staged by liblldb/)
            arm64/
                liblldb.dylib           (Git LFS)
            include/lldb/               lldb-*.h, and API/ with the SB API headers
            licenses/LLVM-LICENSE.TXT
    Builds/                             (gitignored — build output)
        Release/                        (CMake/Ninja build tree — Release)
        Debug/                          (CMake/Ninja build tree — Debug)
    liblldb/                            Child cast project — ExternalProject build of the pinned LLVM liblldb, staged into Resources/macos/
    build.sh                            Copy of cast/build.sh — escape hatch. On Windows it imports the vcvarsall x64 environment.
    carol/
        SPRINT-LOG.md                   Cross-session sprint memory
```

---

## Glossary

| Term | Definition |
|------|------------|
| DAP | Debug Adapter Protocol. JSON-RPC over stdin/stdout. |
| dbgeng | Windows Debug Engine COM API (the engine behind WinDbg). |
| liblldb | LLVM's debugger library. Exposed via the SB (Scriptable Bridge) API. |
| SB API | liblldb's public C++ interface (`lldb::SBDebugger`, `SBTarget`, `SBProcess`, etc.). |
| Sidecar | Pinned debug engine binaries embedded in BinaryData, extracted at runtime into `~/.config/whatdbg`. Windows: DLLs extracted to `dbgeng/` and loaded via `LoadLibrary`. macOS: `liblldb.dylib` extracted to `liblldb/`, then the process re-execs itself with `DYLD_LIBRARY_PATH` set so dyld resolves SB API symbols. |
| Re-exec trampoline | macOS startup pattern: `Main.cpp` extracts `liblldb.dylib`, sets `DYLD_LIBRARY_PATH`, then `execv`s itself. The second exec finds the dylib and proceeds normally. |
| WaitForEvent | Blocking dbgeng call (Windows) that processes debug events. |
| SSOT | Single Source of Truth. |
| Engine context | The `jam::SerialContext` base of `Processor`. Every engine call except `Session::wake` runs on it. |
| Ring | A `jam::ByteFIFO` byte ring: the `jam::StdioServer` input and output, and the Session rings. |
| Request slot | `Processor::requests`, a `std::atomic<jam::JsonDocument*>`. |
| SPSC | Single Producer Single Consumer. |
| prettyPrint | Per-type value formatter for jam::String, std::string, std::unique_ptr, std::vector on Windows. macOS formats `jam::String` only; liblldb formats every other type. |
| dispatch table | `commands`, a `jam::Function::Map<jam::Identifier, jam::Function::pointerCapacity, void (const jam::JsonDocument&)>`, in `Processor`. `onCommand` looks up the DAP command name. |
| cast | Code generator. It reads `project-info.md` and `cast/*.md`. It writes `CMakeLists.txt`, `Source/generated/*`, `gh.cmake`, `liblldbBundle.cmake`, `RELEASE.md`, `entitlements.plist`, `cast/installer/mac/distribution.xml` and `cast/installer/win/installer.nsi`. It then runs the selected toolchain row. |
| toolchain row | A row in the `## toolchain` table of `project-info.md`. |
| `jam::Instance<T>` | CRTP base in jam_core. It gives `getInstance()`. `WHATDBGModel` derives from it. |
| `jam::Union` | Packed transport type in jam_core. `BreakpointLocation` uses it. |
| BreakpointLocation | `jam::Union<std::int32_t, std::int32_t>`. It carries an engine breakpoint ID and a resolved line. |
| help frame | `HELP.frame`, the rendered `--help` page in BinaryData. |

---

## Revision History

| Version | Date | Author | Changes |
|---------|------|--------|---------|
| 0.1 | 2026-03-30 | COUNSELOR | Initial draft (three-thread model) |
| 0.2 | 2026-03-31 | COUNSELOR | Simplified to two-thread model, dropped JUCE message system |
| 0.3 | 2026-04-01 | MACHINIST | Session split (3 files), variable inspection, expression eval, OutputDebugString, pause, multi-thread, stepping, terminate/disconnect, symbol group cache, dispatch table, DynObj consolidation |
| 0.4.0 | 2026-04-24 | ENGINEER | Cross-platform: macOS liblldb backend (Session_mac, SessionInspection_mac, SessionPrettyPrint_mac), per-arch sidecar layout, re-exec trampoline, JAM build system (`configure_app()`), updated stack and module map |
| 0.5.0 | 2026-09-02 | COUNSELOR | Build moved to `cast` (`project-info.md`, `cast/spell.md`, `cast/cmake.cast`); `jam::Context` replaced by `jam::Instance`; `Log.h` replaced by `jam::debug::Log`; `BreakpointInfo` collapsed and `BreakpointLocation` added; Session out-parameters removed; `getOffsetByLine` split into `getOffsetStatus` and `getOffset` |
| 0.6.0 | 2026-09-03 | COUNSELOR | Corrected this document against the codebase: main loop, module map, and data-flow diagrams rewritten cross-platform; macOS zombie-termination fix documented under Terminate vs Disconnect; stepping/pause/multi-thread sections given macOS equivalents |
| 0.7.0 | 2026-11-14 | COUNSELOR | Audio processor shape: `Whatdbg` (JUCEApplicationBase) on the message loop, `WHATDBGModel`, `Processor` on the engine context, the `requests` and `messages` lanes, `VariableManager`, `StopManager`, `dap::Writer`, `dap::FIFO`, `Session::wake/cancel/resetCancel`; the State class, the hand-written loop, and the three old threading decisions replaced by one decision; the help page (`jam::TerminalPage`) |
| 0.8.0 | 2026-11-16 | COUNSELOR | stdio moved to `jam::StdioServer` in jam_terminal over two `jam::TerminalFIFO` rings and `jam::AsyncOutputStream` readiness; `dap::Reader`, `dap::Writer` and `dap::FIFO` deleted; the engine context reads frames in place and writes frames to the output ring; prepare and releaseResources go through `jam::Mailbox`; deferred requests stay in the input ring; the macOS target stderr goes through a FIFO |
| 0.9.0 | 2026-12-17 | CONDUCTOR | JUCE left the project: `jam::ApplicationBase`, `jam::MessageManager`, `jam::SerialContext`, `jam::Parameters::Attachment`, `jam::Properties`; one framework header `<jam.h>`; on macOS the message loop reads stdin; the sidecar and the log in `~/.config/whatdbg`; `cast/text.md`; the help page rendered at build time; `Launcher`, `ToolServer` and the MCP `Session` added to the maps |
| 0.9.1 | 2026-12-18 | CONDUCTOR | Audit of the same work: the stop drain runs before the waiting requests; the end of the target leaves after the poll; a terminate gives `exited` and `terminated` only; the ids of a stop end at the resume; `Session::cancel` and `resetCancel` deleted; no dbgeng symbol index after an expansion; deferred destruction of a closed MCP session |
| 0.9.2 | 2026-12-18 | CONDUCTOR | Second audit: `Processor::drainOutput` reads the output after each poll, so continuous output no longer blocks a request; a pause during the initial break stays pending; a step uses the thread of the request; the target inherits the environment of the adapter; the capabilities list holds only what whatdbg has; this document corrected against the code |

---

**End of Architecture Document**

**JRENG!**
