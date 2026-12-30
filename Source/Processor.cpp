/** @file Processor.cpp
 *  @brief Engine-context side of the adapter: the command table, the request handlers, the engine event handlers, and the poll loop.
 */

#include "Processor.h"
#include "dap/Types.h"

Processor::Processor()
{
    registerCommands();

#if JAM_WINDOWS
    deferrals.add (Id::setBreakpoints);
#endif

    registerEvents();
    registerLauncherEvents();
    registerOutputEvents();

    stdio.onBytesReady = [this] (int numRead)
    {
        if (numRead < 0)
            model.storeValue (model.sessionTag, Id::isInputClosed, 1);

        triggerAsyncUpdate();
        session.wake();
    };
}

Processor::~Processor()
{
    releaseResources();
}

void Processor::prepare (const jam::File& sidecarDirectory)
{
    std::unique_ptr<jam::JsonDocument> superseded { requests.exchange (std::make_unique<jam::JsonDocument> (dap::getRequest (Id::prepare, [&sidecarDirectory] (jam::String& arguments)
    {
        jam::JsonWriter::appendKey (arguments, Id::path);
        jam::JsonWriter::appendString (arguments, sidecarDirectory.getFullPathName());
    })).release(), std::memory_order_acq_rel) };

    handleUpdateNow();

    if (model.getParameters().load<int> (model.sessionTag, Id::isRunning) != 0)
    {
        const bool isOpen { stdio.open (nullptr, bufferSize, debug::Session::maximumPeriodMilliseconds) };
        EXPECT (isOpen);
        jam::ignoreUnused (isOpen);
    }
}

void Processor::releaseResources()
{
    stdio.close();
    cancelPendingUpdate();
    std::unique_ptr<jam::JsonDocument> superseded { requests.exchange (std::make_unique<jam::JsonDocument> (dap::getRequest (Id::releaseResources)).release(), std::memory_order_acq_rel) };

    handleUpdateNow();
}

void Processor::handleAsyncUpdate()
{
    process();
}

void Processor::process()
{
    drainPendingRequests();
    drainInputClosed();

    if (std::unique_ptr<jam::JsonDocument> request { requests.exchange (nullptr, std::memory_order_acq_rel) }; request != nullptr)
        onCommand (jam::Identifier { getText (*request, *request->getRoot()->firstChild, Id::command) }, *request);

    if (isPolling())
    {
        session.pollEvents (pollTimeoutMs);
        drainOutput();
    }
    else
    {
        session.drainLauncherOutput();
    }

    const auto stopReason { static_cast<debug::StopReason> (model.getParameters().load<int> (model.sessionTag, Id::stopReason)) };
    const bool isResumedByDrain { stopReason == debug::StopReason::initialBreak or stopReason == debug::StopReason::breakIn };

    if (isResumedByDrain)
        drainPendingRequests();

    addMessages (stopManager.onStop());

    if (stopReason != debug::StopReason::none and not isResumedByDrain)
        drainPendingRequests();

    drainProcessExited();
    drainTerminateTimeout();

    if (model.getParameters().load<int> (model.sessionTag, Id::isRunning) != 0
        and (isPolling() or model.getParameters().load<int> (model.sessionTag, Id::isInputClosed) != 0))
    {
        triggerAsyncUpdate();
    }
}

debug::ExecutionState Processor::getExecutionState() const
{
    return static_cast<debug::ExecutionState> (model.getParameters().load<int> (model.sessionTag, Id::executionState));
}

bool Processor::isTargetRunning() const
{
    const auto executionState { getExecutionState() };

    return executionState == debug::ExecutionState::running or executionState == debug::ExecutionState::launching;
}

bool Processor::isPolling() const
{
    return model.getParameters().load<int> (model.sessionTag, Id::isRunning) != 0
           and (isTargetRunning() or model.getParameters().load<int64_t> (model.sessionTag, Id::terminateDeadlineMs) != 0);
}

bool Processor::isDeferred (const jam::Identifier& command) const
{
    return deferrals.contains (command) and isTargetRunning();
}

void Processor::drainOutput()
{
    bool hasOutput { session.sendOutput() };

    while (hasOutput and not isTargetRunning())
        hasOutput = session.sendOutput();

    if (hasOutput)
        session.wake();
}

