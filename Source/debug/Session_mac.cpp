/** @file Session_mac.cpp
 *  @brief macOS debug session implementation using LLVM's liblldb SB API.
 *
 *  Platform counterpart to Session.cpp (Windows dbgeng). Implements the whole Session
 *  interface from Session.h using lldb::SBDebugger, SBTarget, SBProcess, SBThread,
 *  and SBFrame. The file holds the lifecycle, the event dispatch that pollEvents runs
 *  for process, stop, exit, and breakpoint events, the stop-reason and process-state
 *  handlers that fire events on Session::events, breakpoint creation and location
 *  lookup, thread and frame queries, variable inspection, expression evaluation, and
 *  getExceptionName.
 *
 *  Threading model: the engine context makes every SB API call, except wake. The stdin
 *  callback of Processor and the standard error stream call wake. pollEvents drives the
 *  event handlers, which fire events on Session::events.
 *
 *  Lifecycle: initialize → (launch | attach) → pollEvents loop → shutdown.
 */
#include "Session.h"
#include "PrettyPrint.h"
#include "../dap/Types.h"
#include "../WHATDBGModel.h"

#if JAM_MAC
#include <csignal>
#include <mach/exception_types.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace debug
{
/*____________________________________________________________________________*/

static void onBreakpointStop (const lldb::StopReason& /*stopReason*/, debug::Events& events, lldb::SBThread& thread) noexcept
{
    events.get (Id::breakpoint, static_cast<int> (thread.GetStopReasonDataAtIndex (0)));
}

static void onStepStop (const lldb::StopReason& /*stopReason*/, debug::Events& events, lldb::SBThread& thread) noexcept
{
    jam::ignoreUnused (thread);
    events.get (Id::step);
}

static void onInterruptStop (const lldb::StopReason& /*stopReason*/, debug::Events& events, lldb::SBThread& thread) noexcept
{
    jam::ignoreUnused (thread);
    events.get (Id::pause);
}

static void onSignalStop (const lldb::StopReason& /*stopReason*/, debug::Events& events, lldb::SBThread& thread) noexcept
{
    events.get (Id::exception,
                static_cast<int64_t> (static_cast<std::uint32_t> (thread.GetStopReasonDataAtIndex (0))),
                static_cast<int64_t> (thread.GetSelectedFrame().GetPC()),
                0);
}

static void onExceptionStop (const lldb::StopReason& /*stopReason*/, debug::Events& events, lldb::SBThread& thread) noexcept
{
    events.get (Id::exception,
                static_cast<int64_t> (static_cast<std::uint32_t> (thread.GetStopReasonDataAtIndex (0))),
                static_cast<int64_t> (thread.GetSelectedFrame().GetPC()),
                1);
}

static constexpr std::size_t stdioReadBufferSize { 1024 };
static constexpr std::uint32_t allEventsMask { ~0u };
static constexpr std::uint32_t wakeEventMask { 1u << 0 };
static constexpr int commFileBufferSize { 4096 };

static std::string_view getView (const char* text) noexcept
{
    return text != nullptr ? std::string_view { text } : std::string_view {};
}

static void onStopReason (WHATDBGModel& model, debug::Events& events, lldb::SBThread& thread, lldb::StopReason lldbStopReason) noexcept
{
    static const auto stopReasons ([]
    {
        jam::Function::Map<lldb::StopReason, jam::Function::pointerCapacity, void (debug::Events&, lldb::SBThread&)> stopReasons;

        stopReasons.add (lldb::eStopReasonBreakpoint,   onBreakpointStop);
        stopReasons.add (lldb::eStopReasonTrace,        onStepStop);
        stopReasons.add (lldb::eStopReasonPlanComplete, onStepStop);
        stopReasons.add (lldb::eStopReasonInterrupt,    onInterruptStop);
        stopReasons.add (lldb::eStopReasonSignal,       onSignalStop);
        stopReasons.add (lldb::eStopReasonException,    onExceptionStop);
        return stopReasons;
    }());

    if (model.getParameters().load<int> (model.sessionTag, Id::isPausePending) != 0)
    {
        onInterruptStop (lldbStopReason, events, thread);
    }
    else
    {
        const auto stopReasonEntry { stopReasons.find (lldbStopReason) };

        if (stopReasonEntry != stopReasons.end())
        {
            const auto& [stopReasonCode, stopReasonCallback] { *stopReasonEntry };
            stopReasonCallback (stopReasonCode, events, thread);
        }
    }
}

static void onProcessStateStopped (const lldb::StateType& /*stateType*/,
                                   WHATDBGModel& model,
                                   debug::Events& events,
                                   lldb::SBProcess& process,
                                   lldb::SBEvent& event) noexcept
{
    if (not lldb::SBProcess::GetRestartedFromEvent (event))
    {
        auto thread { process.GetSelectedThread() };

        if (static_cast<debug::ExecutionState> (model.getParameters().load<int> (model.sessionTag, Id::executionState)) == debug::ExecutionState::launching)
        {
            events.get (Id::initialBreak);
        }
        else
        {
            onStopReason (model, events, thread, thread.GetStopReason());
        }
    }
}

static void onProcessStateExited (const lldb::StateType& /*stateType*/,
                                  WHATDBGModel& model,
                                  debug::Events& events,
                                  lldb::SBProcess& process,
                                  lldb::SBEvent& event) noexcept
{
    jam::ignoreUnused (model, event);
    events.get (Id::exited, static_cast<int> (process.GetExitStatus()));
}

static void onProcessStateRunning (const lldb::StateType& /*stateType*/,
                                   WHATDBGModel& model,
                                   debug::Events& events,
                                   lldb::SBProcess& process,
                                   lldb::SBEvent& event) noexcept
{
    jam::ignoreUnused (model, process, event);
    events.get (Id::running);
}

static void onProcessEvent (WHATDBGModel& model,
                            debug::Events& events,
                            lldb::SBProcess& process,
                            lldb::SBEvent& event) noexcept
{
    static const auto processStates ([]
    {
        jam::Function::Map<lldb::StateType, jam::Function::pointerCapacity, void (WHATDBGModel&, debug::Events&, lldb::SBProcess&, lldb::SBEvent&)> processStates;

        processStates.add (lldb::eStateStopped,   onProcessStateStopped);
        processStates.add (lldb::eStateCrashed,   onProcessStateStopped);
        processStates.add (lldb::eStateSuspended, onProcessStateStopped);
        processStates.add (lldb::eStateExited,    onProcessStateExited);
        processStates.add (lldb::eStateRunning,   onProcessStateRunning);
        processStates.add (lldb::eStateStepping,  onProcessStateRunning);
        return processStates;
    }());

    const auto processState { lldb::SBProcess::GetStateFromEvent (event) };
    const auto processStateEntry { processStates.find (processState) };

    if (processStateEntry != processStates.end())
    {
        const auto& [stateCode, stateCallback] { *processStateEntry };
        stateCallback (stateCode, model, events, process, event);
    }
}

static void onBreakpointEvent (debug::Events& events, lldb::SBEvent& event) noexcept
{
    const auto eventType { lldb::SBBreakpoint::GetBreakpointEventTypeFromEvent (event) };

    const bool isResolved { (eventType == lldb::eBreakpointEventTypeLocationsResolved)
                         or (eventType == lldb::eBreakpointEventTypeLocationsAdded) };

    if (isResolved)
    {
        auto breakpoint { lldb::SBBreakpoint::GetBreakpointFromEvent (event) };

        if (breakpoint.IsValid() and breakpoint.GetNumLocations() > 0)
        {
            auto location { breakpoint.GetLocationAtIndex (0) };
            auto lineEntry { location.GetAddress().GetLineEntry() };

            events.get (Id::breakpointLocationFound,
                        static_cast<int> (breakpoint.GetID()),
                        static_cast<int> (lineEntry.IsValid() ? lineEntry.GetLine() : 0u));
        }
    }
}

Session::Session()
{
    launcherBytes.prepare (commFileBufferSize);
    standardErrorBytes.prepare (static_cast<int> (stdioReadBufferSize));
    standardOutputBytes.prepare (static_cast<int> (stdioReadBufferSize));
}

Session::~Session()
{
    shutdown (EndMode::passive);
}

bool Session::initialize (const jam::File& sidecarDir) noexcept
{
    jam::ignoreUnused (sidecarDir);

    lldb::SBDebugger::Initialize();
    broadcaster = lldb::SBBroadcaster { Id::whatdbg.toString().c_str() };
    debugger = lldb::SBDebugger::Create (false);
    debugger.SetAsync (true);

    const lldb::SBError stopOnExecResult { lldb::SBDebugger::SetInternalVariable (text::Tokens::stopOnExecVariable.data(), Id::tokenFalse.toString().c_str(), debugger.GetInstanceName()) };
    EXPECT (stopOnExecResult.Success());
    jam::ignoreUnused (stopOnExecResult);

    // Redirect the debugger's own input to /dev/null. jam::StdioServer reads the DAP
    // frames from stdin, so liblldb must not read stdin.
    FILE* nullInput { std::fopen (files::nullDevice.toString().c_str(), text::Tokens::readMode.data()) };
    EXPECT (nullInput != nullptr);
    debugger.SetInputFile (lldb::SBFile (nullInput, true));

    listener = debugger.GetListener();
    broadcaster.AddListener (listener, wakeEventMask);

    return debugger.IsValid();
}

bool Session::launch (const jam::String& program) noexcept
{
    bool isLaunched { false };
    target = debugger.CreateTarget (program.c_str());

    if (target.IsValid())
    {
        listener.StartListeningForEvents (target.GetBroadcaster(), allEventsMask);

        lldb::SBEnvironment environment { target.GetEnvironment() };
        environment.Unset (Id::reexecMarker.toString().c_str());
        environment.Unset (Id::dyldLibraryPath.toString().c_str());

        lldb::SBLaunchInfo launchInfo { nullptr };
        launchInfo.SetLaunchFlags (lldb::eLaunchFlagDebug
                                 | lldb::eLaunchFlagInheritTCCFromParent
                                 | lldb::eLaunchFlagStopAtEntry);
        launchInfo.SetEnvironment (environment, false);

        standardErrorFile = jam::File::getTempDirectory().getNonexistentChildFile (files::standardErrorPrefix, {});

        const jam::String standardErrorPath { standardErrorFile.getFullPathName() };
        const bool isCreated { mkfifo (standardErrorPath.c_str(), S_IRUSR | S_IWUSR) == 0 };
        EXPECT (isCreated);
        jam::ignoreUnused (isCreated);

        standardError.onBytesReady = [this] (int) { wake(); };

        standardErrorHandle.emplace (::open (standardErrorPath.c_str(), O_RDWR | O_NONBLOCK));

        const bool isOpen { standardError.open (*standardErrorHandle, nullptr, static_cast<int> (stdioReadBufferSize), maximumPeriodMilliseconds) };
        EXPECT (isOpen);
        jam::ignoreUnused (isOpen);

        const bool isRedirected { launchInfo.AddOpenFileAction (STDERR_FILENO, standardErrorPath.c_str(), false, true) };
        jam::ignoreUnused (isRedirected);

        lldb::SBError error;
        process = target.Launch (launchInfo, error);
        isLaunched = error.Success() and process.IsValid();

        if (isLaunched)
            events.get (Id::targetProcessId, static_cast<int64_t> (process.GetProcessID()));
        else
            closeOutput();
    }

    return isLaunched;
}

static jam::File getDidAttachFile (const jam::File& commFile) noexcept
{
    return commFile.withFileExtension (Id::didAttach);
}

jam::String Session::createCommFile() noexcept
{
    closeCommFile();

    commFile = jam::File::getTempDirectory().getNonexistentChildFile (files::commFilePrefix, {});

    const jam::String path { commFile.getFullPathName() };
    const bool isCreated { mkfifo (path.c_str(), S_IRUSR | S_IWUSR) == 0
                           and mkfifo (getDidAttachFile (commFile).getFullPathName().c_str(), S_IRUSR | S_IWUSR) == 0 };
    EXPECT (isCreated);
    jam::ignoreUnused (isCreated);

    launcherOutput.onBytesReady = [this] (int) { events.get (Id::runInTerminal); };

    launcherHandle.emplace (::open (path.c_str(), O_RDWR | O_NONBLOCK));
    didAttachHandle.emplace (::open (getDidAttachFile (commFile).getFullPathName().c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC));

    const bool isOpen { launcherOutput.open (*launcherHandle, nullptr, commFileBufferSize, maximumPeriodMilliseconds) };
    EXPECT (isOpen);
    jam::ignoreUnused (isOpen);

    return path;
}

void Session::closeCommFile() noexcept
{
    if (launcherHandle.has_value())
    {
        launcherOutput.close();
        ::close (*launcherHandle);
        launcherHandle.reset();
        ::close (*didAttachHandle);
        didAttachHandle.reset();

        for (const auto& file : { commFile, getDidAttachFile (commFile) })
            file.deleteFile();
    }
}

void Session::closeOutput() noexcept
{
    if (standardErrorHandle.has_value())
    {
        standardError.close();
        ::close (*standardErrorHandle);
        standardErrorHandle.reset();
        standardErrorFile.deleteFile();
    }
}

void Session::sendDidAttach() noexcept
{
    jam::String line;

    jam::JsonWriter::appendObject (line, [] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::type);
        jam::JsonWriter::appendString (members, Id::didAttach);
    });
    line.pushBack (static_cast<char> (Chars::newline));

    const auto bytesWritten { ::write (*didAttachHandle, line.data(), line.size()) };
    EXPECT (bytesWritten == static_cast<decltype (bytesWritten)> (line.size()));
    jam::ignoreUnused (bytesWritten);
}

