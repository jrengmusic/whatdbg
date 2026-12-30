/**
 * @file Session.h
 * @brief Unified cross-platform native debug engine (`dbgeng` on Windows, `liblldb` on macOS) behind one C++ interface.
 */
#pragma once
#include <jam.h>
#include "State.h"

#if JAM_WINDOWS
#include <dbgeng.h>
#include <wrl/client.h>
#include "Loader.h"
#include "Callbacks.h"
#endif

#if JAM_MAC
#include <lldb/API/LLDB.h>
#endif

namespace debug
{
/*____________________________________________________________________________*/

/** Mode for ending a debug session.
 *
 *  Cross-platform intent. Choose based on target state:
 *  - terminate: target is alive, kill it on detach
 *  - detach:    target is alive, leave it running
 *  - passive:   target has already exited; release session state only
 *
 *  Windows maps this directly to a dbgeng DEBUG_END_* flag passed to
 *  IDebugClient5::EndSession.
 */
enum class EndMode
{
    terminate,  ///< Target is alive; kill it on detach.
    detach,     ///< Target is alive; leave it running.
    passive     ///< Target has already exited; release session state only.
};

/** Packed (engineId, resolvedLine) pair returned by addBreakpointByLocation.
 *
 *  engineId is the engine-assigned breakpoint ID. resolvedLine is 0 when the
 *  breakpoint has no location yet, which occurs on macOS only.
 */
using BreakpointLocation = jam::Union<std::int32_t,     // engineId
                                      std::int32_t>;    // resolvedLine

/**
 * @class Session
 * @brief Unified native debugger engine wrapping Windows `dbgeng` COM interfaces and macOS `liblldb` SB objects.
 *
 * Concentrates every OS-specific debugging primitive (process launch/attach, Job-Object lifetime management, named-pipe
 * or FIFO `runInTerminal` handshakes, event polling, source/address breakpoints, stepping, stack unwinding, symbol
 * inspection, and expression evaluation) behind one header compiled against `Session.cpp` on Windows and
 * `Session_mac.cpp` on macOS.
 *
 * Run all methods on `Processor`'s serial engine context except `wake()`, which is thread-safe and interrupts a
 * blocked `pollEvents()` wait when new stdin DAP requests or target pipe bytes arrive.
 *
 * @code{.cpp}
 * debug::Session engine;
 * if (engine.initialize (sidecarDirectory) && engine.launch (targetExecutable))
 *     engine.pollEvents (50);
 * engine.shutdown (debug::EndMode::terminate);
 * @endcode
 *
 * @see EndMode, OutputCallbacks, EventCallbacks
 */
class Session
{
public:
    /** Creates a session with no engine objects. initialize creates them. */
    Session();

    /** Calls shutdown with EndMode::passive. */
    ~Session();

    /** Longest period, in milliseconds, of the readiness clock of each jam::AsyncOutputStream.
     *
     *  Session passes it to each stream that it opens. Processor passes it to StdioServer::open.
     */
    static constexpr double maximumPeriodMilliseconds { 1.0 };

    /** Prepare the debug engine for use. Must succeed before any other Session method.
     *
     *  Windows: initializes COM through jam::ScopedComInitialiser (multithreaded), loads
     *  dbgeng.dll from sidecarDir via Loader, calls DebugCreate to obtain IDebugClient5,
     *  QueryInterface for IDebugControl4/IDebugSymbols3/IDebugDataSpaces4/IDebugSystemObjects,
     *  registers OutputCallbacks and EventCallbacks, sets the output mask, adds source-line
     *  symbol loading, sets source-level code level for stepping, appends the srv* symbol
     *  path, and enables the initial-break engine option. On failure it calls shutdown(EndMode::passive).
     *
     *  macOS: SBDebugger::Initialize and Create, then SetAsync(true). It sets
     *  target.process.stop-on-exec to false. It redirects the debugger input to /dev/null,
     *  so liblldb does not read the DAP frames on stdin. It captures the SBListener and adds
     *  the wake broadcaster to it.
     *
     *  @param sidecarDir  Directory containing extracted dbgeng sidecar DLLs. Unused on macOS.
     *  @return true if the engine is ready for launch/attach.
     *
     *  @note Called on the engine context, by Processor::onPrepare.
     */
    bool initialize (const jam::File& sidecarDir) noexcept;

    /** Launch a process for debugging. macOS stops it at its entry point. Windows resumes it on attach.
     *
     *  Windows creates the process suspended, with its standard output and error on pipes
     *  (see launchCaptured), then attaches to it with the resume flag and no initial break.
     *  It does not call WaitForEvent. The caller polls with pollEvents() to receive the
     *  engine events.
     *
     *  macOS creates the target and starts listening for its events. It removes the re-exec marker
     *  and DYLD_LIBRARY_PATH from the environment of the target. It creates a FIFO at a
     *  nonexistent child of the temporary folder, named whatdbg-stderr. It opens the FIFO and
     *  starts standardError on it. It redirects the target standard error to the FIFO with an
     *  open-file action. Then it calls SBTarget::Launch with eLaunchFlagDebug, eLaunchFlagInheritTCCFromParent,
     *  and eLaunchFlagStopAtEntry.
     *  On success the target and process members are populated, and the session fires the
     *  targetProcessId event. The caller still polls via pollEvents() for the resulting stop event.
     *  On failure, both platforms close the output with closeOutput.
     *
     *  @param program  Full path to the executable to launch. Windows resolves it to a native
     *                  path and quotes it when it contains a space.
     *  @return true if the launch call succeeded.
     *
     *  @note On macOS the process stays at its entry point until resume is called. On Windows the
     *        process runs once the attach completes.
     */
    bool launch (const jam::String& program) noexcept;

