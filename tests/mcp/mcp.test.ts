import { describe, expect, test } from "bun:test";
import * as fs from "node:fs";
import * as path from "node:path";
import {
    exeSuffix,
    findMarkerLine,
    isWindows,
    platformName,
    resolveWhatdbgBinary,
} from "../smoke/dapClient";

const requestTimeoutMs = 60000;
const eventsTimeoutMs = 10000;
const terminateEventsTimeoutMs = 5000;
const unknownSessionTimeoutMs = 2000;
const shutdownExitTimeoutMs = 10000;
const childCleanupTimeoutMs = 2000;
const pollIntervalMs = 50;
const testTimeoutMs = 90000;
const sigkillSignal = 9;
const breakpointMarker = "SMOKE_BREAKPOINT_LINE";

const mcpMeta: Record<string, unknown> = {
    "io.modelcontextprotocol/protocolVersion": "2026-07-28",
    "io.modelcontextprotocol/clientCapabilities": {},
};

const repoRoot = path.resolve (import.meta.dir, "../..");
const whatdbgBinary = resolveWhatdbgBinary (repoRoot);
const buildDir = path.join (repoRoot, "tests", "smoke", "build");
const fixturePath = path.join (buildDir, `fixture${exeSuffix}`);
const fixtureWaitPath = path.join (buildDir, `fixture_wait${exeSuffix}`);
const fixtureSourcePath = path.join (repoRoot, "tests", "smoke", "fixture.cpp");
const baselinePath = path.join (import.meta.dir, "baseline", `${platformName}.txt`);
const breakpointLine = findMarkerLine (fixtureSourcePath, breakpointMarker);

interface McpContentEntry
{
    type?: string;
    text?: string;
}

interface McpToolResult
{
    isError?: boolean;
    content?: McpContentEntry[];
    structuredContent?: Record<string, unknown> | McpEventEntry[];
}

interface McpEventEntry
{
    event?: string;
    body?: Record<string, unknown>;
}

interface JsonRpcResponse
{
    id?: number;
    result?: McpToolResult;
    error?: Record<string, unknown>;
}

interface LineWaiter
{
    resolve: (line: string | null) => void;
    timer: ReturnType<typeof setTimeout>;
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

function listChildPids (parentPid: number): number[]
{
    const command = isWindows
        ? ["powershell", "-NoProfile", "-Command", `(Get-CimInstance Win32_Process -Filter "ParentProcessId=${parentPid}").ProcessId`]
        : ["pgrep", "-P", String (parentPid)];
    const result = Bun.spawnSync (command, {
        stdout: "pipe",
        stderr: "pipe",
    });
    const isNoMatchExit = ! isWindows && result.exitCode === 1;

    if (result.exitCode !== 0 && ! isNoMatchExit)
    {
        const stderrText = Buffer.from (result.stderr).toString ("utf8").trim ();
        throw new Error (`listChildPids failed (exit ${String (result.exitCode)}): ${stderrText}`);
    }

    const output = Buffer.from (result.stdout).toString ("utf8");
    const pids: number[] = [];

    for (const match of output.matchAll (/\d+/g))
    {
        pids.push (Number.parseInt (match[0], 10));
    }

    return pids;
}

async function waitForChildrenExit (childPids: number[], timeoutMs: number): Promise<boolean>
{
    const deadline = Date.now () + timeoutMs;

    while (Date.now () < deadline)
    {
        if (childPids.every ((pid) => ! isProcessAlive (pid)))
        {
            return true;
        }

        await Bun.sleep (pollIntervalMs);
    }

    return false;
}

function forceKillChildren (childPids: number[]): void
{
    for (const pid of childPids)
    {
        if (isProcessAlive (pid))
        {
            try
            {
                process.kill (pid, sigkillSignal);
            }
            catch
            {
            }
        }
    }
}

class McpTestClient
{
    public readonly process: ReturnType<typeof Bun.spawn>;
    private readonly lines: string[] = [];
    private readonly waiters: LineWaiter[] = [];
    private buffer = "";
    private nextId = 0;
    private closed = false;

