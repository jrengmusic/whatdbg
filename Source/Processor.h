/**
 * @file Processor.h
 * @brief Single-threaded `SerialContext` Debug Adapter Protocol (DAP) engine driving `debug::Session`.
 */
#pragma once
#include <jam.h>
#include "WHATDBGModel.h"
#include "debug/Session.h"
#include "debug/BreakpointManager.h"
#include "debug/VariableManager.h"
#include "debug/StopManager.h"

/**
 * @class Processor
 * @brief Serializes all DAP request handling, engine polling, target output draining, and stop/exit emission onto one `SerialContext`.
 *
 * Underlying native debuggers (`dbgeng` COM apartments on Windows and `liblldb` `SBListener` sessions on macOS)
 * require single-thread affinity or strict serialization between event waits and symbol/breakpoint mutations.
 * `Processor` runs an asynchronous state-machine pass (`process()`) on its private `jam::SerialContext`, deferring
 * commands such as `setBreakpoints` on Windows behind an automatic target break-in when the debuggee is running and
 * draining target stdout/stderr pipes before emitting `stopped` or `exited` events.
 *
 * @code{.cpp}
 * Processor adapter;
 * adapter.prepare (sidecarDirectory);
 * @endcode
 *
 * @see debug::Session, ToolServer, Launcher
 */
class Processor : private jam::SerialContext
{
public:
    /** Registers the command, engine event, launch channel, and output event handlers.
     *
     *  On Windows it adds setBreakpoints to the deferrals. It sets the stdin callback, which triggers
     *  the engine context and wakes the session. At the end of stdin, the callback stores Id::isInputClosed
     *  with release order, then notifies the engine context and the session.
     */
    Processor();

    /** Calls releaseResources, which shuts the session down on the engine context. */
    ~Processor() override;

    /** Starts the adapter with the sidecar directory of the debug engine.
     *
     *  Writes the prepare request and waits until the engine context runs it. Opens stdio after that
     *  when isRunning is not 0. onPrepare clears isRunning when Session::initialize fails.
     *
     *  @param sidecarDirectory  Directory that Session::initialize receives. The request carries it as its path argument.
     */
    void prepare (const jam::File& sidecarDirectory);

private:
    /** Closes stdio, drops a queued update, and waits until the engine context runs the releaseResources request.
     *
     *  The destructor calls it. onReleaseResources shuts the session down.
     */
    void releaseResources();

    /** Runs process on the engine context. jam::SerialContext calls it on its serial context.
     *  Triggers that arrive before the call give one call.
     */
    void handleAsyncUpdate() override;

    /** Runs one pass of the adapter loop on the engine context.
     *
     *  A pass applies the pending input, calls drainInputClosed, then runs the lifecycle request in requests, if one waits.
     *  When isPolling is true, it polls the engine and then calls drainOutput. Otherwise it drains the launch channel.
     *  Then it sends the stop messages. It applies the pending input again for a stop: before the stop drain
     *  when that drain resumes the target (initial break, break-in), and after it for each other stop.
     *  Last, it sends the exit events and checks the terminate deadline.
     *  It schedules the next pass when isRunning is set, and isPolling is true or stdin has closed.
     */
    void process();

    /** Tells whether the engine polls for events.
     *
     *  @return true while isRunning is set, and the target runs or launches or a terminate deadline is pending.
     */
    bool isPolling() const;

    /** Tells whether the target executes or starts.
     *
     *  @return true when the execution state is running or launching.
     */
    bool isTargetRunning() const;

    /** Returns the execution state that the model holds. */
    debug::ExecutionState getExecutionState() const;

    /** Sends the output that the target wrote.
     *
     *  While the target runs, it reads each stream once, so continuous output cannot hold the pass.
     *  When that read gave bytes, it wakes the next poll. When the target does not run, it reads until
     *  no stream has bytes, so the output leaves before the stopped or exited event.
     */
    void drainOutput();

    /** Makes the thread of the request current. A request with no threadId changes nothing.
     *
     *  @param document  Request document of a stackTrace or step command.
     */
    void setCurrentThread (const jam::JsonDocument& document);

    /** Returns the sequence number of a request. The response repeats it as request_seq.
     *
     *  @param request  Request document.
     *  @return Value of the seq member.
     */
    static int getRequestSeq (const jam::JsonDocument& request);