    /** Creates the channel that the Launcher uses to send its process ID and to get the attach reply.
     *
     *  Both platforms first close an earlier channel with closeCommFile.
     *  Windows creates a duplex overlapped named pipe.
     *  It starts an overlapped ConnectNamedPipe on the pipe. connectSource watches connectEvent for the connect.
     *  launcherOutput opens on the pipe only after the Launcher connects.
     *  A readiness source on a pipe with no client stops for good.
     *  The Windows name is the pipe name followed by the process ID.
     *  macOS creates two FIFOs in the temporary folder: the channel, and the channel with the
     *  didAttach extension. It opens launcherOutput on the channel. On both platforms, the
     *  runInTerminal event fires when the channel has bytes to read.
     *
     *  @return The channel name. The adapter passes it to the Launcher as the comm file argument.
     */
    jam::String createCommFile() noexcept;

    /** Attach to a running process by OS process ID.
     *
     *  Windows calls IDebugClient5::AttachProcess and returns immediately — it does
     *  NOT call WaitForEvent, so the caller must poll via pollEvents() to receive the
     *  initial attach-break event.
     *
     *  macOS creates an empty target, starts listening for its events, then calls
     *  SBTarget::AttachToProcessWithID. Processor::onAttach stores the target process id
     *  after this call returns true.
     *
     *  @param processId  OS process ID of the target process.
     *  @return true if the attach call succeeded.
     */
    bool attach (std::uint32_t processId) noexcept;

    /** Resume execution after a break.
     *
     *  Windows calls removeStepOutBreakpoint, makes the event thread current, and calls
     *  disableBreakpointAtInstruction, then IDebugControl4::SetExecutionStatus with
     *  DEBUG_STATUS_STEP_INTO when a breakpoint was disabled, and with DEBUG_STATUS_GO otherwise.
     *  macOS calls SBProcess::Continue.
     */
    void resume() noexcept;

    /** Poll for debug events with a timeout.
     *
     *  Processor::process calls it on the engine context while the target runs or
     *  launches, or while a terminate deadline is pending. Windows calls IDebugControl4::WaitForEvent.
     *  The timeout is zero when isWakePending was set, so the call still receives the pending debug events.
     *  Otherwise Windows always waits up to timeoutMs. dbgeng invokes the
     *  callbacks in Callbacks.cpp during that call. Afterwards, E_UNEXPECTED from the wait fires
     *  the terminated event. S_OK with a stepped breakpoint calls enableSteppedBreakpoint. S_OK
     *  with a step pending fires the step event. macOS calls
     *  SBListener::WaitForEvent, which only accepts whole-second timeouts, so timeoutMs
     *  is rounded up to the next second before the wait. Each timeoutMs from 1 to 1000
     *  waits one second. A process event goes to the stop-reason dispatch. A breakpoint
     *  event of type LocationsAdded or LocationsResolved fires breakpointLocationFound.
     *
     *  @param timeoutMs  Maximum time to wait in milliseconds. Windows waits up to timeoutMs
     *                    (or 0 when isWakePending is set). On macOS, 0 is a non-blocking poll.
     */
    void pollEvents (std::uint32_t timeoutMs) noexcept;

    /** Detach from the target and release all engine resources.
     *
     *  Safe to call more than once. Processor::onReleaseResources, initialize on failure
     *  (Windows), and ~Session call it. On Windows a second call finds client null and skips
     *  EndSession. On macOS a second call finds the debugger invalid and does nothing.
     *
     *  @param mode  How to end the session:
     *               - EndMode::terminate — target is alive; kill it on detach
     *               - EndMode::detach    — target is alive; leave it running after detach
     *               - EndMode::passive   — target has already exited; release state only
     *
     *  Windows first calls removeStepOutBreakpoint, closeCommFile, and closeOutput; for EndMode::detach
     *  it clears JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE on targetJob before ending the session.
     *  When the client exists, Windows calls IDebugClient5::EndSession with the dbgeng flag that corresponds to mode,
     *  and unregisters OutputCallbacks and EventCallbacks. It then resets targetJob,
     *  resets the symbol group cache, releases all COM interface pointers,
     *  and resets comInitialiser, which uninitializes COM.
     *  macOS first calls closeCommFile and closeOutput.
     *  When the debugger is valid, macOS ends the process by mode.
     *  For detach, it detaches the process.
     *  For terminate, it sends SIGKILL and resumes the process.
     *  For passive, it does nothing to the process.
     *  Then it clears the variables, and destroys and terminates the SBDebugger.
     *
     *  @note Callers must pass an explicit mode. The destructor passes EndMode::passive.
     *        Processor::getEndModeForExit returns EndMode::passive when the target has exited.
     */
    void shutdown (EndMode mode) noexcept;

    /** Wakes a blocked pollEvents.
     *
     *  Processor calls it from its stdin callback. The output streams call it when they report readiness.
     *
     *  Windows sets isWakePending. When isWaiting is set, it calls IDebugControl4::SetInterrupt
     *  with DEBUG_INTERRUPT_EXIT. macOS broadcasts the wake event on the listener.
     */
    void wake() noexcept;

