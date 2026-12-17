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

#include <jam.h>
#include "Generated.h"

namespace Id
{
/*_____________________________________________________________________________*/

/** @brief whatdbg vocabulary — the Model names, the engine events, and the words of the Debug Adapter Protocol. */

    const jam::Identifier accessViolation                  { "ACCESS_VIOLATION" };
    const jam::Identifier adapterExitCode                  { "adapterExitCode" };
    const jam::Identifier adapterId                        { "adapterID" };
    const jam::Identifier allThreadsContinued              { "allThreadsContinued" };
    const jam::Identifier allThreadsStopped                { "allThreadsStopped" };
    const jam::Identifier args                             { "args" };
    const jam::Identifier arguments                        { "arguments" };
    const jam::Identifier arrayBoundsExceeded              { "ARRAY_BOUNDS_EXCEEDED" };
    const jam::Identifier attach                           { "attach" };
    const jam::Identifier breakIn                          { "breakIn" };
    const jam::Identifier breakMode                        { "breakMode" };
    const jam::Identifier breakpoint                       { "breakpoint" };
    const jam::Identifier breakpointEngineId               { "breakpointEngineId" };
    const jam::Identifier breakpointException              { "BREAKPOINT" };
    const jam::Identifier breakpointLocationFound          { "breakpointLocationFound" };
    const jam::Identifier breakpoints                      { "breakpoints" };
    const jam::Identifier category                         { "category" };
    const jam::Identifier changed                          { "changed" };
    const jam::Identifier column                           { "column" };
    const jam::Identifier commFileOption                   { "--comm-file" };
    const jam::Identifier configurationDone                { "configurationDone" };
    const jam::Identifier console                          { "console" };
    const jam::Identifier context                          { "context" };
    const jam::Identifier continueCommand                  { "continue" };
    const jam::Identifier cppException                     { "CPP_EXCEPTION" };
    const jam::Identifier debugCreate                      { "DebugCreate" };
    const jam::Identifier didAttach                        { "didAttach" };
    const jam::Identifier disconnect                       { "disconnect" };
    const jam::Identifier dyldLibraryPath                  { "DYLD_LIBRARY_PATH" };
    const jam::Identifier enabledValue                     { "1" };
    const jam::Identifier error                            { "error" };
    const jam::Identifier evaluate                         { "evaluate" };
    const jam::Identifier events                           { "events" };
    const jam::Identifier exception                        { "exception" };
    const jam::Identifier exceptionAddress                 { "exceptionAddress" };
    const jam::Identifier exceptionCode                    { "exceptionCode" };
    const jam::Identifier exceptionId                      { "exceptionId" };
    const jam::Identifier exceptionInfo                    { "exceptionInfo" };
    const jam::Identifier executionState                   { "executionState" };
    const jam::Identifier exitCode                         { "exitCode" };
    const jam::Identifier exited                           { "exited" };
    const jam::Identifier expensive                        { "expensive" };
    const jam::Identifier expression                       { "expression" };
    const jam::Identifier external                         { "external" };
    const jam::Identifier externalTerminal                 { "externalTerminal" };
    const jam::Identifier floatDenormalOperand             { "FLOAT_DENORMAL_OPERAND" };
    const jam::Identifier floatDivideByZero                { "FLOAT_DIVIDE_BY_ZERO" };
    const jam::Identifier floatInexactResult               { "FLOAT_INEXACT_RESULT" };
    const jam::Identifier floatInvalidOperation            { "FLOAT_INVALID_OPERATION" };
    const jam::Identifier floatOverflow                    { "FLOAT_OVERFLOW" };
    const jam::Identifier floatStackCheck                  { "FLOAT_STACK_CHECK" };
    const jam::Identifier floatUnderflow                   { "FLOAT_UNDERFLOW" };
    const jam::Identifier frameId                          { "frameId" };
    const jam::Identifier helpOption                       { "--help" };
    const jam::Identifier hitBreakpointIds                 { "hitBreakpointIds" };
    const jam::Identifier hover                            { "hover" };
    const jam::Identifier illegalInstruction               { "ILLEGAL_INSTRUCTION" };
    const jam::Identifier initialBreak                     { "initialBreak" };
    const jam::Identifier initialize                       { "initialize" };
    const jam::Identifier initialized                      { "initialized" };
    const jam::Identifier integerDivideByZero              { "INTEGER_DIVIDE_BY_ZERO" };
    const jam::Identifier integerOverflow                  { "INTEGER_OVERFLOW" };
    const jam::Identifier integrated                       { "integrated" };
    const jam::Identifier internalConsole                  { "internalConsole" };
    const jam::Identifier invalidDisposition               { "INVALID_DISPOSITION" };
    const jam::Identifier isBreakInPending                 { "isBreakInPending" };
    const jam::Identifier isConfigurationDone              { "isConfigurationDone" };
    const jam::Identifier isInputClosed                    { "isInputClosed" };
    const jam::Identifier isLocalProcess                   { "isLocalProcess" };
    const jam::Identifier isMachException                  { "isMachException" };
    const jam::Identifier isPausePending                   { "isPausePending" };
    const jam::Identifier isRunInTerminalSupported         { "isRunInTerminalSupported" };
    const jam::Identifier isRunning                        { "isRunning" };
    const jam::Identifier isStepPending                    { "isStepPending" };
    const jam::Identifier kind                             { "kind" };
    const jam::Identifier launch                           { "launch" };
    const jam::Identifier launchSequenceNumber             { "launchSequenceNumber" };
    const jam::Identifier launchTargetOption               { "--launch-target" };
    const jam::Identifier leakDetector                     { "leakDetector" };
    const jam::Identifier machArithmetic                   { "EXC_ARITHMETIC" };
    const jam::Identifier machBadAccess                    { "EXC_BAD_ACCESS" };
    const jam::Identifier machBadInstruction               { "EXC_BAD_INSTRUCTION" };
    const jam::Identifier machBreakpoint                   { "EXC_BREAKPOINT" };
    const jam::Identifier machCrash                        { "EXC_CRASH" };
    const jam::Identifier machEmulation                    { "EXC_EMULATION" };
    const jam::Identifier machKernelSyscall                { "EXC_MACH_SYSCALL" };
    const jam::Identifier machRpcAlert                     { "EXC_RPC_ALERT" };
    const jam::Identifier machSoftware                     { "EXC_SOFTWARE" };
    const jam::Identifier machSyscall                      { "EXC_SYSCALL" };
    const jam::Identifier mcpOption                        { "--mcp" };
    const jam::Identifier moduleLoad                       { "moduleLoad" };
    const jam::Identifier msvcBuffer                       { "_Buf" };
    const jam::Identifier msvcCapacity                     { "_Myres" };
    const jam::Identifier msvcFirst                        { "_Myfirst" };
    const jam::Identifier msvcLast                         { "_Mylast" };
    const jam::Identifier msvcPair                         { "_Mypair" };
    const jam::Identifier msvcPointer                      { "_Ptr" };
    const jam::Identifier msvcSize                         { "_Mysize" };
    const jam::Identifier msvcStorage                      { "_Bx" };
    const jam::Identifier msvcValue                        { "_Myval2" };
    const jam::Identifier next                             { "next" };
    const jam::Identifier nextSequenceNumber               { "nextSequenceNumber" };
    const jam::Identifier noDebugHeap                      { "_NO_DEBUG_HEAP" };
    const jam::Identifier noncontinuableException          { "NONCONTINUABLE_EXCEPTION" };
    const jam::Identifier notStopped                       { "notStopped" };
    const jam::Identifier output                           { "output" };
    const jam::Identifier pause                            { "pause" };
    const jam::Identifier pending                          { "pending" };
    const jam::Identifier pid                              { "pid" };
    const jam::Identifier prepare                          { "prepare" };
    const jam::Identifier privilegedInstruction            { "PRIV_INSTRUCTION" };
    const jam::Identifier process                          { "process" };
    const jam::Identifier processExitCode                  { "processExitCode" };
    const jam::Identifier program                          { "program" };
    const jam::Identifier reason                           { "reason" };
    const jam::Identifier reexecMarker                     { "WHATDBG_REEXEC" };
    const jam::Identifier releaseResources                 { "releaseResources" };
    const jam::Identifier request                          { "request" };
    const jam::Identifier requestSeq                       { "request_seq" };
    const jam::Identifier response                         { "response" };
    const jam::Identifier result                           { "result" };
    const jam::Identifier runInTerminal                    { "runInTerminal" };
    const jam::Identifier running                          { "running" };
    const jam::Identifier scopes                           { "scopes" };
    const jam::Identifier seq                              { "seq" };
    const jam::Identifier session                          { "session" };
    const jam::Identifier setBreakpoints                   { "setBreakpoints" };
    const jam::Identifier shouldTerminateOnExit            { "shouldTerminateOnExit" };
    const jam::Identifier signalAbort                      { "SIGABRT" };
    const jam::Identifier signalAlarm                      { "SIGALRM" };
    const jam::Identifier signalHangup                     { "SIGHUP" };
    const jam::Identifier signalInterrupt                  { "SIGINT" };
    const jam::Identifier signalKill                       { "SIGKILL" };
    const jam::Identifier signalPipe                       { "SIGPIPE" };
    const jam::Identifier signalQuit                       { "SIGQUIT" };
    const jam::Identifier signalTerminate                  { "SIGTERM" };
    const jam::Identifier stackFrames                      { "stackFrames" };
    const jam::Identifier stackOverflow                    { "STACK_OVERFLOW" };
    const jam::Identifier stackTrace                       { "stackTrace" };
    const jam::Identifier standardError                    { "stderr" };
    const jam::Identifier standardOutput                   { "stdout" };
    const jam::Identifier started                          { "started" };
    const jam::Identifier startMethod                      { "startMethod" };
    const jam::Identifier step                             { "step" };
    const jam::Identifier stepIn                           { "stepIn" };
    const jam::Identifier stepOut                          { "stepOut" };
    const jam::Identifier stopped                          { "stopped" };
    const jam::Identifier stopReason                       { "stopReason" };
    const jam::Identifier storage                          { "storage" };
    const jam::Identifier success                          { "success" };
    const jam::Identifier supportsConfigurationDoneRequest { "supportsConfigurationDoneRequest" };
    const jam::Identifier supportsEvaluateForHovers        { "supportsEvaluateForHovers" };
    const jam::Identifier supportsExceptionInfoRequest     { "supportsExceptionInfoRequest" };
    const jam::Identifier supportsRunInTerminalRequest     { "supportsRunInTerminalRequest" };
    const jam::Identifier supportsTerminateRequest         { "supportsTerminateRequest" };
    const jam::Identifier supportTerminateDebuggee         { "supportTerminateDebuggee" };
    const jam::Identifier systemProcessId                  { "systemProcessId" };
    const jam::Identifier targetProcessId                  { "targetProcessId" };
    const jam::Identifier terminate                        { "terminate" };
    const jam::Identifier terminated                       { "terminated" };
    const jam::Identifier terminateDeadlineMs              { "terminateDeadlineMs" };
    const jam::Identifier terminateDebuggee                { "terminateDebuggee" };
    const jam::Identifier thread                           { "thread" };
    const jam::Identifier threadId                         { "threadId" };
    const jam::Identifier threads                          { "threads" };
    const jam::Identifier timeoutMs                        { "timeoutMs" };
    const jam::Identifier totalFrames                      { "totalFrames" };
    const jam::Identifier unhandled                        { "unhandled" };
    const jam::Identifier variables                        { "variables" };
    const jam::Identifier variablesReference               { "variablesReference" };
    const jam::Identifier verified                         { "verified" };
    const jam::Identifier virtualTable                     { "__vfptr" };
    const jam::Identifier whatdbg                          { "whatdbg" };

/**______________________________END OF NAMESPACE______________________________*/
}// namespace Id
namespace files
{
/*_____________________________________________________________________________*/

/** @brief File and directory names whatdbg reads and writes. */

const jam::Identifier whatdbgHelp         { "HELP.frame" };
const jam::Identifier whatdbgTools        { "tools.json" };
const jam::Identifier configDirectory     { ".config/whatdbg" };
const jam::Identifier logFile             { "whatdbg.log" };
const jam::Identifier liblldbDirectory    { "liblldb" };
const jam::Identifier liblldbBinary       { "liblldb.dylib" };
const jam::Identifier dbgengDirectory     { "dbgeng" };
const jam::Identifier dbgengBinary        { "dbgeng.dll" };
const jam::Identifier dbghelpBinary       { "dbghelp.dll" };
const jam::Identifier dbgcoreBinary       { "dbgcore.dll" };
const jam::Identifier symsrvBinary        { "symsrv.dll" };
const jam::Identifier standardErrorPrefix { "whatdbg-stderr" };
const jam::Identifier commFilePrefix      { "whatdbg-run-in-terminal" };
const jam::Identifier nullDevice          { "/dev/null" };
const jam::Identifier pipePrefix          { "\\\\.\\pipe\\whatdbg-" };
const jam::Identifier commPipePrefix      { "\\\\.\\pipe\\whatdbg-run-in-terminal-" };

/**______________________________END OF NAMESPACE______________________________*/
}// namespace files
