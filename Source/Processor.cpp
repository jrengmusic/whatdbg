/** @file Processor.cpp
 *  @brief Engine-context side of the adapter: the command table, the request handlers, the engine event handlers, and the poll loop.
 */

#include "Processor.h"

Processor::Processor ()
{
    registerCommands ();

    cancellations.add (Id::disconnect, [this] (const jam::String&) { session.cancel (); });
    cancellations.add (Id::terminate, [this] (const jam::String&) { session.cancel (); });

#if JUCE_WINDOWS
    deferrals.add (jam::Strings::getView (Id::setBreakpoints.toString ()));
#endif

    registerEvents ();
    registerLauncherEvents ();
    registerOutputEvents ();

    stdio.onBytesReady = [this] (int numRead)
    {
        if (numRead < 0)
            model.getRawParameterValue<int> (model.sessionTag, Id::isInputClosed)->store (1, std::memory_order_release);

        triggerAsyncUpdate ();
        session.wake ();
    };
}

Processor::~Processor ()
{
    releaseResources ();
    const std::unique_ptr<jam::JsonDocument> pending { requests.exchange (nullptr, std::memory_order_acq_rel) };
}

void Processor::prepare (const juce::File& sidecarDirectory)
{
    std::unique_ptr<jam::JsonDocument> superseded { requests.exchange (std::make_unique<jam::JsonDocument> (dap::getRequest (jam::Strings::getView (Id::prepare.toString ()), [&sidecarDirectory] (jam::String& arguments)
    {
        jam::JsonWriter::appendKey (arguments, Id::path);
        jam::JsonWriter::appendString (arguments, jam::Strings::getView (sidecarDirectory.getFullPathName ()));
    })).release (), std::memory_order_acq_rel) };

    handleUpdateNow ();

    if (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunning)->getValue () != 0)
    {
        const bool isOpen { stdio.open (nullptr, bufferSize, debug::Session::maximumPeriodMilliseconds) };
        jassert (isOpen);
        juce::ignoreUnused (isOpen);
    }
}

void Processor::releaseResources ()
{
    stdio.close ();
    cancelPendingUpdate ();
    std::unique_ptr<jam::JsonDocument> superseded { requests.exchange (std::make_unique<jam::JsonDocument> (dap::getRequest (jam::Strings::getView (Id::releaseResources.toString ()))).release (), std::memory_order_acq_rel) };

    handleUpdateNow ();
}

void Processor::handleAsyncUpdate ()
{
    process ();
}

void Processor::process ()
{
    applyPendingRequests ();
    drainInputClosed ();

    if (std::unique_ptr<jam::JsonDocument> request { requests.exchange (nullptr, std::memory_order_acq_rel) }; request != nullptr)
        onCommand (*request);

    if (isPolling ())
    {
        session.pollEvents (pollTimeoutMs);
    }
    else
    {
        session.drainLauncherOutput ();
    }

    if (static_cast<debug::StopReason> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::stopReason)->getValue ()) != debug::StopReason::none)
    {
        applyPendingRequests ();
    }

    addMessages (stopManager.onStop (targetProgram));
    drainTerminateTimeout ();

    if (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunning)->getValue () != 0 and isPolling ())
    {
        triggerAsyncUpdate ();
    }
}

bool Processor::isPolling () const
{
    const auto executionState { static_cast<debug::ExecutionState> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::executionState)->getValue ()) };

    return executionState == debug::ExecutionState::running
           or executionState == debug::ExecutionState::launching
           or model.getParameter<jam::Parameter<int64_t>> (model.sessionTag, Id::terminateDeadlineMs)->getValue () != 0;
}

bool Processor::isDeferred (const jam::JsonDocument& request) const
{
    const jam::String command { getText (request, *request.getRoot ()->firstChild, Id::command) };
    const auto executionState { static_cast<debug::ExecutionState> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::executionState)->getValue ()) };

    return deferrals.contains (command)
           and (executionState == debug::ExecutionState::running or executionState == debug::ExecutionState::launching);
}

void Processor::onRequest (const jam::JsonDocument& request)
{
    if (isDeferred (request))
    {
        const bool isRunning { static_cast<debug::ExecutionState> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::executionState)->getValue ()) == debug::ExecutionState::running };

        if (isRunning and model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isBreakInPending)->getValue () == 0)
        {
            model.storeValue (model.sessionTag, Id::isBreakInPending, 1);
            session.interrupt (static_cast<std::uint32_t> (model.getParameter<jam::Parameter<int64_t>> (model.sessionTag, Id::targetProcessId)->getValue ()));
        }
    }
    else
    {
        onCommand (request);
    }
}

