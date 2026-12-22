# Project Info

## index

+--------------+----------------------------------------------+
| alias        | symbol                                       |
+==============+==============================================+
| @char        | const char* const                            |
| @module-path | ${CMAKE_CURRENT_SOURCE_DIR}/../jam           |
| @source      | ${CMAKE_CURRENT_SOURCE_DIR}/Source           |
| @generated   | ${CMAKE_CURRENT_SOURCE_DIR}/Source/generated |
+--------------+----------------------------------------------+

## root

+------+--------------+--------------------+
| name | value        | description        |
+======+==============+====================+
| jam  | @module-path | JAM framework root |
+------+--------------+--------------------+

## project info

```
@brief Project metadata — the ProjectInfo namespace, generated.

Every field is a complete literal; nothing downstream derives, concatenates, or restates a value.
```

+------------------+-------+--------------------------------------------------+-----------+--------------------------+
| name             | type  | value                                            | format    | description              |
+==================+=======+==================================================+===========+==========================+
| projectName      | @char | whatdbg                                          | toLiteral | Product name.            |
| companyName      | @char | JRENG                                            | toLiteral | Company name.            |
| legalCompanyName | @char | Jubilant Research of Eclectic Novelty Generation | toLiteral | Full legal company name. |
| versionString    | @char | 0.0.1                                            | toLiteral | Product version string.  |
+------------------+-------+--------------------------------------------------+-----------+--------------------------+

## cmake

+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| key                         | value                                                                | description                                  |
+=============================+======================================================================+==============================================+
| projectDescription          | DAP adapter for Windows DbgEng / macOS liblldb                       | Project description, single line             |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| minimumVersion              | 3.25                                                                 | CMake minimum version                        |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| cxxStandard                 | 17                                                                   | C++ language standard                        |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| deploymentTarget            | `12.0`                                                               | Minimum macOS deployment target              |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| architecture                | ${CAST_HOST_PROCESSOR}                                               | macOS architectures                          |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| msvcRuntime                 | `MultiThreaded$<$<CONFIG:Debug>:Debug>`                              | MSVC runtime library selection               |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| modulePath                  | @module-path                                                         | User module root                             |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| installDirectory            | $<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin | Installed binary directory                   |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| bundleIdentifier            | com.jrengmusic.whatdbg                                               | Bundle identifier                            |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| targetName                  | whatdbg                                                              | CMake target name                            |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| productName                 | whatdbg                                                              | Product name                                 |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| interproceduralOptimization | ON                                                                   | Link-time optimization of the program target |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| compileJobMemory            | 1280                                                                 | Compile pool RAM per job, MiB                |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| repository                  | jrengmusic/whatdbg                                                   | GitHub repository of the release             |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| installerResourceDirectory  | ${CMAKE_SOURCE_DIR}/cast/installer/resources                         | Installer artwork directory                  |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| installDirectoryWindows     | $PROFILE\\.local\\bin                                                | Windows installer default directory          |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+
| liblldbManifest             | liblldb/cast/spell.md                                                | Manifest of the liblldb sidecar              |
+-----------------------------+----------------------------------------------------------------------+----------------------------------------------+

## modules

+--------------+----------------------------+------------------------------------------------------+-------------------------------------------------------------------------------------------------------+
| root         | name                       | dependencies                                         | description                                                                                           |
+==============+============================+======================================================+=======================================================================================================+
| @module-path | jam_core                   | Threads::Threads                                     | JAM Core                                                                                              |
| @module-path | jam_events                 | jam_core                                             | Clean-room MessageManager, Timer, MessageUpdater, ChangeBroadcaster, and IPC                          |
| @module-path | jam_data_structures        | jam_core jam_events                                  | Properties tree, lock-free Parameters, and the Model over both                                        |
| @module-path | jam_terminal               | jam_core jam_events jam_data_structures              | VT read-side engine, TTY, protocol vocabulary, keyboard encoding                                      |
| @module-path | jam_model_context_protocol | jam_core jam_events jam_data_structures jam_terminal | Model Context Protocol over stdio: newline framing, JSON Schema 2020-12 validation, server and client |
+--------------+----------------------------+------------------------------------------------------+-------------------------------------------------------------------------------------------------------+

## help modules

