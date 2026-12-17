/** @file WHATDBGModel.cpp
 *  @brief Creates the session row and the exception row, and their parameters.
 */

#include "WHATDBGModel.h"
#include "debug/State.h"

WHATDBGModel::WHATDBGModel()
    : jam::Model (jam::Identifier::toType (Id::whatdbg))
{
    addInt (sessionTag, Id::executionState, static_cast<int> (debug::ExecutionState::idle));
    addInt (sessionTag, Id::stopReason, static_cast<int> (debug::StopReason::none));
    addInt (sessionTag, Id::processExitCode, 0);
    addInt64 (sessionTag, Id::targetProcessId, 0);
    addInt64 (sessionTag, Id::terminateDeadlineMs, 0);
    addInt (sessionTag, Id::isRunning, 1);
    addInt (sessionTag, Id::shouldTerminateOnExit, 0);
    addInt (sessionTag, Id::isConfigurationDone, 0);
    addInt (sessionTag, Id::isStepPending, 0);
    addInt (sessionTag, Id::isPausePending, 0);
    addInt (sessionTag, Id::isBreakInPending, 0);
    addInt (sessionTag, Id::isRunInTerminalSupported, 0);
    addInt (sessionTag, Id::isInputClosed, 0);
    addInt (sessionTag, Id::launchSequenceNumber, 0);
    addInt (sessionTag, Id::breakpointEngineId, 0);
    addInt (sessionTag, Id::nextSequenceNumber, 1);
    addInt (sessionTag, Id::adapterExitCode, 0);
    addText (sessionTag, Id::program, {});
    addText (sessionTag, Id::moduleLoad, {});
    addInt64 (exceptionTag, Id::exceptionCode, 0);
    addInt64 (exceptionTag, Id::exceptionAddress, 0);
    addInt (exceptionTag, Id::isMachException, 0);

    stopAutoFlush();
}