    /** Sends the output of the target to the client as output events.
     *
     *  It reads the standard output and the standard error once each. Windows reads both from their pipes.
     *  macOS reads the process standard output and the standard error FIFO. Each event carries complete
     *  UTF-8 characters. An incomplete character stays in its ring until its other bytes arrive.
     *  Processor::drainOutput calls it after each poll, and repeats the call while the target does not run.
     *
     *  @return true when one of the two reads gave bytes.
     */
    bool sendOutput() noexcept;

    /** Reads the first message from the launch channel, acts on it, and closes the channel.
     *
     *  A pid message calls attachLaunchTarget. An error message fires the error event with its text.
     *  closeCommFile closes the channel after that message.
     *  On Windows, a Launcher that ends without a message also fires the error event and closes the channel.
     *
     *  Processor::process calls it when the engine does not poll.
     */
    void drainLauncherOutput() noexcept;

    /** Dispatch map that reports engine events to Processor and StopManager.
     *
     *  Both register their handlers in their constructors. The engine context fires most
     *  events with events.get. The launch channel fires runInTerminal from its stream
     *  callback, on both platforms.
     */
    Events events;

    // ── Breakpoint API (used by BreakpointManager) ─────────────────────

    /** Create a code breakpoint at the given virtual address.
     *
     *  Windows calls IDebugControl4::AddBreakpoint2 and enables the resulting
     *  breakpoint. macOS calls SBTarget::BreakpointCreateByAddress. Both return the
     *  engine-assigned breakpoint ID, used for subsequent removeBreakpoint calls and
     *  to match incoming breakpoint-hit notifications.
     *
     *  @param offset  Virtual address at which to set the breakpoint.
     *  @return The engine-assigned breakpoint ID, or an empty optional when creation fails.
     */
    std::optional<std::int32_t> addBreakpoint (std::uint64_t offset) noexcept;

    /** Create a breakpoint by source file and line.
     *
     *  Cross-platform entry: Windows calls IDebugSymbols3::GetSourceEntriesByLineWide with
     *  DEBUG_GSEL_ALLOW_HIGHER and DEBUG_GSEL_NEAREST_ONLY, then calls addBreakpoint with the
     *  offset of the first entry; macOS
     *  delegates to `SBTarget::BreakpointCreateByLocation`, which lets
     *  liblldb track pending locations itself and auto-resolve as modules
     *  load (no adapter-side retry loop).
     *
     *  @param filePath  Source file path as the DAP client sent it. Windows resolves it to a
     *                   full native path against the working directory, macOS uses it as is.
     *  @param line      Requested line (1-based, matching DAP).
     *  @return BreakpointLocation packing (engineId, resolvedLine), or an empty
     *          optional when no location was found or BP creation failed.
     *          On macOS resolvedLine is 0 when the BP has no location yet; the
     *          caller then treats it as pending, and liblldb resolves it later.
     */
    std::optional<BreakpointLocation> addBreakpointByLocation (const jam::String& filePath, int line) noexcept;

    /** Remove a previously created breakpoint by its engine ID.
     *
     *  Windows calls IDebugControl4::GetBreakpointById2 then RemoveBreakpoint2, and logs a failure
     *  in debug builds. macOS calls SBTarget::BreakpointDelete. The engine ID is not valid after the call.
     *
     *  @param engineId  The engine-assigned breakpoint ID returned by addBreakpoint or addBreakpointByLocation.
     */
    void removeBreakpoint (std::int32_t engineId) noexcept;

    /** Force-reload symbols for a specific module.
     *
     *  Windows executes ".reload /f" with the quoted basename of imageName, via
     *  IDebugControl4::ExecuteWide. BreakpointManager::onModuleLoad calls it after a module
     *  loads. macOS does nothing, because liblldb loads the symbols of each module itself.
     *
     *  @param imageName  The image file name (basename or full path) as reported
     *                    by the moduleLoad event. Unused on macOS.
     */
    void loadModuleSymbols (const jam::String& imageName) noexcept;

    /** Force-reload symbols for all currently loaded modules.
     *
     *  Windows executes ".reload /f" with no module name, via IDebugControl4::Execute.
     *  BreakpointManager::onReload calls it. macOS does nothing, for the same reason as
     *  loadModuleSymbols.
     */
    void forceReloadAllSymbols() noexcept;

    /** Step over one source line without entering function calls.
     *
     *  Windows calls removeStepOutBreakpoint and disableBreakpointAtInstruction, then calls
     *  IDebugControl4::SetExecutionStatus(DEBUG_STATUS_STEP_OVER); requires
     *  source-level code level, set during initialize. macOS calls
     *  SBThread::StepOver(eOnlyDuringStepping) on the selected thread.
     *
     *  @note The step completes asynchronously. Windows fires the step event from
     *        pollEvents when a wait returns S_OK with a step pending. macOS fires it
     *        from the stop-reason dispatch.
     */
    void stepOver() noexcept;

    /** Step into the next function call on the current source line.
     *
     *  Windows calls removeStepOutBreakpoint and disableBreakpointAtInstruction, then calls
     *  IDebugControl4::SetExecutionStatus(DEBUG_STATUS_STEP_INTO); requires
     *  source-level code level, set during initialize. macOS calls
     *  SBThread::StepInto on the selected thread.
     *
     *  @note The step completes asynchronously, as described for stepOver.
     */
    void stepInto() noexcept;

    /** Step out of the current function to its call site.
     *
     *  Windows calls removeStepOutBreakpoint, setEventThread, and disableBreakpointAtInstruction,
     *  then tries queueStepOutBreakpoint() to place a one-shot thread-filtered breakpoint at the
     *  caller return offset and resumes execution. When queueStepOutBreakpoint() fails, Windows falls
     *  back to executing the "gu" (go up) command via IDebugControl4::Execute. macOS
     *  calls SBThread::StepOutOfFrame on the thread's selected frame.
     *
     *  @note The step completes asynchronously, as described for stepOver.
     */
    void stepOut() noexcept;

