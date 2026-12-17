## index

+-------+------------------+
| alias | symbol           |
+=======+==================+
| @view | std::string_view |
+-------+------------------+

## diagnostics

```
@brief whatdbg message strings: the log lines, and the failures that a client reads.
```

+-------------------------+-------------------------------------------------------------------------+----------------------------------------------------------+
| name                    | value                                                                   | description                                              |
+=========================+=========================================================================+==========================================================+
| attachReceived          | `WHATDBG: attach pid:`                                                  | Log line of the attach request.                          |
| breakpointDeferred      | `WHATDBG: deferred breakpoint set, dapId, requested, resolved:`         | Log line of a breakpoint that a module load resolves.    |
| breakpointHit           | `WHATDBG: breakpoint hit, engineId:`                                    | Log line of a breakpoint hit.                            |
| breakpointPending       | `WHATDBG: breakpoint pending, path, line, dapId:`                       | Log line of a breakpoint whose module is not loaded.     |
| breakpointSet           | `WHATDBG: breakpoint set, dapId, line, engineId:`                       | Log line of a breakpoint that the engine accepts.        |
| breakpointsReceived     | `WHATDBG: setBreakpoints, path, count:`                                 | Log line of the setBreakpoints request.                  |
| commandReceived         | `WHATDBG: command, seq:`                                                | Log line of each request.                                |
| crashed                 | `WHATDBG: CRASH`                                                        | Log line before the stack text of a crash.               |
| engineStepCompleted     | `WHATDBG: engine step completed`                                        | Log line of a step that the debug engine ends.           |
| exceptionRaised         | `WHATDBG: exception, code, firstChance:`                                | Log line of an exception event of the debug engine.      |
| exceptionStopped        | `WHATDBG: exception stopped, name, description, threadId:`              | Log line of the stopped event of an exception.           |
| exitCode                | `WHATDBG: exit code`                                                    | Log line of the exit code of the adapter.                |
| failAddBreakpoint       | `WHATDBG: addBreakpoint: HRESULT 0x`                                    | The debug engine refused a new breakpoint.               |
| failAttach              | `Failed to attach`                                                      | Reply to an attach request that failed.                  |
| failAttachProcess       | `WHATDBG: AttachProcess failed, hr=0x`                                  | The debug engine did not attach to the process.          |
| failAttachTarget        | `Failed to attach to the target process`                                | Error event of a terminal launch that did not attach.    |
| failCreateProcess       | `WHATDBG: CreateProcessW failed, error:`                                | Windows did not start the target process.                |
| failDebugCreate         | `WHATDBG: DebugCreate failed, hr=0x`                                    | The debug engine did not start.                          |
| failEndSession          | `WHATDBG: EndSession failed, hr=0x`                                     | The debug engine did not end the session.                |
| failEvaluate            | `Could not evaluate: `                                                  | Reply to an expression that has no value.                |
| failEventsWaiting       | `events already waiting`                                                | A second events call arrived before the first one ended. |
| failInitialize          | `WHATDBG: initialization failed`                                        | The debug engine interfaces are not available.           |
| failLaunch              | `Failed to launch process`                                              | Reply to a launch request that failed.                   |
| failLaunchTarget        | `Failed to launch target process`                                       | The launcher did not start the target process.           |
| failReexec              | `whatdbg: re-exec failed`                                               | The adapter did not start again with the sidecar.        |
| failRemoveBreakpoint    | `removeBreakpoint: HRESULT 0x`                                          | The debug engine did not remove the breakpoint.          |
| failRequest             | `request failed`                                                        | Tool error of a failed response that has no message.     |
| failRunInTerminal       | `runInTerminal failed: `                                                | Reply to a launch whose terminal request failed.         |
| failSessionEnded        | `session ended`                                                         | The session closed before the reply.                     |
| failSessionOpen         | `failed to open whatdbg session`                                        | The child adapter did not start.                         |
| failSidecar             | `whatdbg: sidecar extraction failed`                                    | The debug engine files were not written.                 |
| failTerminalUnsupported | `Client does not support runInTerminal; set console to internalConsole` | Reply to a terminal launch that the client cannot do.    |
| failTerminateDebuggee   | `WHATDBG: terminateDebuggee failed:`                                    | LLDB did not stop the target process.                    |
| failTerminateProcesses  | `WHATDBG: TerminateProcesses failed, hr=0x`                             | The debug engine did not stop the target process.        |
| failUnknownCommand      | `Unknown command`                                                       | Reply to a command that the adapter does not know.       |
| failUnknownSession      | `unknown session: `                                                     | Tool error of a session handle that does not exist.      |
| initialBreakResumed     | `WHATDBG: resumed after initial break`                                  | Log line of the resume after the initial break.          |
| launchReceived          | `WHATDBG: launch:`                                                      | Log line of the launch request.                          |
| moduleLoaded            | `WHATDBG: LoadModule, module, image:`                                   | Log line of a module load.                               |
| modulePending           | `WHATDBG: pending - module not loaded for `                             | Message of a breakpoint whose module is not loaded.      |
| moduleReloaded          | `WHATDBG: .reload /f, module, hr:`                                      | Log line of the symbol load of one module.               |
| pauseCompleted          | `WHATDBG: pause completed, emitted stopped event`                       | Log line of the stopped event of a pause.                |
| processAttached         | `WHATDBG: attached to process:`                                         | Log line of an attached process.                         |
| processCreated          | `WHATDBG: CreateProcess, module, pid:`                                  | Log line of the process event of the debug engine.       |
| processesTerminated     | `WHATDBG: TerminateProcesses success`                                   | Log line of a stopped target process.                    |
| processExited           | `WHATDBG: ExitProcess, code:`                                           | Log line of the exit event of the debug engine.          |
| processInterrupted      | `WHATDBG: DebugBreakProcess, pid, result, error:`                       | Log line of a break into a target that runs.             |
| processLaunched         | `WHATDBG: launched process:`                                            | Log line of a launched process.                          |
| processStarted          | `WHATDBG: CreateProcessW pid:`                                          | Log line of the process that Windows started.            |
| sidecarDirectory        | `WHATDBG: sidecar at`                                                   | Log line of the sidecar directory.                       |
| sourcePathAppended      | `WHATDBG: appended source path:`                                        | Log line of a new source path.                           |
| started                 | `WHATDBG: started`                                                      | First log line of the adapter.                           |
| stepCompleted           | `WHATDBG: step completed, emitted stopped event`                        | Log line of the stopped event of a step.                 |
| symbolPathAppended      | `WHATDBG: appended symbol path:`                                        | Log line of a new symbol path.                           |
| symbolsReloaded         | `WHATDBG: .reload /f, hr:`                                              | Log line of the symbol load of the modules.              |
| targetExited            | `WHATDBG: emitting exited and terminated events, exit code:`            | Log line of the end of the target.                       |
| terminated              | `WHATDBG: TERMINATE (no active exception)`                              | Log line of a terminate call with no exception.          |
| terminatedByException   | `WHATDBG: TERMINATE std::exception:`                                    | Log line of a standard exception that nothing catches.   |
| terminatedByUnknown     | `WHATDBG: TERMINATE unknown exception`                                  | Log line of an exception of another type.                |
| terminateTimedOut       | `WHATDBG: terminate timed out, forcing exit, ms:`                       | Log line of a target that did not stop in time.          |
| unhandledException      | `Unhandled exception: `                                                 | Output text of the stopped event of an exception.        |
+-------------------------+-------------------------------------------------------------------------+----------------------------------------------------------+

