/** @file StopManager.cpp
 *  @brief Stop-reason table and the drains that turn each stop into DAP messages.
 *
 *  The session fires the stop events. Each handler stores the stop reason, and most
 *  handlers also store the execution state. onStop then runs the drain for the stored reason.
 */

#include "StopManager.h"
#include "../dap/Types.h"

namespace debug
{
/*____________________________________________________________________________*/

StopManager::StopManager (Session& newSession, BreakpointManager& newBreakpointManager, VariableManager& newVariableManager)
    : session { newSession },
      breakpointManager { newBreakpointManager },
      variableManager { newVariableManager }
{
    stops.add (StopReason::initialBreak, [this] (const StopReason&) { return drainInitialBreak(); });
    stops.add (StopReason::moduleLoad,   [this] (const StopReason&) { return drainModuleLoaded(); });
    stops.add (StopReason::breakpoint,   [this] (const StopReason&) { return drainBreakpointHit(); });
    stops.add (StopReason::step,         [this] (const StopReason&) { return drainStepCompleted(); });
    stops.add (StopReason::pause,        [this] (const StopReason&) { return drainPauseCompleted(); });
    stops.add (StopReason::breakIn,      [this] (const StopReason&) { return drainBreakIn(); });
    stops.add (StopReason::exception,    [this] (const StopReason&) { return drainExceptionStopped(); });

    registerEvents();
}

void StopManager::registerEvents()
{
    session.events.add (Id::initialBreak, [this] (const jam::Identifier&)
    {
        model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::initialBreak));
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (ExecutionState::stopped));
    });

    session.events.add (Id::pause, [this] (const jam::Identifier&)
    {
        model.storeValue (model.sessionTag, Id::isPausePending, 0);
        model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::pause));
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (ExecutionState::stopped));
    });

    session.events.add (Id::breakIn, [this] (const jam::Identifier&)
    {
        const bool isStepPending { model.getParameters().load<int> (model.sessionTag, Id::isStepPending) != 0 };

        model.storeValue (model.sessionTag, Id::isBreakInPending, 0);
        model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (isStepPending ? StopReason::step : StopReason::breakIn));
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (ExecutionState::stopped));
    });

    session.events.add<int64_t, int64_t, int> (Id::exception, [this] (const jam::Identifier&, int64_t code, int64_t address, int isMach)
    {
        model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::exception));
        model.storeValue (model.exceptionTag, Id::exceptionCode, static_cast<int64_t> (static_cast<std::uint32_t> (code)));
        model.storeValue (model.exceptionTag, Id::exceptionAddress, address);
        model.storeValue (model.exceptionTag, Id::isMachException, static_cast<int> (isMach != 0));
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (ExecutionState::stopped));
    });

    session.events.add<int> (Id::breakpoint, [this] (const jam::Identifier&, int engineId)
    {
        model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::breakpoint));
        model.storeValue (model.sessionTag, Id::breakpointEngineId, engineId);
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (ExecutionState::stopped));
    });

    session.events.add (Id::step, [this] (const jam::Identifier&)
    {
        model.storeValue (model.sessionTag, Id::isStepPending, 0);
        model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (ExecutionState::stopped));

        if (static_cast<StopReason> (model.getParameters().load<int> (model.sessionTag, Id::stopReason)) == StopReason::none)
            model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::step));
    });

    session.events.add<const jam::String&> (Id::moduleLoad, [this] (const jam::Identifier&, const jam::String& imageName)
    {
        model.storeValue (model.sessionTag, Id::moduleLoad, imageName.c_str(), static_cast<int> (imageName.size()));
        model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::moduleLoad));
    });
}

jam::Strings StopManager::onStop()
{
    const auto stop { stops.find (static_cast<StopReason> (model.getParameters().load<int> (model.sessionTag, Id::stopReason))) };

    if (stop != stops.end())
    {
        const auto& [stopReason, drain] { *stop };
        auto messages { drain (stopReason) };

        if (model.getParameters().load<int64_t> (model.sessionTag, Id::terminateDeadlineMs) == 0)
            return messages;
    }

    return jam::Strings {};
}

