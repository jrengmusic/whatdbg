## files

```
@brief File and directory names whatdbg reads and writes.
```

+---------------------+-----------------------------------------+-------------------------------------------------+
| name                | value                                   | description                                     |
+=====================+=========================================+=================================================+
| whatdbgHelp         | `HELP.frame`                            | Rendered help text.                             |
| whatdbgTools        | `tools.json`                            | MCP tool definitions.                           |
| configDirectory     | `.config/whatdbg`                       | User configuration directory in home directory. |
| logFile             | `whatdbg.log`                           | Debug log file in configuration directory.      |
| liblldbDirectory    | `liblldb`                               | macOS sidecar directory.                        |
| liblldbBinary       | `liblldb.dylib`                         | macOS LLDB engine.                              |
| dbgengDirectory     | `dbgeng`                                | Windows sidecar directory.                      |
| dbgengBinary        | `dbgeng.dll`                            | Windows debug engine.                           |
| dbghelpBinary       | `dbghelp.dll`                           | Windows symbol handling.                        |
| dbgcoreBinary       | `dbgcore.dll`                           | Windows dump core.                              |
| symsrvBinary        | `symsrv.dll`                            | Windows symbol server client.                   |
| standardErrorPrefix | `whatdbg-stderr`                        | Start of the temporary stderr FIFO name.        |
| commFilePrefix      | `whatdbg-run-in-terminal`               | Start of the temporary launcher channel name.   |
| nullDevice          | `/dev/null`                             | Device that holds no data.                      |
| pipePrefix          | `\\\\.\\pipe\\whatdbg-`                 | Start of a Windows output pipe name.            |
| commPipePrefix      | `\\\\.\\pipe\\whatdbg-run-in-terminal-` | Start of the Windows launcher channel name.     |
+---------------------+-----------------------------------------+-------------------------------------------------+
