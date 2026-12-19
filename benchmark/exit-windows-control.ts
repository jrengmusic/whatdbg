const limitMs = 120000;
const settleMs = 5000;

const programPath = Bun.argv[2];
const programRoot = Bun.argv[3];

if (programPath === undefined || programRoot === undefined)
{
    throw new Error ("usage: bun benchmark/exit-windows-control.ts <programPath> <programRoot>");
}

const target = Bun.spawn ([programPath], {
    cwd: programRoot,
    stdout: "ignore",
    stderr: "ignore",
});

const processId = target.pid;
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

let timer: ReturnType<typeof setTimeout> | undefined;

const exitedInTime = await Promise.race ([
    target.exited.then (() => true),
    new Promise<boolean> ((resolve) =>
    {
        timer = setTimeout (() => resolve (false), limitMs);
    }),
]);

if (timer !== undefined)
{
    clearTimeout (timer);
}

if (! exitedInTime)
{
    throw new Error ("target did not exit");
}