    /** Interrupt a running target process.
     *
     *  Windows opens the process with PROCESS_VM_OPERATION, PROCESS_VM_WRITE, and
     *  PROCESS_CREATE_THREAD, then calls DebugBreakProcess on it. macOS calls SBProcess::SendAsyncInterrupt on the
     *  already-bound process; processId is unused there since the Session already
     *  knows its target. The resulting break is reported as a normal stop event.
     *
     *  @param processId  OS process ID of the target to interrupt. Unused on macOS.
     *  @return true when the interrupt was sent. Windows: the process opened and DebugBreakProcess
     *          succeeded. macOS: the process is valid.
     */
    bool interrupt (std::uint32_t processId) noexcept;

    /** Request debuggee termination without blocking the caller.
     *
     *  Sends a kill request to the target process and returns immediately.
     *  The exit is observed later through pollEvents. Processor handles the
     *  exited and terminated events. Windows calls
     *  IDebugClient5::TerminateProcesses, which targets the process this
     *  client is already debugging. macOS sends SIGKILL via SBProcess::Signal
     *  and, on success, resumes the process so it can act on the pending
     *  signal and exit. If Signal fails, it falls back to
     *  SBProcess::Kill, which asks LLDB to terminate the process directly.
     *
     *  @note Callers must keep polling until the exit is observed. Processor::process
     *        keeps polling while terminateDeadlineMs is set.
     */
    void terminateDebuggee() noexcept;

    /** Append a path to the symbol search path.
     *
     *  Windows resolves path to a full native path against the working directory, then passes
     *  it to IDebugSymbols3::AppendSymbolPathWide. macOS appends path to the LLDB command
     *  "settings append target.debug-file-search-paths" and runs it through HandleCommand.
     *
     *  @param path  Windows: a path, resolved to a full native path against the working directory.
     *               macOS: a path, appended to the LLDB command as given.
     */
    void appendSymbolPath (const jam::String& path) noexcept;

    /** Append a path to the source search path.
     *
     *  Windows resolves path to a full native path against the working directory, then passes
     *  it to IDebugSymbols3::AppendSourcePathWide. macOS runs the LLDB command
     *  "settings append target.source-map" through HandleCommand, with "." and path as its two arguments.
     *
     *  @param path  Windows: a path, resolved to a full native path against the working directory.
     *               macOS: a path, used as the target of the remap of ".".
     */
    void appendSourcePath (const jam::String& path) noexcept;

    /** Appends the stack frames of the current thread to json, as DAP stack frame objects.
     *
     *  Windows walks the call stack up to maxFrames deep using
     *  IDebugControl4::GetStackTrace, or GetContextStackTrace for an unreported thread. It
     *  resolves each frame to source file, line, and
     *  function name via IDebugSymbols3::GetNameByOffset and GetLineByOffset. macOS
     *  reads SBThread::GetNumFrames and each SBFrame's function name and SBLineEntry
     *  directly, clamped to the real stack depth.
     *
     *  addFrame is called once for each frame, in frame order. Its return value is the
     *  id that the frame object carries. VariableManager assigns the ids.
     *
     *  Each appended frame object has these fields:
     *  - id          (int)    — the value that addFrame returned for the frame
     *  - name        (String) — function name, or "frame" (Windows) or "??" (macOS) when unavailable
     *  - source      (Object) — { name, path }; present only when line information is available
     *  - line        (int)    — one-based source line number; present only with source
     *  - column      (int)    — always 1; present only with source
     *
     *  @param json       Output text that receives the frame objects.
     *  @param maxFrames  Maximum number of frames to request. Windows requests maxFrames
     *                    frames and appends those that GetStackTrace fills. macOS appends
     *                    at most the stack depth.
     *  @param addFrame   Called with the frame index. Returns the DAP id of the frame.
     *  @return Number of frame objects appended.
     *
     *  @note Must be called while the target is stopped.
     */
    int appendStackFrames (jam::String& json, int maxFrames, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, int (int frameIndex)>& addFrame) noexcept;

    /** Calls function for each local variable of a stack frame, in symbol order.
     *
     *  Windows iterates the top-level symbols of the frame's symbol group, obtained through
     *  getOrCreateSymbolGroup. Value formatting uses debug::prettyPrint and
     *  debug::formatSymbolValue. macOS iterates SBFrame::GetVariables. Value formatting uses
     *  the macOS debug::prettyPrint overload. Both sides skip the names that shouldSkipSymbol
     *  matches.
     *
     *  function receives the symbol name, the formatted value, the type name, whether the
     *  symbol has children, and the symbol index. The index is the position in variables. On macOS, a value
     *  with no children is not recorded, and its index is 0.
     *
     *  @param frameIndex  Zero-based stack frame index (0 = innermost frame).
     *  @param function    Called once for each local variable.
     *
     *  @note Must be called while the target is stopped.
     */
    void applyToLocals (int frameIndex, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex)>& function) noexcept;