void Session::attachLaunchTarget (std::uint32_t processId) noexcept
{
    debugger.SetAsync (false);

    if (attach (processId))
    {
        sendDidAttach();
        events.get (Id::didAttach, static_cast<int64_t> (processId));
    }
    else
    {
        events.get (Id::error, jam::String { text::Diagnostics::failAttachTarget });
    }

    debugger.SetAsync (true);
}

void Session::drainLauncherOutput() noexcept
{
    if (launcherHandle.has_value())
    {
        launcherBytes.writeFromHandle (*launcherHandle);

        launcherBytes.applyPendingData ([this] (const char* data, int size)
        {
            const std::string_view view { data, static_cast<size_t> (size) };

            const auto lineSize { view.find (static_cast<char> (Chars::newline)) };

            if (lineSize == std::string_view::npos) return 0;

            const auto document { jam::JsonDocument::read (view.substr (0, lineSize)) };
            EXPECT (document != nullptr);

            const auto& message { *document->getRoot()->firstChild };
            const jam::Identifier type { document->getString (document->get (message, Id::type)) };

            if (type == Id::pid)
            {
                attachLaunchTarget (jam::String::getNumber<std::uint32_t> (document->getView (document->get (message, Id::pid))));
            }
            else if (type == Id::error)
            {
                events.get (Id::error, jam::String { document->getString (document->get (message, Id::error)) });
            }

            closeCommFile();

            return size;
        });
    }
}