    /** Returns a number member of an object, or zero when the object does not have it.
     *
     *  @tparam NumberType  Type of the returned number.
     *  @param request      Document that holds the object.
     *  @param object       Object that can hold the member.
     *  @param key          Name of the member.
     *  @return The number, or zero when the member is absent.
     */
    template <typename NumberType>
    static NumberType getNumber (const jam::JsonDocument& request, const jam::Document::Element& object, const jam::Identifier& key)
    {
        return request.contains (object, key) ? jam::String::getNumber<NumberType> (request.getView (request.get (object, key))) : NumberType {};
    }

    /** Returns a text member of an object as a view into the document, or an empty view when the object does not have it.
     *
     *  @param request  Document that holds the object and owns the text.
     *  @param object   Object that can hold the member.
     *  @param key      Name of the member.
     *  @return The text, valid while request lives.
     */
    static std::string_view getText (const jam::JsonDocument& request, const jam::Document::Element& object, const jam::Identifier& key);

    /** Appends the Locals scope object of a scopes response.
     *
     *  @param json       Output text that receives the object.
     *  @param localsReference  Variables reference of the locals.
     */
    static void appendLocalsScope (jam::String& json, int localsReference);

    /** Stores the process ID of the attached target, and the execution state that follows an attach.
     *
     *  Windows sets launching, because dbgeng reports the initial break later. The other platforms
     *  set stopped with the initialBreak stop reason, because the attach stops the target.
     *
     *  @param processId  OS process ID of the target.
     */
    void setAttachedState (std::uint32_t processId);

    /** Returns the arguments object of a request, or an empty object when the request has none.
     *
     *  @param request  Request document.
     *  @return The arguments object. It is never absent, so a handler reads each member without a check.
     */
    static const jam::Document::Element& getArguments (const jam::JsonDocument& request);

    /** Runs the handler that commands holds for a command. An unknown command gets an error response.
     *
     *  @param command   Name of the command.
     *  @param document  Request document.
     */
    void onCommand (const jam::Identifier& command, const jam::JsonDocument& document);

    /** Handles the client reply to the runInTerminal request.
     *
     *  A reply with success set to false logs the failure in debug builds and sends a failed launch response.
     *  A successful reply does nothing.
     *
     *  @param document  Reply document from the client.
     */
    void onRunInTerminal (const jam::JsonDocument& document);

    /** Routes one DAP request.
     *
     *  On Windows, a request whose command is in deferrals does not run while the target runs or launches.
     *  When the target runs and no break-in is pending, the call sets the break-in flag.
     *  It then interrupts the target.
     *  The caller, drainPendingRequests, leaves the frame of a deferred request in the input ring.
     *  Every other request runs at once through onCommand.
     *
     *  @param command  Name of the command.
     *  @param request  Request document.
     *  @return false when the request is deferred. The frame then stays in the input ring. true when it ran.
     */
    bool onRequest (const jam::Identifier& command, const jam::JsonDocument& request);

    /** Tells whether a request must wait.
     *
     *  @param command  Name of the command.
     *  @return true when the command is in deferrals and the execution state is running or launching.
     */
    bool isDeferred (const jam::Identifier& command) const;

    /** Applies the requests that wait in the input ring, in arrival order.
     *
     *  A deferred request makes the protocol callback return false. The frame of that request and the
     *  later frames stay in the input ring. A request with a deferred command stays deferred while the
     *  execution state is running or launching. process calls this on each pass. process also calls it
     *  when a stop reason is set. drainProcessExited calls it when the process exits. drainInputClosed
     *  calls it at the end of stdin.
     */
    void drainPendingRequests();

    /** Initializes the session with the sidecar directory of the request. A failure sets the exit code to 1 and clears isRunning. */
    void onPrepare (const jam::JsonDocument& document);

    /** Shuts the session down with the mode of getEndModeForExit, and sets the idle state. */
    void onReleaseResources (const jam::JsonDocument& document);

    /** Stores whether the client supports runInTerminal, then sends the capabilities and the initialized event. */
    void onInitialize (const jam::JsonDocument& document);

    /** Starts the target. The internalConsole setting selects launchInConsole. Any other value selects launchInTerminal. */
    void onLaunch (const jam::JsonDocument& document);

    /** Starts the target with Session::launch, for the internalConsole setting.
     *
     *  On success it adds the search paths, sets the launching state, and stores the program path in the
     *  model. It sends a successful launch response. On failure it sends a failed launch response.
     *
     *  @param sequenceNumber    Sequence number of the launch request.
     *  @param program           Program path from the launch arguments.
     *  @param workingDirectory  Working directory. Adds the search paths when not empty.
     */
    void launchInConsole (int sequenceNumber, const jam::String& program, const jam::String& workingDirectory);

