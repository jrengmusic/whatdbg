import * as fs from "node:fs";
import * as path from "node:path";

export const defaultTimeoutMs = 8000;
export const closeGracefulTimeoutMs = 3000;
export const pollIntervalMs = 20;
export const headlessConsole = "internalConsole";
export const terminalConsole = "integratedTerminal";
export const initializeArguments: Record<string, unknown> = {
    adapterID: "whatdbg-smoke",
    supportsRunInTerminalRequest: true,
};

export const isWindows = process.platform === "win32";
export const platformName = isWindows ? "windows" : "macos";
export const exeSuffix = isWindows ? ".exe" : "";

const headerSeparator = Buffer.from ("\r\n\r\n", "utf8");
const sigkillSignal = 9;

export interface DapMessage
{
    seq?: number;
    type: string;
    command?: string;
    event?: string;
    success?: boolean;
    message?: string;
    request_seq?: number;
    arguments?: Record<string, unknown>;
    body?: Record<string, unknown>;
}

interface MessageWaiter
{
    predicate: (message: DapMessage) => boolean;
    resolve: (message: DapMessage | null) => void;
    timer: ReturnType<typeof setTimeout>;
}

export function getLaunchArguments (program: string): Record<string, unknown>
{
    return { program, console: headlessConsole };
}

export function resolveWhatdbgBinary (repoRoot: string): string
{
    const envBinary = process.env.WHATDBG_BIN;

    if (envBinary !== undefined && envBinary.length > 0)
    {
        return envBinary;
    }

    const debugBinary = path.join (repoRoot, "Builds", "Debug", `whatdbg${exeSuffix}`);

    if (fs.existsSync (debugBinary))
    {
        return debugBinary;
    }

    const releaseBinary = path.join (repoRoot, "Builds", "Release", `whatdbg${exeSuffix}`);

    if (fs.existsSync (releaseBinary))
    {
        return releaseBinary;
    }

    const resolved = Bun.which ("whatdbg");

    if (resolved !== null)
    {
        return resolved;
    }

    throw new Error ("whatdbg binary not found");
}

export function findMarkerLine (sourcePath: string, marker: string): number
{
    const content = fs.readFileSync (sourcePath, "utf8");
    const lines = content.split (/\r?\n/);
    let foundLine: number | null = null;

    for (let index = 0; index < lines.length; ++index)
    {
        if (lines[index].includes (marker))
        {
            foundLine = index + 1;
        }
    }

    if (foundLine === null)
    {
        throw new Error (`breakpoint marker '${marker}' not found in ${sourcePath}`);
    }

    return foundLine;
}

function encodeFrame (body: Record<string, unknown>): Buffer
{
    const content = JSON.stringify (body);
    const byteLength = Buffer.byteLength (content, "utf8");
    return Buffer.from (`Content-Length: ${byteLength}\r\n\r\n${content}`, "utf8");
}

function extractFrame (buffer: Buffer): { message: DapMessage; remaining: Buffer } | null
{
    const headerEnd = buffer.indexOf (headerSeparator);

    if (headerEnd === -1)
    {
        return null;
    }

    const header = buffer.subarray (0, headerEnd).toString ("utf8");
    const lengthMatch = /Content-Length:\s*(\d+)/.exec (header);

    if (lengthMatch === null)
    {
        throw new Error (`malformed DAP header: ${header}`);
    }

    const length = Number.parseInt (lengthMatch[1], 10);
    const bodyStart = headerEnd + headerSeparator.length;
    const bodyEnd = bodyStart + length;

    if (buffer.length < bodyEnd)
    {
        return null;
    }

    const bodyText = buffer.subarray (bodyStart, bodyEnd).toString ("utf8");
    const remaining = buffer.subarray (bodyEnd);
    return { message: JSON.parse (bodyText) as DapMessage, remaining };
}

export class DapClient
{
    public readonly process: ReturnType<typeof Bun.spawn>;
    public terminal: ReturnType<typeof Bun.spawn> | null = null;
    public readonly messages: DapMessage[] = [];
    public readonly log: DapMessage[] = [];

    private buffer: Buffer = Buffer.alloc (0);
    private nextSeq = 1;
    private waiters: MessageWaiter[] = [];
    private closed = false;

    private constructor (binaryPath: string, extraArguments: string[])
    {
        this.process = Bun.spawn ([binaryPath, ...extraArguments], {
            stdin: "pipe",
            stdout: "pipe",
            stderr: "ignore",
        });

        void this.pumpStdout ();
    }