bool Session::attach (std::uint32_t processId) noexcept
{
    target = debugger.CreateTarget (jam::String {}.c_str());

    if (target.IsValid())
    {
        listener.StartListeningForEvents (target.GetBroadcaster(), allEventsMask);

        lldb::SBError error;
        process = target.AttachToProcessWithID (listener,
                                                static_cast<lldb::pid_t> (processId),
                                                error);
    }

    return target.IsValid() and process.IsValid();
}

void Session::resume() noexcept
{
    process.Continue();
}

void Session::pollEvents (std::uint32_t timeoutMs) noexcept
{
    // SBListener::WaitForEvent only accepts whole-second timeouts. Round the
    // caller's millisecond timeout up so the wait actually blocks instead of
    // busy-spinning at timeoutSeconds == 0.
    static constexpr std::uint32_t millisecondsPerSecond { 1000 };
    const std::uint32_t timeoutSeconds {
        (timeoutMs + millisecondsPerSecond - 1) / millisecondsPerSecond };

    lldb::SBEvent event;
    const bool hasEvent { listener.WaitForEvent (timeoutSeconds, event) };

    if (hasEvent)
    {
        auto& model { *WHATDBGModel::getInstance() };

        if (lldb::SBProcess::EventIsProcessEvent (event))
        {
            onProcessEvent (model, events, process, event);
        }
        else if (lldb::SBBreakpoint::EventIsBreakpointEvent (event))
        {
            onBreakpointEvent (events, event);
        }
    }
}

