/*******************************************************************************
                        Codegen Annotated Source of Truth
————————————————————————————————————————————————————————————————————————————————

            ░░████████████░░████████████░░████████████░░████████████
            ░░████  ░░████░░████  ░░████░░████  ░░████    ░░████
            ░░████        ░░████  ░░████░░████            ░░████
            ░░████        ░░████████████░░████████████    ░░████
            ░░████        ░░████  ░░████        ░░████    ░░████
            ░░████  ░░████░░████  ░░████░░████  ░░████    ░░████
            ░░████████████░░████  ░░████░░████████████    ░░████

————————————————————————————————————————————————————————————————————————————————
                         FOR YOUR EYES ONLY, DO NOT EDIT
********************************************************************************/

/**
 * @file Text.h
 * @brief whatdbg message strings and string tokens.
 */

#pragma once

namespace text
{
/*_____________________________________________________________________________*/

/** @brief whatdbg message strings: the log lines, and the failures that a client reads. */
struct Diagnostics
{
    static constexpr const char* const attachReceived          { "WHATDBG: attach pid:"                                                  };///< Log line of the attach request.
    static constexpr const char* const breakpointDeferred      { "WHATDBG: deferred breakpoint set, dapId, requested, resolved:"         };///< Log line of a breakpoint that a module load resolves.
    static constexpr const char* const breakpointHit           { "WHATDBG: breakpoint hit, engineId:"                                    };///< Log line of a breakpoint hit.
    static constexpr const char* const breakpointPending       { "WHATDBG: breakpoint pending, path, line, dapId:"                       };///< Log line of a breakpoint whose module is not loaded.
    static constexpr const char* const breakpointSet           { "WHATDBG: breakpoint set, dapId, line, engineId:"                       };///< Log line of a breakpoint that the engine accepts.
    static constexpr const char* const breakpointsReceived     { "WHATDBG: setBreakpoints, path, count:"                                 };///< Log line of the setBreakpoints request.
    static constexpr const char* const commandReceived         { "WHATDBG: command, seq:"                                                };///< Log line of each request.
    static constexpr const char* const crashed                 { "WHATDBG: CRASH"                                                        };///< Log line before the stack text of a crash.
    static constexpr const char* const engineStepCompleted     { "WHATDBG: engine step completed"                                        };///< Log line of a step that the debug engine ends.
    static constexpr const char* const exceptionRaised         { "WHATDBG: exception, code, firstChance:"                                };///< Log line of an exception event of the debug engine.
    static constexpr const char* const exceptionStopped        { "WHATDBG: exception stopped, name, description, threadId:"              };///< Log line of the stopped event of an exception.
    static constexpr const char* const exitCode                { "WHATDBG: exit code"                                                    };///< Log line of the exit code of the adapter.
    static constexpr const char* const failAddBreakpoint       { "WHATDBG: addBreakpoint: HRESULT 0x"                                    };///< The debug engine refused a new breakpoint.
    static constexpr const char* const failAttach              { "Failed to attach"                                                      };///< Reply to an attach request that failed.
    static constexpr const char* const failAttachProcess       { "WHATDBG: AttachProcess failed, hr=0x"                                  };///< The debug engine did not attach to the process.
    static constexpr const char* const failAttachTarget        { "Failed to attach to the target process"                                };///< Error event of a terminal launch that did not attach.
    static constexpr const char* const failCreateProcess       { "WHATDBG: CreateProcessW failed, error:"                                };///< Windows did not start the target process.
    static constexpr const char* const failDebugCreate         { "WHATDBG: DebugCreate failed, hr=0x"                                    };///< The debug engine did not start.
    static constexpr const char* const failEndSession          { "WHATDBG: EndSession failed, hr=0x"                                     };///< The debug engine did not end the session.
    static constexpr const char* const failEvaluate            { "Could not evaluate: "                                                  };///< Reply to an expression that has no value.
    static constexpr const char* const failEventsWaiting       { "events already waiting"                                                };///< A second events call arrived before the first one ended.
    static constexpr const char* const failInitialize          { "WHATDBG: initialization failed"                                        };///< The debug engine interfaces are not available.
    static constexpr const char* const failLaunch              { "Failed to launch process"                                              };///< Reply to a launch request that failed.
    static constexpr const char* const failLaunchTarget        { "Failed to launch target process"                                       };///< The launcher did not start the target process.
    static constexpr const char* const failReexec              { "whatdbg: re-exec failed"                                               };///< The adapter did not start again with the sidecar.
    static constexpr const char* const failRemoveBreakpoint    { "removeBreakpoint: HRESULT 0x"                                          };///< The debug engine did not remove the breakpoint.
    static constexpr const char* const failRequest             { "request failed"                                                        };///< Tool error of a failed response that has no message.
    static constexpr const char* const failRunInTerminal       { "runInTerminal failed: "                                                };///< Reply to a launch whose terminal request failed.
    static constexpr const char* const failSessionEnded        { "session ended"                                                         };///< The session closed before the reply.
    static constexpr const char* const failSessionOpen         { "failed to open whatdbg session"                                        };///< The child adapter did not start.
    static constexpr const char* const failSidecar             { "whatdbg: sidecar extraction failed"                                    };///< The debug engine files were not written.
    static constexpr const char* const failTerminalUnsupported { "Client does not support runInTerminal; set console to internalConsole" };///< Reply to a terminal launch that the client cannot do.
    static constexpr const char* const failTerminateDebuggee   { "WHATDBG: terminateDebuggee failed:"                                    };///< LLDB did not stop the target process.
    static constexpr const char* const failTerminateProcesses  { "WHATDBG: TerminateProcesses failed, hr=0x"                             };///< The debug engine did not stop the target process.
    static constexpr const char* const failUnknownCommand      { "Unknown command"                                                       };///< Reply to a command that the adapter does not know.
    static constexpr const char* const failUnknownSession      { "unknown session: "                                                     };///< Tool error of a session handle that does not exist.
    static constexpr const char* const initialBreakResumed     { "WHATDBG: resumed after initial break"                                  };///< Log line of the resume after the initial break.
    static constexpr const char* const launchReceived          { "WHATDBG: launch:"                                                      };///< Log line of the launch request.
    static constexpr const char* const moduleLoaded            { "WHATDBG: LoadModule, module, image:"                                   };///< Log line of a module load.
    static constexpr const char* const modulePending           { "WHATDBG: pending - module not loaded for "                             };///< Message of a breakpoint whose module is not loaded.
    static constexpr const char* const moduleReloaded          { "WHATDBG: .reload /f, module, hr:"                                      };///< Log line of the symbol load of one module.
    static constexpr const char* const pauseCompleted          { "WHATDBG: pause completed, emitted stopped event"                       };///< Log line of the stopped event of a pause.
    static constexpr const char* const processAttached         { "WHATDBG: attached to process:"                                         };///< Log line of an attached process.
    static constexpr const char* const processCreated          { "WHATDBG: CreateProcess, module, pid:"                                  };///< Log line of the process event of the debug engine.
    static constexpr const char* const processesTerminated     { "WHATDBG: TerminateProcesses success"                                   };///< Log line of a stopped target process.
    static constexpr const char* const processExited           { "WHATDBG: ExitProcess, code:"                                           };///< Log line of the exit event of the debug engine.
    static constexpr const char* const processInterrupted      { "WHATDBG: DebugBreakProcess, pid, result, error:"                       };///< Log line of a break into a target that runs.
    static constexpr const char* const processLaunched         { "WHATDBG: launched process:"                                            };///< Log line of a launched process.
    static constexpr const char* const processStarted          { "WHATDBG: CreateProcessW pid:"                                          };///< Log line of the process that Windows started.
    static constexpr const char* const sidecarDirectory        { "WHATDBG: sidecar at"                                                   };///< Log line of the sidecar directory.
    static constexpr const char* const sourcePathAppended      { "WHATDBG: appended source path:"                                        };///< Log line of a new source path.
    static constexpr const char* const started                 { "WHATDBG: started"                                                      };///< First log line of the adapter.
    static constexpr const char* const stepCompleted           { "WHATDBG: step completed, emitted stopped event"                        };///< Log line of the stopped event of a step.
    static constexpr const char* const symbolPathAppended      { "WHATDBG: appended symbol path:"                                        };///< Log line of a new symbol path.
    static constexpr const char* const symbolsReloaded         { "WHATDBG: .reload /f, hr:"                                              };///< Log line of the symbol load of the modules.
    static constexpr const char* const targetExited            { "WHATDBG: emitting exited and terminated events, exit code:"            };///< Log line of the end of the target.
    static constexpr const char* const terminated              { "WHATDBG: TERMINATE (no active exception)"                              };///< Log line of a terminate call with no exception.
    static constexpr const char* const terminatedByException   { "WHATDBG: TERMINATE std::exception:"                                    };///< Log line of a standard exception that nothing catches.
    static constexpr const char* const terminatedByUnknown     { "WHATDBG: TERMINATE unknown exception"                                  };///< Log line of an exception of another type.
    static constexpr const char* const terminateTimedOut       { "WHATDBG: terminate timed out, forcing exit, ms:"                       };///< Log line of a target that did not stop in time.
    static constexpr const char* const unhandledException      { "Unhandled exception: "                                                 };///< Output text of the stopped event of an exception.
};
/** @brief Non-diagnostic wire, formatting, and debug engine string tokens. */
struct Tokens
{
    static constexpr std::string_view adapterName            { "whatdbg-mcp"                                     };///< Adapter identifier that the MCP server sends to the child.
    static constexpr std::string_view addressPrefix          { " at 0x"                                          };///< Text between the exception code and the address.
    static constexpr std::string_view argumentSeparator      { " "                                               };///< Text between the arguments of a command line.
    static constexpr std::string_view classPrefix            { "class "                                          };///< Start of a dbgeng value that names a class.
    static constexpr std::string_view decimalPrefix          { "0n"                                              };///< Decimal number prefix of dbgeng.
    static constexpr std::string_view defaultFrameName       { "frame"                                           };///< Name of a stack frame that has no symbol.
    static constexpr std::string_view defaultThreadName      { "Thread "                                         };///< Start of the name of a thread that has no name.
    static constexpr std::string_view digitSeparator         { "`"                                               };///< Text between the digit groups of a dbgeng address.
    static constexpr std::string_view emptyArray             { "[]"                                              };///< JSON array with no element.
    static constexpr std::string_view emptyObject            { "{}"                                              };///< JSON object with no member.
    static constexpr std::string_view formatStringLine       { "%s\n"                                            };///< Printf format for a single string line.
    static constexpr std::string_view formatStringPairLine   { "%s: %s\n"                                        };///< Printf format for a label and detail line.
    static constexpr std::string_view jamSentinel            { "jam::compileUnitMismatchSentinel"                };///< Link check object of a JAM target, not a local variable.
    static constexpr std::string_view jamStringType          { "jam::String"                                     };///< Type name of a JAM string.
    static constexpr std::string_view juceSentinel           { "juce::compileUnitMismatchSentinel"               };///< Link check object of a JUCE target, not a local variable.
    static constexpr std::string_view localsScope            { "Locals"                                          };///< Name of the scope of the local variables.
    static constexpr std::string_view noName                 { "(null)"                                          };///< Log text of a name that the debug engine does not give.
    static constexpr std::string_view numBytesSuffix         { " bytes"                                          };///< End of the size text of a vector whose element size is unknown.
    static constexpr std::string_view numElementsPrefix      { "size="                                           };///< Start of the size text of a vector.
    static constexpr std::string_view pointerSuffix          { " *"                                              };///< End of the type name of a pointer.
    static constexpr std::string_view processIdPrefix        { "pid "                                            };///< Start of the process name of an attached target.
    static constexpr std::string_view readMode               { "r"                                               };///< Mode of a file that opens for a read.
    static constexpr std::string_view reloadAllCommand       { ".reload /f"                                      };///< dbgeng command that loads the symbols of the modules.
    static constexpr std::string_view sourceMapCommand       { "settings append target.source-map \".\" "        };///< LLDB command that maps relative source paths.
    static constexpr std::string_view stepOutCommand         { "gu"                                              };///< dbgeng command that runs to the caller.
    static constexpr std::string_view stopOnExecVariable     { "target.process.stop-on-exec"                     };///< LLDB setting that stops a target at each exec.
    static constexpr std::string_view stringType             { "std::basic_string<char,"                         };///< Start of the type name of a standard string.
    static constexpr std::string_view structPrefix           { "struct "                                         };///< Start of a dbgeng value that names a struct.
    static constexpr std::string_view symbolFilePathsCommand { "settings append target.debug-file-search-paths " };///< LLDB command that adds a symbol path.
    static constexpr std::string_view symbolServerPath       { "srv*"                                            };///< Symbol path of the Microsoft symbol server.
    static constexpr std::string_view unavailableValue       { "<unavailable>"                                   };///< Text of a value that the debug engine cannot read.
    static constexpr std::string_view uniquePointerType      { "std::unique_ptr<"                                };///< Start of the type name of a unique pointer.
    static constexpr std::string_view vectorType             { "std::vector<"                                    };///< Start of the type name of a standard vector.
};

/**______________________________END OF NAMESPACE______________________________*/
}// namespace text