bool Processor::onRequest (const jam::Identifier& command, const jam::JsonDocument& request)
{
    if (isDeferred (command))
    {
        if (getExecutionState() == debug::ExecutionState::running and model.getParameters().load<int> (model.sessionTag, Id::isBreakInPending) == 0)
            model.storeValue (model.sessionTag, Id::isBreakInPending, static_cast<int> (session.interrupt (static_cast<std::uint32_t> (model.getParameters().load<int64_t> (model.sessionTag, Id::targetProcessId)))));

        return false;
    }

    onCommand (command, request);
    return true;
}

void Processor::drainPendingRequests()
{
    stdio.applyPendingData ([this] (const char* data, int size)
    {
        return jam::StdioProtocol::applyMessages (data, size, [this] (std::string_view body)
        {
            const auto request { jam::JsonDocument::read (body) };
            const auto* message { request != nullptr ? request->getChildByToken (*request->getRoot(), request->getValue()) : nullptr };
            const bool isRequest { message != nullptr and message->id == Id::object and request->contains (*message, Id::command) and request->contains (*message, Id::seq) };
            EXPECT (isRequest);

            if (isRequest)
            {
                const jam::Identifier command { request->getString (request->get (*message, Id::command)) };
                return onRequest (command, *request);
            }

            return true;
        });
    });
}

void Processor::registerCommands()
{
    commands.add (Id::initialize, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onInitialize (document); });
    commands.add (Id::launch, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onLaunch (document); });
    commands.add (Id::runInTerminal, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onRunInTerminal (document); });
    commands.add (Id::attach, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onAttach (document); });
    commands.add (Id::configurationDone, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onConfigurationDone (document); });
    commands.add (Id::disconnect, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onDisconnect (document, false); });
    commands.add (Id::terminate, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onDisconnect (document, true); });
    commands.add (Id::setBreakpoints, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onSetBreakpoints (document); });
    commands.add (Id::threads, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onThreads (document); });
    commands.add (Id::stackTrace, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onStackTrace (document); });
    commands.add (Id::scopes, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onScopes (document); });
    commands.add (Id::variables, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onVariables (document); });
    commands.add (Id::continueCommand, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onContinue (document); });
    commands.add (Id::next, [this] (const jam::Identifier& command, const jam::JsonDocument& document) { onStep (command, document, &debug::Session::stepOver); });
    commands.add (Id::stepIn, [this] (const jam::Identifier& command, const jam::JsonDocument& document) { onStep (command, document, &debug::Session::stepInto); });
    commands.add (Id::stepOut, [this] (const jam::Identifier& command, const jam::JsonDocument& document) { onStep (command, document, &debug::Session::stepOut); });
    commands.add (Id::pause, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onPause (document); });
    commands.add (Id::evaluate, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onEvaluate (document); });
    commands.add (Id::exceptionInfo, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onExceptionInfo (document); });
    commands.add (Id::prepare, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onPrepare (document); });
    commands.add (Id::releaseResources, [this] (const jam::Identifier&, const jam::JsonDocument& document) { onReleaseResources (document); });
}

void Processor::registerEvents()
{
    session.events.add<int64_t> (Id::targetProcessId, [this] (const jam::Identifier&, int64_t processId)
    {
        model.storeValue (model.sessionTag, Id::targetProcessId, processId);
    });

    session.events.add<int> (Id::exited, [this] (const jam::Identifier&, int exitCode)
    {
        model.storeValue (model.sessionTag, Id::processExitCode, exitCode);
        model.storeValue (model.sessionTag, Id::isStepPending, 0);
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::exited));
    });

    session.events.add (Id::terminated, [this] (const jam::Identifier&)
    {
        model.storeValue (model.sessionTag, Id::isStepPending, 0);
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::exited));
    });

    session.events.add (Id::running, [this] (const jam::Identifier&)
    {
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));

        if (model.getParameters().load<int> (model.sessionTag, Id::isPausePending) != 0)
            model.storeValue (model.sessionTag, Id::isPausePending, static_cast<int> (session.interrupt (static_cast<std::uint32_t> (model.getParameters().load<int64_t> (model.sessionTag, Id::targetProcessId)))));
    });

    session.events.add<int, int> (Id::breakpointLocationFound, [this] (const jam::Identifier&, int engineId, int line)
    {
        addMessages (breakpointManager.onBreakpointLocationFound (engineId, line));
    });
}