void Processor::applyPendingRequests ()
{
    stdio.applyPendingData ([this] (const char* data, int size)
    {
        return jam::StdioProtocol::applyMessages (data, size, [this] (std::string_view body)
        {
            const auto request { jam::JsonDocument::read (body) };
            jassert (request != nullptr);
            const jam::String command { getText (*request, *request->getRoot ()->firstChild, Id::command) };

            if (cancellations.contains (command))
                cancellations.get (command);

            onRequest (*request);
            return not isDeferred (*request);
        });
    });
}

void Processor::registerCommands ()
{
    commands.add (Id::initialize, [this] (const jam::String&, const jam::JsonDocument& document) { onInitialize (document); });
    commands.add (Id::launch, [this] (const jam::String&, const jam::JsonDocument& document) { onLaunch (document); });
    commands.add (Id::runInTerminal, [this] (const jam::String&, const jam::JsonDocument& document) { onRunInTerminal (document); });
    commands.add (Id::attach, [this] (const jam::String&, const jam::JsonDocument& document) { onAttach (document); });
    commands.add (Id::configurationDone, [this] (const jam::String&, const jam::JsonDocument& document) { onConfigurationDone (document); });
    commands.add (Id::disconnect, [this] (const jam::String&, const jam::JsonDocument& document) { onDisconnect (document, false); });
    commands.add (Id::terminate, [this] (const jam::String&, const jam::JsonDocument& document) { onDisconnect (document, true); });
    commands.add (Id::setBreakpoints, [this] (const jam::String&, const jam::JsonDocument& document) { onSetBreakpoints (document); });
    commands.add (Id::threads, [this] (const jam::String&, const jam::JsonDocument& document) { onThreads (document); });
    commands.add (Id::stackTrace, [this] (const jam::String&, const jam::JsonDocument& document) { onStackTrace (document); });
    commands.add (Id::scopes, [this] (const jam::String&, const jam::JsonDocument& document) { onScopes (document); });
    commands.add (Id::variables, [this] (const jam::String&, const jam::JsonDocument& document) { onVariables (document); });
    commands.add (Id::continueCommand, [this] (const jam::String&, const jam::JsonDocument& document) { onContinue (document); });
    commands.add (Id::next, [this] (const jam::String&, const jam::JsonDocument& document) { onNext (document); });
    commands.add (Id::stepIn, [this] (const jam::String&, const jam::JsonDocument& document) { onStepIn (document); });
    commands.add (Id::stepOut, [this] (const jam::String&, const jam::JsonDocument& document) { onStepOut (document); });
    commands.add (Id::pause, [this] (const jam::String&, const jam::JsonDocument& document) { onPause (document); });
    commands.add (Id::evaluate, [this] (const jam::String&, const jam::JsonDocument& document) { onEvaluate (document); });
    commands.add (Id::exceptionInfo, [this] (const jam::String&, const jam::JsonDocument& document) { onExceptionInfo (document); });
    commands.add (Id::prepare, [this] (const jam::String&, const jam::JsonDocument& document) { onPrepare (document); });
    commands.add (Id::releaseResources, [this] (const jam::String&, const jam::JsonDocument& document) { onReleaseResources (document); });
}

void Processor::registerEvents ()
{
    session.events.add<int> (Id::targetProcessId, [this] (const jam::Identifier&, int processId)
    {
        model.storeValue (model.sessionTag, Id::targetProcessId, static_cast<int64_t> (static_cast<std::uint32_t> (processId)));
    });

    session.events.add<int> (Id::exited, [this] (const jam::Identifier&, int exitCode)
    {
        session.drainOutput ();
        model.storeValue (model.sessionTag, Id::processExitCode, exitCode);
        drainProcessExited ();
    });

    session.events.add (Id::terminated, [this] (const jam::Identifier&)
    {
        drainProcessExited ();
    });

    session.events.add (Id::running, [this] (const jam::Identifier&)
    {
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
    });

    session.events.add<int, int> (Id::breakpointLocationFound, [this] (const jam::Identifier&, int engineId, int line)
    {
        addMessages (breakpointManager.onBreakpointLocationFound (engineId, static_cast<std::uint16_t> (line)));
    });
}

