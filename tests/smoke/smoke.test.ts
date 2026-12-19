import { describe, expect, test } from "bun:test";
import * as path from "node:path";
import {
    DapClient,
    type DapMessage,
    exeSuffix,
    findMarkerLine,
    getLaunchArguments,
    initializeArguments,
    isWindows,
    platformName,
    resolveWhatdbgBinary,
    runScenario,
    terminalConsole,
} from "./dapClient";

const exitTimeoutMs = 10000;
const scenarioTimeoutMs = 30000;
const attachStartupWaitMs = 500;
const detachCheckDurationMs = 500;
const terminateCheckTimeoutMs = 5000;
const processPollIntervalMs = 100;
const sigkillSignal = 9;
const breakpointMarker = "SMOKE_BREAKPOINT_LINE";
const innerMarker = "SMOKE_INNER_LINE";
const emptyMarker = "SMOKE_EMPTY_LINE";
const moduleMarker = "SMOKE_MODULE_LINE";

const repoRoot = path.resolve (import.meta.dir, "../..");
const binaryPath = resolveWhatdbgBinary (repoRoot);
const buildDir = path.join (import.meta.dir, "build");
const baselineDir = path.join (import.meta.dir, "baseline", platformName);

const fixturePath = path.join (buildDir, `fixture${exeSuffix}`);
const fixtureWaitPath = path.join (buildDir, `fixture_wait${exeSuffix}`);
const fixtureCrashPath = path.join (buildDir, `fixture_crash${exeSuffix}`);
const fixtureLoadPath = path.join (buildDir, `fixture_load${exeSuffix}`);

const fixtureSourcePath = path.join (import.meta.dir, "fixture.cpp");
const waitSourcePath = path.join (import.meta.dir, "fixture_wait.cpp");
const moduleSourcePath = path.join (import.meta.dir, "fixture_module.cpp");

const breakpointLine = findMarkerLine (fixtureSourcePath, breakpointMarker);
const innerLine = findMarkerLine (fixtureSourcePath, innerMarker);
const emptyLine = findMarkerLine (fixtureSourcePath, emptyMarker);
const waitLine = findMarkerLine (waitSourcePath, breakpointMarker);
const moduleLine = findMarkerLine (moduleSourcePath, moduleMarker);

interface DapVariable
{
    name: string;
    value: string;
    variablesReference: number;
}

interface DapStackFrame
{
    id: number;
    name: string;
}

interface DapScope
{
    variablesReference: number;
}

interface DapThread
{
    id: number;
}

interface DapBreakpoint
{
    verified: boolean;
}

function findVariable (variables: DapVariable[], variableName: string): DapVariable | undefined
{
    return variables.find ((variable) => variable.name === variableName);
}

function findDebuggeePid (client: DapClient): number | null
{
    for (const message of client.log)
    {
        if (message.type === "event" && message.event === "process")
        {
            const pid = message.body?.systemProcessId;

            if (typeof pid === "number")
            {
                return pid;
            }
        }
    }

    return null;
}

function isProcessAlive (processId: number): boolean
{
    try
    {
        process.kill (processId, 0);
        return true;
    }
    catch (error)
    {
        return (error as NodeJS.ErrnoException).code === "EPERM";
    }
}

function countZombies (parentPid: number): number
{
    const psResult = Bun.spawnSync (["ps", "-ax", "-o", "pid,ppid,stat"], {
        stdout: "pipe",
        stderr: "ignore",
    });
    const output = Buffer.from (psResult.stdout).toString ("utf8");
    let zombieCount = 0;

    for (const line of output.split (/\r?\n/))
    {
        const match = /^\s*(\d+)\s+(\d+)\s+(\S+)/.exec (line);

        if (match !== null)
        {
            const parentProcessId = Number.parseInt (match[2], 10);
            const processStat = match[3];

            if (parentProcessId === parentPid && processStat.startsWith ("Z"))
            {
                zombieCount += 1;
            }
        }
    }

    return zombieCount;
}