void Processor::registerLauncherEvents()
{
    session.events.add (Id::runInTerminal, [this] (const jam::Identifier&)
    {
        triggerAsyncUpdate();
    });

    session.events.add<int64_t> (Id::didAttach, [this] (const jam::Identifier&, int64_t processId)
    {
        jam::String json;

        setAttachedState (static_cast<std::uint32_t> (processId));
        dap::appendResponse (json, model.getParameters().load<int> (model.sessionTag, Id::launchSequenceNumber), Id::launch, true);
        addMessage (json);
    });

    session.events.add<const jam::String&> (Id::error, [this] (const jam::Identifier&, const jam::String& text)
    {
        addLaunchErrorResponse (text);
    });
}

void Processor::registerOutputEvents()
{
    session.events.add<const jam::String&> (Id::console, [this] (const jam::Identifier& key, const jam::String& text)
    {
        addMessage (dap::getOutputEvent (key, text));
    });

    for (const auto& id : { Id::standardOutput, Id::standardError })
        session.events.add<std::string_view> (id, [this] (const jam::Identifier& key, std::string_view text)
        {
            addMessage (dap::getOutputEvent (key, text));
        });
}

int Processor::getRequestSeq (const jam::JsonDocument& request)
{
    return jam::String::getNumber<int> (request.getView (request.get (*request.getRoot()->firstChild, Id::seq)));
}

const jam::Document::Element& Processor::getArguments (const jam::JsonDocument& request)
{
    static const auto emptyArguments { jam::JsonDocument::read (text::Tokens::emptyObject) };
    const auto* arguments { request.getChildByToken (*request.getRoot()->firstChild, Id::arguments) };

    return arguments != nullptr ? *arguments : *emptyArguments->getRoot()->firstChild;
}

std::string_view Processor::getText (const jam::JsonDocument& request, const jam::Document::Element& object, const jam::Identifier& key)
{
    return request.contains (object, key) ? request.getString (request.get (object, key)) : std::string_view {};
}

void Processor::appendLocalsScope (jam::String& json, int localsReference)
{
    jam::JsonWriter::appendObject (json, [localsReference] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::name);
        jam::JsonWriter::appendString (members, text::Tokens::localsScope);
        jam::JsonWriter::appendKey (members, Id::variablesReference);
        jam::String::appendDecimal (members, localsReference);
        jam::JsonWriter::appendKey (members, Id::expensive);
        jam::JsonWriter::appendBoolean (members, false);
    });
}

void Processor::onCommand (const jam::Identifier& command, const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::commandReceived, command, sequenceNumber);
#endif

    const auto commandEntry { commands.find (command) };

    if (commandEntry != commands.end())
    {
        const auto& [commandName, commandCallback] { *commandEntry };
        commandCallback (commandName, document);
    }
    else
    {
        jam::String json;

        dap::appendErrorResponse (json, sequenceNumber, command, text::Diagnostics::failUnknownCommand);
        addMessage (json);
    }
}

void Processor::onRunInTerminal (const jam::JsonDocument& document)
{
    const auto& message { *document.getRoot()->firstChild };

    if (document.contains (message, Id::success) and not document.getBoolean (document.get (message, Id::success)))
    {
        jam::String text { text::Diagnostics::failRunInTerminal };
        text.append (getText (document, message, Id::message));

#if JAM_DEBUG
        jam::Logger::write (text);
#endif

        addLaunchErrorResponse (text);
    }
}

void Processor::addLaunchErrorResponse (std::string_view text)
{
    jam::String json;

    dap::appendErrorResponse (json, model.getParameters().load<int> (model.sessionTag, Id::launchSequenceNumber), Id::launch, text);
    addMessage (json);
}

void Processor::addMessage (std::string_view json)
{
    jam::StdioProtocol::writeMessage (stdio, json);
}

void Processor::addMessages (const jam::Strings& messages)
{
    for (int index { 0 }; index < messages.size(); ++index)
    {
        addMessage (messages.getView (index));
    }
}