void Session::wake() noexcept
{
    broadcaster.BroadcastEventByType (wakeEventMask, true);
}

bool Session::sendOutput() noexcept
{
    const int numOutput { standardOutputBytes.writeFromDevice ([this] (char* data, int maxBytes) { return static_cast<int> (process.GetSTDOUT (data, static_cast<size_t> (maxBytes))); }) };
    const int numError { standardErrorHandle.has_value() ? standardErrorBytes.writeFromHandle (*standardErrorHandle) : 0 };

    standardOutputBytes.applyPendingText ([this] (std::string_view text) { events.get (Id::standardOutput, text); });
    standardErrorBytes.applyPendingText ([this] (std::string_view text) { events.get (Id::standardError, text); });

    return numOutput > 0 or numError > 0;
}

void Session::terminateDebuggee() noexcept
{
    const lldb::SBError error { process.Signal (SIGKILL) };

    if (error.Fail())
    {
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::failTerminateDebuggee, getView (error.GetCString()));
#endif
        jam::ignoreUnused (process.Kill());
    }
    else
    {
        resume();
    }
}

void Session::shutdown (EndMode mode) noexcept
{
    closeCommFile();
    closeOutput();

    if (debugger.IsValid())
    {
        switch (mode)
        {
            case EndMode::detach:
                process.Detach();
                break;
            case EndMode::terminate:
                jam::ignoreUnused (process.Signal (SIGKILL));
                resume();
                break;
            case EndMode::passive:
                break;
        }

        resetSymbolGroupCache();
        process.Clear();
        target = lldb::SBTarget {};
        broadcaster.Clear();
        listener.Clear();
        lldb::SBDebugger::Destroy (debugger);
        lldb::SBDebugger::Terminate();
        debugger = lldb::SBDebugger {};
    }
}

