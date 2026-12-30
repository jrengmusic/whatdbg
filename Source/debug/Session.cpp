/** @file Session.cpp
 *  @brief Windows debug session implementation using Microsoft's dbgeng COM API.
 *
 *  Platform counterpart to Session_mac.cpp (macOS liblldb). Implements the whole
 *  Session interface from Session.h using IDebugClient5, IDebugControl4,
 *  IDebugSymbols3, IDebugDataSpaces4, and IDebugSystemObjects. The file holds the
 *  lifecycle (initialize, launch, attach, shutdown), event polling, stepping and
 *  interrupt, breakpoint resolution, thread queries, stack trace, locals, child
 *  variables, and expression evaluation, with file-local helpers for symbol formatting.
 *
 *  Threading model: the engine context runs every call except wake. The stdin callback of
 *  Processor and the output streams call wake. dbgeng
 *  invokes the callbacks in Callbacks.cpp during WaitForEvent, on the engine context.
 *  The callbacks fire events on Session::events.
 *
 *  Lifecycle: initialize (COM → Loader → interfaces) → (launch | attach) → pollEvents loop → shutdown.
 */

#include "Session.h"
#include "PrettyPrint.h"
#include "../dap/Types.h"
#include "../WHATDBGModel.h"

#if JAM_WINDOWS
#include <dbghelp.h>
#include <tlhelp32.h>

namespace debug
{
/*____________________________________________________________________________*/

static constexpr int outputPipeSize { 4096 };

#if JAM_DEBUG
static jam::String getResultText (std::string_view prefix, HRESULT result) noexcept
{
    jam::String text { prefix };
    jam::Codec::Hex::appendEncoded (text, static_cast<std::uint64_t> (static_cast<unsigned long> (result)));
    return text;
}
#endif

Session::Session()
{
    launcherBytes.prepare (outputPipeSize);
    standardOutputBytes.prepare (outputPipeSize);
    standardErrorBytes.prepare (outputPipeSize);
}

Session::~Session()
{
    shutdown (EndMode::passive);
}

bool Session::createDebugInterfaces() noexcept
{
    return SUCCEEDED (client.As (&control))
           and SUCCEEDED (client.As (&symbols))
           and SUCCEEDED (client.As (&dataSpaces))
           and SUCCEEDED (client.As (&systemObjects));
}

bool Session::setDebugInterfaces() noexcept
{
    client->SetOutputMask (
        DEBUG_OUTPUT_NORMAL
        | DEBUG_OUTPUT_WARNING
        | DEBUG_OUTPUT_ERROR
        | DEBUG_OUTPUT_DEBUGGEE);

    symbols->AddSymbolOptions (SYMOPT_LOAD_LINES);
    control->SetCodeLevel (DEBUG_LEVEL_SOURCE);
    symbols->AppendSymbolPath (text::Tokens::symbolServerPath.data());
    control->AddEngineOptions (DEBUG_ENGOPT_INITIAL_BREAK);

    return SUCCEEDED (client->SetOutputCallbacks (static_cast<IDebugOutputCallbacks*> (&outputCallbacks)))
           and SUCCEEDED (client->SetEventCallbacks (&eventCallbacks));
}

static int sendPipeText (debug::Events& events, const jam::Identifier& id, jam::ByteFIFO& bytes, HANDLE pipe) noexcept
{
    const int numBytes { bytes.writeFromHandle (pipe) };

    bytes.applyPendingText ([&events, &id] (std::string_view text) { events.get (id, text); });

    return numBytes;
}

bool Session::sendOutput() noexcept
{
    const int numOutput { sendPipeText (events, Id::standardOutput, standardOutputBytes, standardOutputPipe.get()) };
    const int numError { sendPipeText (events, Id::standardError, standardErrorBytes, standardErrorPipe.get()) };

    return numOutput > 0 or numError > 0;
}

bool Session::initialize (const jam::File& sidecarDir) noexcept
{
    comInitialiser.emplace();

    if (loader.load (sidecarDir))
        client = loader.createDebugClient();

    const bool isInitialized { client != nullptr and createDebugInterfaces() and setDebugInterfaces() };

    if (not isInitialized)
    {
        shutdown (EndMode::passive);
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::failInitialize);
#endif
    }

    return isInitialized;
}

static jam::String getNativePath (std::string_view path) noexcept
{
    return jam::File::getCurrentWorkingDirectory().getChildFile (path).getFullPathName();
}

static std::optional<CONTEXT> getThreadContext (std::uint32_t systemId) noexcept
{
    const std::unique_ptr<void, decltype (&CloseHandle)> threadHandle {
        OpenThread (THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, static_cast<DWORD> (systemId)), &CloseHandle };
    CONTEXT threadContext {};
    threadContext.ContextFlags = CONTEXT_FULL;

    if (threadHandle != nullptr and GetThreadContext (threadHandle.get(), &threadContext))
        return threadContext;

    return std::nullopt;
}

jam::String getExceptionName (std::uint32_t code, bool isMachException) noexcept
{
    jam::ignoreUnused (isMachException);

    static constexpr DWORD msvcCppException { 0xe06d7363 };
    static const jam::HashMap<DWORD, jam::Identifier> exceptionNames
    {
        { EXCEPTION_ACCESS_VIOLATION,         Id::accessViolation         },
        { EXCEPTION_BREAKPOINT,               Id::breakpointException     },
        { EXCEPTION_ILLEGAL_INSTRUCTION,      Id::illegalInstruction      },
        { EXCEPTION_NONCONTINUABLE_EXCEPTION, Id::noncontinuableException },
        { EXCEPTION_INVALID_DISPOSITION,      Id::invalidDisposition      },
        { EXCEPTION_ARRAY_BOUNDS_EXCEEDED,    Id::arrayBoundsExceeded     },
        { EXCEPTION_FLT_DENORMAL_OPERAND,     Id::floatDenormalOperand    },
        { EXCEPTION_FLT_DIVIDE_BY_ZERO,       Id::floatDivideByZero       },
        { EXCEPTION_FLT_INEXACT_RESULT,       Id::floatInexactResult      },
        { EXCEPTION_FLT_INVALID_OPERATION,    Id::floatInvalidOperation   },
        { EXCEPTION_FLT_OVERFLOW,             Id::floatOverflow           },
        { EXCEPTION_FLT_STACK_CHECK,          Id::floatStackCheck         },
        { EXCEPTION_FLT_UNDERFLOW,            Id::floatUnderflow          },
        { EXCEPTION_INT_DIVIDE_BY_ZERO,       Id::integerDivideByZero     },
        { EXCEPTION_INT_OVERFLOW,             Id::integerOverflow         },
        { EXCEPTION_PRIV_INSTRUCTION,         Id::privilegedInstruction   },
        { EXCEPTION_STACK_OVERFLOW,           Id::stackOverflow           },
        { msvcCppException,                   Id::cppException            }
    };

    const auto exceptionEntry { exceptionNames.find (static_cast<DWORD> (code)) };

    if (exceptionEntry != exceptionNames.end())
    {
        const auto& [exceptionCode, exceptionName] { *exceptionEntry };
        return exceptionName.toString();
    }

    return jam::Codec::Hex::getPrefixed (static_cast<std::uint64_t> (code));
}