void Processor::registerLauncherEvents ()
{
    session.events.add (Id::runInTerminal, [this] (const jam::Identifier&)
    {
        triggerAsyncUpdate ();
    });

    session.events.add<int> (Id::didAttach, [this] (const jam::Identifier&, int processId)
    {
        jam::String json;

        setAttachedState (static_cast<std::uint32_t> (processId));
        dap::appendResponse (json, model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::launchSequenceNumber)->getValue (), jam::Strings::getView (Id::launch.toString ()), true);
        addMessage (json);
    });

    session.events.add<const jam::String&> (Id::error, [this] (const jam::Identifier&, const jam::String& text)
    {
        addLaunchErrorResponse (text);
    });
}

void Processor::registerOutputEvents ()
{
    session.events.add<const jam::String&> (Id::console, [this] (const jam::Identifier& key, const jam::String& text)
    {
        addMessage (dap::getOutputEvent (jam::Strings::getView (key.toString ()), text));
    });

    for (const auto& id : { Id::standardOutput, Id::standardError })
        session.events.add<std::string_view> (id, [this] (const jam::Identifier& key, std::string_view text)
        {
            addMessage (dap::getOutputEvent (jam::Strings::getView (key.toString ()), text));
        });
}

int Processor::getRequestSeq (const jam::JsonDocument& request)
{
    return jam::String::getNumber<int> (request.getView (request.get (*request.getRoot ()->firstChild, jam::Strings::getView (Id::seq.toString ()))));
}

const jam::Document::Element& Processor::getArguments (const jam::JsonDocument& request)
{
    const auto& message { *request.getRoot ()->firstChild };

    return *request.getChildByToken (message, request.get (message, jam::Strings::getView (Id::arguments.toString ())));
}

jam::String Processor::getText (const jam::JsonDocument& request, const jam::Document::Element& object, const jam::Identifier& key)
{
    return request.contains (object, jam::Strings::getView (key.toString ())) ? jam::String { request.getString (request.get (object, jam::Strings::getView (key.toString ()))) } : jam::String {};
}

void Processor::appendLocalsScope (jam::String& json, int localsRef)
{
    jam::JsonWriter::appendObject (json, [localsRef] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::name);
        jam::JsonWriter::appendString (members, "Locals");
        jam::JsonWriter::appendKey (members, Id::variablesReference);
        jam::String::appendDecimal (members, localsRef);
        jam::JsonWriter::appendKey (members, Id::expensive);
        jam::JsonWriter::appendBoolean (members, false);
    });
}

void Processor::onCommand (const jam::JsonDocument& document)
{
    const jam::String command { getText (document, *document.getRoot ()->firstChild, Id::command) };
    const int seq { getRequestSeq (document) };

#if JUCE_DEBUG
    jam::debug::Log::write ("[Whatdbg] command=" + command + " seq=" + jam::String (seq));
#endif

    const auto commandEntry { commands.find (command) };

    if (commandEntry != commands.end ())
    {
        const auto& [commandName, commandCallback] { *commandEntry };
        commandCallback (commandName, document);
    }
    else
    {
        jam::String json;

        dap::appendErrorResponse (json, seq, command, "Unknown command");
        addMessage (json);
    }
}

void Processor::onRunInTerminal (const jam::JsonDocument& document)
{
    const auto& message { *document.getRoot ()->firstChild };

    if (document.contains (message, jam::Strings::getView (Id::success.toString ())) and not document.getBoolean (document.get (message, jam::Strings::getView (Id::success.toString ()))))
    {
        const jam::String text { "runInTerminal failed: " + getText (document, message, Id::message) };

#if JUCE_DEBUG
        jam::debug::Log::write ("[Whatdbg] " + text);
#endif

        addLaunchErrorResponse (text);
    }
}

void Processor::addLaunchErrorResponse (std::string_view text)
{
    jam::String json;

    dap::appendErrorResponse (json, model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::launchSequenceNumber)->getValue (), jam::Strings::getView (Id::launch.toString ()), text);
    addMessage (json);
}

void Processor::addMessage (std::string_view json)
{
    jam::StdioProtocol::writeMessage (stdio, json);
}