void Session::stepOver() noexcept
{
    process.GetSelectedThread().StepOver (lldb::eOnlyDuringStepping);
}

void Session::stepInto() noexcept
{
    process.GetSelectedThread().StepInto();
}

void Session::stepOut() noexcept
{
    auto thread { process.GetSelectedThread() };
    auto frame  { thread.GetSelectedFrame() };
    thread.StepOutOfFrame (frame);
}

bool Session::interrupt (std::uint32_t processId) noexcept
{
    jam::ignoreUnused (processId);
    process.SendAsyncInterrupt();
    return process.IsValid();
}

std::optional<std::int32_t> Session::addBreakpoint (std::uint64_t offset) noexcept
{
    auto breakpoint { target.BreakpointCreateByAddress (static_cast<lldb::addr_t> (offset)) };
    std::optional<std::int32_t> engineId;

    if (breakpoint.IsValid())
        engineId = breakpoint.GetID();

    return engineId;
}

std::optional<BreakpointLocation> Session::addBreakpointByLocation (const jam::String& filePath, int line) noexcept
{
    auto breakpoint { target.BreakpointCreateByLocation (filePath.c_str(), static_cast<std::uint32_t> (line)) };
    std::optional<BreakpointLocation> location;

    if (breakpoint.IsValid())
    {
        const std::int32_t  engineId     { breakpoint.GetID() };
        const std::uint32_t numLocations { static_cast<std::uint32_t> (breakpoint.GetNumLocations()) };
        std::int32_t        resolvedLine { 0 };

        if (numLocations > 0)
        {
            auto breakpointLocation { breakpoint.GetLocationAtIndex (0) };
            auto lineEntry { breakpointLocation.GetAddress().GetLineEntry() };

            resolvedLine = lineEntry.IsValid() ? static_cast<std::int32_t> (lineEntry.GetLine()) : line;
        }

        location = BreakpointLocation::pack (engineId, resolvedLine);
    }

    return location;
}

void Session::removeBreakpoint (std::int32_t engineId) noexcept
{
    const bool isRemoved { target.BreakpointDelete (engineId) };
    EXPECT (isRemoved);
    jam::ignoreUnused (isRemoved);
}

void Session::loadModuleSymbols (const jam::String& imageName) noexcept
{
    jam::ignoreUnused (imageName);
}

void Session::forceReloadAllSymbols() noexcept
{
}

void Session::appendSymbolPath (const jam::String& path) noexcept
{
    jam::String command { text::Tokens::symbolFilePathsCommand };
    command.append (path.quoted());
    debugger.HandleCommand (command.c_str());
}

void Session::appendSourcePath (const jam::String& path) noexcept
{
    jam::String command { text::Tokens::sourceMapCommand };
    command.append (path.quoted());
    debugger.HandleCommand (command.c_str());
}

void Session::appendThreads (jam::String& json) noexcept
{
    const std::uint32_t numThreads { process.GetNumThreads() };

    for (std::uint32_t i { 0 }; i < numThreads; ++i)
    {
        auto thread { process.GetThreadAtIndex (i) };
        const char* rawName { thread.GetName() };
        const lldb::tid_t tid { thread.GetThreadID() };
        EXPECT (tid <= std::numeric_limits<std::uint32_t>::max());

        jam::JsonWriter::appendSeparator (json);
        jam::JsonWriter::appendObject (json, [tid, rawName] (jam::String& threadEntry)
        {
            jam::JsonWriter::appendKey (threadEntry, Id::id);
            jam::String::appendDecimal (threadEntry, static_cast<int64_t> (tid));
            jam::JsonWriter::appendKey (threadEntry, Id::name);
            jam::JsonWriter::appendString (threadEntry, getView (rawName));
        });
    }
}