static std::pair<jam::Array<DEBUG_STACK_FRAME>, jam::Array<CONTEXT>> getContextStackTrace (IDebugControl4& control, std::uint32_t systemId, int frameCount) noexcept
{
    std::optional<CONTEXT> threadContext (getThreadContext (systemId));
    jam::Array<DEBUG_STACK_FRAME> stackFrames;
    jam::Array<CONTEXT> frameContexts;

    if (threadContext.has_value())
    {
        stackFrames.resize (frameCount);
        frameContexts.resize (frameCount);
        ULONG framesFilled { 0 };

        control.GetContextStackTrace (&*threadContext, sizeof (CONTEXT),
                                      stackFrames.data(),
                                      static_cast<ULONG> (frameCount),
                                      frameContexts.data(),
                                      static_cast<ULONG> (frameCount * sizeof (CONTEXT)),
                                      sizeof (CONTEXT),
                                      &framesFilled);
        stackFrames.resize (static_cast<int> (framesFilled));
        frameContexts.resize (static_cast<int> (framesFilled));
    }

    return { std::move (stackFrames), std::move (frameContexts) };
}

static jam::String getOutputPipeName (const jam::AsyncOutputStream& stream)
{
    jam::String pipeName { files::pipePrefix.toString() };
    jam::String::appendDecimal (pipeName, static_cast<int64_t> (GetCurrentProcessId()));
    pipeName.pushBack (static_cast<char> (Chars::dash));
    jam::Codec::Hex::appendEncoded (pipeName, static_cast<std::uint64_t> (reinterpret_cast<std::uintptr_t> (&stream)));
    return pipeName;
}

static std::unique_ptr<void, decltype (&CloseHandle)> createPipe (std::string_view name, DWORD openMode) noexcept
{
    static constexpr DWORD maxPipeInstances { 1 };
    static constexpr DWORD defaultPipeTimeoutMs { 0 };

    const HANDLE pipe { CreateNamedPipeW (jam::Codec::Utf16::toWideString (name).c_str(),
                                          openMode,
                                          PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                                          maxPipeInstances,
                                          static_cast<DWORD> (outputPipeSize),
                                          static_cast<DWORD> (outputPipeSize),
                                          defaultPipeTimeoutMs,
                                          nullptr) };

    return { pipe != INVALID_HANDLE_VALUE ? pipe : nullptr, &CloseHandle };
}

static jam::String getCommPipeName()
{
    jam::String pipeName { files::commPipePrefix.toString() };
    jam::String::appendDecimal (pipeName, static_cast<int64_t> (GetCurrentProcessId()));
    return pipeName;
}

static std::unique_ptr<void, decltype (&CloseHandle)> createPipeClient (std::string_view name) noexcept
{
    SECURITY_ATTRIBUTES inheritableSecurity { sizeof (SECURITY_ATTRIBUTES), nullptr, TRUE };
    const HANDLE client { CreateFileW (jam::Codec::Utf16::toWideString (name).c_str(), GENERIC_WRITE, 0, &inheritableSecurity, OPEN_EXISTING, 0, nullptr) };
    EXPECT (client != INVALID_HANDLE_VALUE);

    return { client != INVALID_HANDLE_VALUE ? client : nullptr, &CloseHandle };
}

static auto getHandleAttributeList (std::array<HANDLE, 2>& inheritedHandles) noexcept
{
    SIZE_T attributeListSize { 0 };
    InitializeProcThreadAttributeList (nullptr, 1, 0, &attributeListSize);
    jam::Array<char> attributeListBuffer;
    attributeListBuffer.resize (static_cast<int> (attributeListSize));
    auto* attributeList { reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST> (attributeListBuffer.data()) };

    const BOOL isListInitialised { InitializeProcThreadAttributeList (attributeList, 1, 0, &attributeListSize) };
    const BOOL isListUpdated { UpdateProcThreadAttribute (attributeList,
                                                          0,
                                                          PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                                          inheritedHandles.data(),
                                                          sizeof (inheritedHandles),
                                                          nullptr,
                                                          nullptr) };
    EXPECT (isListInitialised and isListUpdated);
    jam::ignoreUnused (isListInitialised, isListUpdated);

    auto deleteList { [ownedBuffer = std::move (attributeListBuffer)] (LPPROC_THREAD_ATTRIBUTE_LIST list) { DeleteProcThreadAttributeList (list); } };

    return std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, decltype (deleteList)> { attributeList, std::move (deleteList) };
}

static std::unique_ptr<void, decltype (&CloseHandle)> createSuspendedProcess (std::string_view commandLine, HANDLE outputClient, HANDLE errorClient) noexcept
{
    std::array<HANDLE, 2> inheritedHandles { outputClient, errorClient };
    std::wstring commandLineBuffer { jam::Codec::Utf16::toWideString (commandLine) };
    const auto attributeList { getHandleAttributeList (inheritedHandles) };

    STARTUPINFOEXW startupInfo {};
    startupInfo.StartupInfo.cb = sizeof (STARTUPINFOEXW);
    startupInfo.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startupInfo.StartupInfo.hStdOutput = inheritedHandles.at (0);
    startupInfo.StartupInfo.hStdError = inheritedHandles.at (1);
    startupInfo.lpAttributeList = attributeList.get();

    PROCESS_INFORMATION processInformation {};
    const BOOL isCreated { CreateProcessW (nullptr, commandLineBuffer.data(), nullptr, nullptr, TRUE,
                                           CREATE_SUSPENDED | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
                                           nullptr, nullptr, &startupInfo.StartupInfo, &processInformation) };

#if JAM_DEBUG
    if (isCreated)
        jam::Logger::write (text::Diagnostics::processStarted, static_cast<int64_t> (processInformation.dwProcessId));
    else
        jam::Logger::write (text::Diagnostics::failCreateProcess, static_cast<int64_t> (GetLastError()));
#endif

    const std::unique_ptr<void, decltype (&CloseHandle)> threadHandle { isCreated ? processInformation.hThread : nullptr, &CloseHandle };
    return std::unique_ptr<void, decltype (&CloseHandle)> { isCreated ? processInformation.hProcess : nullptr, &CloseHandle };
}

