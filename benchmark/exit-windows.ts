import * as path from "node:path";
import {
    DapClient,
    initializeArguments,
    resolveWhatdbgBinary,
    terminalConsole,
} from "../tests/smoke/dapClient";

const limitMs = 120000;
const settleMs = 5000;
const pollIntervalMs = 50;

const programPath = Bun.argv[2];
const programRoot = Bun.argv[3];

if (programPath === undefined || programRoot === undefined)
{
    throw new Error ("usage: bun benchmark/exit-windows.ts <programPath> <programRoot>");
}

const repoRoot = path.resolve (import.meta.dir, "..");
const binaryPath = resolveWhatdbgBinary (repoRoot);
const client = DapClient.spawn (binaryPath);

let processId: number | null = null;

try
{
    client.send ("initialize", initializeArguments);
    const initializeResponse = await client.waitForResponse ("initialize", limitMs);

    if (initializeResponse === null || initializeResponse.success !== true)
    {
        throw new Error ("initialize failed");
    }

    const initializedEvent = await client.waitForEvent ("initialized", limitMs);

    if (initializedEvent === null)
    {
        throw new Error ("no initialized event");
    }

    client.send ("launch", {
        program: programPath,
        cwd: programRoot,
        console: terminalConsole,
        stopOnEntry: false,
    });
    const launchResponse = await client.waitForResponse ("launch", limitMs);

    if (launchResponse === null || launchResponse.success !== true)
    {
        throw new Error ("launch failed");
    }

    client.send ("configurationDone", {});
    const configDoneResponse = await client.waitForResponse ("configurationDone", limitMs);

    if (configDoneResponse === null || configDoneResponse.success !== true)
    {
        throw new Error ("configurationDone failed");
    }

    const processEvent = await client.waitForEvent ("process", limitMs);
    const rawProcessId = processEvent?.body?.systemProcessId;

    if (typeof rawProcessId !== "number")
    {
        throw new Error ("no process event");
    }

    processId = rawProcessId;
    await Bun.sleep (settleMs);

    const closeResult = Bun.spawnSync (["taskkill", "/PID", String (processId)], {
        stdout: "pipe",
        stderr: "pipe",
    });

    if (closeResult.exitCode !== 0)
    {
        const errorText = Buffer.from (closeResult.stderr).toString ("utf8");
        throw new Error (`taskkill failed: ${errorText}`);
    }

    const terminatedEvent = await client.waitForEvent ("terminated", limitMs);

    if (terminatedEvent === null)
    {
        throw new Error ("no terminated event");
    }
}
finally
{
    await client.close ();
}

const deadline = Date.now () + limitMs;
let targetGone = false;

while (Date.now () < deadline)
{
    const listResult = Bun.spawnSync (["tasklist", "/FI", `PID eq ${String (processId)}`, "/NH"], {
        stdout: "pipe",
        stderr: "ignore",
    });
    const output = Buffer.from (listResult.stdout).toString ("utf8");

    if (! output.includes (String (processId)))
    {
        targetGone = true;
        break;
    }

    await Bun.sleep (pollIntervalMs);
}

if (! targetGone)
{
    throw new Error ("target did not exit");
}