void Processor::addMessages (const jam::Strings& messages)
{
    for (int index { 0 }; index < messages.size (); ++index)
    {
        addMessage (messages.getView (index));
    }
}

void Processor::drainProcessExited ()
{
    applyPendingRequests ();

    if (static_cast<debug::ExecutionState> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::executionState)->getValue ()) != debug::ExecutionState::exited)
    {
#if JUCE_DEBUG
        jam::debug::Log::write ("[Whatdbg] emitting exited (code=" + jam::String (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::processExitCode)->getValue ())
                                 + ") + terminated events");
#endif

        jam::String json;

        dap::appendEvent (json, jam::Strings::getView (Id::exited.toString ()), [this] (jam::String& body)
        {
            jam::JsonWriter::appendKey (body, Id::exitCode);
            jam::String::appendDecimal (body, static_cast<int> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::processExitCode)->getValue ()));
        });

        addMessage (json);

        json.clear ();
        dap::appendEvent (json, jam::Strings::getView (Id::terminated.toString ()));
        addMessage (json);

        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::exited));
        model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunning)->setValue (0);
        model.storeValue (model.sessionTag, Id::terminateDeadlineMs, int64_t { 0 });
    }
}

void Processor::drainTerminateTimeout ()
{
    if (model.getParameter<jam::Parameter<int64_t>> (model.sessionTag, Id::terminateDeadlineMs)->getValue () != 0
        and juce::Time::getMillisecondCounter () >= static_cast<std::uint32_t> (model.getParameter<jam::Parameter<int64_t>> (model.sessionTag, Id::terminateDeadlineMs)->getValue ()))
    {
#if JUCE_DEBUG
        jam::debug::Log::write ("[Whatdbg] terminate timed out after "
                                 + jam::String (static_cast<int> (terminateTimeoutMs)) + "ms, forcing exit");
#endif
        model.storeValue (model.sessionTag, Id::terminateDeadlineMs, int64_t { 0 });
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::exited));
        model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunning)->setValue (0);
    }
}

void Processor::drainInputClosed ()
{
    if (model.getRawParameterValue<int> (model.sessionTag, Id::isInputClosed)->load (std::memory_order_acquire) != 0)
    {
        applyPendingRequests ();

        if (model.getParameter<jam::Parameter<int64_t>> (model.sessionTag, Id::terminateDeadlineMs)->getValue () == 0
            and model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isBreakInPending)->getValue () == 0)
            model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunning)->setValue (0);
    }
}

debug::EndMode Processor::getEndModeForExit () const noexcept
{
    if (static_cast<debug::ExecutionState> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::executionState)->getValue ()) == debug::ExecutionState::exited) return debug::EndMode::passive;
    if (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::shouldTerminateOnExit)->getValue () != 0) return debug::EndMode::terminate;

    return debug::EndMode::detach;
}

void Processor::onPrepare (const jam::JsonDocument& document)
{
    const bool isInitialized { session.initialize (juce::File { getText (document, getArguments (document), Id::path).toJuceString() }) };

    if (not isInitialized)
    {
        model.storeValue (model.sessionTag, Id::adapterExitCode, 1);
        model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunning)->setValue (0);
    }
}

void Processor::onReleaseResources (const jam::JsonDocument&)
{
    session.shutdown (getEndModeForExit ());
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::idle));
    model.storeValue (model.sessionTag, Id::terminateDeadlineMs, int64_t { 0 });
}

void Processor::onInitialize (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    jam::String json;

    model.storeValue (model.sessionTag, Id::isRunInTerminalSupported, document.contains (getArguments (document), jam::Strings::getView (Id::supportsRunInTerminalRequest.toString ())) and document.getBoolean (document.get (getArguments (document), jam::Strings::getView (Id::supportsRunInTerminalRequest.toString ()))) ? 1 : 0);
    dap::appendResponse (json, seq, jam::Strings::getView (Id::initialize.toString ()), true, &dap::appendCapabilities);
    addMessage (json);

    json.clear ();
    dap::appendEvent (json, jam::Strings::getView (Id::initialized.toString ()));
    addMessage (json);
}

