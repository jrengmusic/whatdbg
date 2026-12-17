#pragma once
#include <jam.h>
#include "BreakpointManager.h"
#include "VariableManager.h"
#include "../WHATDBGModel.h"

namespace debug
{
/*____________________________________________________________________________*/

/** Turns each stop of the target into DAP messages.
 *
 *  The session fires the stop events. The handlers that StopManager registers store the
 *  stop reason in the model, and most of them also store the execution state. onStop then
 *  runs the drain for the stored reason. A drain returns the DAP messages to send.
 */
class StopManager
{
public:
    /** Registers the stop drains and the stop event handlers.
     *
     *  @param newSession             Session that fires the stop events. Not owned.
     *  @param newBreakpointManager   Breakpoint registry that builds the breakpoint messages. Not owned.
     *  @param newVariableManager     Registry that resumeExecution resets. Not owned.
     */
    StopManager (Session& newSession, BreakpointManager& newBreakpointManager, VariableManager& newVariableManager);

    /** Runs the drain for the stored stop reason, and returns the DAP messages it builds.
     *
     *  Processor::process calls it on each pass of the engine context. A stop reason of none
     *  gives no messages. While a terminate deadline is set, the drain runs and its messages are dropped,
     *  so the client sees no stop for the kill.
     *
     *  @return DAP messages to send, in order. Empty when no drain runs.
     */
    jam::Strings onStop();

    /** Resets the variable references, clears the stop reason, resumes the target, and stores the running state. */
    void resumeExecution();

private:
    /** Adds the handlers of the session stop events. Each one stores the stop reason, so the drain runs later in onStop. */
    void registerEvents();

    /** Resumes the target after the initial break, when the client sent configurationDone.
     *
     *  Until then it keeps the stop reason, so the next pass tries again.
     */
    jam::Strings drainInitialBreak();

    /** Returns the stopped event of the breakpoint that the engine reported. */
    jam::Strings drainBreakpointHit();

    /** Returns the stopped event of a step and the changed breakpoint events. */
    jam::Strings drainStepCompleted();

    /** Returns the stopped event of a pause request. */
    jam::Strings drainPauseCompleted();

    /** Returns the breakpoint events that the loaded module causes, and resumes the target. The client sees no stop. */
    jam::Strings drainModuleLoaded();

    /** Resumes the target after the break-in that let a deferred request run. Returns no messages. */
    jam::Strings drainBreakIn();

    /** Returns the stopped event and the output event of an exception. */
    jam::Strings drainExceptionStopped();

    /** Resumes the target, and returns the events that start the session for the client.
     *
     *  The messages are the breakpoint events, the process event of a launch, and the thread event.
     *  It reads the event thread before the resume, because the target then runs.
     */
    jam::Strings resumeAfterInitialBreak();

    /** Maps each stop reason to its drain. A stop reason of none has no entry. */
    jam::Function::Map<StopReason, jam::Function::pointerCapacity, jam::Strings()> stops;

    Session& session;

    BreakpointManager& breakpointManager;

    VariableManager& variableManager;

    WHATDBGModel& model { *WHATDBGModel::getInstance() };

    JAM_DECLARE_NON_COPYABLE (StopManager)
};

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
