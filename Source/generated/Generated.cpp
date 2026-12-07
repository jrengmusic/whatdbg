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

#include <JuceHeader.h>
#include "Generated.h"

namespace Id
{
/*_____________________________________________________________________________*/

/** @brief whatdbg vocabulary — the Model names, the engine events, and the words of the Debug Adapter Protocol. */

    const jam::Identifier adapterExitCode                    { "adapterExitCode" };
    const jam::Identifier allThreadsContinued                { "allThreadsContinued" };
    const jam::Identifier allThreadsStopped                  { "allThreadsStopped" };
    const jam::Identifier args                               { "args" };
    const jam::Identifier arguments                          { "arguments" };
    const jam::Identifier attach                             { "attach" };
    const jam::Identifier breakIn                            { "breakIn" };
    const jam::Identifier breakMode                          { "breakMode" };
    const jam::Identifier breakpoint                         { "breakpoint" };
    const jam::Identifier breakpointEngineId                 { "breakpointEngineId" };
    const jam::Identifier breakpointLocationFound            { "breakpointLocationFound" };
    const jam::Identifier breakpoints                        { "breakpoints" };
    const jam::Identifier category                           { "category" };
    const jam::Identifier changed                            { "changed" };
    const jam::Identifier column                             { "column" };
    const jam::Identifier commFileOption                     { "--comm-file" };
    const jam::Identifier configurationDone                  { "configurationDone" };
    const jam::Identifier console                            { "console" };
    const jam::Identifier context                            { "context" };
    const jam::Identifier continueCommand                    { "continue" };
    const jam::Identifier didAttach                          { "didAttach" };
    const jam::Identifier disconnect                         { "disconnect" };
    const jam::Identifier error                              { "error" };
    const jam::Identifier evaluate                           { "evaluate" };
    const jam::Identifier events                             { "events" };
    const jam::Identifier exception                          { "exception" };
    const jam::Identifier exceptionAddress                   { "exceptionAddress" };
    const jam::Identifier exceptionCode                      { "exceptionCode" };
    const jam::Identifier exceptionId                        { "exceptionId" };
    const jam::Identifier exceptionInfo                      { "exceptionInfo" };
    const jam::Identifier executionState                     { "executionState" };
    const jam::Identifier exitCode                           { "exitCode" };
    const jam::Identifier exited                             { "exited" };
    const jam::Identifier expensive                          { "expensive" };
    const jam::Identifier expression                         { "expression" };
    const jam::Identifier external                           { "external" };
    const jam::Identifier externalTerminal                   { "externalTerminal" };
    const jam::Identifier frameId                            { "frameId" };
    const jam::Identifier hitBreakpointIds                   { "hitBreakpointIds" };
    const jam::Identifier hover                              { "hover" };
    const jam::Identifier initialBreak                       { "initialBreak" };
    const jam::Identifier initialize                         { "initialize" };
    const jam::Identifier initialized                        { "initialized" };
    const jam::Identifier integrated                         { "integrated" };
    const jam::Identifier integratedTerminal                 { "integratedTerminal" };
    const jam::Identifier internalConsole                    { "internalConsole" };
    const jam::Identifier isBreakInPending                   { "isBreakInPending" };
    const jam::Identifier isConfigurationDone                { "isConfigurationDone" };
    const jam::Identifier isInputClosed                      { "isInputClosed" };
    const jam::Identifier isLocalProcess                     { "isLocalProcess" };
    const jam::Identifier isMachException                    { "isMachException" };
    const jam::Identifier isPausePending                     { "isPausePending" };
    const jam::Identifier isRunInTerminalSupported           { "isRunInTerminalSupported" };
    const jam::Identifier isRunning                          { "isRunning" };
    const jam::Identifier isStepPending                      { "isStepPending" };
    const jam::Identifier kind                               { "kind" };
    const jam::Identifier launch                             { "launch" };
    const jam::Identifier launchSequenceNumber               { "launchSequenceNumber" };
    const jam::Identifier launchTargetOption                 { "--launch-target" };
    const jam::Identifier mcpOption                          { "--mcp" };
    const jam::Identifier moduleLoad                         { "moduleLoad" };
    const jam::Identifier next                               { "next" };
    const jam::Identifier nextSeq                            { "nextSeq" };
    const jam::Identifier nextSequenceNumber                 { "nextSequenceNumber" };
    const jam::Identifier output                             { "output" };
    const jam::Identifier pause                              { "pause" };
    const jam::Identifier pending                            { "pending" };
    const jam::Identifier pid                                { "pid" };
    const jam::Identifier prepare                            { "prepare" };
    const jam::Identifier process                            { "process" };
    const jam::Identifier processExitCode                    { "processExitCode" };
    const jam::Identifier processId                          { "processId" };
    const jam::Identifier program                            { "program" };
    const jam::Identifier reason                             { "reason" };
    const jam::Identifier releaseResources                   { "releaseResources" };
    const jam::Identifier request                            { "request" };
    const jam::Identifier requestSeq                         { "request_seq" };
    const jam::Identifier response                           { "response" };
    const jam::Identifier result                             { "result" };
    const jam::Identifier runInTerminal                      { "runInTerminal" };
    const jam::Identifier running                            { "running" };
    const jam::Identifier scopes                             { "scopes" };
    const jam::Identifier seq                                { "seq" };
    const jam::Identifier session                            { "session" };
    const jam::Identifier setBreakpoints                     { "setBreakpoints" };
    const jam::Identifier shouldTerminateOnExit              { "shouldTerminateOnExit" };
    const jam::Identifier source                             { "source" };
    const jam::Identifier stackFrames                        { "stackFrames" };
    const jam::Identifier stackTrace                         { "stackTrace" };
    const jam::Identifier standardError                      { "stderr" };
    const jam::Identifier standardOutput                     { "stdout" };
    const jam::Identifier started                            { "started" };
    const jam::Identifier startMethod                        { "startMethod" };
    const jam::Identifier step                               { "step" };
    const jam::Identifier stepIn                             { "stepIn" };
    const jam::Identifier stepOut                            { "stepOut" };
    const jam::Identifier stopped                            { "stopped" };
    const jam::Identifier stopReason                         { "stopReason" };
    const jam::Identifier success                            { "success" };
    const jam::Identifier supportsBreakpointLocationsRequest { "supportsBreakpointLocationsRequest" };
    const jam::Identifier supportsCancelRequest              { "supportsCancelRequest" };
    const jam::Identifier supportsClipboardContext           { "supportsClipboardContext" };
    const jam::Identifier supportsCompletionsRequest         { "supportsCompletionsRequest" };
    const jam::Identifier supportsConditionalBreakpoints     { "supportsConditionalBreakpoints" };
    const jam::Identifier supportsConfigurationDoneRequest   { "supportsConfigurationDoneRequest" };
    const jam::Identifier supportsDataBreakpoints            { "supportsDataBreakpoints" };
    const jam::Identifier supportsDelayedStackTraceLoading   { "supportsDelayedStackTraceLoading" };
    const jam::Identifier supportsDisassembleRequest         { "supportsDisassembleRequest" };
    const jam::Identifier supportsEvaluateForHovers          { "supportsEvaluateForHovers" };
    const jam::Identifier supportsExceptionFilterOptions     { "supportsExceptionFilterOptions" };
    const jam::Identifier supportsExceptionInfoRequest       { "supportsExceptionInfoRequest" };
    const jam::Identifier supportsExceptionOptions           { "supportsExceptionOptions" };
    const jam::Identifier supportsFunctionBreakpoints        { "supportsFunctionBreakpoints" };
    const jam::Identifier supportsGotoTargetsRequest         { "supportsGotoTargetsRequest" };
    const jam::Identifier supportsHitConditionalBreakpoints  { "supportsHitConditionalBreakpoints" };
    const jam::Identifier supportsInstructionBreakpoints     { "supportsInstructionBreakpoints" };
    const jam::Identifier supportsLoadedSourcesRequest       { "supportsLoadedSourcesRequest" };
    const jam::Identifier supportsLogPoints                  { "supportsLogPoints" };
    const jam::Identifier supportsModulesRequest             { "supportsModulesRequest" };
    const jam::Identifier supportsReadMemoryRequest          { "supportsReadMemoryRequest" };
    const jam::Identifier supportsRestartFrame               { "supportsRestartFrame" };
    const jam::Identifier supportsRunInTerminalRequest       { "supportsRunInTerminalRequest" };
    const jam::Identifier supportsSetExpression              { "supportsSetExpression" };
    const jam::Identifier supportsSetVariable                { "supportsSetVariable" };
    const jam::Identifier supportsStepBack                   { "supportsStepBack" };
    const jam::Identifier supportsStepInTargetsRequest       { "supportsStepInTargetsRequest" };
    const jam::Identifier supportsSteppingGranularity        { "supportsSteppingGranularity" };
    const jam::Identifier supportsTerminateRequest           { "supportsTerminateRequest" };
    const jam::Identifier supportsTerminateThreadsRequest    { "supportsTerminateThreadsRequest" };
    const jam::Identifier supportsValueFormattingOptions     { "supportsValueFormattingOptions" };
    const jam::Identifier supportTerminateDebuggee           { "supportTerminateDebuggee" };
    const jam::Identifier systemProcessId                    { "systemProcessId" };
    const jam::Identifier targetProcessId                    { "targetProcessId" };
    const jam::Identifier terminate                          { "terminate" };
    const jam::Identifier terminated                         { "terminated" };
    const jam::Identifier terminateDeadlineMs                { "terminateDeadlineMs" };
    const jam::Identifier terminateDebuggee                  { "terminateDebuggee" };
    const jam::Identifier thread                             { "thread" };
    const jam::Identifier threadId                           { "threadId" };
    const jam::Identifier threads                            { "threads" };
    const jam::Identifier timeoutMs                          { "timeoutMs" };
    const jam::Identifier totalFrames                        { "totalFrames" };
    const jam::Identifier unhandled                          { "unhandled" };
    const jam::Identifier variables                          { "variables" };
    const jam::Identifier variablesReference                 { "variablesReference" };
    const jam::Identifier verified                           { "verified" };
    const jam::Identifier whatdbg                            { "whatdbg" };

/**______________________________END OF NAMESPACE______________________________*/
}// namespace Id
namespace files
{
/*_____________________________________________________________________________*/

/** @brief File names whatdbg reads: help. */

const jam::Identifier whatdbgHelp  { "HELP.frame" };
const jam::Identifier whatdbgTools { "tools.json" };

/**______________________________END OF NAMESPACE______________________________*/
}// namespace files