void Processor::onLaunch (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const jam::String program { getText (document, arguments, Id::program) };
    const jam::String console { getText (document, arguments, Id::console) };

#if JUCE_DEBUG
    jam::debug::Log::write ("[Whatdbg] launch: " + program);
#endif

    if (console.isNotEmpty () and console.compare (jam::Strings::getView (Id::internalConsole.toString ())) == 0)
        launchInConsole (seq, program, getText (document, arguments, Id::cwd));
    else
        launchInTerminal (seq, program, console, getText (document, arguments, Id::cwd));
}

void Processor::launchInConsole (int seq, const jam::String& program, const jam::String& cwd)
{
    jam::String json;
    const bool isLaunched { session.launch (program) };

    if (isLaunched)
    {
        addSearchPaths (cwd);

        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::launching));
        targetProgram = program;
        dap::appendResponse (json, seq, jam::Strings::getView (Id::launch.toString ()), true);
    }
    else
    {
        dap::appendErrorResponse (json, seq, jam::Strings::getView (Id::launch.toString ()), "Failed to launch process");
    }

    addMessage (json);
}

void Processor::launchInTerminal (int seq, const jam::String& program, const jam::String& console, const jam::String& cwd)
{
    jam::String json;

    if (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunInTerminalSupported)->getValue () != 0)
    {
        addSearchPaths (cwd);
        targetProgram = program;
        model.storeValue (model.sessionTag, Id::launchSequenceNumber, seq);

        const jam::Identifier& type { console.isNotEmpty () and console.compare (jam::Strings::getView (Id::externalTerminal.toString ())) == 0 ? Id::external : Id::integrated };
        const jam::Strings args { jam::String { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName () },
                                  jam::Strings::getView (Id::commFileOption.toString ()), session.createCommFile (), jam::Strings::getView (Id::launchTargetOption.toString ()), program };

        dap::appendRequest (json, jam::Strings::getView (Id::runInTerminal.toString ()), [&cwd, &args, &type] (jam::String& arguments) { dap::appendRunInTerminalArguments (arguments, type, cwd, args); });
    }
    else
    {
        dap::appendErrorResponse (json, seq, jam::Strings::getView (Id::launch.toString ()), "Client does not support runInTerminal; set console to internalConsole");
    }

    addMessage (json);
}

void Processor::addSearchPaths (const jam::String& cwd)
{
    if (cwd.isNotEmpty ())
    {
        session.appendSourcePath (cwd);
        session.appendSymbolPath (cwd);
    }
}

void Processor::setAttachedState (std::uint32_t pid)
{
    model.storeValue (model.sessionTag, Id::targetProcessId, static_cast<int64_t> (pid));

#if JUCE_WINDOWS
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::launching));
#else
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::stopped));
    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (debug::StopReason::initialBreak));
#endif
}

void Processor::onAttach (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const std::uint32_t pid { getNumber<std::uint32_t> (document, arguments, Id::pid) };
    jam::String json;

#if JUCE_DEBUG
    jam::debug::Log::write ("[Whatdbg] attach: pid=" + jam::String (static_cast<int> (pid)));
#endif

    const bool isAttached { session.attach (pid) };

    if (isAttached)
    {
        addSearchPaths (getText (document, arguments, Id::cwd));

        setAttachedState (pid);

        dap::appendResponse (json, seq, jam::Strings::getView (Id::attach.toString ()), true);
        addMessage (json);
        addMessage (dap::getProcessEvent ("pid " + jam::String (static_cast<int> (pid)), pid, jam::Strings::getView (Id::attach.toString ())));
    }
    else
    {
        dap::appendErrorResponse (json, seq, jam::Strings::getView (Id::attach.toString ()), "Failed to attach");
        addMessage (json);
    }
}

void Processor::onConfigurationDone (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    model.storeValue (model.sessionTag, Id::isConfigurationDone, 1);

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::configurationDone.toString ()), true);
    addMessage (json);
}