    /** Starts the target in a terminal that the client opens, with a runInTerminal reverse request.
     *
     *  Stores the sequence number, so the launch response is sent after the Launcher attaches.
     *  When the client does not support runInTerminal, it sends a failed launch response.
     *
     *  @param sequenceNumber    Sequence number of the launch request.
     *  @param program           Program path from the launch arguments. An empty path gives a failed launch response.
     *  @param console           Console setting. externalTerminal selects an external terminal. Any other
     *                           value selects the integrated terminal.
     *  @param workingDirectory  Working directory. It goes to the client. Adds the search paths when not empty.
     */
    void launchInTerminal (int sequenceNumber, const jam::String& program, std::string_view console, const jam::String& workingDirectory);

    /** Attaches to the process ID of the request, then sends the response and the process event. */
    void onAttach (const jam::JsonDocument& document);

    /** Adds the working directory to the search paths of the session. An empty directory adds nothing.
     *
     *  @param workingDirectory  Working directory from the launch or attach arguments.
     */
    void addSearchPaths (const jam::String& workingDirectory);

    /** Stores that the client finished its configuration, which lets the initial break resume. */
    void onConfigurationDone (const jam::JsonDocument& document);

    /** Ends the debug session for the disconnect and terminate commands.
     *
     *  A live target that must end is terminated, and the terminate deadline starts. In every other
     *  case isRunning is cleared at once, and getEndModeForExit selects how the session ends.
     *  While a terminate deadline is pending, the call sends the response only.
     *
     *  @param document     Request document. Its terminateDebuggee argument can ask for the end of the target.
     *  @param isTerminate  true for the terminate command, which always ends the target.
     */
    void onDisconnect (const jam::JsonDocument& document, bool isTerminate);

    /** Replaces the breakpoints of one source file, then sends the breakpoint events that a reload gives. */
    void onSetBreakpoints (const jam::JsonDocument& document);

    /** Sends the threads of the target. */
    void onThreads (const jam::JsonDocument& document);

    /** Makes the thread of the request current, and sends its stack frames. */
    void onStackTrace (const jam::JsonDocument& document);

    /** Sends the Locals scope of the frame in the request. */
    void onScopes (const jam::JsonDocument& document);

    /** Sends the variables that the variables reference of the request names. */
    void onVariables (const jam::JsonDocument& document);

    /** Resumes a stopped target, and clears a pending step.
     *
     *  When the target is not stopped, it sends an error response.
     */
    void onContinue (const jam::JsonDocument& document);

    /** Runs one step of a stopped target, for the next, stepIn, and stepOut commands.
     *
     *  It makes the thread of the request current and resets the variable references first.
     *  When the target is not stopped, it sends an error response.
     *
     *  @param command   Name of the command. The response repeats it.
     *  @param document  Request document.
     *  @param step      Session member that starts the step.
     */
    void onStep (const jam::Identifier& command, const jam::JsonDocument& document, void (debug::Session::*step)() noexcept);

    /** Interrupts a running target. The stopped event follows when the engine reports the stop.
     *
     *  A stop that the adapter resumes by itself (initial break, break-in) counts as running. The pause then
     *  stays pending until the target stops. The response reports the result of Session::interrupt.
     *  A target that is stopped already, or a pause that is pending already, gets a successful response only.
     *  Any other state gets a failed response.
     */
    void onPause (const jam::JsonDocument& document);

    /** Evaluates an expression in the frame of the request. An empty result gives an error response. */
    void onEvaluate (const jam::JsonDocument& document);

    /** Sends the name and the description of the last exception that the model holds. */
    void onExceptionInfo (const jam::JsonDocument& document);

    /** Adds the handler of each DAP command to commands. The constructor calls it. */
    void registerCommands();

    /** Adds the handlers of the engine events: targetProcessId, exited, terminated, running, and breakpointLocationFound.
     *
     *  The running handler interrupts the target again while a pause is pending.
     */
    void registerEvents();

    /** Registers the handlers for the launch channel: runInTerminal, didAttach, and error.
     *
     *  runInTerminal triggers the engine context, which reads the channel when the engine does
     *  not poll. didAttach sets the attached state and sends the successful launch response.
     *  error sends a failed launch response that carries its text.
     */
    void registerLauncherEvents();

    /** Registers the handlers that send the console, standardOutput, and standardError events as DAP output events. */
    void registerOutputEvents();

    /** Emits the exited and terminated events once, when the execution state is exited.
     *
     *  It also clears isRunning and the terminate deadline. drainPendingRequests runs first,
     *  before the exit events are added. Nothing happens once isRunning is 0.
     */
    void drainProcessExited();