std::unique_ptr<void, decltype (&CloseHandle)> Session::openOutput (jam::AsyncOutputStream& stream, HANDLE pipe) noexcept
{
    EXPECT (pipe != nullptr);

    stream.onBytesReady = [this] (int) { wake(); };
    auto outputClient { createPipeClient (getOutputPipeName (stream)) };
    const bool isOpen { stream.open (pipe, nullptr, outputPipeSize, maximumPeriodMilliseconds) };
    EXPECT (isOpen);
    jam::ignoreUnused (isOpen);

    return outputClient;
}

static std::unique_ptr<void, decltype (&CloseHandle)> createTargetJob() noexcept
{
    std::unique_ptr<void, decltype (&CloseHandle)> job { CreateJobObjectW (nullptr, nullptr), &CloseHandle };

    if (job != nullptr)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits {};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

        if (SetInformationJobObject (job.get(), JobObjectExtendedLimitInformation, &limits, sizeof (limits)))
            return job;
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::failLaunchTarget, static_cast<int64_t> (GetLastError()));
#endif
    }
    else
    {
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::failLaunchTarget, static_cast<int64_t> (GetLastError()));
#endif
    }

    return { nullptr, &CloseHandle };
}

HRESULT Session::launchCaptured (std::string_view commandLine) noexcept
{
    static constexpr UINT failedAttachExitCode { 1 };
    static constexpr DWORD outputPipeMode { PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE };

    standardOutputPipe = createPipe (getOutputPipeName (standardOutput), outputPipeMode);
    standardErrorPipe = createPipe (getOutputPipeName (standardError), outputPipeMode);

    const auto outputClient { openOutput (standardOutput, standardOutputPipe.get()) };
    const auto errorClient { openOutput (standardError, standardErrorPipe.get()) };
    const auto process { createSuspendedProcess (commandLine, outputClient.get(), errorClient.get()) };
    HRESULT result { E_FAIL };

    if (process != nullptr)
    {
        auto job { createTargetJob() };

        if (job != nullptr and AssignProcessToJobObject (job.get(), process.get()))
        {
            targetJob = std::move (job);
            result = attachSuspended (GetProcessId (process.get()));

            if (FAILED (result))
            {
                targetJob.reset();
                TerminateProcess (process.get(), failedAttachExitCode);
#if JAM_DEBUG
                jam::Logger::write (getResultText (text::Diagnostics::failAttachProcess, result));
#endif
            }
        }
        else
        {
#if JAM_DEBUG
            if (job != nullptr)
                jam::Logger::write (text::Diagnostics::failLaunchTarget, static_cast<int64_t> (GetLastError()));
#endif
            TerminateProcess (process.get(), failedAttachExitCode);
        }
    }

    if (FAILED (result))
        closeOutput();

    return result;
}

HRESULT Session::attachSuspended (std::uint32_t processId) noexcept
{
    return client->AttachProcess (0, processId, DEBUG_ATTACH_INVASIVE_RESUME_PROCESS | DEBUG_ATTACH_INVASIVE_NO_INITIAL_BREAK);
}

bool Session::launch (const jam::String& program) noexcept
{
    EXPECT (client != nullptr);

    const HRESULT result { launchCaptured (jam::ChildProcess::getCommandLine (getNativePath (program), jam::Strings {})) };

#if JAM_DEBUG
    if (SUCCEEDED (result))
        jam::Logger::write (text::Diagnostics::processLaunched, program);
#endif

    return SUCCEEDED (result);
}

jam::String Session::createCommFile() noexcept
{
    closeCommFile();

    const jam::String name { getCommPipeName() };
    launcherPipe = createPipe (name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED);
    EXPECT (launcherPipe != nullptr);
    launcherOutput.onBytesReady = [this] (int) { events.get (Id::runInTerminal); };

    connectEvent.reset (CreateEventW (nullptr, TRUE, FALSE, nullptr));
    connectOverlapped = {};
    connectOverlapped.hEvent = connectEvent.get();

    connectSource.onReady = [this] (int)
    {
        const bool isOpen { launcherOutput.open (launcherPipe.get(), nullptr, outputPipeSize, maximumPeriodMilliseconds) };
        EXPECT (isOpen);
        jam::ignoreUnused (isOpen);
    };

    const bool isSourceOpen { connectEvent != nullptr and connectSource.open (nullptr, connectEvent.get()) };
    EXPECT (isSourceOpen);
    jam::ignoreUnused (isSourceOpen);

    const BOOL isConnected { ConnectNamedPipe (launcherPipe.get(), &connectOverlapped) };
    EXPECT (isConnected == FALSE and GetLastError() == ERROR_IO_PENDING);
    jam::ignoreUnused (isConnected);

    connectSource.arm();

    return name;
}

void Session::closeCommFile() noexcept
{
    connectSource.close();
    launcherOutput.close();

    if (launcherPipe != nullptr and not HasOverlappedIoCompleted (&connectOverlapped))
    {
        DWORD numBytes { 0 };
        CancelIoEx (launcherPipe.get(), &connectOverlapped);
        GetOverlappedResult (launcherPipe.get(), &connectOverlapped, &numBytes, TRUE);
    }

    launcherPipe.reset();
    connectEvent.reset();
}

void Session::closeOutput() noexcept
{
    standardOutput.close();
    standardError.close();
    standardOutputPipe.reset();
    standardErrorPipe.reset();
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

    const std::unique_ptr<void, decltype (&CloseHandle)> writeEvent { CreateEventW (nullptr, TRUE, FALSE, nullptr), &CloseHandle };
    OVERLAPPED overlapped {};
    overlapped.hEvent = writeEvent.get();
    DWORD numBytes { 0 };
    BOOL isWritten { WriteFile (launcherPipe.get(), line.data(), static_cast<DWORD> (line.size()), nullptr, &overlapped) };

    if (not isWritten and GetLastError() == ERROR_IO_PENDING)
        isWritten = GetOverlappedResult (launcherPipe.get(), &overlapped, &numBytes, TRUE);

    EXPECT (isWritten);
    jam::ignoreUnused (isWritten);
}