+--------------+-----------------------+-----------------------------------------------------------------------------------------------------------+--------------------------------------------------------------------------------------------------+
| root         | name                  | dependencies                                                                                              | description                                                                                      |
+==============+=======================+===========================================================================================================+==================================================================================================+
| @module-path | jam_document          | jam_core                                                                                                  | Universal line break and reflow (UAX #14)                                                        |
| @module-path | jam_markdown          | jam_core jam_document jam_web                                                                             | Clean-room native CommonMark + GFM markdown parsing and rendering                                |
| @module-path | jam_graphics          | jam_core jam_data_structures jam_events jam_style                                                         | Graphics utilities, blur, shadows, colours, fonts, mesh                                          |
| @module-path | jam_web               | jam_core                                                                                                  | HTML authored-subset and CSS Syntax Level 3 subset tokenizers and parsers                        |
| @module-path | jam_style             | jam_core                                                                                                  | JAM Style — colour, font, icon and metric ids                                                    |
| @module-path | jam_gui_basics        | jam_core jam_events jam_graphics jam_data_structures jam_style jam_document                               | GUI foundation — Component, Window, widgets and style                                            |
| @module-path | jam_mermaid_diagram   | jam_core jam_document jam_web                                                                             | Clean-room native mermaid diagram parsing over jam::Document producing the semantic Element tree |
| @module-path | jam_markdown_graphics | jam_core jam_document jam_graphics jam_gui_basics jam_markdown jam_mermaid_diagram jam_style jam_terminal | Markdown and mermaid materialisation, layout and view component                                  |
| @module-path | jam_tui               | jam_core jam_events jam_graphics jam_style jam_markdown jam_markdown_graphics jam_gui_basics jam_terminal | Terminal user interface components, painted through the terminal graphics context                |
+--------------+-----------------------+-----------------------------------------------------------------------------------------------------------+--------------------------------------------------------------------------------------------------+

## source glob

+---------+-----------+-------------------------------------+
| path    | extension | description                         |
+=========+===========+=====================================+
| @source | cpp       | Source .cpp files                   |
| @source | h         | Source headers, including generated |
+---------+-----------+-------------------------------------+

## macro

+------------------+---------------------------------------------------+-------------------------------------------------+
| name             | value                                             | description                                     |
+==================+===================================================+=================================================+
| win32LeanAndMean | `$<$<PLATFORM_ID:Windows>:WIN32_LEAN_AND_MEAN=1>` | Exclude rarely used Windows headers             |
| nominmax         | `$<$<PLATFORM_ID:Windows>:NOMINMAX=1>`            | No Windows min/max macros                       |
| win32Ie          | `$<$<PLATFORM_ID:Windows>:_WIN32_IE=0x0A00>`      | Windows IE platform version                     |
| haveFreetype     | HAVE_FREETYPE                                     | FreeType font backend, consumed by jam_graphics |
| haveUnistdH      | `$<$<NOT:$<PLATFORM_ID:Windows>>:HAVE_UNISTD_H>`  | POSIX unistd.h present, non-Windows             |
| debugConfig      | `$<$<CONFIG:Debug>:DEBUG=1;_DEBUG=1>`             | Enable JAM_DEBUG in Debug builds                |
| releaseConfig    | `$<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>`              | Disable assertions in Release builds            |
+------------------+---------------------------------------------------+-------------------------------------------------+

## include

+------------+-----------------------------------------------+-------------------------------------------+
| name       | value                                         | description                               |
+============+===============================================+===========================================+
| modulePath | @module-path                                  | User module root, for #include resolution |
| generated  | @generated                                    | Generated headers                         |
| lldb       | `${CMAKE_SOURCE_DIR}/Resources/macos/include` | LLDB SB API headers                       |
+------------+-----------------------------------------------+-------------------------------------------+

## help

+------------+-------------------------------+------------------------------------+
| name       | value                         | description                        |
+============+===============================+====================================+
| help       | Source/HELP.md                | Help document source               |
| styleSheet | ../jam/jam_tui/page/style.css | Stylesheet, embedded as BinaryData |
+------------+-------------------------------+------------------------------------+

## binary

+-------+-------------------+---------------------------------------+
| name  | value             | description                           |
+=======+===================+=======================================+
| tools | Source/tools.json | MCP tool list, embedded as BinaryData |
+-------+-------------------+---------------------------------------+

## sidecar

+---------+------------------------------------------------------------+-----------------------------------------------------------------------+------------------------------+
| name    | mac                                                        | win                                                                   | description                  |
+=========+============================================================+=======================================================================+==============================+
| liblldb | `Resources/macos/${CMAKE_OSX_ARCHITECTURES}/liblldb.dylib` |                                                                       | macOS LLDB engine            |
| dbgeng  |                                                            | `Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/dbgeng.dll`  | Windows debug engine         |
| dbghelp |                                                            | `Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/dbghelp.dll` | Windows symbol handling      |
| dbgcore |                                                            | `Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/dbgcore.dll` | Windows dump core            |
| symsrv  |                                                            | `Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/symsrv.dll`  | Windows symbol server client |
+---------+------------------------------------------------------------+-----------------------------------------------------------------------+------------------------------+

## help binary

+------+--------------------+----------------------------------+
| name | value              | description                      |
+======+====================+==================================+
| help | ${CAST_HELP_FILES} | Help documents BinaryData inputs |
+------+--------------------+----------------------------------+

## app binary

+--------+----------------------------------------------------------------+------------------------------------+
| name   | value                                                          | description                        |
+========+================================================================+====================================+
| binary | ${CAST_FRAME_FILES} ${CAST_BINARY_FILES} ${CAST_SIDECAR_FILES} | Application BinaryData input files |
+--------+----------------------------------------------------------------+------------------------------------+

## library

+----------+---------------------------------------------------------------------------------------------------------+------------------------+
| name     | value                                                                                                   | description            |
+==========+=========================================================================================================+========================+
| liblldb  | `$<$<PLATFORM_ID:Darwin>:${CMAKE_SOURCE_DIR}/Resources/macos/${CMAKE_OSX_ARCHITECTURES}/liblldb.dylib>` | macOS LLDB engine      |
| ole32    | `$<$<PLATFORM_ID:Windows>:ole32>`                                                                       | Windows COM runtime    |
| oleaut32 | `$<$<PLATFORM_ID:Windows>:oleaut32>`                                                                    | Windows COM automation |
+----------+---------------------------------------------------------------------------------------------------------+------------------------+

## toolchain

+----------+---------+----------------------------------------------------------------------------+
| argument | command | flag                                                                       |
+==========+=========+============================================================================+
|          | cmake   | -P liblldbBundle.cmake                                                     |
+----------+---------+----------------------------------------------------------------------------+
|          | cast    | ../jam/cast/spell.md                                                       |
+----------+---------+----------------------------------------------------------------------------+
|          | cmake   | -S . -B Builds/Release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCAST_SIGN=ON  |
+----------+---------+----------------------------------------------------------------------------+
|          | ninja   | -C Builds/Release                                                          |
+----------+---------+----------------------------------------------------------------------------+
|          | cmake   | -P gh.cmake                                                                |
+----------+---------+----------------------------------------------------------------------------+
| debug    | cmake   | -P liblldbBundle.cmake                                                     |
+----------+---------+----------------------------------------------------------------------------+
| debug    | cast    | ../jam/cast/spell.md                                                       |
+----------+---------+----------------------------------------------------------------------------+
| debug    | cmake   | -S . -B Builds/Debug -G Ninja -DCMAKE_BUILD_TYPE=Debug                     |
+----------+---------+----------------------------------------------------------------------------+
| debug    | ninja   | -C Builds/Debug                                                            |
+----------+---------+----------------------------------------------------------------------------+
| no-sign  | cmake   | -P liblldbBundle.cmake                                                     |
+----------+---------+----------------------------------------------------------------------------+
| no-sign  | cast    | ../jam/cast/spell.md                                                       |
+----------+---------+----------------------------------------------------------------------------+
| no-sign  | cmake   | -S . -B Builds/Release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCAST_SIGN=OFF |
+----------+---------+----------------------------------------------------------------------------+
| no-sign  | ninja   | -C Builds/Release                                                          |
+----------+---------+----------------------------------------------------------------------------+

## pack

+----------+----------------------------------+------------+-----------------------------------+
| name     | mac                              | win        | description                       |
+==========+==================================+============+===================================+
| folder   | ../Release                       | ../Release | Archive folder                    |
| format   | pkg                              | exe        | Archive format                    |
| platform | macOS ${CMAKE_OSX_ARCHITECTURES} | Windows    | Platform word in the archive name |
+----------+----------------------------------+------------+-----------------------------------+

## release notes

+--------------------------------------------------------------------------------------------------------------------------------------------------+
| note                                                                                                                                             |
+==================================================================================================================================================+
| Release lane: a signed macOS pkg and Windows x64 and arm64 installers, uploaded to the GitHub release.                                           |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| First cross-platform release. macOS support via liblldb sidecar, matching full Windows feature parity.                                           |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Launch & Attach** -- debug any process by launch or PID attach                                                                                 |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Breakpoints** -- deferred resolution, pending breakpoints, per-module symbol reload                                                            |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Stepping** -- source-level next, step in, step out                                                                                             |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Pause** -- break into a running target                                                                                                         |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Variable Inspection** -- full locals panel, struct/class expansion, pretty-printing for jam::String, std::string, std::unique_ptr, std::vector |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Expression Evaluation** -- C++ expressions in DAP REPL (member access, pointer dereference, casts, sizeof)                                     |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Multi-Thread** -- thread enumeration with names, per-thread stack trace and locals                                                             |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Debug Output Capture** -- OutputDebugString/DBG() forwarded to nvim-dap                                                                        |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Exception Surfacing** -- crash info with exception code, address, and name                                                                     |
+--------------------------------------------------------------------------------------------------------------------------------------------------+
| **Terminate / Disconnect** -- kill or detach cleanly                                                                                             |
+--------------------------------------------------------------------------------------------------------------------------------------------------+

## release

+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| name                    | mac                        | win            | clangCl    | stage  | description                                                                  |
+=========================+============================+================+============+========+==============================================================================+
| shadow                  |                            | /wd4456        |            |        | Lambda captures / declarations may shadow intentionally                      |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| unusedParameter         |                            | /wd4100        |            |        | Debug/template code may not use all parameters                               |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| floatToDoubleConversion |                            | /wd4244        |            |        | Conversions from a wide type to a narrow type, reported at /W4               |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| permissiveMinus         |                            | /permissive-   |            |        | Standards conformance matching clang                                         |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| rvalueCast              |                            | /Zc:rvalueCast |            |        | Off by default, not implied by /permissive- — needed for correct T deduction |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| warningLevel4           |                            | /W4            |            |        | Warning level 4                                                              |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| fullPathInPdb           |                            | /FC            |            |        | Full path in PDB, required for debugger source-line resolution               |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| optimization            | -O3                        | /O2            | /clang:-O3 |        | Full optimization                                                            |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| deadCodeStripping       | -dead_strip                | /OPT:REF       |            | linker | Strip unreferenced functions and data                                        |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| deadDylibStripping      | -Wl,-dead_strip_dylibs     |                |            | linker | Drop the libraries that no live code references.                             |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| exportedSymbols         | -Wl,-exported_symbol,_main |                |            | linker | Export the entry point only.                                                 |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+
| identicalCodeFolding    |                            | /OPT:ICF       |            | linker | Fold identical COMDATs                                                       |
+-------------------------+----------------------------+----------------+------------+--------+------------------------------------------------------------------------------+

## debug

+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| name                    | mac | win            | clangCl | stage | description                                                                  |
+=========================+=====+================+=========+=======+==============================================================================+
| shadow                  |     | /wd4456        |         |       | Lambda captures / declarations may shadow intentionally                      |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| unusedParameter         |     | /wd4100        |         |       | Debug/template code may not use all parameters                               |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| floatToDoubleConversion |     | /wd4244        |         |       | Conversions from a wide type to a narrow type, reported at /W4               |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| permissiveMinus         |     | /permissive-   |         |       | Standards conformance matching clang                                         |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| rvalueCast              |     | /Zc:rvalueCast |         |       | Off by default, not implied by /permissive- — needed for correct T deduction |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| warningLevel4           |     | /W4            |         |       | Warning level 4                                                              |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| fullPathInPdb           |     | /FC            |         |       | Full path in PDB, required for debugger source-line resolution               |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| optimization            | -O0 | /Od            |         |       | No optimization                                                              |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
| debugSymbols            | -g  |                | /Z7     |       | Debug symbols                                                                |
+-------------------------+-----+----------------+---------+-------+------------------------------------------------------------------------------+