    /** Ends the run when the terminate deadline passes before the exit event. It clears the deadline and isRunning.
     *
     *  process calls it on each pass. onDisconnect sets the deadline when it terminates the debuggee.
     */
    void drainTerminateTimeout();

    /** Clears isRunning when stdin has closed, unless a terminate is pending, the target launches, or a break-in of a running target is pending.
     *
     *  process calls it on each pass. When isInputClosed is not 0, it applies the pending input first.
     *  The acquire load pairs with the release store in the stdin callback.
     *  Frames the readiness context wrote before the end of stdin are in the input ring when the pass applies them.
     *  A pending terminate keeps the passes running, so drainProcessExited or drainTerminateTimeout can run.
     *  The frames behind a deferred request stay in the input ring until the target stops.
     *  A launch or a pending break-in keeps the passes running, so a later pass applies them.
     *  It runs before the lifecycle request, so a releaseResources pass applies the pending input before session.shutdown.
     */
    void drainInputClosed();

    /** Writes one DAP message to the stdio output.
     *
     *  jam::StdioProtocol::writeMessage writes the Content-Length header and the body, then flushes the output.
     *
     *  @param json  One serialized DAP message.
     */
    void addMessage (std::string_view json);

    /** Adds a failed launch response that carries the sequence number stored by launchInTerminal.
     *
     *  @param text  Failure text for the message member.
     */
    void addLaunchErrorResponse (std::string_view text);

    /** Writes each message in order, through addMessage.
     *
     *  @param messages  Serialized DAP messages.
     */
    void addMessages (const jam::Strings& messages);

    /** Returns the end mode that the session shutdown uses.
     *
     *  It returns passive after the exit. It returns terminate when the client asked to terminate the debuggee.
     *  Otherwise it returns detach. onReleaseResources passes the result to Session::shutdown.
     *
     *  @return The end mode.
     */
    debug::EndMode getEndModeForExit() const noexcept;

    /** @brief Process-wide adapter state model tracking execution state, thread selection, and launch sequence numbers. */
    WHATDBGModel& model { *WHATDBGModel::getInstance() };

    /** @brief Platform debug engine (`dbgeng` on Windows, `liblldb` on macOS) owned exclusively by this serial context. */
    debug::Session session;

    /** @brief Source-line and pending-module breakpoint reconciler bound to `session`. */
    debug::BreakpointManager breakpointManager { session };

    /** @brief Per-stop stack-frame and variable-reference table bound to `session`. */
    debug::VariableManager variableManager { session };

    /** @brief Translates low-level engine stop, step, module-load, and exception notifications into DAP stop events. */
    debug::StopManager stopManager { session, breakpointManager, variableManager };

    /** Command names that onRequest defers while the target runs or launches. Windows adds
     *  setBreakpoints. macOS adds none.
     */
    jam::Array<jam::Identifier> deferrals;

    /** One slot for the prepare and releaseResources requests.
     *
     *  A write replaces an unread request, and the replaced request is deleted. process reads one request on each pass.
     *  The stdio requests do not use this slot.
     */
    std::atomic<jam::JsonDocument*> requests { nullptr };

    /** Byte capacity of each stdio ring, for input and for output. Its value is one mebibyte. */
    static constexpr int bufferSize { 1 << 20 };

    /** Maps each DAP command name to its handler. The handler receives the name and the request document.
     *
     *  registerCommands fills it. onCommand looks up each request here. An unknown command gets an error response.
     */
    jam::Function::Map<jam::Identifier, jam::Function::pointerCapacity, void (const jam::JsonDocument&)> commands;

    /** Time, in milliseconds, that the adapter waits for the target to exit after a terminate request.
     *
     *  onDisconnect sets the deadline from this value. drainTerminateTimeout ends the run at the deadline.
     */
    static constexpr std::uint32_t terminateTimeoutMs { 5000 };

    /** Timeout, in milliseconds, of each engine poll in process.
     *
     *  On Windows, the timeout applies only while a terminate deadline is pending.
     *  On macOS, the wait rounds the timeout up to a whole second.
     */
    static constexpr std::uint32_t pollTimeoutMs { 50 };

    /** Adapter channel: stdin for the input, stdout for the output.
     *
     *  prepare opens it, and releaseResources closes it. drainPendingRequests reads its input ring.
     *  addMessage writes its output. Its stdin callback triggers the engine context and wakes the session.
     *  The end of stdin ends the run through drainInputClosed, unless a terminate or a break-in is pending.
     *  It is the last member, so it is destroyed first.
     */
    jam::StdioServer stdio;

    JAM_DECLARE_NON_COPYABLE (Processor)
};