jam::Strings StopManager::drainInitialBreak()
{
    if (model.getParameters().load<int> (model.sessionTag, Id::isConfigurationDone) != 0)
        return resumeAfterInitialBreak();

    return jam::Strings {};
}

jam::Strings StopManager::drainBreakpointHit()
{
    jam::Strings messages;

    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::none));

    jam::String json;

    breakpointManager.appendBreakpointStoppedEvent (json, model.getParameters().load<int> (model.sessionTag, Id::breakpointEngineId), session.getEventThreadSystemId());
    messages.add (json);

    return messages;
}

jam::Strings StopManager::drainStepCompleted()
{
    jam::Strings messages;

    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::none));

    messages.add (dap::getStoppedEvent (Id::step, session.getEventThreadSystemId()));
    messages.addArray (breakpointManager.onReload());
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::stepCompleted);
#endif

    return messages;
}

jam::Strings StopManager::drainPauseCompleted()
{
    jam::Strings messages;

    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::none));

    messages.add (dap::getStoppedEvent (Id::pause, session.getEventThreadSystemId()));
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::pauseCompleted);
#endif

    return messages;
}

jam::Strings StopManager::drainModuleLoaded()
{
    jam::Strings messages;

    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::none));

    const jam::String imageName { model.getParameters().getText (model.sessionTag, Id::moduleLoad) };

    messages.addArray (breakpointManager.onModuleLoad (imageName));
    session.resume();

    return messages;
}

jam::Strings StopManager::drainBreakIn()
{
    resumeExecution();

    return jam::Strings {};
}

jam::Strings StopManager::drainExceptionStopped()
{
    jam::Strings messages;

    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::none));

    const jam::String exceptionName { getExceptionName (static_cast<std::uint32_t> (model.getParameters().load<int64_t> (model.exceptionTag, Id::exceptionCode)), model.getParameters().load<int> (model.exceptionTag, Id::isMachException) != 0) };
    const jam::String description   { dap::getExceptionDescription (model.getParameters().load<int64_t> (model.exceptionTag, Id::exceptionCode), model.getParameters().load<int64_t> (model.exceptionTag, Id::exceptionAddress)) };
    const std::uint32_t threadId { session.getEventThreadSystemId() };

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::exceptionStopped, exceptionName, description, threadId);
#endif

    messages.add (dap::getExceptionStoppedEvent (exceptionName, description, threadId));
    messages.add (dap::getExceptionOutputEvent (exceptionName, description));

    return messages;
}

jam::Strings StopManager::resumeAfterInitialBreak()
{
    jam::Strings messages;

    messages.addArray (breakpointManager.onReload());

    const jam::String program { model.getParameters().getText (model.sessionTag, Id::program) };
    const bool isLaunchSession { program.isNotEmpty() };

    if (isLaunchSession)
        messages.add (dap::getProcessEvent (program, static_cast<std::uint32_t> (model.getParameters().load<int64_t> (model.sessionTag, Id::targetProcessId)), Id::launch));

    const std::uint32_t threadId { session.getEventThreadSystemId() };

    resumeExecution();

    jam::String json;

    dap::appendEvent (json, Id::thread, [threadId] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::reason);
        jam::JsonWriter::appendString (body, Id::started);
        jam::JsonWriter::appendKey (body, Id::threadId);
        jam::String::appendDecimal (body, static_cast<int64_t> (threadId));
    });

    messages.add (json);

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::initialBreakResumed);
#endif

    return messages;
}

void StopManager::resumeExecution()
{
    variableManager.resetVariablesState();
    model.storeValue (model.sessionTag, Id::stopReason, static_cast<int> (StopReason::none));
    session.resume();
    model.storeValue (model.sessionTag, Id::executionState, static_cast<int> (ExecutionState::running));
}

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