void Processor::drainProcessExited()
{
    if (getExecutionState() == debug::ExecutionState::exited
        and model.getParameters().load<int> (model.sessionTag, Id::isRunning) != 0)
    {
        drainPendingRequests();

#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::targetExited, model.getParameters().load<int> (model.sessionTag, Id::processExitCode));
#endif

        jam::String json;

        dap::appendEvent (json, Id::exited, [this] (jam::String& body)
        {
            jam::JsonWriter::appendKey (body, Id::exitCode);
            jam::String::appendDecimal (body, model.getParameters().load<int> (model.sessionTag, Id::processExitCode));
        });

        addMessage (json);

        json.clear();
        dap::appendEvent (json, Id::terminated);
        addMessage (json);

        model.storeValue (model.sessionTag, Id::isRunning, 0);
        model.storeValue (model.sessionTag, Id::terminateDeadlineMs, int64_t { 0 });
    }
}

void Processor::drainTerminateTimeout()
{
    const auto terminateDeadlineMs { model.getParameters().load<int64_t> (model.sessionTag, Id::terminateDeadlineMs) };

    if (terminateDeadlineMs != 0
        and static_cast<std::int32_t> (jam::Time::getMillisecondCounter() - static_cast<std::uint32_t> (terminateDeadlineMs)) >= 0)
    {
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::terminateTimedOut, terminateTimeoutMs);
#endif
        model.storeValue (model.sessionTag, Id::terminateDeadlineMs, int64_t { 0 });
        model.storeValue (model.sessionTag, Id::isRunning, 0);
    }
}

void Processor::drainInputClosed()
{
    if (model.getParameters().load<int> (model.sessionTag, Id::isInputClosed) != 0)
    {
        drainPendingRequests();

        const auto executionState { getExecutionState() };
        const bool hasDeferredRequests { executionState == debug::ExecutionState::launching
                                         or (executionState == debug::ExecutionState::running
                                             and model.getParameters().load<int> (model.sessionTag, Id::isBreakInPending) != 0) };

        if (model.getParameters().load<int64_t> (model.sessionTag, Id::terminateDeadlineMs) == 0
            and not hasDeferredRequests)
            model.storeValue (model.sessionTag, Id::isRunning, 0);
    }
}

debug::EndMode Processor::getEndModeForExit() const noexcept
{
    if (getExecutionState() == debug::ExecutionState::exited) return debug::EndMode::passive;
    if (model.getParameters().load<int> (model.sessionTag, Id::shouldTerminateOnExit) != 0) return debug::EndMode::terminate;

    return debug::EndMode::detach;
}

void Processor::onPrepare (const jam::JsonDocument& document)
{
    const bool isInitialized { session.initialize (jam::File { getText (document, getArguments (document), Id::path) }) };

    if (not isInitialized)
    {
        model.storeValue (model.sessionTag, Id::adapterExitCode, 1);
        model.storeValue (model.sessionTag, Id::isRunning, 0);
    }
}

void Processor::onReleaseResources (const jam::JsonDocument&)
{
    session.shutdown (getEndModeForExit());
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::idle));
    model.storeValue (model.sessionTag, Id::terminateDeadlineMs, int64_t { 0 });
}

void Processor::onInitialize (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    jam::String json;

    model.storeValue (model.sessionTag, Id::isRunInTerminalSupported, document.contains (getArguments (document), Id::supportsRunInTerminalRequest) and document.getBoolean (document.get (getArguments (document), Id::supportsRunInTerminalRequest)) ? 1 : 0);
    dap::appendResponse (json, sequenceNumber, Id::initialize, true, &dap::appendCapabilities);
    addMessage (json);

    json.clear();
    dap::appendEvent (json, Id::initialized);
    addMessage (json);
}

void Processor::onLaunch (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const jam::String program { getText (document, arguments, Id::program) };
    const std::string_view console { getText (document, arguments, Id::console) };
    const jam::String workingDirectory { getText (document, arguments, Id::cwd) };

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::launchReceived, program);
#endif

    if (console.compare (Id::internalConsole) == 0)
        launchInConsole (sequenceNumber, program, workingDirectory);
    else
        launchInTerminal (sequenceNumber, program, console, workingDirectory);
}