    /** Calls function for each child of a variable, to expand it in DAP.
     *
     *  Windows finds the parent in the frame's symbol group from its record in variables, calls
     *  IDebugSymbolGroup2::ExpandSymbol on it, then iterates its children. macOS reads
     *  SBValue::GetNumChildren and GetChildAtIndex directly on the parent value in variables.
     *  liblldb builds children on demand, with no separate expand step.
     *
     *  function receives the same arguments as in applyToLocals.
     *
     *  @param frameIndex   Zero-based stack frame index containing the parent variable. Not used on macOS.
     *  @param symbolIndex  Symbol index that applyToLocals or this function gave for the parent.
     *  @param function     Called once for each child.
     *
     *  @note Must be called while the target is stopped.
     */
    void applyToVariableChildren (int frameIndex, int symbolIndex, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex)>& function) noexcept;

    /** Evaluate a C++ expression in the context of a specific stack frame.
     *
     *  Windows sets the scope of the frame, makes a new symbol group, adds the expression to it with
     *  AddSymbol while SYMOPT_NO_PUBLICS is set, and formats the new symbol. The
     *  previous symbol options are restored on exit, and the group is released.
     *  A result is returned only when the scope is set and AddSymbol returns S_OK.
     *  macOS first reads the expression as a variable path with
     *  SBFrame::GetValueForVariablePath, which needs no expression parser. Only when that
     *  fails, and the request is not a hover, it calls SBFrame::EvaluateExpression. The
     *  SBValue is formatted the same way as applyToLocals. A result is returned only
     *  when the SBValue is valid and its SBError reports success.
     *
     *  @param expression  C++ expression string to evaluate (for example `"myVar->field"`).
     *  @param frameIndex  Zero-based stack frame index for symbol resolution context.
     *  @param isHover     True when the DAP request context is "hover". Windows ignores it.
     *  @return Formatted result string, or an empty string when the evaluation fails.
     *          Processor::onEvaluate sends the error response for an empty string.
     *
     *  @note Must be called while the target is stopped. Complex expressions may cause
     *        the engine to execute target code (function calls in expression).
     */
    jam::String evaluateExpression (const jam::String& expression, int frameIndex, bool isHover) noexcept;

    /** Appends the threads of the target process to json, as DAP thread objects.
     *
     *  Windows uses IDebugSystemObjects::GetNumberThreads and GetThreadIdsByIndex to
     *  list all threads, and resolves each name with GetThreadDescription. A thread with
     *  no description is named "Thread " followed by its id. Then Windows appends the threads
     *  that dbgeng does not report, see appendUnreportedThreads. macOS uses
     *  SBProcess::GetNumThreads and GetThreadAtIndex, and reads each SBThread ID and name.
     *
     *  Each appended thread object has these fields:
     *  - id   (int)    — OS thread ID (system TID, not the engine's internal index)
     *  - name (String) — thread name; empty on macOS when the thread has none
     *
     *  @param json  Output text that receives the thread objects.
     *
     *  @note Must be called while the target is stopped.
     */
    void appendThreads (jam::String& json) noexcept;

    /** Return the OS thread ID of the thread that triggered the last debug event.
     *
     *  Windows calls IDebugSystemObjects::GetEventThread then
     *  GetCurrentThreadSystemId, restoring the previously current thread afterward;
     *  valid only immediately after a WaitForEvent call returns an event (i.e., while
     *  stopped). macOS reads SBProcess::GetSelectedThread's SBThread ID directly — the
     *  stop-reason dispatch in pollEvents already selects the reporting thread.
     *
     *  @return OS system thread ID, or 0 if the query fails.
     */
    std::uint32_t getEventThreadSystemId() noexcept;

    /** Set the current debug context to the thread with the given OS thread ID.
     *
     *  Windows looks up the dbgeng internal thread index for systemId. When dbgeng reports the
     *  thread, Windows calls IDebugSystemObjects::SetCurrentThreadId. Otherwise it records systemId
     *  as the unreported thread, which setScope and appendStackFrames read. macOS calls
     *  SBProcess::SetSelectedThreadByID directly with systemId. All subsequent symbol
     *  queries (applyToLocals, appendStackFrames, evaluateExpression) operate on this
     *  thread's context. On Windows, a change of the thread discards the cached symbol group, because
     *  the group is keyed on the frame index only. The records in variables stay valid.
     *
     *  @param systemId  OS system thread ID to make current.
     *
     *  @note Must be called while the target is stopped. On Windows, 0 fails an assert.
     */
    void setCurrentThreadBySystemId (std::uint32_t systemId) noexcept;

    /** Discards the variables of the stop and, on Windows, the cached symbol group and the unreported thread.
     *
     *  The values of a stop are not valid after the target runs.
     *  VariableManager::resetVariablesState calls it. On Windows, shutdown calls it too.
     */
    void resetSymbolGroupCache() noexcept;