async function pollUntil (predicate: () => boolean, timeoutMs: number, intervalMs: number): Promise<boolean>
{
    const deadline = Date.now () + timeoutMs;

    while (Date.now () < deadline)
    {
        if (predicate ())
        {
            return true;
        }

        await Bun.sleep (intervalMs);
    }

    return predicate ();
}

async function runToLaunched (client: DapClient, launchArguments: Record<string, unknown>): Promise<void>
{
    client.send ("initialize", initializeArguments);
    const initializeResponse = await client.waitForResponse ("initialize");
    expect (initializeResponse?.success).toBe (true);

    const initializedEvent = await client.waitForEvent ("initialized");
    expect (initializedEvent).not.toBeNull ();

    client.send ("launch", launchArguments);
    const launchResponse = await client.waitForResponse ("launch");
    expect (launchResponse?.success).toBe (true);

    client.send ("configurationDone", {});
    const configurationDoneResponse = await client.waitForResponse ("configurationDone");
    expect (configurationDoneResponse?.success).toBe (true);
}

async function runToStoppedBreakpoint (
    client: DapClient,
    launchArguments: Record<string, unknown>,
    sourcePath: string,
    line: number,
): Promise<DapMessage>
{
    client.send ("initialize", initializeArguments);
    const initializeResponse = await client.waitForResponse ("initialize");
    expect (initializeResponse?.success).toBe (true);

    const initializedEvent = await client.waitForEvent ("initialized");
    expect (initializedEvent).not.toBeNull ();

    client.send ("launch", launchArguments);
    const launchResponse = await client.waitForResponse ("launch");
    expect (launchResponse?.success).toBe (true);

    client.send ("setBreakpoints", {
        source: { path: sourcePath },
        breakpoints: [{ line }],
    });
    const setBreakpointsResponse = await client.waitForResponse ("setBreakpoints");
    expect (setBreakpointsResponse?.success).toBe (true);

    client.send ("configurationDone", {});
    const configurationDoneResponse = await client.waitForResponse ("configurationDone");
    expect (configurationDoneResponse?.success).toBe (true);

    const stoppedEvent = await client.waitForEvent ("stopped");
    expect (stoppedEvent).not.toBeNull ();
    expect (stoppedEvent?.body?.reason).toBe ("breakpoint");

    return stoppedEvent as DapMessage;
}

