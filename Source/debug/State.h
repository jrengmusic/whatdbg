#pragma once
#include <jam.h>
#include "../generated/Generated.h"

namespace debug
{
/*____________________________________________________________________________*/

/** Coarse execution state of the debug target, stored in the executionState parameter.
 *
 *  The engine context writes the state. Processor reads it to decide whether to
 *  poll the engine and whether a command can run.
 */
enum class ExecutionState : int
{
    idle      = 0,  ///< No target attached. Initial state.
    launching = 1,  ///< launch or attach request sent; the first stop has not arrived yet.
    running   = 2,  ///< Target is executing. Resume/step have been issued.
    stopped   = 3,  ///< Target is paused at a breakpoint, step completion, or exception.
    exited    = 4   ///< Target process has exited.
};

/** Cause of the current stop, stored in the stopReason parameter.
 *
 *  StopManager::onStop reads stopReason and runs the drain for that value. The drains
 *  set it back to none when they run. drainInitialBreak does so only after
 *  configurationDone is set.
 *
 *  Writers, by value. StopManager stores each value in the handler of its event. Each
 *  entry names the code that fires that event.
 *  - none:         The default, and the value that the drains store.
 *  - initialBreak: StopManager initialBreak handler. Callbacks.cpp onBreakpoint while launching;
 *                  Session_mac onProcessStateStopped while launching; Processor::setAttachedState on macOS.
 *  - moduleLoad:   StopManager moduleLoad handler. Callbacks.cpp LoadModule, when no step is pending.
 *  - breakpoint:   StopManager breakpoint handler. Callbacks.cpp Breakpoint; Session_mac onBreakpointStop.
 *  - step:         StopManager step handler, only when stopReason is none. Session::pollEvents on Windows;
 *                  Session_mac onStepStop. Also the breakIn handler, when a step is pending.
 *  - pause:        StopManager pause handler. Callbacks.cpp onBreakpoint while isPausePending;
 *                  Session_mac onInterruptStop.
 *  - exception:    StopManager exception handler. Callbacks.cpp onBreakpoint and onUnknownException
 *                  (second chance); Session_mac onSignalStop and onExceptionStop.
 *  - breakIn:      StopManager breakIn handler, when no step is pending. Callbacks.cpp onBreakpoint while
 *                  isBreakInPending.
 */
enum class StopReason
{
    none,
    initialBreak,
    moduleLoad,
    breakpoint,
    step,
    pause,
    exception,
    breakIn
};

/** Dispatch map of the engine events, keyed by jam::Identifier.
 *
 *  Session fires an event with Session::events.get. Processor and StopManager register
 *  handlers with add. The payload of an event is one of the argument lists in the type.
 */
using Events = jam::Function::Map<jam::Identifier, jam::Function::pointerCapacity, void (), void (int), void (int, int), void (int64_t), void (int64_t, int64_t, int), void (const jam::String&), void (std::string_view)>;

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