void Processor::onDisconnect (const jam::JsonDocument& document, bool isTerminate)
{
    session.resetCancel ();

    const auto& request { *document.getRoot ()->firstChild };
    const int seq { getRequestSeq (document) };
    const jam::String command { getText (document, request, Id::command) };
    bool shouldTerminate { isTerminate };

    if (document.contains (request, jam::Strings::getView (Id::arguments.toString ())))
    {
        const auto& arguments { *document.getChildByToken (request, document.get (request, jam::Strings::getView (Id::arguments.toString ()))) };

        if (document.contains (arguments, jam::Strings::getView (Id::terminateDebuggee.toString ())))
            shouldTerminate = shouldTerminate or document.getBoolean (document.get (arguments, jam::Strings::getView (Id::terminateDebuggee.toString ())));
    }

    model.storeValue (model.sessionTag, Id::shouldTerminateOnExit, static_cast<int> (shouldTerminate));

    jam::String json;

    dap::appendResponse (json, seq, command, true);
    addMessage (json);

    const bool isDebuggeeAlive { static_cast<debug::ExecutionState> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::executionState)->getValue ()) != debug::ExecutionState::idle
                              and static_cast<debug::ExecutionState> (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::executionState)->getValue ()) != debug::ExecutionState::exited };

    if (model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::shouldTerminateOnExit)->getValue () != 0 and isDebuggeeAlive)
    {
        session.terminateDebuggee (static_cast<std::uint32_t> (model.getParameter<jam::Parameter<int64_t>> (model.sessionTag, Id::targetProcessId)->getValue ()));

        // terminateDebuggee only sends the kill request. The exit arrives later
        // through pollEvents, so process() keeps polling while terminateDeadlineMs
        // is set. terminateDeadlineMs ends that wait.
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
        model.storeValue (model.sessionTag, Id::terminateDeadlineMs, static_cast<int64_t> (juce::Time::getMillisecondCounter () + terminateTimeoutMs));
    }
    else
    {
        model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::isRunning)->setValue (0);
    }
}

void Processor::onSetBreakpoints (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const auto& source { *document.getChildByToken (arguments, document.get (arguments, jam::Strings::getView (Id::source.toString ()))) };
    const jam::String sourcePath { getText (document, source, Id::path) };
    const auto* requestedBreakpoints { document.contains (arguments, jam::Strings::getView (Id::breakpoints.toString ())) ? document.getChildByToken (arguments, document.get (arguments, jam::Strings::getView (Id::breakpoints.toString ()))) : nullptr };

#if JUCE_DEBUG
    jam::debug::Log::write ("[Whatdbg] setBreakpoints: " + sourcePath + " ("
                             + jam::String (static_cast<int> (requestedBreakpoints != nullptr ? requestedBreakpoints->get<jam::Document::Tokens> (Id::tokens)->size () : 0))
                             + " breakpoints)");
#endif

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::setBreakpoints.toString ()), true, [this, &sourcePath, &document, requestedBreakpoints] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::breakpoints);
        jam::JsonWriter::appendArray (body, [this, &sourcePath, &document, requestedBreakpoints] (jam::String& elements)
        {
            breakpointManager.onSetBreakpoints (elements, sourcePath, document, requestedBreakpoints);
        });
    });

    addMessage (json);
    addMessages (breakpointManager.onReload ());
}

void Processor::onThreads (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::threads.toString ()), true, [this] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::threads);
        jam::JsonWriter::appendArray (body, [this] (jam::String& elements) { session.appendThreads (elements); });
    });

    addMessage (json);
}

void Processor::onStackTrace (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const int threadId { getNumber<int> (document, arguments, Id::threadId) };

    if (threadId > 0)
    {
        session.setCurrentThreadBySystemId (static_cast<std::uint32_t> (threadId));
    }

    int frameCount { 0 };
    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::stackTrace.toString ()), true, [this, &frameCount, threadId] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::stackFrames);
        jam::JsonWriter::appendArray (body, [this, &frameCount, threadId] (jam::String& elements)
        {
            frameCount = variableManager.onStackTrace (elements, static_cast<std::uint32_t> (threadId));
        });
        jam::JsonWriter::appendKey (body, Id::totalFrames);
        jam::String::appendDecimal (body, frameCount);
    });

    addMessage (json);
}

void Processor::onScopes (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const int frameId { getNumber<int> (document, arguments, Id::frameId) };

    const int localsRef { variableManager.onScopes (frameId) };

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::scopes.toString ()), true, [localsRef] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::scopes);
        jam::JsonWriter::appendArray (body, [localsRef] (jam::String& elements) { appendLocalsScope (elements, localsRef); });
    });

    addMessage (json);
}

void Processor::onVariables (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const int ref { getNumber<int> (document, arguments, Id::variablesReference) };

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::variables.toString ()), true, [this, ref] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::variables);
        jam::JsonWriter::appendArray (body, [this, ref] (jam::String& elements) { variableManager.onVariables (elements, ref); });
    });

    addMessage (json);
}