void Processor::launchInConsole (int sequenceNumber, const jam::String& program, const jam::String& workingDirectory)
{
    jam::String json;
    const bool isLaunched { session.launch (program) };

    if (isLaunched)
    {
        addSearchPaths (workingDirectory);

        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::launching));
        model.storeValue (model.sessionTag, Id::program, program.view());
        model.storeValue (model.sessionTag, Id::shouldTerminateOnExit, 1);
        dap::appendResponse (json, sequenceNumber, Id::launch, true);
    }
    else
    {
        dap::appendErrorResponse (json, sequenceNumber, Id::launch, text::Diagnostics::failLaunch);
    }

    addMessage (json);
}

void Processor::launchInTerminal (int sequenceNumber, const jam::String& program, std::string_view console, const jam::String& workingDirectory)
{
    jam::String json;

    const bool isSupported { model.getParameters().load<int> (model.sessionTag, Id::isRunInTerminalSupported) != 0 };

    if (isSupported and program.isNotEmpty())
    {
        addSearchPaths (workingDirectory);
        const jam::String terminalWorkingDirectory { workingDirectory.isNotEmpty() ? workingDirectory : jam::File::getCurrentWorkingDirectory().getFullPathName() };
        model.storeValue (model.sessionTag, Id::program, program.view());
        model.storeValue (model.sessionTag, Id::shouldTerminateOnExit, 1);
        model.storeValue (model.sessionTag, Id::launchSequenceNumber, sequenceNumber);

        const jam::Identifier& type { console.compare (Id::externalTerminal) == 0 ? Id::external : Id::integrated };
        const jam::Strings arguments { jam::File::getCurrentExecutableFile().getFullPathName(),
                                       Id::commFileOption, session.createCommFile(), Id::launchTargetOption, program };

        dap::appendRequest (json, dap::nextSeq(), Id::runInTerminal, [&terminalWorkingDirectory, &arguments, &type] (jam::String& requestArguments) { dap::appendRunInTerminalArguments (requestArguments, type, terminalWorkingDirectory, arguments); });
    }
    else
    {
        dap::appendErrorResponse (json, sequenceNumber, Id::launch, isSupported ? text::Diagnostics::failLaunch : text::Diagnostics::failTerminalUnsupported);
    }

    addMessage (json);
}

void Processor::addSearchPaths (const jam::String& workingDirectory)
{
    if (workingDirectory.isNotEmpty())
    {
        session.appendSourcePath (workingDirectory);
        session.appendSymbolPath (workingDirectory);
    }
}

void Processor::setAttachedState (std::uint32_t processId)
{
    model.storeValue (model.sessionTag, Id::targetProcessId, static_cast<int64_t> (processId));
#if JAM_WINDOWS
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::launching));
#else
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::stopped));
    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (debug::StopReason::initialBreak));
#endif
}

void Processor::onAttach (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const std::uint32_t processId { getNumber<std::uint32_t> (document, arguments, Id::pid) };
    jam::String json;

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::attachReceived, processId);
#endif

    const bool isAttached { session.attach (processId) };

    if (isAttached)
    {
        const jam::String workingDirectory { getText (document, arguments, Id::cwd) };
        addSearchPaths (workingDirectory);

        setAttachedState (processId);

        dap::appendResponse (json, sequenceNumber, Id::attach, true);
        addMessage (json);
        jam::String name { text::Tokens::processIdPrefix };

        jam::String::appendDecimal (name, static_cast<int64_t> (processId));
        addMessage (dap::getProcessEvent (name, processId, Id::attach));
    }
    else
    {
        dap::appendErrorResponse (json, sequenceNumber, Id::attach, text::Diagnostics::failAttach);
        addMessage (json);
    }
}

void Processor::onConfigurationDone (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    model.storeValue (model.sessionTag, Id::isConfigurationDone, 1);

    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::configurationDone, true);
    addMessage (json);
}