void Session::attachLaunchTarget (std::uint32_t processId) noexcept
{
    if (SUCCEEDED (attachSuspended (processId)))
    {
        sendDidAttach();
        events.get (Id::didAttach, static_cast<int64_t> (processId));
    }
    else
    {
        events.get (Id::error, jam::String { text::Diagnostics::failAttachTarget });
    }
}

void Session::drainLauncherOutput() noexcept
{
    if (launcherPipe != nullptr)
    {
        const int numBytes { launcherBytes.writeFromHandle (launcherPipe.get()) };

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

        if (numBytes < 0 and launcherPipe != nullptr and HasOverlappedIoCompleted (&connectOverlapped))
        {
            events.get (Id::error, jam::String { text::Diagnostics::failLaunchTarget });
            closeCommFile();
        }
    }
}

bool Session::attach (std::uint32_t processId) noexcept
{
    EXPECT (client != nullptr);

    const HRESULT attachResult { client->AttachProcess (0, static_cast<ULONG> (processId), DEBUG_ATTACH_DEFAULT) };
    const bool attached { SUCCEEDED (attachResult) };

    if (attached)
    {
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::processAttached, static_cast<int64_t> (processId));
#endif
    }
    else
    {
#if JAM_DEBUG
        jam::Logger::write (getResultText (text::Diagnostics::failAttachProcess, attachResult));
#endif
    }

    return attached;
}

std::optional<std::int32_t> Session::getBreakpointAtInstruction() noexcept
{
    DEBUG_STACK_FRAME frame {};
    ULONG framesFilled { 0 };
    ULONG breakpointCount { 0 };

    control->GetStackTrace (0, 0, 0, &frame, 1, &framesFilled);
    control->GetNumberBreakpoints (&breakpointCount);

    if (framesFilled == 1)
    {
        for (ULONG i { 0 }; i < breakpointCount; ++i)
        {
            IDebugBreakpoint2* breakpoint { nullptr };
            control->GetBreakpointByIndex2 (i, &breakpoint);

            EXPECT (breakpoint != nullptr);

            if (breakpoint != nullptr)
            {
                ULONG64 offset { 0 };
                ULONG flags { 0 };
                ULONG engineId { 0 };

                breakpoint->GetOffset (&offset);
                breakpoint->GetFlags (&flags);
                breakpoint->GetId (&engineId);

                if (offset == frame.InstructionOffset and (flags bitand DEBUG_BREAKPOINT_ENABLED) != 0)
                    return static_cast<std::int32_t> (engineId);
            }
        }
    }

    return std::nullopt;
}

bool Session::enableSteppedBreakpoint() noexcept
{
    IDebugBreakpoint2* breakpoint { nullptr };
    control->GetBreakpointById2 (static_cast<ULONG> (*steppedBreakpointEngineId), &breakpoint);

    EXPECT (breakpoint != nullptr);

    if (breakpoint != nullptr)
        breakpoint->AddFlags (DEBUG_BREAKPOINT_ENABLED);

    steppedBreakpointEngineId = std::nullopt;

    auto* model { WHATDBGModel::getInstance() };
    const bool shouldResume { model->getParameters().load<int> (model->sessionTag, Id::stopReason) == static_cast<int> (debug::StopReason::none)
                              and (model->getParameters().load<int> (model->sessionTag, Id::isStepPending) == 0
                                   or stepOutBreakpointEngineId.has_value()) };

    if (shouldResume)
        control->SetExecutionStatus (DEBUG_STATUS_GO);

    return shouldResume;
}

void Session::setEventThread() noexcept
{
    ULONG eventEngineId { 0 };
    systemObjects->GetEventThread (&eventEngineId);
    systemObjects->SetCurrentThreadId (eventEngineId);
    symbols->ResetScope();
}

void Session::disableBreakpointAtInstruction() noexcept
{
    ULONG currentEngineId { 0 };
    systemObjects->GetCurrentThreadId (&currentEngineId);
    const jam::ScopeGuard threadRestore { [this, currentEngineId] { systemObjects->SetCurrentThreadId (currentEngineId); } };

    setEventThread();

    const auto engineId { getBreakpointAtInstruction() };

    if (engineId.has_value())
    {
        IDebugBreakpoint2* breakpoint { nullptr };
        control->GetBreakpointById2 (static_cast<ULONG> (*engineId), &breakpoint);

        EXPECT (breakpoint != nullptr);

        if (breakpoint != nullptr)
        {
            breakpoint->RemoveFlags (DEBUG_BREAKPOINT_ENABLED);
            steppedBreakpointEngineId = engineId;
        }
    }
}

void Session::removeStepOutBreakpoint() noexcept
{
    if (stepOutBreakpointEngineId.has_value())
    {
        if (control != nullptr)
            removeBreakpoint (*stepOutBreakpointEngineId);

        stepOutBreakpointEngineId = std::nullopt;
    }
}

void Session::resume() noexcept
{
    removeStepOutBreakpoint();
    setEventThread();
    disableBreakpointAtInstruction();
    control->SetExecutionStatus (steppedBreakpointEngineId.has_value() ? DEBUG_STATUS_STEP_INTO : DEBUG_STATUS_GO);
}

void Session::pollEvents (std::uint32_t timeoutMs) noexcept
{
    auto* model { WHATDBGModel::getInstance() };
    const ULONG waitTimeoutMs { static_cast<ULONG> (timeoutMs) };

    isWaiting.store (true);

    // Continuous output wakes each poll. A poll with a wait of zero still receives the pending debug events.
    const HRESULT hr { control->WaitForEvent (0, isWakePending.exchange (false) ? 0 : waitTimeoutMs) };

    isWaiting.store (false);

    control->GetInterrupt();

    const bool isResumed { hr == S_OK and steppedBreakpointEngineId.has_value() and enableSteppedBreakpoint() };

    if (hr == S_OK and not isResumed and stepOutBreakpointEngineId.has_value())
    {
        const auto stopReason { model->getParameters().load<int> (model->sessionTag, Id::stopReason) };

        if (stopReason == static_cast<int> (debug::StopReason::none))
        {
            stepOutBreakpointEngineId = std::nullopt;
        }
        else
        {
            removeStepOutBreakpoint();
            model->storeValue (model->sessionTag, Id::isStepPending, 0);
        }
    }

    if (hr == E_UNEXPECTED)
    {
        events.get (Id::terminated);
    }
    else if (hr == S_OK and not isResumed and model->getParameters().load<int> (model->sessionTag, Id::isStepPending) != 0)
    {
        events.get (Id::step);

#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::engineStepCompleted);
#endif
    }
}