## tokens

```
@brief Non-diagnostic wire, formatting, and debug engine string tokens.
```

+-------+------------------------+---------------------------------------------------+-----------------------------------------------------------------+
| type  | name                   | value                                             | description                                                     |
+=======+========================+===================================================+=================================================================+
| @view | adapterName            | `whatdbg-mcp`                                     | Adapter identifier that the MCP server sends to the child.      |
| @view | addressPrefix          | ` at 0x`                                          | Text between the exception code and the address.                |
| @view | argumentSeparator      | ` `                                               | Text between the arguments of a command line.                   |
| @view | classPrefix            | `class `                                          | Start of a dbgeng value that names a class.                     |
| @view | decimalPrefix          | `0n`                                              | Decimal number prefix of dbgeng.                                |
| @view | defaultFrameName       | `frame`                                           | Name of a stack frame that has no symbol.                       |
| @view | defaultThreadName      | `Thread `                                         | Start of the name of a thread that has no name.                 |
| @view | digitSeparator         | `` ` ``                                           | Text between the digit groups of a dbgeng address.              |
| @view | emptyArray             | `[]`                                              | JSON array with no element.                                     |
| @view | emptyObject            | `{}`                                              | JSON object with no member.                                     |
| @view | formatStringLine       | `%s\n`                                            | Printf format for a single string line.                         |
| @view | formatStringPairLine   | `%s: %s\n`                                        | Printf format for a label and detail line.                      |
| @view | jamSentinel            | `jam::compileUnitMismatchSentinel`                | Link check object of a JAM target, not a local variable.        |
| @view | jamStringType          | `jam::String`                                     | Type name of a JAM string.                                      |
| @view | juceSentinel           | `juce::compileUnitMismatchSentinel`               | Link check object of a JUCE target, not a local variable.       |
| @view | localsScope            | `Locals`                                          | Name of the scope of the local variables.                       |
| @view | noName                 | `(null)`                                          | Log text of a name that the debug engine does not give.         |
| @view | numBytesSuffix         | ` bytes`                                          | End of the size text of a vector whose element size is unknown. |
| @view | numElementsPrefix      | `size=`                                           | Start of the size text of a vector.                             |
| @view | pointerSuffix          | ` *`                                              | End of the type name of a pointer.                              |
| @view | processIdPrefix        | `pid `                                            | Start of the process name of an attached target.                |
| @view | readMode               | `r`                                               | Mode of a file that opens for a read.                           |
| @view | reloadAllCommand       | `.reload /f`                                      | dbgeng command that loads the symbols of the modules.           |
| @view | sourceMapCommand       | `settings append target.source-map "." `          | LLDB command that maps relative source paths.                   |
| @view | stepOutCommand         | `gu`                                              | dbgeng command that runs to the caller.                         |
| @view | stopOnExecVariable     | `target.process.stop-on-exec`                     | LLDB setting that stops a target at each exec.                  |
| @view | stringType             | `std::basic_string<char,`                         | Start of the type name of a standard string.                    |
| @view | structPrefix           | `struct `                                         | Start of a dbgeng value that names a struct.                    |
| @view | symbolFilePathsCommand | `settings append target.debug-file-search-paths ` | LLDB command that adds a symbol path.                           |
| @view | symbolServerPath       | `srv*`                                            | Symbol path of the Microsoft symbol server.                     |
| @view | unavailableValue       | `<unavailable>`                                   | Text of a value that the debug engine cannot read.              |
| @view | uniquePointerType      | `std::unique_ptr<`                                | Start of the type name of a unique pointer.                     |
| @view | vectorType             | `std::vector<`                                    | Start of the type name of a standard vector.                    |
+-------+------------------------+---------------------------------------------------+-----------------------------------------------------------------+