private:
    /** Writes the didAttach message to the launch channel. The Launcher reads it as the adapter's reply.
     *
     *  Windows writes the line to launcherPipe, and waits when the write is pending. macOS
     *  writes the line to the didAttach FIFO, which createCommFile opened.
     */
    void sendDidAttach() noexcept;

    /** Attaches to the target that the Launcher reported, then sends the reply.
     *
     *  Windows calls attachSuspended. On success it calls sendDidAttach and fires the didAttach event.
     *  macOS sets the debugger to synchronous mode, attaches, and calls sendDidAttach. It fires
     *  didAttach, then sets the debugger back to asynchronous mode. It does not resume the process. On failure,
     *  both platforms fire the error event with the text "Failed to attach to the target process".
     *
     *  @param processId  OS process ID of the target that the Launcher reported.
     */
    void attachLaunchTarget (std::uint32_t processId) noexcept;

    /** Closes the launch channel. It does nothing when no channel is open.
     *
     *  Windows closes connectSource first, so no connect callback can open launcherOutput after that.
     *  Then it closes launcherOutput, cancels a connect that has not completed and waits for its end,
     *  and closes launcherPipe and connectEvent.
     *  macOS closes launcherOutput and both FIFOs, and deletes the two files.
     */
    void closeCommFile() noexcept;

    /** Closes the output of the target. It does nothing when no output is open.
     *
     *  Windows closes both streams and their pipes. macOS closes standardError and its FIFO, and deletes the file.
     */
    void closeOutput() noexcept;

    /** Reports when the launch channel has bytes to read. It reads no bytes.
     *
     *  macOS createCommFile opens it.
     *  Windows connectSource opens it when the Launcher connects.
     *  Its callback fires runInTerminal.
     *  closeCommFile closes it.
     */
    jam::AsyncOutputStream launcherOutput;

    /** Holds the bytes that drainLauncherOutput reads from the launch channel.
     *
     *  The bytes stay in the ring until a newline arrives.
     */
    jam::ByteFIFO launcherBytes;

    /** Reports when the standard error of the target has bytes to read. It reads no bytes.
     *
     *  launch on macOS and openOutput on Windows set its onBytesReady callback to call wake.
     *  sendOutput reads the bytes through standardErrorBytes.
     */
    jam::AsyncOutputStream standardError;

    /** Holds the bytes of the standard error of the target. sendOutput forwards them as standardError events. */
    jam::ByteFIFO standardErrorBytes;

    /** Holds the bytes of the standard output of the target. sendOutput forwards them as standardOutput events. */
    jam::ByteFIFO standardOutputBytes;

#if JAM_MAC
    /** File descriptor of the launch channel. createCommFile opens it. closeCommFile closes it. */
    std::optional<int> launcherHandle;

    /** File descriptor of the didAttach FIFO. createCommFile opens it, so the Launcher can open its end at once.
     *  sendDidAttach writes to it. closeCommFile closes it.
     */
    std::optional<int> didAttachHandle;

    /** File descriptor of the standard error FIFO. launch opens it. sendOutput reads it. closeOutput closes it. */
    std::optional<int> standardErrorHandle;
#endif

