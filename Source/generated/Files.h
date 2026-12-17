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
 * @file Files.h
 * @brief whatdbg's own file names, referenced by the program.
 */

#pragma once

namespace files
{
/*_____________________________________________________________________________*/

/** @brief File and directory names whatdbg reads and writes. */

extern const jam::Identifier whatdbgHelp;        ///< Rendered help text.
extern const jam::Identifier whatdbgTools;       ///< MCP tool definitions.
extern const jam::Identifier configDirectory;    ///< User configuration directory in home directory.
extern const jam::Identifier logFile;            ///< Debug log file in configuration directory.
extern const jam::Identifier liblldbDirectory;   ///< macOS sidecar directory.
extern const jam::Identifier liblldbBinary;      ///< macOS LLDB engine.
extern const jam::Identifier dbgengDirectory;    ///< Windows sidecar directory.
extern const jam::Identifier dbgengBinary;       ///< Windows debug engine.
extern const jam::Identifier dbghelpBinary;      ///< Windows symbol handling.
extern const jam::Identifier dbgcoreBinary;      ///< Windows dump core.
extern const jam::Identifier symsrvBinary;       ///< Windows symbol server client.
extern const jam::Identifier standardErrorPrefix;///< Start of the temporary stderr FIFO name.
extern const jam::Identifier commFilePrefix;     ///< Start of the temporary launcher channel name.
extern const jam::Identifier nullDevice;         ///< Device that holds no data.
extern const jam::Identifier pipePrefix;         ///< Start of a Windows output pipe name.
extern const jam::Identifier commPipePrefix;     ///< Start of the Windows launcher channel name.

/**______________________________END OF NAMESPACE______________________________*/
}// namespace files