void Session::shutdown (EndMode mode) noexcept
{
    removeStepOutBreakpoint();
    closeCommFile();
    closeOutput();

    if (mode == EndMode::detach and targetJob != nullptr)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION clearLimits {};
        const BOOL isCleared { SetInformationJobObject (targetJob.get(), JobObjectExtendedLimitInformation, &clearLimits, sizeof (clearLimits)) };
        EXPECT (isCleared);
        jam::ignoreUnused (isCleared);
    }
    if (client != nullptr)
    {
        ULONG endFlag { DEBUG_END_PASSIVE };

        if (mode == EndMode::terminate)
            endFlag = DEBUG_END_ACTIVE_TERMINATE;
        else if (mode == EndMode::detach)
            endFlag = DEBUG_END_ACTIVE_DETACH;

        const HRESULT result { client->EndSession (endFlag) };
#if JAM_DEBUG
        if (FAILED (result))
            jam::Logger::write (getResultText (text::Diagnostics::failEndSession, result));
#endif
        jam::ignoreUnused (result);
        client->SetEventCallbacks (nullptr);
        client->SetOutputCallbacks (nullptr);
    }

    targetJob.reset();

    resetSymbolGroupCache();
    systemObjects = nullptr;
    dataSpaces = nullptr;
    symbols = nullptr;
    control = nullptr;
    client = nullptr;
    comInitialiser.reset();
}

void Session::wake() noexcept
{
    isWakePending.store (true);

    if (isWaiting.load())
        control->SetInterrupt (DEBUG_INTERRUPT_EXIT);
}

void Session::appendSymbolPath (const jam::String& path) noexcept
{
    const jam::String nativePath { getNativePath (path) };

    symbols->AppendSymbolPathWide (jam::Codec::Utf16::toWideString (nativePath).c_str());
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::symbolPathAppended, nativePath);
#endif
}

void Session::appendSourcePath (const jam::String& path) noexcept
{
    const jam::String nativePath { getNativePath (path) };

    symbols->AppendSourcePathWide (jam::Codec::Utf16::toWideString (nativePath).c_str());
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::sourcePathAppended, nativePath);
#endif
}

void Session::stepOver() noexcept
{
    removeStepOutBreakpoint();
    disableBreakpointAtInstruction();

    control->SetExecutionStatus (DEBUG_STATUS_STEP_OVER);
}

void Session::stepInto() noexcept
{
    removeStepOutBreakpoint();
    disableBreakpointAtInstruction();

    control->SetExecutionStatus (DEBUG_STATUS_STEP_INTO);
}

bool Session::queueStepOutBreakpoint() noexcept
{
    static constexpr ULONG singleFrame { 1 };
    DEBUG_STACK_FRAME frame {};
    ULONG framesFilled { 0 };
    ULONG currentEngineId { 0 };

    if (SUCCEEDED (control->GetStackTrace (0, 0, 0, &frame, singleFrame, &framesFilled))
        and framesFilled == singleFrame
        and frame.ReturnOffset != 0
        and SUCCEEDED (systemObjects->GetCurrentThreadId (&currentEngineId)))
    {
        IDebugBreakpoint2* breakpoint { nullptr };
        if (SUCCEEDED (control->AddBreakpoint2 (DEBUG_BREAKPOINT_CODE, DEBUG_ANY_ID, &breakpoint)) and breakpoint != nullptr)
        {
            ULONG engineId { 0 };
            if (SUCCEEDED (breakpoint->SetOffset (frame.ReturnOffset))
                and SUCCEEDED (breakpoint->SetMatchThreadId (currentEngineId))
                and SUCCEEDED (breakpoint->SetFlags (DEBUG_BREAKPOINT_ENABLED bitor DEBUG_BREAKPOINT_ONE_SHOT))
                and SUCCEEDED (breakpoint->GetId (&engineId)))
            {
                stepOutBreakpointEngineId = static_cast<std::int32_t> (engineId);
                return true;
            }
            control->RemoveBreakpoint2 (breakpoint);
        }
    }

    return false;
}

void Session::stepOut() noexcept
{
    removeStepOutBreakpoint();
    setEventThread();
    disableBreakpointAtInstruction();

    if (queueStepOutBreakpoint())
        control->SetExecutionStatus (steppedBreakpointEngineId.has_value() ? DEBUG_STATUS_STEP_INTO : DEBUG_STATUS_GO);
    else
        control->Execute (DEBUG_OUTCTL_IGNORE, text::Tokens::stepOutCommand.data(), DEBUG_EXECUTE_NOT_LOGGED);
}

bool Session::interrupt (std::uint32_t processId) noexcept
{
    const std::unique_ptr<void, decltype (&CloseHandle)> process { OpenProcess (PROCESS_VM_OPERATION bitor PROCESS_VM_WRITE bitor PROCESS_CREATE_THREAD,
                                                                                FALSE, static_cast<DWORD> (processId)), &CloseHandle };
    const bool isInterrupted { process != nullptr and DebugBreakProcess (process.get()) != FALSE };

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::processInterrupted, static_cast<int64_t> (processId), static_cast<int> (isInterrupted), static_cast<int64_t> (GetLastError()));
#endif

    return isInterrupted;
}

void Session::terminateDebuggee() noexcept
{
    EXPECT (client != nullptr);

    const HRESULT result { client->TerminateProcesses() };

#if JAM_DEBUG
    if (SUCCEEDED (result))
        jam::Logger::write (text::Diagnostics::processesTerminated);
    else
        jam::Logger::write (getResultText (text::Diagnostics::failTerminateProcesses, result));
#endif
    jam::ignoreUnused (result);
}

void Session::loadModuleSymbols (const jam::String& imageName) noexcept
{
    const jam::String basename { jam::File { imageName }.getFileName() };
    jam::String command { text::Tokens::reloadAllCommand };
    command.append (text::Tokens::argumentSeparator);
    command.append (basename.quoted());
    const HRESULT hr { control->ExecuteWide (DEBUG_OUTCTL_IGNORE,
                                             jam::Codec::Utf16::toWideString (command).c_str(),
                                             DEBUG_EXECUTE_NOT_LOGGED) };
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::moduleReloaded, basename, getResultText (Id::hexPrefix, hr));
#endif
    jam::ignoreUnused (hr);
}