    public static spawn (binaryPath: string, extraArguments: string[] = []): DapClient
    {
        return new DapClient (binaryPath, extraArguments);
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
                    this.buffer = Buffer.concat ([this.buffer, Buffer.from (value)]);
                    this.drainMessages ();
                }
            }
        }
        finally
        {
            reader.releaseLock ();
            this.closed = true;

            const remainingWaiters = this.waiters.splice (0, this.waiters.length);

            for (const waiter of remainingWaiters)
            {
                clearTimeout (waiter.timer);
                waiter.resolve (null);
            }
        }
    }

    private drainMessages (): void
    {
        while (true)
        {
            const extracted = extractFrame (this.buffer);

            if (extracted === null)
            {
                return;
            }

            this.buffer = extracted.remaining;
            const { message } = extracted;

            if (message.type === "request" && message.command === "runInTerminal")
            {
                this.handleRunInTerminal (message);
            }
            else
            {
                this.log.push (message);
                const waiterIndex = this.waiters.findIndex ((waiter) => waiter.predicate (message));

                if (waiterIndex !== -1)
                {
                    const [waiter] = this.waiters.splice (waiterIndex, 1);
                    clearTimeout (waiter.timer);
                    waiter.resolve (message);
                }
                else
                {
                    this.messages.push (message);
                }
            }
        }
    }

    private handleRunInTerminal (request: DapMessage): void
    {
        const requestArguments = request.arguments ?? {};
        const args = (requestArguments.args as string[] | undefined) ?? [];
        const cwd = requestArguments.cwd as string | undefined;
        const env = requestArguments.env as Record<string, string> | undefined;

        this.terminal = Bun.spawn (args, {
            cwd,
            env,
            stdout: "ignore",
            stderr: "ignore",
        });

        const seq = this.nextSeq;
        this.nextSeq += 1;

        this.writeFrame ({
            seq,
            type: "response",
            request_seq: request.seq,
            success: true,
            command: "runInTerminal",
            body: { processId: this.terminal.pid },
        });
    }

    private writeFrame (body: Record<string, unknown>): void
    {
        const sink = this.process.stdin;

        if (sink !== undefined && typeof sink !== "number")
        {
            sink.write (encodeFrame (body));
            sink.flush ();
        }
    }

    public send (command: string, args: Record<string, unknown> = {}): number
    {
        const seq = this.nextSeq;
        this.nextSeq += 1;

        this.writeFrame ({
            seq,
            type: "request",
            command,
            arguments: args,
        });

        return seq;
    }

    public waitFor (predicate: (message: DapMessage) => boolean, timeoutMs = defaultTimeoutMs): Promise<DapMessage | null>
    {
        const existingIndex = this.messages.findIndex (predicate);

        if (existingIndex !== -1)
        {
            const [message] = this.messages.splice (existingIndex, 1);
            return Promise.resolve (message);
        }

        if (this.closed)
        {
            return Promise.resolve (null);
        }

        return new Promise<DapMessage | null> ((resolve) =>
        {
            const waiter: MessageWaiter = {
                predicate,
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

    public waitForResponse (command: string, timeoutMs = defaultTimeoutMs): Promise<DapMessage | null>
    {
        return this.waitFor ((message) => message.type === "response" && message.command === command, timeoutMs);
    }

    public waitForEvent (eventName: string, timeoutMs = defaultTimeoutMs): Promise<DapMessage | null>
    {
        return this.waitFor ((message) => message.type === "event" && message.event === eventName, timeoutMs);
    }

    public getTranscript (): string
    {
        const lines: string[] = [];

        for (const message of this.log)
        {
            if (message.type === "response")
            {
                let line = `response ${String (message.command)} ${String (message.success)}`;

                if (message.success === false)
                {
                    line += ` ${String (message.message)}`;
                }

                lines.push (line);
            }
            else if (message.type === "event" && message.event !== "output")
            {
                let line = `event ${String (message.event)}`;

                if (message.body !== undefined && message.body.reason !== undefined && message.body.reason !== null)
                {
                    line += ` ${String (message.body.reason)}`;
                }

                lines.push (line);
            }
        }

        return lines.length > 0 ? `${lines.join ("\n")}\n` : "";
    }

    public async close (): Promise<void>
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

        let graceTimer: ReturnType<typeof setTimeout> | undefined;

        const exitedInTime = await Promise.race ([
            this.process.exited.then (() => true),
            new Promise<boolean> ((resolve) =>
            {
                graceTimer = setTimeout (() => resolve (false), closeGracefulTimeoutMs);
            }),
        ]);

        if (graceTimer !== undefined)
        {
            clearTimeout (graceTimer);
        }

        if (! exitedInTime)
        {
            try
            {
                this.process.kill (sigkillSignal);
            }
            catch
            {
            }

            await this.process.exited;
        }

        if (this.terminal !== null)
        {
            try
            {
                this.terminal.kill (sigkillSignal);
            }
            catch
            {
            }
        }
    }
}

export async function runScenario (
    name: string,
    binaryPath: string,
    baselineDirectory: string,
    body: (client: DapClient) => Promise<void>,
): Promise<{ transcript: string; baselineText: string }>
{
    const client = DapClient.spawn (binaryPath);

    try
    {
        await body (client);
    }
    finally
    {
        await client.close ();
    }

    const transcript = client.getTranscript ();
    const baselinePath = path.join (baselineDirectory, `${name}.txt`);

    if (process.env.WHATDBG_RECORD === "1")
    {
        fs.mkdirSync (baselineDirectory, { recursive: true });
        fs.writeFileSync (baselinePath, transcript, "utf8");
        return { transcript, baselineText: transcript };
    }

    const baselineText = fs.readFileSync (baselinePath, "utf8").replace (/\r\n/g, "\n");
    return { transcript, baselineText };
}