    public constructor (binaryPath: string)
    {
        this.process = Bun.spawn ([binaryPath, "--mcp"], {
            stdin: "pipe",
            stdout: "pipe",
            stderr: "ignore",
        });

        void this.pumpStdout ();
    }

    private async pumpStdout (): Promise<void>
    {
        const stdout = this.process.stdout;

        if (stdout === undefined || typeof stdout === "number")
        {
            this.closed = true;
            return;
        }

        const reader = stdout.getReader ();
        const decoder = new TextDecoder ();

        try
        {
            while (true)
            {
                const { done, value } = await reader.read ();

                if (done)
                {
                    break;
                }

                if (value !== undefined && value.byteLength > 0)
                {
                    this.buffer += decoder.decode (value, { stream: true });
                    this.drainLines ();
                }
            }
        }
        finally
        {
            reader.releaseLock ();
            this.closed = true;

            const remaining = this.waiters.splice (0, this.waiters.length);

            for (const waiter of remaining)
            {
                clearTimeout (waiter.timer);
                waiter.resolve (null);
            }
        }
    }

    private drainLines (): void
    {
        while (true)
        {
            const newlineIndex = this.buffer.indexOf ("\n");

            if (newlineIndex === -1)
            {
                return;
            }

            const line = this.buffer.slice (0, newlineIndex).replace (/\r$/, "");
            this.buffer = this.buffer.slice (newlineIndex + 1);

            if (line.length > 0)
            {
                const waiter = this.waiters.shift ();

                if (waiter !== undefined)
                {
                    clearTimeout (waiter.timer);
                    waiter.resolve (line);
                }
                else
                {
                    this.lines.push (line);
                }
            }
        }
    }

    private readLine (timeoutMs: number): Promise<string | null>
    {
        const existing = this.lines.shift ();

        if (existing !== undefined)
        {
            return Promise.resolve (existing);
        }

        if (this.closed)
        {
            return Promise.resolve (null);
        }

        return new Promise<string | null> ((resolve) =>
        {
            const waiter: LineWaiter = {
                resolve,
                timer: setTimeout (() =>
                {
                    const index = this.waiters.indexOf (waiter);

                    if (index !== -1)
                    {
                        this.waiters.splice (index, 1);
                    }

                    resolve (null);
                }, timeoutMs),
            };

            this.waiters.push (waiter);
        });
    }

    public async callTool (name: string, args: Record<string, unknown>): Promise<McpToolResult>
    {
        this.nextId += 1;
        const payload = JSON.stringify ({
            jsonrpc: "2.0",
            id: this.nextId,
            method: "tools/call",
            params: {
                _meta: mcpMeta,
                name,
                arguments: args,
            },
        });

        const sink = this.process.stdin;

        if (sink !== undefined && typeof sink !== "number")
        {
            sink.write (`${payload}\n`);
            sink.flush ();
        }

        const responseLine = await this.readLine (requestTimeoutMs);
        expect (responseLine).not.toBeNull ();
        const response = JSON.parse (responseLine as string) as JsonRpcResponse;
        expect (response.result).toBeDefined ();
        return response.result as McpToolResult;
    }

    public async waitForEvents (session: string, expectedEvents: string[], timeoutMs: number): Promise<McpEventEntry[]>
    {
        const collected: McpEventEntry[] = [];
        const seen = new Set<string> ();
        const deadline = Date.now () + timeoutMs;

        const allSeen = (): boolean => expectedEvents.every ((name) => seen.has (name));

        while (! allSeen ())
        {
            const remaining = deadline - Date.now ();

            if (remaining <= 0)
            {
                break;
            }

            const result = await this.callTool ("events", {
                session,
                timeoutMs: Math.min (remaining, timeoutMs),
            });

            if (result.isError === true)
            {
                break;
            }

            if (Array.isArray (result.structuredContent))
            {
                for (const item of result.structuredContent)
                {
                    collected.push (item);

                    if (typeof item.event === "string")
                    {
                        seen.add (item.event);
                    }
                }
            }
        }

        return collected;
    }

    public async waitForUnknownSession (session: string, timeoutMs: number): Promise<McpToolResult>
    {
        const deadline = Date.now () + timeoutMs;
        let result = await this.callTool ("threads", { session });

        while (! isUnknownSessionError (result) && Date.now () < deadline)
        {
            await Bun.sleep (pollIntervalMs);
            result = await this.callTool ("threads", { session });
        }

        return result;
    }