void Processor::onDisconnect (const jam::JsonDocument& document, bool isTerminate)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto command { getText (document, *document.getRoot()->firstChild, Id::command) };
    const auto& arguments { getArguments (document) };
    const bool shouldTerminate { isTerminate or (document.contains (arguments, Id::terminateDebuggee) and document.getBoolean (document.get (arguments, Id::terminateDebuggee))) };

    jam::String json;

    dap::appendResponse (json, sequenceNumber, command, true);
    addMessage (json);

    if (model.getParameters().load<int64_t> (model.sessionTag, Id::terminateDeadlineMs) == 0)
    {
        const auto executionState { getExecutionState() };
        const bool isDebuggeeAlive { executionState != debug::ExecutionState::idle and executionState != debug::ExecutionState::exited };

        model.storeValue (model.sessionTag, Id::shouldTerminateOnExit, static_cast<int> (shouldTerminate));

        if (shouldTerminate and isDebuggeeAlive)
        {
            variableManager.resetVariablesState();
            session.terminateDebuggee();
            model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
            model.storeValue (model.sessionTag, Id::terminateDeadlineMs, static_cast<int64_t> (jam::Time::getMillisecondCounter()) + terminateTimeoutMs);
        }
        else
        {
            model.storeValue (model.sessionTag, Id::isRunning, 0);
        }
    }
}

void Processor::onSetBreakpoints (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const auto* source { document.getChildByToken (arguments, Id::source) };
    const jam::String sourcePath { source != nullptr ? getText (document, *source, Id::path) : std::string_view {} };
    const auto* requestedBreakpoints { document.getChildByToken (arguments, Id::breakpoints) };

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::breakpointsReceived, sourcePath,
                        requestedBreakpoints != nullptr ? requestedBreakpoints->get<jam::Document::Tokens> (Id::tokens)->size() : 0);
#endif

    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::setBreakpoints, true, [this, &sourcePath, &document, requestedBreakpoints] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::breakpoints);
        jam::JsonWriter::appendArray (body, [this, &sourcePath, &document, requestedBreakpoints] (jam::String& elements)
        {
            breakpointManager.onSetBreakpoints (elements, sourcePath, document, requestedBreakpoints);
        });
    });

    addMessage (json);
    addMessages (breakpointManager.onReload());
}

void Processor::onThreads (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::threads, true, [this] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::threads);
        jam::JsonWriter::appendArray (body, [this] (jam::String& elements) { session.appendThreads (elements); });
    });

    addMessage (json);
}

void Processor::setCurrentThread (const jam::JsonDocument& document)
{
    const std::uint32_t threadId { getNumber<std::uint32_t> (document, getArguments (document), Id::threadId) };

    if (threadId != 0)
        session.setCurrentThreadBySystemId (threadId);
}

void Processor::onStackTrace (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const std::uint32_t threadId { getNumber<std::uint32_t> (document, arguments, Id::threadId) };

    setCurrentThread (document);

    int frameCount { 0 };
    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::stackTrace, true, [this, &frameCount, threadId] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::stackFrames);
        jam::JsonWriter::appendArray (body, [this, &frameCount, threadId] (jam::String& elements)
        {
            frameCount = variableManager.onStackTrace (elements, threadId);
        });
        jam::JsonWriter::appendKey (body, Id::totalFrames);
        jam::String::appendDecimal (body, frameCount);
    });

    addMessage (json);
}

void Processor::onScopes (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const int frameId { getNumber<int> (document, arguments, Id::frameId) };

    const int localsReference { variableManager.onScopes (frameId) };

    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::scopes, true, [localsReference] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::scopes);
        jam::JsonWriter::appendArray (body, [localsReference] (jam::String& elements) { appendLocalsScope (elements, localsReference); });
    });

    addMessage (json);
}

void Processor::onVariables (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const int reference { getNumber<int> (document, arguments, Id::variablesReference) };

    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::variables, true, [this, reference] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::variables);
        jam::JsonWriter::appendArray (body, [this, reference] (jam::String& elements) { variableManager.onVariables (elements, reference); });
    });

    addMessage (json);
}

void Processor::onContinue (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    jam::String json;

    if (getExecutionState() == debug::ExecutionState::stopped)
    {
        stopManager.resumeExecution();
        model.storeValue (model.sessionTag, Id::isStepPending, 0);

        dap::appendResponse (json, sequenceNumber, Id::continueCommand, true, [] (jam::String& body)
        {
            jam::JsonWriter::appendKey (body, Id::allThreadsContinued);
            jam::JsonWriter::appendBoolean (body, true);
        });
    }
    else
    {
        dap::appendErrorResponse (json, sequenceNumber, Id::continueCommand, Id::notStopped);
    }

    addMessage (json);
}

