/*******************************************************************************
                        Codegen Annotated Source of Truth
————————————————————————————————————————————————————————————————————————————————

            ░░████████████░░████████████░░████████████░░████████████
            ░░████  ░░████░░████  ░░████░░████  ░░████    ░░████
            ░░████        ░░████  ░░████░░████            ░░████
            ░░████        ░░████████████░░████████████    ░░████
            ░░████        ░░████  ░░████        ░░████    ░░████
            ░░████  ░░████░░████  ░░████░░████  ░░████    ░░████
            ░░████████████░░████  ░░████░░████████████    ░░████

————————————————————————————————————————————————————————————————————————————————
                         FOR YOUR EYES ONLY, DO NOT EDIT
********************************************************************************/

/**
 * @file Identifiers.h
 * @brief whatdbg vocabulary.
 */

#pragma once

namespace Id
{
/*_____________________________________________________________________________*/

/** @brief whatdbg vocabulary — the Model names, the engine events, and the words of the Debug Adapter Protocol. */

extern const jam::Identifier accessViolation;
extern const jam::Identifier adapterExitCode;
extern const jam::Identifier adapterId;
extern const jam::Identifier allThreadsContinued;
extern const jam::Identifier allThreadsStopped;
extern const jam::Identifier args;
extern const jam::Identifier arguments;
extern const jam::Identifier arrayBoundsExceeded;
extern const jam::Identifier attach;
extern const jam::Identifier breakIn;
extern const jam::Identifier breakMode;
extern const jam::Identifier breakpoint;
extern const jam::Identifier breakpointEngineId;
extern const jam::Identifier breakpointException;
extern const jam::Identifier breakpointLocationFound;
extern const jam::Identifier breakpoints;
extern const jam::Identifier category;
extern const jam::Identifier changed;
extern const jam::Identifier column;
extern const jam::Identifier commFileOption;
extern const jam::Identifier configurationDone;
extern const jam::Identifier console;
extern const jam::Identifier context;
extern const jam::Identifier continueCommand;
extern const jam::Identifier cppException;
extern const jam::Identifier debugCreate;
extern const jam::Identifier didAttach;
extern const jam::Identifier disconnect;
extern const jam::Identifier dyldLibraryPath;
extern const jam::Identifier enabledValue;
extern const jam::Identifier error;
extern const jam::Identifier evaluate;
extern const jam::Identifier events;
extern const jam::Identifier exception;
extern const jam::Identifier exceptionAddress;
extern const jam::Identifier exceptionCode;
extern const jam::Identifier exceptionId;
extern const jam::Identifier exceptionInfo;
extern const jam::Identifier executionState;
extern const jam::Identifier exitCode;
extern const jam::Identifier exited;
extern const jam::Identifier expensive;
extern const jam::Identifier expression;
extern const jam::Identifier external;
extern const jam::Identifier externalTerminal;
extern const jam::Identifier floatDenormalOperand;
extern const jam::Identifier floatDivideByZero;
extern const jam::Identifier floatInexactResult;
extern const jam::Identifier floatInvalidOperation;
extern const jam::Identifier floatOverflow;
extern const jam::Identifier floatStackCheck;
extern const jam::Identifier floatUnderflow;
extern const jam::Identifier frameId;
extern const jam::Identifier helpOption;
extern const jam::Identifier hitBreakpointIds;
extern const jam::Identifier hover;
extern const jam::Identifier illegalInstruction;
extern const jam::Identifier initialBreak;
extern const jam::Identifier initialize;
extern const jam::Identifier initialized;
extern const jam::Identifier integerDivideByZero;
extern const jam::Identifier integerOverflow;
extern const jam::Identifier integrated;
extern const jam::Identifier internalConsole;
extern const jam::Identifier invalidDisposition;
extern const jam::Identifier isBreakInPending;
extern const jam::Identifier isConfigurationDone;
extern const jam::Identifier isInputClosed;
extern const jam::Identifier isLocalProcess;
extern const jam::Identifier isMachException;
extern const jam::Identifier isPausePending;
extern const jam::Identifier isRunInTerminalSupported;
extern const jam::Identifier isRunning;
extern const jam::Identifier isStepPending;
extern const jam::Identifier kind;
extern const jam::Identifier launch;
extern const jam::Identifier launchSequenceNumber;
extern const jam::Identifier launchTargetOption;
extern const jam::Identifier leakDetector;
extern const jam::Identifier machArithmetic;
extern const jam::Identifier machBadAccess;
extern const jam::Identifier machBadInstruction;
extern const jam::Identifier machBreakpoint;
extern const jam::Identifier machCrash;
extern const jam::Identifier machEmulation;
extern const jam::Identifier machKernelSyscall;
extern const jam::Identifier machRpcAlert;
extern const jam::Identifier machSoftware;
extern const jam::Identifier machSyscall;
extern const jam::Identifier mcpOption;
extern const jam::Identifier moduleLoad;
extern const jam::Identifier msvcBuffer;
extern const jam::Identifier msvcCapacity;
extern const jam::Identifier msvcFirst;
extern const jam::Identifier msvcLast;
extern const jam::Identifier msvcPair;
extern const jam::Identifier msvcPointer;
extern const jam::Identifier msvcSize;
extern const jam::Identifier msvcStorage;
extern const jam::Identifier msvcValue;
extern const jam::Identifier next;
extern const jam::Identifier nextSequenceNumber;
extern const jam::Identifier noDebugHeap;
extern const jam::Identifier noncontinuableException;
extern const jam::Identifier notStopped;
extern const jam::Identifier output;
extern const jam::Identifier pause;
extern const jam::Identifier pending;
extern const jam::Identifier pid;
extern const jam::Identifier prepare;
extern const jam::Identifier privilegedInstruction;
extern const jam::Identifier process;
extern const jam::Identifier processExitCode;
extern const jam::Identifier program;
extern const jam::Identifier reason;
extern const jam::Identifier reexecMarker;
extern const jam::Identifier releaseResources;
extern const jam::Identifier request;
extern const jam::Identifier requestSeq;
extern const jam::Identifier response;
extern const jam::Identifier result;
extern const jam::Identifier runInTerminal;
extern const jam::Identifier running;
extern const jam::Identifier scopes;
extern const jam::Identifier seq;
extern const jam::Identifier session;
extern const jam::Identifier setBreakpoints;
extern const jam::Identifier shouldTerminateOnExit;
extern const jam::Identifier signalAbort;
extern const jam::Identifier signalAlarm;
extern const jam::Identifier signalHangup;
extern const jam::Identifier signalInterrupt;
extern const jam::Identifier signalKill;
extern const jam::Identifier signalPipe;
extern const jam::Identifier signalQuit;
extern const jam::Identifier signalTerminate;
extern const jam::Identifier stackFrames;
extern const jam::Identifier stackOverflow;
extern const jam::Identifier stackTrace;
extern const jam::Identifier standardError;
extern const jam::Identifier standardOutput;
extern const jam::Identifier started;
extern const jam::Identifier startMethod;
extern const jam::Identifier step;
extern const jam::Identifier stepIn;
extern const jam::Identifier stepOut;
extern const jam::Identifier stopped;
extern const jam::Identifier stopReason;
extern const jam::Identifier storage;
extern const jam::Identifier success;
extern const jam::Identifier supportsConfigurationDoneRequest;
extern const jam::Identifier supportsEvaluateForHovers;
extern const jam::Identifier supportsExceptionInfoRequest;
extern const jam::Identifier supportsRunInTerminalRequest;
extern const jam::Identifier supportsTerminateRequest;
extern const jam::Identifier supportTerminateDebuggee;
extern const jam::Identifier systemProcessId;
extern const jam::Identifier targetProcessId;
extern const jam::Identifier terminate;
extern const jam::Identifier terminated;
extern const jam::Identifier terminateDeadlineMs;
extern const jam::Identifier terminateDebuggee;
extern const jam::Identifier thread;
extern const jam::Identifier threadId;
extern const jam::Identifier threads;
extern const jam::Identifier timeoutMs;
extern const jam::Identifier totalFrames;
extern const jam::Identifier unhandled;
extern const jam::Identifier variables;
extern const jam::Identifier variablesReference;
extern const jam::Identifier verified;
extern const jam::Identifier virtualTable;
extern const jam::Identifier whatdbg;

/**______________________________END OF NAMESPACE______________________________*/
}// namespace Id