void Session::forceReloadAllSymbols() noexcept
{
    const HRESULT hr { control->Execute (DEBUG_OUTCTL_IGNORE,
                                         text::Tokens::reloadAllCommand.data(),
                                         DEBUG_EXECUTE_NOT_LOGGED) };
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::symbolsReloaded, getResultText (Id::hexPrefix, hr));
#endif
    jam::ignoreUnused (hr);
}

std::optional<std::int32_t> Session::addBreakpoint (std::uint64_t offset) noexcept
{
    std::optional<std::int32_t> engineId;

    IDebugBreakpoint2* breakpoint { nullptr };
    const HRESULT hr { control->AddBreakpoint2 (DEBUG_BREAKPOINT_CODE, DEBUG_ANY_ID, &breakpoint) };

    if (hr == S_OK and breakpoint != nullptr)
    {
        ULONG rawEngineId { 0 };

        if (SUCCEEDED (breakpoint->SetOffset (offset)) and SUCCEEDED (breakpoint->AddFlags (DEBUG_BREAKPOINT_ENABLED)) and SUCCEEDED (breakpoint->GetId (&rawEngineId)))
            engineId = static_cast<std::int32_t> (rawEngineId);
        else
            control->RemoveBreakpoint2 (breakpoint);
    }
    else
    {
#if JAM_DEBUG
        jam::Logger::write (getResultText (text::Diagnostics::failAddBreakpoint, hr));
#endif
    }

    return engineId;
}

std::optional<BreakpointLocation> Session::addBreakpointByLocation (const jam::String& filePath,
                                                                    int line) noexcept
{
    std::optional<BreakpointLocation> location;
    DEBUG_SYMBOL_SOURCE_ENTRY entry {};
    ULONG entriesAvailable { 0 };
    const jam::String nativePath { getNativePath (filePath) };

    const HRESULT hr { symbols->GetSourceEntriesByLineWide (static_cast<ULONG> (line),
                                                            jam::Codec::Utf16::toWideString (nativePath).c_str(),
                                                            DEBUG_GSEL_ALLOW_HIGHER | DEBUG_GSEL_NEAREST_ONLY,
                                                            &entry, 1, &entriesAvailable) };

    if (SUCCEEDED (hr) and entriesAvailable > 0)
    {
        const std::optional<std::int32_t> engineId { addBreakpoint (entry.Offset) };

        if (engineId.has_value())
            location = BreakpointLocation::pack (*engineId, static_cast<std::int32_t> (entry.StartLine));
    }

    return location;
}

void Session::removeBreakpoint (std::int32_t engineId) noexcept
{
    IDebugBreakpoint2* breakpoint { nullptr };
    HRESULT hr { control->GetBreakpointById2 (static_cast<ULONG> (engineId), &breakpoint) };

    if (SUCCEEDED (hr))
        hr = control->RemoveBreakpoint2 (breakpoint);

#if JAM_DEBUG
    if (FAILED (hr))
        jam::Logger::write (getResultText (text::Diagnostics::failRemoveBreakpoint, hr));
#endif
}

void Session::resetSymbolGroupCache() noexcept
{
    variables.clear();
    cachedSymbolGroup = nullptr;
    cachedFrameIndex = -1;
    unreportedThreadId = 0;
}

bool Session::setScope (int frameIndex) noexcept
{
    if (unreportedThreadId != 0)
    {
        auto [traceFrames, traceContexts] { getContextStackTrace (*control.Get(), unreportedThreadId, frameIndex + 1) };

        return frameIndex >= 0
               and frameIndex < traceContexts.size()
               and SUCCEEDED (symbols->SetScope (0, nullptr, &traceContexts.at (frameIndex), sizeof (CONTEXT)));
    }

    return SUCCEEDED (symbols->SetScopeFrameByIndex (static_cast<ULONG> (frameIndex)));
}

IDebugSymbolGroup2* Session::getOrCreateSymbolGroup (int frameIndex) noexcept
{
    IDebugSymbolGroup2* result { nullptr };

    if (cachedSymbolGroup != nullptr and cachedFrameIndex == frameIndex)
    {
        result = cachedSymbolGroup.Get();
    }
    else
    {
        cachedSymbolGroup = nullptr;
        cachedFrameIndex = -1;

        IDebugSymbolGroup2* group { nullptr };
        const HRESULT hr { symbols->GetScopeSymbolGroup2 (
            DEBUG_SCOPE_GROUP_ALL, nullptr, &group) };

        if (SUCCEEDED (hr) and group != nullptr)
        {
            cachedSymbolGroup.Attach (group);
            cachedFrameIndex = frameIndex;
            result = cachedSymbolGroup.Get();
        }
    }

    return result;
}

static jam::String getDefaultThreadName (std::uint32_t systemId)
{
    jam::String name { text::Tokens::defaultThreadName };
    jam::String::appendDecimal (name, static_cast<int64_t> (systemId));
    return name;
}

static void appendThread (jam::String& json, std::uint32_t systemId, std::string_view name)
{
    jam::JsonWriter::appendSeparator (json);
    jam::JsonWriter::appendObject (json, [systemId, name] (jam::String& thread)
    {
        jam::JsonWriter::appendKey (thread, Id::id);
        jam::String::appendDecimal (thread, static_cast<int64_t> (systemId));
        jam::JsonWriter::appendKey (thread, Id::name);
        jam::JsonWriter::appendString (thread, name);
    });
}

jam::String Session::getThreadName (std::uint32_t systemId) noexcept
{
    jam::String name { getDefaultThreadName (systemId) };

    ULONG64 handle { 0 };
    systemObjects->GetCurrentThreadHandle (&handle);

    if (handle != 0)
    {
        PWSTR description { nullptr };
        const HRESULT descriptionResult { GetThreadDescription (
            reinterpret_cast<HANDLE> (static_cast<ULONG_PTR> (handle)), &description) };

        if (SUCCEEDED (descriptionResult) and description != nullptr)
        {
            const jam::String threadName { jam::Codec::Utf16::fromWideString (description) };
            LocalFree (description);

            if (threadName.isNotEmpty())
            {
                name = threadName;
            }
        }
    }

    return name;
}