std::uint32_t Session::getEventThreadSystemId() noexcept
{
    const lldb::tid_t tid { process.GetSelectedThread().GetThreadID() };
    EXPECT (tid <= std::numeric_limits<std::uint32_t>::max());
    return static_cast<std::uint32_t> (tid);
}

void Session::setCurrentThreadBySystemId (std::uint32_t systemId) noexcept
{
    process.SetSelectedThreadByID (static_cast<lldb::tid_t> (systemId));
}

void Session::resetSymbolGroupCache() noexcept
{
    variables.Clear();
}

jam::String getExceptionName (std::uint32_t code, bool isMachException) noexcept
{
    static const jam::HashMap<std::uint32_t, jam::Identifier> machExceptionNames
    {
        { EXC_BAD_ACCESS,      Id::machBadAccess      },
        { EXC_BAD_INSTRUCTION, Id::machBadInstruction },
        { EXC_ARITHMETIC,      Id::machArithmetic     },
        { EXC_EMULATION,       Id::machEmulation      },
        { EXC_SOFTWARE,        Id::machSoftware       },
        { EXC_BREAKPOINT,      Id::machBreakpoint     },
        { EXC_SYSCALL,         Id::machSyscall        },
        { EXC_MACH_SYSCALL,    Id::machKernelSyscall  },
        { EXC_RPC_ALERT,       Id::machRpcAlert       },
        { EXC_CRASH,           Id::machCrash          }
    };

    static const jam::HashMap<std::uint32_t, jam::Identifier> signalNames
    {
        { SIGHUP,  Id::signalHangup                              },
        { SIGINT,  Id::signalInterrupt                           },
        { SIGQUIT, Id::signalQuit                                },
        { SIGILL,  machExceptionNames.at (EXC_BAD_INSTRUCTION)   },
        { SIGTRAP, machExceptionNames.at (EXC_BREAKPOINT)        },
        { SIGABRT, Id::signalAbort                               },
        { SIGFPE,  machExceptionNames.at (EXC_ARITHMETIC)        },
        { SIGKILL, Id::signalKill                                },
        { SIGBUS,  machExceptionNames.at (EXC_BAD_ACCESS)        },
        { SIGSEGV, machExceptionNames.at (EXC_BAD_ACCESS)        },
        { SIGPIPE, Id::signalPipe                                },
        { SIGALRM, Id::signalAlarm                               },
        { SIGTERM, Id::signalTerminate                           }
    };

    const auto& table { isMachException
        ? machExceptionNames
        : signalNames };

    const auto entry { table.find (code) };

    jam::String result;

    if (entry != table.end())
    {
        const auto& [exceptionCode, exceptionName] { *entry };
        result = exceptionName.toString();
    }
    else
    {
        result = jam::Codec::Hex::getPrefixed (static_cast<std::uint64_t> (code));
    }

    return result;
}

static jam::String getDisplayValue (lldb::SBValue& value, const jam::String& typeName) noexcept
{
    const jam::String prettyValue { prettyPrint (value, typeName) };

    if (prettyValue.isNotEmpty())
        return prettyValue;

    if (const char* rawValue { value.GetValue() }; rawValue != nullptr)
        return jam::String { rawValue };

    if (const char* rawSummary { value.GetSummary() }; rawSummary != nullptr)
        return jam::String { rawSummary };

    return jam::String {};
}

template <typename Function>
static void applyToVariable (lldb::SBValueList& variables, lldb::SBValue value, const Function& function) noexcept
{
    if (value.IsValid())
    {
        const char* rawName { value.GetName() };
        const jam::String name { getView (rawName) };

        if (not shouldSkipSymbol (name))
        {
            const char* rawType { value.GetTypeName() };
            const jam::String typeName { getView (rawType) };
            const bool isUnavailable { value.GetError().Fail() };
            const jam::String displayValue { isUnavailable ? jam::String {} : getDisplayValue (value, typeName) };
            const bool hasChildren { not isUnavailable and value.MightHaveChildren() };
            int symbolIndex { 0 };

            if (hasChildren)
            {
                symbolIndex = static_cast<int> (variables.GetSize());
                variables.Append (value);
            }

            function (name, isUnavailable ? text::Tokens::unavailableValue : std::string_view { displayValue }, typeName, hasChildren, symbolIndex);
        }
    }
}