    public async closeStdinAndWait (timeoutMs: number): Promise<number | null>
    {
        const sink = this.process.stdin;

        if (sink !== undefined && typeof sink !== "number")
        {
            try
            {
                sink.end ();
            }
            catch
            {
            }
        }

        let timer: ReturnType<typeof setTimeout> | undefined;

        const code = await Promise.race ([
            this.process.exited,
            new Promise<null> ((resolve) =>
            {
                timer = setTimeout (() => resolve (null), timeoutMs);
            }),
        ]);

        if (timer !== undefined)
        {
            clearTimeout (timer);
        }

        return code;
    }

    public forceKill (): void
    {
        try
        {
            this.process.kill (sigkillSignal);
        }
        catch
        {
        }
    }
}

function isUnknownSessionError (result: McpToolResult): boolean
{
    return result.isError === true
        && Array.isArray (result.content)
        && result.content.length > 0
        && typeof result.content[0].text === "string"
        && result.content[0].text.includes ("unknown session");
}

describe ("whatdbg MCP conformance", () =>
{
    test ("mcp session lifecycle matches baseline", async () =>
    {
        const client = new McpTestClient (whatdbgBinary);
        const childPids: number[] = [];

        try
        {
            const transcript: string[] = [];

            const launchResult = await client.callTool ("launch", { program: fixturePath });
            expect (launchResult.isError).not.toBe (true);
            const session1 = (launchResult.structuredContent as Record<string, unknown> | undefined)?.session;
            expect (typeof session1).toBe ("string");
            expect ((session1 as string).length).toBeGreaterThan (0);
            transcript.push ("launch ok");

            const breakpointsResult = await client.callTool ("setBreakpoints", {
                session: session1,
                source: { path: fixtureSourcePath },
                breakpoints: [{ line: breakpointLine }],
            });
            expect (breakpointsResult.isError).not.toBe (true);
            const breakpoints = (breakpointsResult.structuredContent as Record<string, unknown> | undefined)?.breakpoints as Array<{ verified?: boolean }> | undefined;
            expect (breakpoints?.[0]?.verified).toBe (true);
            transcript.push ("setBreakpoints ok");

            const configDoneResult = await client.callTool ("configurationDone", { session: session1 });
            expect (configDoneResult.isError).not.toBe (true);
            transcript.push ("configurationDone ok");

            const stopEvents = await client.waitForEvents (session1 as string, ["process", "thread", "stopped"], eventsTimeoutMs);
            let processIndex: number | null = null;
            let threadIndex: number | null = null;
            let stoppedIndex: number | null = null;

            for (let index = 0; index < stopEvents.length; ++index)
            {
                const item = stopEvents[index];

                if (processIndex === null && item.event === "process")
                {
                    processIndex = index;
                }
                else if (processIndex !== null && threadIndex === null && item.event === "thread")
                {
                    threadIndex = index;
                }
                else if (threadIndex !== null && stoppedIndex === null && item.event === "stopped" && item.body?.reason === "breakpoint")
                {
                    stoppedIndex = index;
                }
            }

            expect (processIndex).not.toBeNull ();
            expect (threadIndex).not.toBeNull ();
            expect (stoppedIndex).not.toBeNull ();
            transcript.push ("events ok process,thread,stopped(breakpoint)");

            const stackTraceResult = await client.callTool ("stackTrace", { session: session1 });
            expect (stackTraceResult.isError).not.toBe (true);
            const stackFrames = (stackTraceResult.structuredContent as Record<string, unknown> | undefined)?.stackFrames as unknown[] | undefined;
            expect (Array.isArray (stackFrames)).toBe (true);
            expect (stackFrames?.length ?? 0).toBeGreaterThanOrEqual (1);
            transcript.push ("stackTrace ok");

            const continueResult = await client.callTool ("continue", { session: session1 });
            expect (continueResult.isError).not.toBe (true);
            transcript.push ("continue ok");

            const exitEvents = await client.waitForEvents (session1 as string, ["exited", "terminated"], eventsTimeoutMs);
            let exitedIndex: number | null = null;
            let terminatedIndex: number | null = null;

            for (let index = 0; index < exitEvents.length; ++index)
            {
                const item = exitEvents[index];

                if (exitedIndex === null && item.event === "exited")
                {
                    exitedIndex = index;
                }
                else if (exitedIndex !== null && terminatedIndex === null && item.event === "terminated")
                {
                    terminatedIndex = index;
                }
            }

            expect (exitedIndex).not.toBeNull ();
            expect (terminatedIndex).not.toBeNull ();
            transcript.push ("events ok exited,terminated");

            const threadsAfterExit = await client.waitForUnknownSession (session1 as string, unknownSessionTimeoutMs);
            expect (isUnknownSessionError (threadsAfterExit)).toBe (true);
            transcript.push ("threads error unknown session");

            const launchWaitResult = await client.callTool ("launch", { program: fixtureWaitPath });
            expect (launchWaitResult.isError).not.toBe (true);
            const session2 = (launchWaitResult.structuredContent as Record<string, unknown> | undefined)?.session;
            expect (typeof session2).toBe ("string");
            expect ((session2 as string).length).toBeGreaterThan (0);

            const terminateResult = await client.callTool ("terminate", { session: session2 });
            expect (terminateResult.isError).not.toBe (true);
            await client.waitForEvents (session2 as string, ["terminated"], terminateEventsTimeoutMs);

            const threadsAfterTerminate = await client.waitForUnknownSession (session2 as string, unknownSessionTimeoutMs);
            expect (isUnknownSessionError (threadsAfterTerminate)).toBe (true);
            transcript.push ("terminate ok");

            const launchShutdownResult = await client.callTool ("launch", { program: fixtureWaitPath });
            expect (launchShutdownResult.isError).not.toBe (true);
            const session3 = (launchShutdownResult.structuredContent as Record<string, unknown> | undefined)?.session;
            expect (typeof session3).toBe ("string");
            expect ((session3 as string).length).toBeGreaterThan (0);

            for (const pid of listChildPids (client.process.pid))
            {
                childPids.push (pid);
            }

            expect (childPids.length).toBeGreaterThan (0);

            const exitCode = await client.closeStdinAndWait (shutdownExitTimeoutMs);
            expect (exitCode).toBe (0);

            const noChildrenRemain = await waitForChildrenExit (childPids, childCleanupTimeoutMs);
            expect (noChildrenRemain).toBe (true);

            transcript.push (`exit ${String (exitCode)}`);

            const expected = fs.readFileSync (baselinePath, "utf8").trimEnd ().split (/\r?\n/);
            expect (transcript).toEqual (expected);
        }
        finally
        {
            client.forceKill ();
            forceKillChildren (childPids);
        }
    }, testTimeoutMs);

    test ("disconnect terminateDebuggee exits child without events call", async () =>
    {
        const client = new McpTestClient (whatdbgBinary);
        const childPids: number[] = [];

        try
        {
            const launchResult = await client.callTool ("launch", { program: fixtureWaitPath });
            expect (launchResult.isError).not.toBe (true);
            const session = (launchResult.structuredContent as Record<string, unknown> | undefined)?.session;
            expect (typeof session).toBe ("string");
            expect ((session as string).length).toBeGreaterThan (0);

            const configDoneResult = await client.callTool ("configurationDone", { session });
            expect (configDoneResult.isError).not.toBe (true);

            for (const pid of listChildPids (client.process.pid))
            {
                childPids.push (pid);
            }

            expect (childPids.length).toBeGreaterThan (0);

            const disconnectResult = await client.callTool ("disconnect", { session, terminateDebuggee: true });
            expect (disconnectResult.isError).not.toBe (true);

            const noChildrenRemain = await waitForChildrenExit (childPids, terminateEventsTimeoutMs);
            expect (noChildrenRemain).toBe (true);

            const exitCode = await client.closeStdinAndWait (shutdownExitTimeoutMs);
            expect (exitCode).toBe (0);
        }
        finally
        {
            client.forceKill ();
            forceKillChildren (childPids);
        }
    }, testTimeoutMs);
});