#if JAM_WINDOWS
    /** Return the symbol group for the given frame, creating or updating it as needed.
     *
     *  If the cached group matches frameIndex it is returned directly. Otherwise a new
     *  group is created via IDebugSymbols3::GetScopeSymbolGroup2.
     *
     *  @param frameIndex  Zero-based stack frame index.
     *  @return Pointer to the symbol group, or nullptr on failure. Lifetime is managed
     *          by cachedSymbolGroup, a Microsoft::WRL::ComPtr.
     */
    IDebugSymbolGroup2* getOrCreateSymbolGroup (int frameIndex) noexcept;

    /** Sets the debug scope to one stack frame.
     *
     *  When unreportedThreadId is set, the call walks the stack of that thread from its CONTEXT
     *  records, and sets the scope from the record of the frame. When the walk does not reach the
     *  frame, the scope does not change. Otherwise the call sets the scope by frame index.
     *
     *  @param frameIndex  Zero-based stack frame index (0 = innermost frame).
     *  @return true when the scope is set. The callers read no symbol when it is false.
     */
    bool setScope (int frameIndex) noexcept;

    /** Returns the engine ID of the enabled breakpoint at the instruction of the innermost frame.
     *
     *  Scans every breakpoint. A match has the instruction offset of the innermost frame and has
     *  the enabled flag set.
     *
     *  @return The engine breakpoint ID, or an empty optional when no frame or no enabled breakpoint matches.
     */
    std::optional<std::int32_t> getBreakpointAtInstruction() noexcept;

    /** Disables the enabled breakpoint at the current instruction, and records its engine ID.
     *
     *  Makes the event thread current and resets the scope. When an enabled breakpoint sits at the
     *  instruction, it clears the enabled flag and stores the engine ID in steppedBreakpointEngineId.
     *  Then it makes the previous thread current again.
     *  resume, stepOver, stepInto, and stepOut call it.
     */
    void disableBreakpointAtInstruction() noexcept;

    /** Makes the thread of the last debug event current, and resets the scope. */
    void setEventThread() noexcept;

    /** Re-enables the breakpoint that disableBreakpointAtInstruction disabled.
     *
     *  Clears steppedBreakpointEngineId. Resumes the target with IDebugControl4::SetExecutionStatus
     *  and DEBUG_STATUS_GO when no stop reason is set and either no step is pending or
     *  stepOutBreakpointEngineId is active. pollEvents calls it when a wait returns S_OK.
     *
     *  @return true when execution was resumed with DEBUG_STATUS_GO.
     */
    bool enableSteppedBreakpoint() noexcept;

    /** Appends the threads of the target process that dbgeng does not report, as DAP thread objects.
     *
     *  Walks a Toolhelp thread snapshot. Each thread of the target process that dbgeng does not find
     *  is named "Thread " followed by its ID. appendThreads calls it after the reported threads.
     *
     *  @param json  Output text that receives the thread objects.
     */
    void appendUnreportedThreads (jam::String& json) noexcept;

    /** Appends one DAP stack frame object. A frame with no line information has no source, line, or column member.
     *
     *  @param json        Output text that receives the object.
     *  @param stackFrame  Frame that the engine reported.
     *  @param frameId     Frame id of the object.
     */
    void appendStackFrame (jam::String& json, const DEBUG_STACK_FRAME& stackFrame, int frameId) noexcept;

    /** Returns the description of the current thread, or a default name when it has none.
     *
     *  @param systemId  OS thread id that the default name contains.
     *  @return The thread name.
     */
    jam::String getThreadName (std::uint32_t systemId) noexcept;

    /** Returns the symbol name at an instruction, or the default frame name when no symbol matches.
     *
     *  @param instructionOffset  Instruction address of the frame.
     *  @return The frame name.
     */
    jam::String getFrameName (std::uint64_t instructionOffset) noexcept;

    /** QueryInterface client for the remaining dbgeng interfaces this Session needs.
     *
     *  Populates control, symbols, dataSpaces, and systemObjects from client.
     *
     *  @return true if every interface was obtained successfully.
     */
    bool createDebugInterfaces() noexcept;

    /** Apply the engine options initialize() requires and register the callbacks.
     *
     *  Sets the output mask, enables source-line symbol loading, sets source-level code level for
     *  stepping, appends the srv* symbol path, and enables the initial-break engine option.
     *  Then it registers outputCallbacks and eventCallbacks with client.
     *
     *  @return true when both callbacks are registered.
     */
    bool setDebugInterfaces() noexcept;

    /** Starts the target suspended, with its standard output and error on pipes, and attaches to it.
     *
     *  Creates the server end of each pipe, and calls openOutput for it.
     *  Creates the target with the client ends of the pipes as its standard handles, creates targetJob
     *  with JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE, and assigns the target process to it. Calls
     *  attachSuspended on the target. When job creation, job assignment, or attachSuspended fails,
     *  resets targetJob and terminates the target with exit code 1. On each failure it calls closeOutput.
     *
     *  @param commandLine  Native command line of the target.
     *  @return The HRESULT of attachSuspended, or E_FAIL when the target or job was not created.
     */
    HRESULT launchCaptured (std::string_view commandLine) noexcept;

    /** Opens an output stream on the server end of its pipe.
     *
     *  Sets the stream to call wake when bytes are ready. Creates the client end before the stream opens,
     *  because a readiness source with no client stops for good.
     *
     *  @param stream  Output stream to open. Its address is part of the pipe name.
     *  @param pipe    Server end of the pipe.
     *  @return The client end, which the target inherits.
     */
    std::unique_ptr<void, decltype (&CloseHandle)> openOutput (jam::AsyncOutputStream& stream, HANDLE pipe) noexcept;

    /** Attaches the engine to a process with the resume-process flag and without an initial break.
     *
     *  @param processId  OS process ID of the target.
     *  @return The HRESULT of IDebugClient5::AttachProcess.
     */
    HRESULT attachSuspended (std::uint32_t processId) noexcept;

    /**
     * @brief Places a one-shot thread-filtered breakpoint at the current frame's return offset to implement `stepOut()` without `gu`.
     * @return `true` when the caller return offset was resolved and `stepOutBreakpointEngineId` was armed.
     */
    bool queueStepOutBreakpoint() noexcept;

    /** @brief Removes and clears `stepOutBreakpointEngineId` if an internal one-shot step-out breakpoint is still registered. */
    void removeStepOutBreakpoint() noexcept;

    /** The COM apartment that initialize opens. shutdown resets it, which uninitializes COM. */
    std::optional<jam::ScopedComInitialiser> comInitialiser;

    /** True while pollEvents waits in WaitForEvent. wake reads it to decide whether to interrupt the wait. */
    std::atomic<bool> isWaiting { false };

    /** Set by wake. pollEvents clears it, and gives WaitForEvent a timeout of zero when it was set. */
    std::atomic<bool> isWakePending { false };

    /** Reports when the standard output of the target has bytes to read. It reads no bytes.
     *
     *  openOutput sets its onBytesReady callback to call wake. sendOutput reads the bytes through standardOutputBytes.
     */
    jam::AsyncOutputStream standardOutput;

    /** Server end of the pipe that carries the standard output of the target. launchCaptured opens it, and closeOutput closes it. */
    std::unique_ptr<void, decltype (&CloseHandle)> standardOutputPipe { nullptr, &CloseHandle };

    /** Server end of the pipe that carries the standard error of the target. launchCaptured opens it, and closeOutput closes it. */
    std::unique_ptr<void, decltype (&CloseHandle)> standardErrorPipe { nullptr, &CloseHandle };

    /** @brief Win32 Job Object (`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`) scoping launched targets; cleared on `EndMode::detach` so detached targets survive. */
    std::unique_ptr<void, decltype (&CloseHandle)> targetJob { nullptr, &CloseHandle };

    /** Server end of the launch channel. createCommFile opens it. closeCommFile closes it. */
    std::unique_ptr<void, decltype (&CloseHandle)> launcherPipe { nullptr, &CloseHandle };

    /** Manual-reset event that the system signals when the Launcher connects to launcherPipe.
     *
     *  createCommFile creates it, and sets it as the hEvent of connectOverlapped. It is manual reset,
     *  so it stays signaled after the connect. closeCommFile closes it.
     */
    std::unique_ptr<void, decltype (&CloseHandle)> connectEvent { nullptr, &CloseHandle };

    /** Overlapped record of the ConnectNamedPipe call on launcherPipe. Its hEvent is connectEvent.
     *
     *  createCommFile sets it up. The system updates it when the connect completes. closeCommFile reads it
     *  to find a connect that has not completed, and drainLauncherOutput reads it to find a Launcher that ended.
     */
    OVERLAPPED connectOverlapped {};

    /** Watches connectEvent, and opens launcherOutput on launcherPipe when the Launcher connects.
     *
     *  createCommFile arms it once. Each onReady needs one arm, so onReady runs once. open passes a
     *  nullptr context, so onReady does not run on the engine context. closeCommFile closes it before
     *  launcherOutput.
     */
    jam::SerialContext::Source connectSource;

    /** Loads dbgeng.dll from the sidecar directory and exposes DebugCreate. */
    Loader loader;

    /** Registered with client to receive OutputDebugString text from the target. */
    OutputCallbacks outputCallbacks { events };

    /** @brief Engine ID of the active internal one-shot return breakpoint armed by `queueStepOutBreakpoint()`, or empty when none. */
    std::optional<std::int32_t> stepOutBreakpointEngineId {};

    /** Registered with client to receive breakpoint, exception, module, and
     *  process lifecycle events.
     */
    EventCallbacks eventCallbacks { events, stepOutBreakpointEngineId };

    /** Root dbgeng interface obtained from DebugCreate; source of every other interface. */
    Microsoft::WRL::ComPtr<IDebugClient5> client;

    /** Execution control — resume, step, WaitForEvent, engine options. */
    Microsoft::WRL::ComPtr<IDebugControl4> control;

    /** Symbol resolution — offsets, symbol groups, search paths. */
    Microsoft::WRL::ComPtr<IDebugSymbols3> symbols;

    /** Target virtual-memory access — used to read target strings. */
    Microsoft::WRL::ComPtr<IDebugDataSpaces4> dataSpaces;

    /** Thread and event-thread queries. */
    Microsoft::WRL::ComPtr<IDebugSystemObjects> systemObjects;

    /** Symbol group for the frame identified by cachedFrameIndex, rebuilt by
     *  getOrCreateSymbolGroup when the requested frame index changes. A change of the thread discards it.
     */
    Microsoft::WRL::ComPtr<IDebugSymbolGroup2> cachedSymbolGroup;

    /** Frame index cachedSymbolGroup was built for, or -1 when no group is cached. */
    int cachedFrameIndex { -1 };

    /** Record of every value that applyToLocals and applyToVariableChildren gave out during the current stop.
     *
     *  Each record holds the index here of the parent value, or -1 for a local, and the position of the
     *  value among the symbols of that parent. An index in a symbol group is not recorded, because each
     *  expansion can change it and a new group has different indexes. resetSymbolGroupCache clears the list.
     */
    jam::Array<std::pair<int, int>> variables;

    /** System ID of a thread that dbgeng does not report, set by setCurrentThreadBySystemId.
     *  Zero when dbgeng reports the current thread.
     */
    std::uint32_t unreportedThreadId { 0 };

    /** Engine ID of the breakpoint that disableBreakpointAtInstruction disabled. Empty when none.
     *  enableSteppedBreakpoint re-enables it and clears it.
     */
    std::optional<std::int32_t> steppedBreakpointEngineId;