void Session::appendStackFrame (jam::String& json, lldb::SBFrame frame, int frameId) noexcept
{
    static constexpr int firstColumn { 1 };
    const char* rawName { frame.GetFunctionName() };
    auto lineEntry { frame.GetLineEntry() };

    jam::JsonWriter::appendSeparator (json);
    jam::JsonWriter::appendObject (json, [rawName, frameId, &lineEntry] (jam::String& frameEntry)
    {
        jam::JsonWriter::appendKey (frameEntry, Id::id);
        jam::String::appendDecimal (frameEntry, frameId);
        jam::JsonWriter::appendKey (frameEntry, Id::name);
        jam::JsonWriter::appendString (frameEntry, rawName != nullptr ? std::string_view { rawName } : text::Tokens::defaultFrameName);

        if (lineEntry.IsValid())
        {
            const char* rawFileName { lineEntry.GetFileSpec().GetFilename() };
            const char* rawFilePath { lineEntry.GetFileSpec().GetDirectory() };
            const jam::String fileName { getView (rawFileName) };
            jam::String filePath { getView (rawFilePath) };

            if (filePath.isNotEmpty())
                filePath.pushBack (static_cast<char> (Chars::slash));

            filePath.append (fileName);

            jam::JsonWriter::appendKey (frameEntry, Id::source);
            dap::appendSource (frameEntry, fileName, filePath);
            jam::JsonWriter::appendKey (frameEntry, Id::line);
            jam::String::appendDecimal (frameEntry, static_cast<int> (lineEntry.GetLine()));
            jam::JsonWriter::appendKey (frameEntry, Id::column);
            jam::String::appendDecimal (frameEntry, firstColumn);
        }
    });
}

int Session::appendStackFrames (jam::String& json, int maxFrames, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, int (int frameIndex)>& addFrame) noexcept
{
    EXPECT (maxFrames > 0);

    auto thread { process.GetSelectedThread() };
    const int numFrames { static_cast<int> (thread.GetNumFrames()) };
    const int clampedMax { std::min (maxFrames, numFrames) };

    for (int i { 0 }; i < clampedMax; ++i)
        appendStackFrame (json, thread.GetFrameAtIndex (static_cast<std::uint32_t> (i)), addFrame (i));

    return clampedMax;
}

void Session::applyToLocals (int frameIndex, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex)>& function) noexcept
{
    auto frame { process.GetSelectedThread().GetFrameAtIndex (static_cast<std::uint32_t> (frameIndex)) };
    auto locals { frame.GetVariables (true, true, false, true) };

    for (std::uint32_t i { 0 }; i < locals.GetSize(); ++i)
        applyToVariable (variables, locals.GetValueAtIndex (i), function);
}

void Session::applyToVariableChildren (int frameIndex, int symbolIndex, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex)>& function) noexcept
{
    jam::ignoreUnused (frameIndex);

    static constexpr std::uint32_t maxVariableChildren { 1024 };
    auto parent { variables.GetValueAtIndex (static_cast<std::uint32_t> (symbolIndex)) };
    const std::uint32_t numChildren { std::min (parent.GetNumChildren (maxVariableChildren), maxVariableChildren) };

    for (std::uint32_t i { 0 }; i < numChildren; ++i)
        applyToVariable (variables, parent.GetChildAtIndex (i), function);
}

jam::String Session::evaluateExpression (const jam::String& expression, int frameIndex, bool isHover) noexcept
{
    jam::String result;
    auto thread { process.GetSelectedThread() };
    auto frame { thread.GetFrameAtIndex (static_cast<std::uint32_t> (frameIndex)) };
    auto value { frame.GetValueForVariablePath (expression.c_str(), lldb::eDynamicDontRunTarget) };

    if (value.GetError().Fail() and not isHover)
        value = frame.EvaluateExpression (expression.c_str());

    if (value.IsValid() and value.GetError().Success())
    {
        const char* rawType { value.GetTypeName() };
        const jam::String typeName { getView (rawType) };
        result = getDisplayValue (value, typeName);
    }

    return result;
}

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug

#endif