void Session::appendThreads (jam::String& json) noexcept
{
    ULONG threadCount { 0 };
    systemObjects->GetNumberThreads (&threadCount);

    if (threadCount > 0)
    {
        jam::Array<ULONG> engineIds;
        jam::Array<ULONG> systemIds;
        engineIds.resize (static_cast<int> (threadCount));
        systemIds.resize (static_cast<int> (threadCount));

        if (SUCCEEDED (systemObjects->GetThreadIdsByIndex (0, threadCount, engineIds.data(), systemIds.data())))
        {
            ULONG savedEngineId { 0 };
            systemObjects->GetCurrentThreadId (&savedEngineId);

            for (int i { 0 }; i < engineIds.size(); ++i)
            {
                systemObjects->SetCurrentThreadId (engineIds.at (i));
                appendThread (json, systemIds.at (i), getThreadName (systemIds.at (i)));
            }

            systemObjects->SetCurrentThreadId (savedEngineId);
        }
    }

    appendUnreportedThreads (json);
}

void Session::appendUnreportedThreads (jam::String& json) noexcept
{
    auto* model { WHATDBGModel::getInstance() };
    const auto targetProcessId { static_cast<DWORD> (model->getParameters().load<int64_t> (model->sessionTag, Id::targetProcessId)) };
    const HANDLE threads { CreateToolhelp32Snapshot (TH32CS_SNAPTHREAD, 0) };
    const std::unique_ptr<void, decltype (&CloseHandle)> snapshot { threads != INVALID_HANDLE_VALUE ? threads : nullptr, &CloseHandle };
    EXPECT (snapshot != nullptr);
    THREADENTRY32 entry { sizeof (THREADENTRY32) };

    for (BOOL hasEntry { Thread32First (snapshot.get(), &entry) }; hasEntry; hasEntry = Thread32Next (snapshot.get(), &entry))
    {
        ULONG engineId { 0 };

        if (entry.th32OwnerProcessID == targetProcessId
            and FAILED (systemObjects->GetThreadIdBySystemId (static_cast<ULONG> (entry.th32ThreadID), &engineId)))
            appendThread (json, entry.th32ThreadID, getDefaultThreadName (static_cast<std::uint32_t> (entry.th32ThreadID)));
    }
}

std::uint32_t Session::getEventThreadSystemId() noexcept
{
    std::uint32_t systemId { 0 };

    ULONG eventEngineId { 0 };
    const HRESULT hr { systemObjects->GetEventThread (&eventEngineId) };

    if (SUCCEEDED (hr))
    {
        ULONG savedId { 0 };
        systemObjects->GetCurrentThreadId (&savedId);
        systemObjects->SetCurrentThreadId (eventEngineId);
        ULONG rawSystemId { 0 };
        systemObjects->GetCurrentThreadSystemId (&rawSystemId);
        systemObjects->SetCurrentThreadId (savedId);
        systemId = static_cast<std::uint32_t> (rawSystemId);
    }

    return systemId;
}

void Session::setCurrentThreadBySystemId (std::uint32_t systemId) noexcept
{
    EXPECT (systemId != 0);

    ULONG engineId { 0 };
    const HRESULT hr { systemObjects->GetThreadIdBySystemId (static_cast<ULONG> (systemId), &engineId) };

    const std::uint32_t previousUnreportedThreadId { unreportedThreadId };
    ULONG previousEngineId { 0 };
    systemObjects->GetCurrentThreadId (&previousEngineId);

    if (SUCCEEDED (hr))
    {
        systemObjects->SetCurrentThreadId (engineId);
        unreportedThreadId = 0;
    }
    else
    {
        unreportedThreadId = systemId;
    }

    ULONG currentEngineId { 0 };
    systemObjects->GetCurrentThreadId (&currentEngineId);

    if (currentEngineId != previousEngineId or unreportedThreadId != previousUnreportedThreadId)
    {
        cachedSymbolGroup = nullptr;
        cachedFrameIndex = -1;
    }
}

static jam::String getSymbolTypeName (IDebugSymbolGroup2* group, ULONG index) noexcept
{
    static constexpr int symbolTypeSize { 256 };

    std::array<char, symbolTypeSize> typeBuffer {};
    group->GetSymbolTypeName (index, typeBuffer.data(), symbolTypeSize, nullptr);

    return jam::String { typeBuffer.data() };
}

static jam::String getSymbolValue (IDebugSymbolGroup2* group, IDebugDataSpaces4* dataSpaces,
                                   IDebugSymbols3* symbols, ULONG index,
                                   std::string_view typeName) noexcept
{
    static constexpr int symbolValueSize { 512 };

    std::array<char, symbolValueSize> valueBuffer {};
    const HRESULT valueResult { group->GetSymbolValueText (index, valueBuffer.data(), symbolValueSize, nullptr) };

    jam::String displayValue { SUCCEEDED (valueResult)
        ? formatSymbolValue (valueBuffer.data())
        : jam::String { text::Tokens::unavailableValue } };

    const jam::String prettyValue { prettyPrint (group, dataSpaces, symbols, static_cast<int> (index), jam::String { typeName }) };

    if (prettyValue.isNotEmpty())
        displayValue = prettyValue;

    return displayValue;
}

static ULONG findVariable (IDebugSymbolGroup2* group, const jam::Array<std::pair<int, int>>& variables, int parentVariable, int variablePosition) noexcept
{
    ULONG parentSymbol { DEBUG_ANY_ID };

    if (parentVariable >= 0)
    {
        const auto [grandparentVariable, parentPosition] { variables.at (parentVariable) };
        parentSymbol = findVariable (group, variables, grandparentVariable, parentPosition);
    }

    if (parentVariable < 0 or parentSymbol != DEBUG_ANY_ID)
    {
        ULONG count { 0 };
        group->GetNumberSymbols (&count);

        if (count > 0)
        {
            jam::Array<DEBUG_SYMBOL_PARAMETERS> parameters;
            parameters.resize (static_cast<int> (count));

            if (SUCCEEDED (group->GetSymbolParameters (0, count, parameters.data())))
            {
                int position { 0 };

                for (ULONG i { 0 }; i < count; ++i)
                {
                    if (parameters.at (static_cast<int> (i)).ParentSymbol == parentSymbol)
                    {
                        if (position == variablePosition) return i;

                        ++position;
                    }
                }
            }
        }
    }

    return DEBUG_ANY_ID;
}

static void expandVariable (IDebugSymbolGroup2* group, const jam::Array<std::pair<int, int>>& variables, int variableIndex) noexcept
{
    const auto [parentVariable, variablePosition] { variables.at (variableIndex) };

    if (parentVariable >= 0)
        expandVariable (group, variables, parentVariable);

    const ULONG symbol { findVariable (group, variables, parentVariable, variablePosition) };

    if (symbol != DEBUG_ANY_ID)
        group->ExpandSymbol (symbol, TRUE);
}