#endif

#if JAM_MAC
    /** Appends one DAP stack frame object. A frame with no line entry has no source, line, or column member.
     *
     *  @param json     Output text that receives the object.
     *  @param frame    Frame that liblldb reported.
     *  @param frameId  Frame id of the object.
     */
    void appendStackFrame (jam::String& json, lldb::SBFrame frame, int frameId) noexcept;

    /** The liblldb debugger instance owning target and process for this session's lifetime. */
    lldb::SBDebugger debugger;

    /** Listens for process, target, and breakpoint events; polled by pollEvents. */
    lldb::SBListener listener;

    /** Carries the wake event. initialize adds it to the listener. wake broadcasts it, which wakes a blocked pollEvents. */
    lldb::SBBroadcaster broadcaster;

    /** The debug target created by launch or attach. */
    lldb::SBTarget target;

    /** The debuggee process bound to target once launch or attach succeeds. */
    lldb::SBProcess process;

    /** Every value with children that applyToLocals and applyToVariableChildren gave out during the current stop.
     *
     *  The symbol index of a value is its position here, so one index names one value over all
     *  frames, threads and levels until resetSymbolGroupCache clears the list.
     */
    lldb::SBValueList variables;

    /** FIFO of the launch channel, created in the temporary folder by createCommFile.
     *
     *  The didAttach FIFO has the same path with the didAttach extension. closeCommFile deletes both FIFOs.
     */
    jam::File commFile;

    /** FIFO that carries the standard error of the target. launch creates it, and closeOutput deletes it. */
    jam::File standardErrorFile;
#endif

    JAM_DECLARE_NON_COPYABLE (Session)
};

/** Translate a platform-native exception or signal code to a name.
 *
 *  Windows: code is an NTSTATUS or SEH exception code, for example 0xC0000005 gives
 *           ACCESS_VIOLATION. isMachException is ignored.
 *  macOS:   code is a POSIX signal number when isMachException is false, or a Mach
 *           exception type when it is true. Signal 11 gives EXC_BAD_ACCESS when
 *           isMachException is false. Mach exception type 1 gives EXC_BAD_ACCESS when
 *           it is true.
 *
 *  Implementations live in platform-specific files: Session.cpp on Windows,
 *  Session_mac.cpp on macOS. Called by StopManager::drainExceptionStopped and
 *  Processor::onExceptionInfo to build the DAP exceptionId field.
 *
 *  @param code             Platform-native exception or signal code, from Id::exceptionCode.
 *  @param isMachException  Value of Id::isMachException. Selects the Mach table on macOS.
 *  @return The name, or a fallback of the form 0x\<hex\> when the code is not in the table.
 */
jam::String getExceptionName (std::uint32_t code, bool isMachException) noexcept;

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