describe ("whatdbg DAP smoke", () =>
{
    test ("01_launch_bp_continue", async () =>
    {
        const { transcript, baselineText } = await runScenario ("01_launch_bp_continue", binaryPath, baselineDir, async (client) =>
        {
            await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);

            client.send ("threads", {});
            const threadsResponse = await client.waitForResponse ("threads");
            const threads = (threadsResponse?.body?.threads as DapThread[] | undefined) ?? [];
            expect (threads.length).toBeGreaterThanOrEqual (1);
            const threadId = threads[0].id;

            client.send ("stackTrace", { threadId });
            const stackTraceResponse = await client.waitForResponse ("stackTrace");
            const stackFrames = (stackTraceResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            expect (stackFrames.length).toBeGreaterThanOrEqual (1);

            client.send ("continue", { threadId });
            const continueResponse = await client.waitForResponse ("continue");
            expect (continueResponse?.success).toBe (true);

            const exitedEvent = await client.waitForEvent ("exited", exitTimeoutMs);
            expect (exitedEvent).not.toBeNull ();

            const terminatedEvent = await client.waitForEvent ("terminated", exitTimeoutMs);
            expect (terminatedEvent).not.toBeNull ();
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("02_attach", async () =>
    {
        const { transcript, baselineText } = await runScenario ("02_attach", binaryPath, baselineDir, async (client) =>
        {
            const waitProcess = Bun.spawn ([fixtureWaitPath], { stdout: "ignore", stderr: "ignore" });

            try
            {
                await Bun.sleep (attachStartupWaitMs);
                const pid = waitProcess.pid;
                expect (pid).toBeGreaterThan (0);

                client.send ("initialize", initializeArguments);
                const initializeResponse = await client.waitForResponse ("initialize");
                expect (initializeResponse?.success).toBe (true);

                const initializedEvent = await client.waitForEvent ("initialized");
                expect (initializedEvent).not.toBeNull ();

                client.send ("attach", { pid });
                const attachResponse = await client.waitForResponse ("attach");
                expect (attachResponse?.success).toBe (true);

                client.send ("configurationDone", {});
                const configurationDoneResponse = await client.waitForResponse ("configurationDone");
                expect (configurationDoneResponse?.success).toBe (true);

                const threadEvent = await client.waitForEvent ("thread");
                expect (threadEvent).not.toBeNull ();
                expect (threadEvent?.body?.reason).toBe ("started");

                client.send ("terminate", {});
                await client.waitForResponse ("terminate");
                await client.waitForEvent ("terminated");
            }
            finally
            {
                try
                {
                    waitProcess.kill (sigkillSignal);
                }
                catch
                {
                }
            }
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("03_step", async () =>
    {
        const { transcript, baselineText } = await runScenario ("03_step", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("next", { threadId });
            const nextResponse = await client.waitForResponse ("next");
            expect (nextResponse?.success).toBe (true);

            const stepEvent = await client.waitForEvent ("stopped");
            expect (stepEvent).not.toBeNull ();
            expect (stepEvent?.body?.reason).toBe ("step");

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            const exitedEvent = await client.waitForEvent ("exited", exitTimeoutMs);
            expect (exitedEvent).not.toBeNull ();
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("04_pause", async () =>
    {
        const { transcript, baselineText } = await runScenario ("04_pause", binaryPath, baselineDir, async (client) =>
        {
            await runToLaunched (client, getLaunchArguments (fixtureWaitPath));

            const threadEvent = await client.waitForEvent ("thread");
            expect (threadEvent?.body?.reason).toBe ("started");
            const threadId = threadEvent?.body?.threadId as number;

            client.send ("pause", { threadId });
            const pauseResponse = await client.waitForResponse ("pause");
            expect (pauseResponse?.success).toBe (true);

            const stoppedEvent = await client.waitForEvent ("stopped");
            expect (stoppedEvent).not.toBeNull ();
            expect (stoppedEvent?.body?.reason).toBe ("pause");

            client.send ("terminate", {});
            await client.waitForResponse ("terminate");
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("05_variables", async () =>
    {
        const { transcript, baselineText } = await runScenario ("05_variables", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("stackTrace", { threadId });
            const stackTraceResponse = await client.waitForResponse ("stackTrace");
            const stackFrames = (stackTraceResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            expect (stackFrames.length).toBeGreaterThanOrEqual (1);
            const frameId = stackFrames[0].id;

            client.send ("scopes", { frameId });
            const scopesResponse = await client.waitForResponse ("scopes");
            const scopes = (scopesResponse?.body?.scopes as DapScope[] | undefined) ?? [];
            expect (scopes.length).toBeGreaterThanOrEqual (1);
            const variablesReference = scopes[0].variablesReference;

            client.send ("variables", { variablesReference });
            const variablesResponse = await client.waitForResponse ("variables");
            expect (variablesResponse?.body).toBeDefined ();
            const variables = (variablesResponse?.body?.variables as DapVariable[] | undefined) ?? [];

            const nameVariable = findVariable (variables, "name");
            expect (nameVariable).toBeDefined ();
            expect (String (nameVariable?.value)).toContain ("whatdbg");

            const counterVariable = findVariable (variables, "counter");
            expect (counterVariable).toBeDefined ();
            expect (String (counterVariable?.value)).toContain ("42");

            const numbersVariable = findVariable (variables, "numbers");
            expect (numbersVariable).toBeDefined ();
            expect (String (numbersVariable?.value)).toContain ("size=");

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("06_evaluate", async () =>
    {
        const { transcript, baselineText } = await runScenario ("06_evaluate", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("stackTrace", { threadId });
            const stackTraceResponse = await client.waitForResponse ("stackTrace");
            const stackFrames = (stackTraceResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            const frameId = stackFrames[0].id;

            client.send ("evaluate", { expression: "1 + 2", frameId, context: "repl" });
            const sumResponse = await client.waitForResponse ("evaluate");
            expect (String (sumResponse?.body?.result)).toContain ("3");

            client.send ("evaluate", { expression: "*counterPtr", frameId, context: "repl" });
            const derefResponse = await client.waitForResponse ("evaluate");
            expect (String (derefResponse?.body?.result)).toContain ("42");

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("07_output", async () =>
    {
        const { transcript, baselineText } = await runScenario ("07_output", binaryPath, baselineDir, async (client) =>
        {
            await runToLaunched (client, getLaunchArguments (fixturePath));

            const exitedEvent = await client.waitForEvent ("exited", exitTimeoutMs);
            expect (exitedEvent).not.toBeNull ();

            let stdoutFound = false;
            let stderrFound = false;
            let exitedIndex: number | null = null;
            let stdoutIndex: number | null = null;
            let stderrIndex: number | null = null;

            for (let messageIndex = 0; messageIndex < client.log.length; ++messageIndex)
            {
                const message = client.log[messageIndex];

                if (exitedIndex === null && message.type === "event" && message.event === "exited")
                {
                    exitedIndex = messageIndex;
                }

                if (message.type === "event" && message.event === "output" && message.body !== undefined)
                {
                    const outputText = String (message.body.output);

                    if (outputText.includes ("BREAKPOINT_TARGET_A") && message.body.category === "stdout")
                    {
                        stdoutFound = true;
                        stdoutIndex = messageIndex;
                    }

                    if (outputText.includes ("BREAKPOINT_TARGET_B") && message.body.category === "stderr")
                    {
                        stderrFound = true;
                        stderrIndex = messageIndex;
                    }
                }
            }

            expect (stdoutFound).toBe (true);
            expect (stderrFound).toBe (true);
            expect (stdoutIndex).not.toBeNull ();
            expect (stderrIndex).not.toBeNull ();
            expect (exitedIndex).not.toBeNull ();
            expect (stdoutIndex as number).toBeLessThan (exitedIndex as number);
            expect (stderrIndex as number).toBeLessThan (exitedIndex as number);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("08_crash", async () =>
    {
        const { transcript, baselineText } = await runScenario ("08_crash", binaryPath, baselineDir, async (client) =>
        {
            client.send ("initialize", initializeArguments);
            const initializeResponse = await client.waitForResponse ("initialize");
            expect (initializeResponse?.success).toBe (true);

            const initializedEvent = await client.waitForEvent ("initialized");
            expect (initializedEvent).not.toBeNull ();

            client.send ("launch", getLaunchArguments (fixtureCrashPath));
            const launchResponse = await client.waitForResponse ("launch");
            expect (launchResponse?.success).toBe (true);

            client.send ("configurationDone", {});
            const configurationDoneResponse = await client.waitForResponse ("configurationDone");
            expect (configurationDoneResponse?.success).toBe (true);

            const stoppedEvent = await client.waitForEvent ("stopped", exitTimeoutMs);
            expect (stoppedEvent).not.toBeNull ();
            expect (stoppedEvent?.body?.reason).toBe ("exception");
            const threadId = stoppedEvent?.body?.threadId as number;

            client.send ("exceptionInfo", { threadId });
            const exceptionInfoResponse = await client.waitForResponse ("exceptionInfo");
            expect (exceptionInfoResponse?.success).toBe (true);
            const expectedExceptionId = isWindows ? "ACCESS_VIOLATION" : "EXC_BAD_ACCESS";
            expect (String (exceptionInfoResponse?.body?.exceptionId)).toContain (expectedExceptionId);
            expect (exceptionInfoResponse?.body?.breakMode).toBe ("unhandled");

            client.send ("terminate", {});
            await client.waitForResponse ("terminate");
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("09_terminate_no_zombie", async () =>
    {
        const { transcript, baselineText } = await runScenario ("09_terminate_no_zombie", binaryPath, baselineDir, async (client) =>
        {
            await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);

            const debuggeePid = findDebuggeePid (client);
            expect (debuggeePid).not.toBeNull ();

            const zombieCountBefore = isWindows ? 0 : countZombies (client.process.pid);

            client.send ("terminate", {});
            const terminateResponse = await client.waitForResponse ("terminate");
            expect (terminateResponse?.success).toBe (true);

            const pidGone = await pollUntil (
                () => ! isProcessAlive (debuggeePid as number),
                terminateCheckTimeoutMs,
                processPollIntervalMs,
            );
            expect (pidGone).toBe (true);

            if (! isWindows)
            {
                const zombieCountAfter = countZombies (client.process.pid);
                expect (zombieCountAfter).toBeLessThanOrEqual (zombieCountBefore);
            }
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("10_disconnect_detach", async () =>
    {
        const { transcript, baselineText } = await runScenario ("10_disconnect_detach", binaryPath, baselineDir, async (client) =>
        {
            await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);

            const debuggeePid = findDebuggeePid (client);
            expect (debuggeePid).not.toBeNull ();

            try
            {
                client.send ("disconnect", {});
                const disconnectResponse = await client.waitForResponse ("disconnect");
                expect (disconnectResponse?.success).toBe (true);

                const diedDuringWait = await pollUntil (
                    () => ! isProcessAlive (debuggeePid as number),
                    detachCheckDurationMs,
                    processPollIntervalMs,
                );
                expect (diedDuringWait).toBe (false);
            }
            finally
            {
                if (debuggeePid !== null)
                {
                    try
                    {
                        process.kill (debuggeePid, sigkillSignal);
                    }
                    catch
                    {
                    }
                }
            }
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("11_step_in_out", async () =>
    {
        const { transcript, baselineText } = await runScenario ("11_step_in_out", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("next", { threadId });
            await client.waitForResponse ("next");
            const nextEvent = await client.waitForEvent ("stopped");
            expect (nextEvent?.body?.reason).toBe ("step");

            client.send ("stepIn", { threadId });
            await client.waitForResponse ("stepIn");
            const stepInEvent = await client.waitForEvent ("stopped");
            expect (stepInEvent?.body?.reason).toBe ("step");

            client.send ("stackTrace", { threadId });
            const stepInStackResponse = await client.waitForResponse ("stackTrace");
            const stepInFrames = (stepInStackResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            expect (String (stepInFrames[0]?.name)).toContain ("computeSum");

            client.send ("stepOut", { threadId });
            await client.waitForResponse ("stepOut");
            const stepOutEvent = await client.waitForEvent ("stopped");
            expect (stepOutEvent?.body?.reason).toBe ("step");

            client.send ("stackTrace", { threadId });
            const stepOutStackResponse = await client.waitForResponse ("stackTrace");
            const stepOutFrames = (stepOutStackResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            expect (String (stepOutFrames[0]?.name)).toContain ("main");

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("12_struct_children", async () =>
    {
        const { transcript, baselineText } = await runScenario ("12_struct_children", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("stackTrace", { threadId });
            const stackTraceResponse = await client.waitForResponse ("stackTrace");
            const stackFrames = (stackTraceResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            expect (stackFrames.length).toBeGreaterThanOrEqual (1);
            const frameId = stackFrames[0].id;

            client.send ("scopes", { frameId });
            const scopesResponse = await client.waitForResponse ("scopes");
            const scopes = (scopesResponse?.body?.scopes as DapScope[] | undefined) ?? [];
            expect (scopes.length).toBeGreaterThanOrEqual (1);
            const variablesReference = scopes[0].variablesReference;

            client.send ("variables", { variablesReference });
            const variablesResponse = await client.waitForResponse ("variables");
            expect (variablesResponse?.body).toBeDefined ();
            const variables = (variablesResponse?.body?.variables as DapVariable[] | undefined) ?? [];

            const pointVariable = findVariable (variables, "point");
            expect (pointVariable).toBeDefined ();
            expect (pointVariable?.variablesReference ?? 0).toBeGreaterThan (0);

            client.send ("variables", { variablesReference: pointVariable?.variablesReference });
            const childrenResponse = await client.waitForResponse ("variables");
            const children = (childrenResponse?.body?.variables as DapVariable[] | undefined) ?? [];

            const xVariable = findVariable (children, "x");
            expect (xVariable).toBeDefined ();
            expect (String (xVariable?.value)).toContain ("3");

            const yVariable = findVariable (children, "y");
            expect (yVariable).toBeDefined ();
            expect (String (yVariable?.value)).toContain ("4");

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("13_thread_frames", async () =>
    {
        const { transcript, baselineText } = await runScenario ("13_thread_frames", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const stoppedThreadId = stoppedEvent.body?.threadId as number;

            client.send ("threads", {});
            const threadsResponse = await client.waitForResponse ("threads");
            const threads = (threadsResponse?.body?.threads as DapThread[] | undefined) ?? [];
            expect (threads.length).toBeGreaterThanOrEqual (2);

            const otherThread = threads.find ((thread) => thread.id !== stoppedThreadId);
            expect (otherThread).toBeDefined ();

            client.send ("stackTrace", { threadId: otherThread?.id });
            const stackTraceResponse = await client.waitForResponse ("stackTrace");
            expect (stackTraceResponse?.success).toBe (true);
            const stackFrames = (stackTraceResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            expect (stackFrames.length).toBeGreaterThanOrEqual (1);
            const frameId = stackFrames[0].id;

            client.send ("scopes", { frameId });
            const scopesResponse = await client.waitForResponse ("scopes");
            expect (scopesResponse?.success).toBe (true);
            const scopes = (scopesResponse?.body?.scopes as DapScope[] | undefined) ?? [];
            const variablesReference = scopes[0].variablesReference;

            client.send ("variables", { variablesReference });
            const variablesResponse = await client.waitForResponse ("variables");
            expect (variablesResponse?.success).toBe (true);

            client.send ("continue", { threadId: stoppedThreadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("14_breakpoint_while_running", async () =>
    {
        const { transcript, baselineText } = await runScenario ("14_breakpoint_while_running", binaryPath, baselineDir, async (client) =>
        {
            await runToLaunched (client, getLaunchArguments (fixtureWaitPath));
            await client.waitForEvent ("thread");

            client.send ("setBreakpoints", {
                source: { path: waitSourcePath },
                breakpoints: [{ line: waitLine }],
            });
            const setBreakpointsResponse = await client.waitForResponse ("setBreakpoints");
            expect (setBreakpointsResponse?.success).toBe (true);

            const stoppedEvent = await client.waitForEvent ("stopped", exitTimeoutMs);
            expect (stoppedEvent?.body?.reason).toBe ("breakpoint");

            client.send ("terminate", {});
            await client.waitForResponse ("terminate");
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("15_breakpoint_remove_and_window", async () =>
    {
        const { transcript, baselineText } = await runScenario ("15_breakpoint_remove_and_window", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("setBreakpoints", {
                source: { path: fixtureSourcePath },
                breakpoints: [{ line: emptyLine }],
            });
            const windowResponse = await client.waitForResponse ("setBreakpoints");
            expect (windowResponse?.success).toBe (true);
            const windowBreakpoints = (windowResponse?.body?.breakpoints as DapBreakpoint[] | undefined) ?? [];
            expect (windowBreakpoints[0]?.verified).toBe (true);

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            const windowEvent = await client.waitForEvent ("stopped", exitTimeoutMs);
            expect (windowEvent?.body?.reason).toBe ("breakpoint");

            client.send ("setBreakpoints", {
                source: { path: fixtureSourcePath },
                breakpoints: [],
            });
            const removeResponse = await client.waitForResponse ("setBreakpoints");
            expect (removeResponse?.success).toBe (true);
            const remainingBreakpoints = (removeResponse?.body?.breakpoints as DapBreakpoint[] | undefined) ?? [];
            expect (remainingBreakpoints.length).toBe (0);

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("16_pause_continue_breakpoint", async () =>
    {
        const { transcript, baselineText } = await runScenario ("16_pause_continue_breakpoint", binaryPath, baselineDir, async (client) =>
        {
            await runToLaunched (client, getLaunchArguments (fixtureWaitPath));

            const threadEvent = await client.waitForEvent ("thread");
            const threadId = threadEvent?.body?.threadId as number;

            client.send ("pause", { threadId });
            await client.waitForResponse ("pause");
            const pauseEvent = await client.waitForEvent ("stopped");
            expect (pauseEvent?.body?.reason).toBe ("pause");

            client.send ("setBreakpoints", {
                source: { path: waitSourcePath },
                breakpoints: [{ line: waitLine }],
            });
            const setBreakpointsResponse = await client.waitForResponse ("setBreakpoints");
            expect (setBreakpointsResponse?.success).toBe (true);

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            const breakpointEvent = await client.waitForEvent ("stopped", exitTimeoutMs);
            expect (breakpointEvent?.body?.reason).toBe ("breakpoint");

            client.send ("terminate", {});
            await client.waitForResponse ("terminate");
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("17_evaluate_fail", async () =>
    {
        const { transcript, baselineText } = await runScenario ("17_evaluate_fail", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, breakpointLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("stackTrace", { threadId });
            const stackTraceResponse = await client.waitForResponse ("stackTrace");
            const stackFrames = (stackTraceResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            const frameId = stackFrames[0].id;

            client.send ("evaluate", { expression: "notAVariable", frameId, context: "repl" });
            const evaluateResponse = await client.waitForResponse ("evaluate");
            expect (evaluateResponse?.success).toBe (false);
            expect (String (evaluateResponse?.message)).toContain ("Could not evaluate");

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("18_inner_frame", async () =>
    {
        const { transcript, baselineText } = await runScenario ("18_inner_frame", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (client, getLaunchArguments (fixturePath), fixtureSourcePath, innerLine);
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("stackTrace", { threadId });
            const stackTraceResponse = await client.waitForResponse ("stackTrace");
            const stackFrames = (stackTraceResponse?.body?.stackFrames as DapStackFrame[] | undefined) ?? [];
            expect (stackFrames.length).toBeGreaterThanOrEqual (2);
            expect (String (stackFrames[0]?.name)).toContain ("computeSum");
            expect (String (stackFrames[1]?.name)).toContain ("main");
            const outerFrameId = stackFrames[1].id;

            client.send ("scopes", { frameId: outerFrameId });
            const scopesResponse = await client.waitForResponse ("scopes");
            const scopes = (scopesResponse?.body?.scopes as DapScope[] | undefined) ?? [];
            const variablesReference = scopes[0].variablesReference;

            client.send ("variables", { variablesReference });
            const variablesResponse = await client.waitForResponse ("variables");
            const variables = (variablesResponse?.body?.variables as DapVariable[] | undefined) ?? [];
            const counterVariable = findVariable (variables, "counter");
            expect (counterVariable).toBeDefined ();
            expect (String (counterVariable?.value)).toContain ("42");

            client.send ("evaluate", { expression: "counter", frameId: outerFrameId, context: "repl" });
            const evaluateResponse = await client.waitForResponse ("evaluate");
            expect (String (evaluateResponse?.body?.result)).toContain ("42");

            client.send ("setBreakpoints", {
                source: { path: fixtureSourcePath },
                breakpoints: [],
            });
            const removeResponse = await client.waitForResponse ("setBreakpoints");
            expect (removeResponse?.success).toBe (true);

            client.send ("continue", { threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("19_configuration_done_order", async () =>
    {
        const { transcript, baselineText } = await runScenario ("19_configuration_done_order", binaryPath, baselineDir, async (client) =>
        {
            await runToLaunched (client, getLaunchArguments (fixturePath));

            await client.waitForEvent ("process");
            await client.waitForEvent ("thread");

            let configurationDoneIndex: number | null = null;
            let processIndex: number | null = null;
            let threadIndex: number | null = null;

            for (let messageIndex = 0; messageIndex < client.log.length; ++messageIndex)
            {
                const message = client.log[messageIndex];

                if (message.type === "response" && message.command === "configurationDone" && configurationDoneIndex === null)
                {
                    configurationDoneIndex = messageIndex;
                }
                else if (message.type === "event" && message.event === "process" && processIndex === null)
                {
                    processIndex = messageIndex;
                }
                else if (message.type === "event" && message.event === "thread" && threadIndex === null)
                {
                    threadIndex = messageIndex;
                }
            }

            expect (configurationDoneIndex).not.toBeNull ();
            expect (processIndex).not.toBeNull ();
            expect (threadIndex).not.toBeNull ();
            expect (configurationDoneIndex as number).toBeLessThan (processIndex as number);
            expect (processIndex as number).toBeLessThan (threadIndex as number);

            const exitedEvent = await client.waitForEvent ("exited", exitTimeoutMs);
            expect (exitedEvent).not.toBeNull ();
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("20_unknown_command", async () =>
    {
        const { transcript, baselineText } = await runScenario ("20_unknown_command", binaryPath, baselineDir, async (client) =>
        {
            client.send ("initialize", initializeArguments);
            const initializeResponse = await client.waitForResponse ("initialize");
            expect (initializeResponse?.success).toBe (true);

            const initializedEvent = await client.waitForEvent ("initialized");
            expect (initializedEvent).not.toBeNull ();

            client.send ("notACommand", {});
            const unknownResponse = await client.waitForResponse ("notACommand");
            expect (unknownResponse?.success).toBe (false);
            expect (unknownResponse?.message).toBe ("Unknown command");

            client.send ("disconnect", {});
            const disconnectResponse = await client.waitForResponse ("disconnect");
            expect (disconnectResponse?.success).toBe (true);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("21_pending_breakpoint", async () =>
    {
        const { transcript, baselineText } = await runScenario ("21_pending_breakpoint", binaryPath, baselineDir, async (client) =>
        {
            client.send ("initialize", initializeArguments);
            await client.waitForResponse ("initialize");
            await client.waitForEvent ("initialized");

            client.send ("launch", getLaunchArguments (fixtureLoadPath));
            const launchResponse = await client.waitForResponse ("launch");
            expect (launchResponse?.success).toBe (true);

            client.send ("setBreakpoints", {
                source: { path: moduleSourcePath },
                breakpoints: [{ line: moduleLine }],
            });
            const setBreakpointsResponse = await client.waitForResponse ("setBreakpoints");
            expect (setBreakpointsResponse?.success).toBe (true);
            const breakpoints = (setBreakpointsResponse?.body?.breakpoints as DapBreakpoint[] | undefined) ?? [];
            expect (breakpoints[0]?.verified).toBe (false);

            client.send ("configurationDone", {});
            await client.waitForResponse ("configurationDone");

            const breakpointEvent = await client.waitForEvent ("breakpoint", exitTimeoutMs);
            expect (breakpointEvent?.body?.reason).toBe ("changed");

            const stoppedEvent = await client.waitForEvent ("stopped", exitTimeoutMs);
            expect (stoppedEvent?.body?.reason).toBe ("breakpoint");

            client.send ("continue", { threadId: stoppedEvent?.body?.threadId });
            await client.waitForResponse ("continue");
            await client.waitForEvent ("exited", exitTimeoutMs);
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);

    test ("22_run_in_terminal", async () =>
    {
        const { transcript, baselineText } = await runScenario ("22_run_in_terminal", binaryPath, baselineDir, async (client) =>
        {
            const stoppedEvent = await runToStoppedBreakpoint (
                client,
                { program: fixturePath, console: terminalConsole },
                fixtureSourcePath,
                breakpointLine,
            );
            const threadId = stoppedEvent.body?.threadId as number;

            client.send ("continue", { threadId });
            const continueResponse = await client.waitForResponse ("continue");
            expect (continueResponse?.success).toBe (true);

            const exitedEvent = await client.waitForEvent ("exited", exitTimeoutMs);
            expect (exitedEvent).not.toBeNull ();

            const terminatedEvent = await client.waitForEvent ("terminated", exitTimeoutMs);
            expect (terminatedEvent).not.toBeNull ();
        });

        expect (transcript).toBe (baselineText);
    }, scenarioTimeoutMs);
});