template <typename Function>
static void applyToSymbols (IDebugSymbolGroup2* group, IDebugDataSpaces4* dataSpaces,
                            IDebugSymbols3* symbols, jam::Array<std::pair<int, int>>& variables,
                            int parentVariable, const Function& function) noexcept
{
    static constexpr int symbolNameSize { 256 };

    for (int position { 0 }; ; ++position)
    {
        const ULONG symbol { findVariable (group, variables, parentVariable, position) };

        if (symbol == DEBUG_ANY_ID) break;

        DEBUG_SYMBOL_PARAMETERS symbolParameters {};
        const HRESULT paramResult { group->GetSymbolParameters (symbol, 1, &symbolParameters) };

        if (SUCCEEDED (paramResult))
        {
            std::array<char, symbolNameSize> nameBuffer {};
            group->GetSymbolName (symbol, nameBuffer.data(), symbolNameSize, nullptr);
            const jam::String symbolName { nameBuffer.data() };

            if (not shouldSkipSymbol (symbolName))
            {
                const jam::String typeName { getSymbolTypeName (group, symbol) };
                const jam::String displayValue { getSymbolValue (group, dataSpaces, symbols, symbol, typeName) };
                const int symbolIndex { variables.size() };
                variables.add (std::pair<int, int> { parentVariable, position });

                function (symbolName, displayValue, typeName, symbolParameters.SubElements > 0, symbolIndex);
            }
        }
    }
}

jam::String Session::getFrameName (std::uint64_t instructionOffset) noexcept
{
    static constexpr int nameBufferSize { 512 };

    std::array<char, nameBufferSize> nameBuffer {};

    const HRESULT nameResult { symbols->GetNameByOffset (
        instructionOffset, nameBuffer.data(), nameBufferSize, nullptr, nullptr) };

    return SUCCEEDED (nameResult) ? jam::String { nameBuffer.data() } : jam::String { text::Tokens::defaultFrameName };
}

void Session::appendStackFrame (jam::String& json, const DEBUG_STACK_FRAME& stackFrame, int frameId) noexcept
{
    static constexpr int fileBufferSize { 1024 };
    static constexpr int firstColumn { 1 };
    std::array<char, fileBufferSize> fileBuffer {};
    ULONG line { 0 };

    const HRESULT lineResult { symbols->GetLineByOffset (
        stackFrame.InstructionOffset, &line, fileBuffer.data(), fileBufferSize, nullptr, nullptr) };
    const jam::String filePath { fileBuffer.data() };

    jam::JsonWriter::appendSeparator (json);
    jam::JsonWriter::appendObject (json, [this, frameId, line, lineResult, &stackFrame, &filePath] (jam::String& frame)
    {
        jam::JsonWriter::appendKey (frame, Id::id);
        jam::String::appendDecimal (frame, frameId);
        jam::JsonWriter::appendKey (frame, Id::name);
        jam::JsonWriter::appendString (frame, getFrameName (stackFrame.InstructionOffset));

        if (SUCCEEDED (lineResult))
        {
            jam::JsonWriter::appendKey (frame, Id::source);
            dap::appendSource (frame, jam::File { filePath }.getFileName(), filePath.replace (static_cast<char> (Chars::backslash), static_cast<char> (Chars::slash)));
            jam::JsonWriter::appendKey (frame, Id::line);
            jam::String::appendDecimal (frame, static_cast<int> (line));
            jam::JsonWriter::appendKey (frame, Id::column);
            jam::String::appendDecimal (frame, firstColumn);
        }
    });
}

int Session::appendStackFrames (jam::String& json, int maxFrames, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, int (int frameIndex)>& addFrame) noexcept
{
    EXPECT (maxFrames > 0);

    jam::Array<DEBUG_STACK_FRAME> stackFrames;
    ULONG framesFilled { 0 };

    if (unreportedThreadId != 0)
    {
        auto [traceFrames, traceContexts] { getContextStackTrace (*control.Get(), unreportedThreadId, maxFrames) };
        framesFilled = static_cast<ULONG> (traceFrames.size());
        stackFrames = std::move (traceFrames);
    }
    else
    {
        stackFrames.resize (maxFrames);
        control->GetStackTrace (0, 0, 0, stackFrames.data(), static_cast<ULONG> (maxFrames), &framesFilled);
    }

    for (int i { 0 }; i < static_cast<int> (framesFilled); ++i)
        appendStackFrame (json, stackFrames.at (i), addFrame (i));

    return static_cast<int> (framesFilled);
}

void Session::applyToLocals (int frameIndex, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex)>& function) noexcept
{
    if (setScope (frameIndex))
    {
        IDebugSymbolGroup2* group { getOrCreateSymbolGroup (frameIndex) };

        if (group != nullptr)
        {
            applyToSymbols (group, dataSpaces.Get(), symbols.Get(), variables, -1, function);
        }
    }
}

void Session::applyToVariableChildren (int frameIndex, int symbolIndex, const jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex)>& function) noexcept
{
    if (setScope (frameIndex))
    {
        IDebugSymbolGroup2* group { getOrCreateSymbolGroup (frameIndex) };

        if (group != nullptr)
        {
            expandVariable (group, variables, symbolIndex);
            applyToSymbols (group, dataSpaces.Get(), symbols.Get(), variables, symbolIndex, function);
        }
    }
}

jam::String Session::evaluateExpression (const jam::String& expression, int frameIndex, bool isHover) noexcept
{
    jam::ignoreUnused (isHover);

    jam::String result;

    if (setScope (frameIndex))
    {
        Microsoft::WRL::ComPtr<IDebugSymbolGroup2> group;

        if (SUCCEEDED (symbols->CreateSymbolGroup2 (group.GetAddressOf())) and group != nullptr)
        {
            ULONG previousOptions { 0 };
            symbols->GetSymbolOptions (&previousOptions);
            symbols->AddSymbolOptions (SYMOPT_NO_PUBLICS);
            const jam::ScopeGuard optionsRestore { [this, previousOptions] { symbols->SetSymbolOptions (previousOptions); } };

            ULONG index { DEBUG_ANY_ID };
            const HRESULT addResult { group->AddSymbol (expression.c_str(), &index) };

            if (addResult == S_OK)
            {
                result = getSymbolValue (group.Get(), dataSpaces.Get(), symbols.Get(), index, getSymbolTypeName (group.Get(), index));
            }
        }
    }

    return result;
}

/**______________________________END OF NAMESPACE______________________________*/
}// namespace debug

#endif // JAM_WINDOWS