void Processor::onStep (const jam::Identifier& command, const jam::JsonDocument& document, void (debug::Session::*step)() noexcept)
{
    const int sequenceNumber { getRequestSeq (document) };
    jam::String json;

    if (getExecutionState() == debug::ExecutionState::stopped)
    {
        setCurrentThread (document);
        variableManager.resetVariablesState();
        model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (debug::StopReason::none));
        (session.*step)();
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
        model.storeValue (model.sessionTag, Id::isStepPending, 1);
        dap::appendResponse (json, sequenceNumber, command, true);
    }
    else
    {
        dap::appendErrorResponse (json, sequenceNumber, command, Id::notStopped);
    }

    addMessage (json);
}

void Processor::onPause (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto executionState { getExecutionState() };
    const auto stopReason { static_cast<debug::StopReason> (model.getParameters().load<int> (model.sessionTag, Id::stopReason)) };
    const bool isResumePending { stopReason == debug::StopReason::initialBreak or stopReason == debug::StopReason::breakIn };
    const bool isInterruptible { executionState == debug::ExecutionState::running or isResumePending };
    const bool isPaused { executionState == debug::ExecutionState::stopped and not isResumePending };
    const bool isPausePending { model.getParameters().load<int> (model.sessionTag, Id::isPausePending) != 0 };
    bool isSuccess { isPaused or isPausePending };

    if (isInterruptible and not isPausePending)
    {
        isSuccess = session.interrupt (static_cast<std::uint32_t> (model.getParameters().load<int64_t> (model.sessionTag, Id::targetProcessId)));
        model.storeValue (model.sessionTag, Id::isPausePending, static_cast<int> (isSuccess));
    }

    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::pause, isSuccess);
    addMessage (json);
}

void Processor::onExceptionInfo (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };

    const jam::String exceptionId { debug::getExceptionName (static_cast<std::uint32_t> (model.getParameters().load<int64_t> (model.exceptionTag, Id::exceptionCode)), model.getParameters().load<int> (model.exceptionTag, Id::isMachException) != 0) };
    jam::String json;

    dap::appendResponse (json, sequenceNumber, Id::exceptionInfo, true, [this, &exceptionId] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::exceptionId);
        jam::JsonWriter::appendString (body, exceptionId);
        jam::JsonWriter::appendKey (body, Id::description);
        jam::JsonWriter::appendString (body, dap::getExceptionDescription (model.getParameters().load<int64_t> (model.exceptionTag, Id::exceptionCode), model.getParameters().load<int64_t> (model.exceptionTag, Id::exceptionAddress)));
        jam::JsonWriter::appendKey (body, Id::breakMode);
        jam::JsonWriter::appendString (body, Id::unhandled);
    });

    addMessage (json);
}

void Processor::onEvaluate (const jam::JsonDocument& document)
{
    const int sequenceNumber { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const jam::String expression { getText (document, arguments, Id::expression) };
    const int frameId { getNumber<int> (document, arguments, Id::frameId) };
    const bool isHover { getText (document, arguments, Id::context).compare (Id::hover) == 0 };

    const auto [threadSystemId, frameIndex] { variableManager.selectFrameFromId (frameId) };

    const jam::String result { session.evaluateExpression (expression, frameIndex, isHover) };
    jam::String json;

    if (result.isNotEmpty())
    {
        dap::appendResponse (json, sequenceNumber, Id::evaluate, true, [&result] (jam::String& body)
        {
            jam::JsonWriter::appendKey (body, Id::result);
            jam::JsonWriter::appendString (body, result);
            jam::JsonWriter::appendKey (body, Id::variablesReference);
            jam::String::appendDecimal (body, 0);
        });
    }
    else
    {
        jam::String text { text::Diagnostics::failEvaluate };

        text.append (expression);
        dap::appendErrorResponse (json, sequenceNumber, Id::evaluate, text);
    }

    addMessage (json);
}