void Processor::onContinue (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };

    session.resume ();
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
    model.storeValue (model.sessionTag, Id::isStepPending, 0);
    model.storeValue (model.sessionTag, Id::isPausePending, 0);

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::continueCommand.toString ()), true, [] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::allThreadsContinued);
        jam::JsonWriter::appendBoolean (body, true);
    });

    addMessage (json);
}

void Processor::onNext (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };

    session.stepOver ();
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
    model.storeValue (model.sessionTag, Id::isStepPending, 1);
#if JUCE_DEBUG
    jam::debug::Log::write ("[Whatdbg] next issued");
#endif

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::next.toString ()), true);
    addMessage (json);
}

void Processor::onStepIn (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };

    session.stepInto ();
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
    model.storeValue (model.sessionTag, Id::isStepPending, 1);
#if JUCE_DEBUG
    jam::debug::Log::write ("[Whatdbg] stepIn issued");
#endif

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::stepIn.toString ()), true);
    addMessage (json);
}

void Processor::onStepOut (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };

    session.stepOut ();
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
    model.storeValue (model.sessionTag, Id::isStepPending, 1);
#if JUCE_DEBUG
    jam::debug::Log::write ("[Whatdbg] stepOut issued");
#endif

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::stepOut.toString ()), true);
    addMessage (json);
}

void Processor::onPause (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };

    session.interrupt (static_cast<std::uint32_t> (model.getParameter<jam::Parameter<int64_t>> (model.sessionTag, Id::targetProcessId)->getValue ()));
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::running));
    model.storeValue (model.sessionTag, Id::isPausePending, 1);

    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::pause.toString ()), true);
    addMessage (json);
}

void Processor::onExceptionInfo (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };

    const jam::String exceptionId { debug::getExceptionName (static_cast<std::uint32_t> (model.getParameter<jam::Parameter<int64_t>> (model.exceptionTag, Id::exceptionCode)->getValue ()), model.getParameter<jam::Parameter<int>> (model.exceptionTag, Id::isMachException)->getValue () != 0) };
    jam::String json;

    dap::appendResponse (json, seq, jam::Strings::getView (Id::exceptionInfo.toString ()), true, [this, &exceptionId] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::exceptionId);
        jam::JsonWriter::appendString (body, exceptionId);
        jam::JsonWriter::appendKey (body, Id::description);
        jam::JsonWriter::appendString (body, dap::getExceptionDescription (static_cast<juce::int64> (model.getParameter<jam::Parameter<int64_t>> (model.exceptionTag, Id::exceptionCode)->getValue ()), static_cast<juce::int64> (model.getParameter<jam::Parameter<int64_t>> (model.exceptionTag, Id::exceptionAddress)->getValue ())));
        jam::JsonWriter::appendKey (body, Id::breakMode);
        jam::JsonWriter::appendString (body, jam::Strings::getView (Id::unhandled.toString ()));
    });

    addMessage (json);
}

void Processor::onEvaluate (const jam::JsonDocument& document)
{
    const int seq { getRequestSeq (document) };
    const auto& arguments { getArguments (document) };
    const jam::String expression { getText (document, arguments, Id::expression) };
    const int frameId { getNumber<int> (document, arguments, Id::frameId) };
    const bool isHover { document.contains (arguments, jam::Strings::getView (Id::context.toString ()))
                         and getText (document, arguments, Id::context).compare (jam::Strings::getView (Id::hover.toString ())) == 0 };

    const auto [threadSystemId, frameIndex] { variableManager.selectFrameFromId (frameId) };

    const jam::String result { session.evaluateExpression (expression, frameIndex, isHover) };
    jam::String json;

    if (result.isNotEmpty ())
    {
        dap::appendResponse (json, seq, jam::Strings::getView (Id::evaluate.toString ()), true, [&result] (jam::String& body)
        {
            jam::JsonWriter::appendKey (body, Id::result);
            jam::JsonWriter::appendString (body, result);
            jam::JsonWriter::appendKey (body, Id::variablesReference);
            jam::String::appendDecimal (body, 0);
        });
    }
    else
    {
        dap::appendErrorResponse (json, seq, jam::Strings::getView (Id::evaluate.toString ()),
            "Could not evaluate: " + expression);
    }

    addMessage (json);
}
