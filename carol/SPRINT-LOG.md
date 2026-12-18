# SPRINT-LOG.md
## whatdbg — Windows Host Abstraction Translator for dbgeng

**Project:** whatdbg  
**Repository:** https://github.com/jrengmusic/whatdbg  
**Started:** 2026-03-15

**Purpose:** Long-term context memory across sessions. Tracks completed work, technical debt, and unresolved issues. Written by PRIMARY agents only when ARCHITECT explicitly requests.

---

## 📖 Notation Reference

**[N]** = Sprint Number (e.g., `1`, `2`, `3`...)

**Sprint:** A discrete unit of work completed by one or more agents, ending with ARCHITECT approval ("done", "good", "commit")

---

## ⚠️ CRITICAL RULES

**AGENTS BUILD CODE FOR ARCHITECT TO TEST**
- Agents build/modify code ONLY when ARCHITECT explicitly requests
- ARCHITECT tests and provides feedback
- Agents wait for ARCHITECT approval before proceeding

**AGENTS NEVER RUN GIT COMMANDS**
- Write code changes without running git commands
- Agent runs git ONLY when user explicitly requests
- Never autonomous git operations
- **When committing:** Always stage ALL changes with `git add -A` before commit
  - ❌ DON'T selectively stage files (agents forget/miss files)
  - ✅ DO `git add -A` to capture every modified file

**SPRINT-LOG WRITTEN BY PRIMARY AGENTS ONLY**
- **COUNSELOR** or **SURGEON** write to SPRINT-LOG
- Only when user explicitly says: `"log sprint"`
- No intermediate summary files
- No automatic logging after every task
- Latest sprint at top, keep last 5 entries

**NAMING RULE (CODE VOCABULARY)**
- All identifiers must obey project-specific naming conventions (see NAMING-CONVENTION.md)
- Variable names: semantic + precise (not `temp`, `data`, `x`)
- Function names: verb-noun pattern (initRepository, detectCanonBranch)
- Struct fields: domain-specific terminology (not generic `value`, `item`, `entry`)
- Type names: PascalCase, clear intent (CanonBranchConfig, not BranchData)

**BEFORE CODING: ALWAYS SEARCH EXISTING PATTERNS**
- ❌ NEVER invent new states, enums, or utility functions without checking if they exist
- ✅ Always grep/search the codebase first for existing patterns
- ✅ Check types, constants, and error handling patterns before creating new ones
- **Methodology:** Read → Understand → Find SSOT → Use existing pattern

**TRUST THE LIBRARY, DON'T REINVENT**
- ❌ NEVER create custom helpers for things the library/framework already does
- ✅ Trust the library/framework - it's battle-tested

**FAIL-FAST RULE (CRITICAL)**
- ❌ NEVER silently ignore errors (no error suppression)
- ❌ NEVER use fallback values that mask failures
- ❌ NEVER return empty strings/zero values when operations fail
- ❌ NEVER use early returns
- ✅ ALWAYS check error returns explicitly
- ✅ ALWAYS return errors to caller or log + fail fast

**⚠️ NEVER REMOVE THESE RULES**
- Rules at top of SPRINT-LOG.md are immutable
- If rules need update: ADD new rules, don't erase old ones

---

## Quick Reference

### For Agents

**When user says:** `"log sprint"`

1. **Check:** Did I (PRIMARY agent) complete work this session?
2. **If YES:** Write sprint block to SPRINT-LOG.md (latest first)
3. **Include:** Files modified, changes made, alignment check, technical debt

### For User

**Activate PRIMARY:**
```
"@CAROL.md COUNSELOR: Rock 'n Roll"
"@CAROL.md SURGEON: Rock 'n Roll"
```

**Log completed work:**
```
"log sprint"
```

**Invoke subagent:**
```
"@oracle analyze this"
"@engineer scaffold that"
"@auditor verify this"
```

**Available Agents:**
- **PRIMARY:** COUNSELOR (domain specific strategic analysis), SURGEON (surgical precision problem solving)
- **Subagents:** Pathfinder, Oracle, Engineer, Auditor, Machinist, Librarian

---

<!-- SPRINT HISTORY STARTS BELOW -->
<!-- Latest sprint at top, oldest at bottom -->
<!-- Keep last 5 sprints, rotate older to git history -->

## SPRINT HISTORY

## Sprint 42: Stage 2 part B of `whatdbg`, the orders of the session, and the adversary audit ✅

**Date:** 2026-12-18
**Duration:** Not measured. Two sessions and one context compaction.
**Scope:** `jam/PLAN-jam-clean-room-juce.md` Stage 2 part B (Steps 13.1 and 17.1), the orders of ARCHITECT during the first session, then the 46 findings of `ADVERSARY-whatdbg-juce-free.md`. ARCHITECT, second session: *"FOCUS ON whatdbg and jam grand scheme only"*, *"fix audit findings in adherence to /contract"*, *"whatdbg conformance test, ensure no regression"*, *"comprehensive doxygen pass"*, *"/log commit and push"*, *"build permission granted"*, *"just run conformance test with lua"*.

### Agents Participated
- CONDUCTOR (first session): Steps 13.1 and 17.1, the orders, the adversary brief.
- ORACLE (adversary session): the audit, findings F1 to F46.
- CONDUCTOR (second session): the validation of each finding by read, the delegation, the validation of each return by read, the document fixes, the doxygen corrections, the conformance analysis, this log.
- Engineer (Claude Code agent, haiku): the fix batches E1 to E6, and the Lua suite runs.
- Housekeeper (`caroline --mcp`): the doxygen pass, git evidence, the table reads of `jam/index.md`.
- Instrumentalist (`caroline --mcp`): the `cast` builds of `whatdbg` and `caroline`, the scout run of `benchmark/smoke.md`.

### Key Decisions
- Ruling 28 (`PLAN-jam-clean-room-juce.md:746`), ARCHITECT: *"start now by wrapping up whatdbg (+mcp), caroline (restart), cast, tit, and so on"*
- ARCHITECT: *"fold into this sprint @../RFC-mcp-usage-guidance.md"*
- Ruling 27, ARCHITECT: *"what's aligned with contract? declarative tools.json no 4th args?"*
- Ruling 23, ARCHITECT: *"agents must need not read --help just to understand what, how, when to use it"*
- Ruling 30 (`TODO-jam-clean-room-juce.md:62`), ARCHITECT: *"WE HAVE ABANDON LUA FOR TESTING, FORBIDDEN"*. For this sprint only, ARCHITECT: *"just run conformance test with lua"*
- ARCHITECT: *"remove cast banner for config. cast is now part of jam. jam can only build with cast. no individual banner for each project, remove all"*
- ARCHITECT, for the build blockers: *"fix it"*
- ARCHITECT: *"change the banner format like this"*, with ` v0.0.1` after the last row of the art.
- ARCHITECT, the nvim report: *"libc++abi: terminating due to uncaught exception of type std::out_of_range: Attributes::get: absent key marker"*
- ARCHITECT: *"this whole sprint havent yet audited, i want adversary"*
- ARCHITECT, first session: *"NO FUCKING CAST, NO COMMIT"*. Second session: *"/log commit and push"*

### Files Modified
- `whatdbg/Source/tools.json` — member `instructions`; the tool descriptions; the parameter descriptions. F9 to F12: descriptions of `path` and `line`, `launch` without "stopped at entry", the replace and clear behaviour of `setBreakpoints`, optional `threadId` on `next`, `stepIn` and `stepOut`. 18 tools, no property without a description.
- `whatdbg/project-info.md` — configure banner row deleted; `installDirectory` (`:50`) is the platform path, no backticks; `clangCl` column in `## release` and `## debug`; `## cmake` column 2 is wider.
- `whatdbg/cast/cmake.cast` — configure banner deleted; the `list (REMOVE_ITEM …)` and `list (APPEND …)` lines and the `if(WIN32)` install block deleted; `clangCl` fence; `:::install:::` only.
- `whatdbg/cast/spell.md:79,81` — `@cmake:clangCl`.
- `whatdbg/CLAUDE.md` — duplicate `PrettyPrint.h` bullet deleted; Current State.
- `whatdbg/Source/Processor.cpp:514,522` — `runInTerminal` sends the working directory of the adapter when the launch has no `cwd`; `whatdbg/Source/dap/Types.h:187` — the `cwd` parameter line.
- `whatdbg/tests/mcp/run_mcp.lua:268-294` — the exit check covers only the child PIDs of the server.
- `whatdbg/.project` — written by the nvim state file writer (`~/.config/nvim/lua/core/project.lua:16`) from the new `Builds/Release` flags.
- `whatdbg/benchmark/smoke-report.md` — written by the scout run of `benchmark/smoke.md`.
- Deleted at the log: `ADVERSARY-whatdbg-juce-free.md` (Adversary Report read, Status `Reported`; adversary-writer `SKILL.md:52`) and `RFC-mcp-usage-guidance.md` (consumed by Step 17.1; `PLAN-jam-clean-room-juce.md:4`).
- `jam/cast/model_context_protocol.md` — row `instructions`; `toolUriPrefix` value `urn:jam:tool:`.
- `jam/jam_model_context_protocol/server/jam_ModelContextServer.{h,cpp}` — `discover` writes `instructions`; the constructor reads with `getChildByToken`; `listTools` writes straight to the stream; `applyValidMeta` with no bail-out; `FixedSizeFunction` callbacks; `Chars::slash` pointers; `mcp::Message::emptyObject`; doxygen of `addTools`.
- `jam/jam_model_context_protocol/client/jam_ModelContextClient.cpp` — `Chars::slash` pointer.
- `jam/cast/code.cast`, `jam/jam_core/system/jam_SystemStats.cpp` — banner format; F18 to F20.
- `jam/jam_markdown/document/jam_MarkdownWriter.{h,cpp}` — indented code block written as a fenced block; F22 to F28; doxygen.
- `jam/jam_markdown/document/jam_MarkdownDocument.h` — `minFenceLength` and `minThematicBreakLength`, with doxygen.
- `jam/jam_gui_basics/commands/jam_CommandManager.{h,cpp}`, `jam/jam_graphics/fonts/jam_Typeface.{h,cpp}`, `jam/jam_graphics/fonts/jam_Font.{h,cpp}`, `jam/cast/graphics.md` — build blockers; F29 to F41.
- `jam/jam_core/containers/jam_ByteFIFO.{h,cpp}` — a `jam::OutputStream` only; F21 part 2, the bound assert of `write (Callback&&)`; doxygen of `writePendingData`.
- `jam/jam_audio_devices/audio_io/jam_VirtualDevice.{h,cpp}`, `jam/jam_audio_devices/jam_audio_devices.{h,cpp}`, `jam/cast/audio_devices.md` (new), `jam/cast/spell.md` — `jam::AudioIODevice*`; F42 to F44; generated `Id::virtualDevice`.
- `jam/jam_tui/processor/jam_RunProcessor.h:260`, `jam/jam_tui/processor/jam_TerminalAppProcessor.h:79`, `caroline/Source/Processor.h:292` — `Id::virtualDevice.toStringView()`.
- `jam/index.md` — `module_lines` and `submodule_lines` recomputed.
- `jam/PLAN-jam-clean-room-juce.md`, `jam/TODO-jam-clean-room-juce.md` — grand scheme and tracker.
- `cast/cmake.cast` and `project-info.md` of `caroline`, `ggwp`, `ling`, `saw`, `scout`, `stamp`, `tit`, `eve/cygwinPTY`, `archetype/cli`, and `archetype/cli/init.cast` — configure banner and `banner` row deleted.
- Generated by `cast`: `whatdbg/CMakeLists.txt`, `caroline/CMakeLists.txt`, `jam/generated/jam_Banner.cmake`, `jam/generated/jam_ModelContextProtocol.h`, `jam/generated/jam_AudioDevices.{h,cpp}`.
- `whatdbg/ADVERSARY-cast-juce-free-part-a.md` (wrong subject) is gone.

### Alignment Check
- [x] BLESSED principles followed
- [x] NAMES.md adhered
- [x] MANIFESTO.md principles applied
- [ ] No `whatdbg` build compiles a `#if JUCE_MODULE_AVAILABLE_*` branch, and the Windows code is not compiled. This host is macOS.

### Problems Solved
- Step 13.1: `discover` writes member 5 `instructions` when the tools root holds it (`jam_ModelContextServer.cpp`). The row goes into `## Member` of `jam/cast/model_context_protocol.md` (grand scheme correction at `PLAN-jam-clean-room-juce.md:1014`).
- Step 17.1: the declared guidance is in `tools.json` (ruling 27). Both `cwd` descriptions read *"Sets the symbol and source search paths."*
- Orders: the configure banner leaves every project; the JAM banner stays. The version ` v0.0.1` follows the last row of the art. The nvim crash (*"Attributes::get: absent key marker"*) is gone: an indented code block is written as a fenced block.
- Adversary audit: 42 findings resolved. F21, F24, F30 and F32 resolved with a part rejected. Each verdict and its file:line were in the Adversary Report.
- F21: the finding had two parts. Part 1 (dead overload) is rejected: CONDUCTOR first accepted it, and the build then failed at `jam_StdioServer.h:99`, the caller that the finding said did not exist. The overload is back, word for word. Part 2 (no bound on the staged count) is resolved: `write (Callback&&)` asserts `numStaged >= 0 and numStaged <= numFree` before it adds the count (`jam_ByteFIFO.h:240`), as its siblings do (`jam_ByteFIFO.cpp:47`, `jam_ByteFIFO.h:202`).
- F6: the finding proposed `Function::pointerCapacity * 2`. The capacity is `sizeof (std::string_view)`, the size of the one capture.
- F46: cast writes a backticked value as a quoted string (`whatdbg/cast/cmake.cast:31` against the generated `CMakeLists.txt:46`). The backticked `installDirectory` gave eight CMake author warnings. The bare value, like `caroline/project-info.md:55`, gives none.
- F43: the deleted `virtualDeviceTypeName` had three more callers that `whatdbg` does not compile. The `caroline` build (ruling 24) found them.
- Doxygen: the Housekeeper patch of `jam_MarkdownWriter.h` put one block inside another and broke the build. It also wrote `juce::String` and `@param` for a template parameter in `jam_ModelContextServer.h`, a copied `@return` for `getLiteralCellText`, and a deleted constant name. CONDUCTOR corrected each line.

### Verification
- `cast cast/spell.md --no-sign` in `whatdbg`: no error, no compiler warning, no CMake warning.
- `cast cast/spell.md --no-sign` in `caroline`: no error, no warning.
- Lua suites, ARCHITECT's order, with `Builds/Release/whatdbg`: smoke `== SUMMARY == pass=22 fail=0`; the MCP suite prints `PASS` (transcript equal to `tests/mcp/baseline/macos.txt`).
- The first run gave smoke 21 of 22 and an MCP stop at `run_mcp.lua:279`, the same as the installed Sprint 41 binary. Both causes are now fixed:
  - Scenario 22: with no launch `cwd`, `runInTerminal` sent `"cwd": ""`, and Neovim refuses an empty `cwd` (`tests/smoke/dap_client.lua:90`). `Processor::launchInTerminal` now sends the working directory of the adapter when the launch has none (`Source/Processor.cpp:514,522`).
  - MCP: `pgrep -x whatdbg` matched every whatdbg process of the host, such as the `whatdbg --mcp` server of the CONDUCTOR session. The suite now records the child PIDs of its server before the exit, and checks only those (`tests/mcp/run_mcp.lua:268-294`).
- `run_smoke.lua` exits 0 when a scenario fails (`:90-103`), and `benchmark/smoke.sh` runs the installed binary. Thus the scout run of `benchmark/smoke.md` proves nothing about a new build.

### State for Continuation
- Stage 2 part A: the Windows build is open (`jam/TODO-jam-clean-room-juce.md` Step 17).
- Next: Stage 1 part H, `caroline` Step 13.2 (ruling 28, `PLAN-jam-clean-room-juce.md:746`).
- Open questions for ARCHITECT, carried from the first session: the source of the guidance text (grand scheme open question 2); the permission-dialog fact in `instructions` (open question 9); the draft sentences that the engineer deleted because no code line supported them ("C or C++"; "needs no install / safe for headless and scripted use"; "Use whatdbg in place of raw lldb…"; "A launched program waits at entry"; "After exited and terminated, the session handle is no longer valid"; "once" in `configurationDone`; "while the program is stopped" in `stackTrace`, `scopes`, `evaluate`; "member access, arithmetic and casts" and `type` in `evaluate`; "with an absolute path" in `setBreakpoints.source`; "or from an evaluate result" in `variables.variablesReference`); the text of Step 17.1 (open question 3).
- `benchmark/smoke-report.md` holds the scout run of `benchmark/smoke.md` of this sprint. `benchmark/smoke.sh` runs the installed binary, so the report measures the Sprint 41 binary.
- The `caroline` build (ruling 24) after the `ByteFIFO.h:240` assert did not run: the hook allows no second build in the new session. `whatdbg` compiles the same template through `jam::StdioServer`.
- `caroline/Source/Processor.h:292` is changed and not committed.
- The doxygen XML in `jam/docs/xml` is older than the header edits. `<leader>bd` writes it again.

### Debts Paid
- None

### Debts Deferred
- None
---
## Sprint 41: whatdbg without JUCE, on the clean-room JAM infrastructure ✅

**Date:** 2026-12-17, second and third audit closed on 2026-12-18
**Duration:** Not measured. One day, several sessions and context compactions.
**Scope:** `jam/PLAN-jam-clean-room-juce.md` Stage 0, Stage 1 (Steps 3.1 to 13) and Stage 2 (Steps 14 to 17), then the audit findings of the adversary brief. ARCHITECT: *"this sprint objective is whatdbg juce free. you test cast why?"*, *"project should never cherry pick module. it's messy. should have just include one header, convenient and familiar pattern."*, *"no magic strings allowed anywhere, currently there's a lot of violations, all strings must be declared with cast table, use Id or text for long messages"*, *"i want the banner showing for ALL BUILD at building. showing on console for debug build"*, *"not harcoded to project. this is from framework"*, *"WE HAVE ABANDON LUA FOR TESTING, FORBIDDEN"*.

### Agents Participated
- CONDUCTOR (main session): plan, delegation, validation of each return by read, document fixes, resolution of the findings, doxygen corrections, conformance runs, this log.
- Engineer (agy workers): the code steps, the three fix slices of the first audit, and the two fix batches of the second audit.
- ORACLE (adversary session, Gemini Web): first audit of the sprint, findings F1 to F102.
- Auditor (agy workers): second audit. Reports on `VariableManager.cpp`, `Session_mac.cpp`, `Processor.cpp`, `StopManager.cpp`, `BreakpointManager.cpp`, `debug/Session.cpp` from line 890, `Callbacks.cpp`, `Loader.cpp`, `ToolServer.cpp` and `Source/Session.cpp`.
- Auditor (Claude Code agents): third audit, six slices, all finished. Engine context; entry, launcher and MCP sources; breakpoints; Windows engine; formatters and message builders; tables and documents.
- Engineer (Claude Code agent): the fix batches of the third audit.
- Librarian: Microsoft documentation of the dbgeng symbol groups, the DLL search order and the output callback formats.
- Housekeeper (`caroline --mcp`): module and git evidence, doxygen blocks of `Processor.h` and `StopManager.h`.
- Instrumentalist (`caroline --mcp`): the `cast` builds.

### Files Modified (120 in whatdbg by `git-status`, 774 in jam, and the build tables of 10 projects)
- `Source/` — every `juce::` type is a JAM type. Each file includes the one framework header `<jam.h>`. The messages are `jam::String` text that `dap::` builders write, and `jam::Parameters` holds the session state.
- `Source/Processor.{h,cpp}` — the program path and the launch sequence number are in `WHATDBGModel`, not in members. Requests route by `jam::Identifier`.
- `Source/debug/VariableManager.{h,cpp}` — a variables reference records its thread, its frame index and its symbol index, so the references of two threads stay valid at the same time.
- `Source/debug/Session.{h,cpp}` — `variables` records each value that a stop gave out: its parent record and its position below that parent. `findVariable` finds the group index again for each request. A change of the thread discards only the cached symbol group.
- `Source/debug/Session_mac.cpp` — `variables` holds each value that a stop gave out, and the symbol index is the position in that list. `cacheFrameVariables` and `cachedFrameIndex` are deleted on macOS.
- `Source/ToolServer.{h,cpp}`, `Source/Session.{h,cpp}` — one hash probe for each session lookup. The stdio callbacks write only `jam::Parameters`.
- `cast/{identifiers,files,text}.md` — every identifier, file name and message text of the program. `cast/text.md` and `Source/generated/Text.h` are new.
- `project-info.md`, `cast/{spell.md,cmake.cast,source.cast,installer.cast}` — the tables `## modules` and `## help modules`, and the shared build blocks of `jam/cast/jam.cast`. The install copy runs only for a signed Release build.
- `README.md`, `CLAUDE.md`, `ARCHITECTURE.md`, `SPEC.md`, `Source/HELP.md` — equal to the code. Sidecar and logs are in `~/.config/whatdbg`.
- `jam/` — JUCE folder structure of the modules, `modules.md` and `index.md`, generated `<jam.h>`, `SystemStats`, `File`, `TemporaryFile`, `ZipFile`, `URL`, `BigInteger`, `IPAddress`, `RelativeTime`, scope guards, and the framework banner. `jam/carol/SPRINT-LOG.md` Sprint 217 holds the list.
- `caroline`, `cast`, `tit`, `saw`, `ling`, `scout`, `ggwp`, `stamp`, `end`, `eve` — build tables for the new manifest names, the install gate and the banner. `~/.config/nvim/lua/core/build.lua` prints the banner.
- Deleted: `RFC-macos-create-target-preload.md`, `PLAN-whatdbg-juce-free.md`, `ADVERSARY-whatdbg-juce-free.md`.

### Alignment Check
- [x] BLESSED principles followed
- [x] NAMES.md adhered
- [x] MANIFESTO.md principles applied
- [ ] The Windows code is not compiled. This host is macOS.

### Problems Solved
- First audit: 102 findings. F2, F16, F17, F18, F39, F52, F61, F74, F102 and one part of F84 are rejected, each with the read that refutes it. All others are resolved.
- Second audit, resolved in the engine context (`Source/Processor.cpp`, `Source/debug/StopManager.cpp`): the stop messages leave before the waiting requests run; the exit events leave after the poll; a continue or a step of a target that is not stopped gets an error response; a terminate gives `exited` and `terminated`, and no `stopped` event for the kill; the variable references end at the resume; three step handlers are one `onStep`; the `cancel` path that had no use is deleted.
- Second audit, resolved in the Windows engine (`Source/debug/Session.cpp`, `Callbacks.cpp`, `Loader.cpp`): no symbol group index stays in use after an expansion; `evaluate` uses its own symbol group; a scope that does not set gives no values; `LoadLibraryExW` finds the dependencies of `dbgeng.dll` in the sidecar folder; the output callback asks for plain text only.
- Second audit, resolved in the macOS engine (`Source/debug/Session_mac.cpp`): the SB handles end before `SBDebugger::Destroy`; a variable shows 1024 children at most; signal and exception names; `settings append target.source-map` keeps each earlier entry.
- Second audit, resolved in the MCP server (`Source/ToolServer.cpp`, `Source/Session.cpp`): a closed session is destroyed after its callback returns; a cancelled start of a target ends that target.
- Second audit, resolved in `Source/debug/BreakpointManager.cpp:117`: the source path match ignores case when `jam::File::areFileNamesCaseSensitive` is false.
- Second audit, rejected, each with the read that refutes it: a pending break-in flag must survive another stop; the `IUnknown` cast of `OutputCallbacks` is not ambiguous (`IDebugOutputCallbacks2` has `IUnknown` as its base); the reference count has one thread; `jam::Logger::write` takes each arithmetic type; no CONTRACT clause forbids two small objects in one file; a structured binding cannot leave out a name.
- Third audit, confirmed by a run before the fix and resolved: continuous output of the target held the engine context, so `pause` got no answer and `disconnect` hung (`Processor::drainOutput` now reads each stream once while the target runs); the macOS target got an empty environment (`Session::launch` in `Session_mac.cpp`); a start of `whatdbg` by its bare name failed at the re-exec (`Main.cpp`, `execWithSidecar`).
- Third audit, resolved in the engine context: a pause during the initial break or a break-in stays pending until the target runs; a step uses the thread of its request; a second disconnect gets its response only; `interrupt` reports its result.
- Third audit, resolved in the output path: `jam::ByteFIFO::applyPendingText` gives complete UTF-8 characters only, so a character that two reads split is not damaged.
- Third audit, resolved in the launch channel: one `closeCommFile` and one `closeOutput` own the cleanup on both platforms; a failed launch leaves no pipe or FIFO open; a terminal launch after a failed one works; a launch with no program gets a failed response; a Windows launcher that ends without a message gives an error.
- Third audit, resolved in the MCP server: the events of a target that ended stay readable one more time, then the session closes; a tool call after the end gets `session ended`.
- Third audit, resolved in the Windows engine, not compiled: `Microsoft::WRL::ComPtr` from `Loader::createDebugClient`; one quoting rule, `jam::ChildProcess::getCommandLine`; `WaitForEvent` with a timeout of zero in place of a skipped wait, so debug events arrive during continuous output.
- Third audit, resolved in the Windows formatters, not compiled: a name inside template arguments selects no formatter (`isTypeNamed`); a string uses its size and its capacity, so an embedded or long string shows correctly; text inside quotes stays unchanged; an empty vector shows `size=0`.
- Third audit, resolved in the messages: `initialize` sends the five capabilities that the adapter has; `runInTerminal` always sends `cwd`, because DAP requires it.
- Third audit, resolved in the tables: the sidecar files have their own table `## sidecar` in `project-info.md`, with one column for each platform. The old mixed rows put two Windows DLL names and `liblldb.dylib` in one list and removed the `value` column of `## binary`, so `ling` could not read the manifest. The macOS binary embeds `liblldb.dylib` only. Unused identifiers and texts are deleted.
- Third audit, rejected: engine context F6, F18, F19 and F20; the finding that asks for another access than `.at()`, because CODING.md requires `.at()`. F18 was withdrawn by its auditor.
- Third audit, not proven and not changed: Windows engine F22 (breakpoint gaps on resume, depends on dbgeng behavior), and formatter F20 and F21. They need a Windows run.
- Signed Release lane, first run: scenario 16 failed with one `breakpoint changed` event where the baseline had two. liblldb sends "locations added" and "locations resolved" for one breakpoint, and each gave an identical event after the `setBreakpoints` response had already reported the line. How many arrived before the stop depended on timing; 10 repeat runs on each build gave two. `BreakpointManager::onBreakpointLocationFound` now sends the event only when the resolved line changes (MANIFESTO S, D). The macOS transcripts now match Windows: only scenario 21, a pending breakpoint, sends one event. 16 macOS baselines lost the duplicate lines.
- F17: `jam::ArgumentList::getValueForOption` gives the text after `=` for a long option (`jam/jam_core/misc/jam_ArgumentList.h:148`). The launcher options pass the value as the next argument, so the index form stays.
- F39, F52, F74: `jam::JsonDocument::read` gives a complete document or null, and the callers check null. A second check is defensive programming (MANIFESTO D).
- The framework banner comes from `jam/modules.md` `## framework`. `cast` generates it for the configure step and for the Debug console, so no project holds it.
- Doxygen: a run over `Source/` and over the three changed `jam_core` headers gives zero warnings after the third audit.
- macOS nested variables. `applyToVariableChildren` gave the index of a child in its parent, and the next expansion read that index in the top-level list of the frame. A variable at level 2 or deeper expanded a different variable. The JUCE binary had the same defect: `worker > __t_` of the smoke fixture gave no children. The new binary gives `__sig,__cleanup_stack,__opaque`, level 3 expands, and the reference stays valid after a change of frame.
- Windows nested variables. A variables reference held an index in the dbgeng symbol group. Microsoft Learn, Scopes and Symbol Groups: *"Each time a symbol is added to or removed from a symbol group -- for example, by expanding a symbol -- the index of all the symbols in the symbol group may change."* A change of frame or thread also made a new group. The reference now names a record in `variables`.

### Verification
- `cast cast/spell.md` on macOS arm64 with the breakpoint event fix (2026-12-18): no compiler error and no warning; signed, notarized (Accepted), stapled; the `.pkg` is on GitHub release `v0.0.1`; `~/.local/bin/whatdbg` is this binary. Conformance of the installed binary: 23 pass and 0 fail.
- `cast cast/spell.md --debug` on macOS arm64, after the fixes of the third audit (2026-12-18): no compiler error and no warning. Each code line of the sprint is in this build, except the Windows code.
- Conformance of that binary: 23 pass and 0 fail (22 DAP scenarios and the MCP scenario).
- Other runs of that binary: `pause` stops a target that writes without a stop in 117 ms, and the adapter then exits; 3000 of 3000 euro signs arrive with no damage; the target has `HOME` and `PATH`, and not `WHATDBG_REEXEC` or `DYLD_LIBRARY_PATH`; a start by bare name works; a pause before `configurationDone` stops the target after it; two disconnects get two responses; a missing program, no program and a missing reply FIFO each give an error; `threads` and `events` after the exit of an MCP session answer as designed.
- The nested variable check passes with the same binary: level 2, level 3, and again after a change of frame.
- The conformance run after the second audit: 23 pass and 0 fail. The macOS baselines 04, 08, 09, 14 and 16 lost their last `stopped` line, the one for the kill. The Windows baselines never had that line.
- Conformance before the nested variable fix: 22 DAP scenarios and the MCP scenario, 23 pass and 0 fail. The last JUCE binary: 22 pass and 1 fail (the `exited,terminated` line of the MCP scenario, timing).
- Conformance before the second audit, with the nested variable fix: 22 pass and 1 fail. Scenario 04 did not send the stop after `terminate`. 176 later runs of the same sequence all sent it.
- Message by message against the JUCE binary: 17 scenarios are equal. 04, 12, 13, 15 and 19 differ in output chunks, in the sampled thread, or in the reason of the stop after `terminate`.
- The reason of that stop in scenario 04 depends on how early `pause` comes after the start of the program. With 0 to 50 ms, the JUCE binary gives mostly `exception` and the new binary mostly `step`. With 300 ms, both give `exception` 0x11 in 12 of 12 runs.

### State for Continuation
- The Windows build and the unsigned Release run (`--no-sign`) are open: Step 17 in `jam/TODO-jam-clean-room-juce.md`. The signed macOS lane is done.
- The third audit read the files that the second audit did not read.
- The conformance runs used a script outside the repository. The Lua files in `tests/` are not run (ARCHITECT's ruling), and no replacement suite is in the repository.
- The Windows code of the sprint and of the two last audits is not compiled and not run. Test: expand one struct, then a second struct below it, then a nested value after a change of frame and back. Test `terminate`: its events now leave after `WaitForEvent` returns, not inside the callback. Test a step on another thread, a pause at the initial break, a pause during continuous output, and the display of `std::string`, `std::unique_ptr` and `std::vector`.
- An incomplete UTF-8 character at the exit of the target is not sent.
- A `pause` while the execution state is `launching` gets a failed response.
- `cast/signing.md` names no timestamp server, so the signature of a Windows build has no timestamp.
- The doxygen XML in `docs/xml` is older than the last header edits. `<leader>bd` writes it again.

### Debts Paid
- None

### Debts Deferred
- None
## Sprint 40: macOS launch crash fixed — liblldb 23.1.6 from a child cast chain, host architecture only ✅

**Date:** 2026-11-24
**Duration:** one session (2026-11-23 to 2026-11-24), continued across context compactions
**Scope:** `RFC-macos-create-target-preload.md`. ARCHITECT: *"if this whatdbg defects we must fix it"*; *"no steps complete without testing whether your changes actually fix it. build permission granted. verify and fix it. no audit until you actually fix it"*; *"fix all first, ensure all working as expected then audit, to fix contract violations without runtime behaviour changes"*; *"so how can we CORRECT this? - only carry per arch what whatdbg actually need - strip everything we genuinely dont need - ensure rfc bug covered"*.

### Agents Participated
- COUNSELOR: root cause, plan, every brief, validation of each return by read, cast builds and runtime proof, option rows, document fixes, this log.
- Librarian (haiku): LLVM commits and release tags, LLVM and LLDB build options.
- Pathfinder (haiku): discovery reads.
- Engineer (haiku): child cast project, `Main.cpp`, audit fixes.
- Auditor (opus): a first pass (F1-F10) that ran before ARCHITECT's order allowed it, and the one audit after the proof (F1-F8).

### Files Modified (66 total)
- `liblldb/project-info.md`, `liblldb/cast/cmake.cast`, `liblldb/cast/spell.md`, `liblldb/cast/.cast-format` (new), `liblldb/CMakeLists.txt`, `liblldb/stage.cmake` (new, generated) — child cast project: `ExternalProject` builds the pinned `llvmTag` (`llvmorg-23.1.6`, `liblldb/project-info.md:12`) for the host architecture; the `stage` step copies, renames the install name, strips, and stages headers and license (`liblldb/cast/cmake.cast:25-31,38-54`).
- `liblldb/project-info.md:34,40,42,44` — slim rows: `LLVM_TARGETS_TO_BUILD` `Native`, no dynamic script interpreters, no protocol servers, no bug reporter.
- `cast/cmake.cast:422-427`, `cast/spell.md`, `project-info.md` (`liblldbManifest`, first toolchain row of each lane) and `liblldbBundle.cmake` (new, generated) — each macOS lane runs the child project first, as END chains EVE.
- `Source/Main.cpp:95-111` — `hasSidecarBinary` and `setSidecarBinary` replace `applySidecarBinary`; `:116,134,179` use `jam::File::getOrCreateDirectory`; `getOrCreateConfigDirectory` and `getOrCreateSidecarDirectory` deleted.
- `Resources/macos/arm64/liblldb.dylib`, `Resources/macos/include/lldb/` — staged from 23.1.6; five `lldb-private*` headers deleted, `API/SBFrameList.h` new.
- `Resources/macos/x86_64/liblldb.dylib` — deleted. ARCHITECT: *"still being used or not? if not delete"*.
- `build-liblldb.sh` — deleted; the child project replaces it.
- `CMakeLists.txt` — regenerated by cast. The diff also holds a JUCE patch row (`juce-plugin-window-focus-hook.patch`) that this sprint did not write.
- `CLAUDE.md`, `README.md`, `ARCHITECTURE.md` — sidecar paths, chain, headers and LFS statements match the code.

### Alignment Check
- [x] BLESSED principles followed
- [x] NAMES.md adhered
- [x] MANIFESTO.md principles applied
- [ ] The Windows branch of `Source/Main.cpp` is not compiled on this macOS host.

### Problems Solved
- The adapter crashed in `SBDebugger::CreateTarget` on macOS 27. `ParseTrieEntries` in liblldb 21.1.8 recursed without end on a shared-cache export trie (no cycle check). Upstream `5e7b35d31eea` and `6a5fe4bf112d` fix it; both are in `llvmorg-23.1.6` and absent from 21.1.8 and 22.1.8. The scaffold of the RFC (`target.preload-symbols`) is not used: the recursion is in the symbol table parse, not in the preload step.
- The new dylib did not load after the first update. `FileOutputStream` appended to the extracted sidecar (192,356,320 bytes = 60,753,280 + 2 × 65,801,520). `setSidecarBinary` now compares and replaces the file.
- Homebrew tree-sitter was linked into liblldb: `LLDB_ENABLE_TREESITTER:BOOL=OFF`. LZMA is off for the same reason.
- Size: liblldb 65,801,520 → 56,726,736 bytes; whatdbg Release unsigned 96,679,416 → 87,531,608 bytes.

### Verification
- Fresh child build through `--no-sign`: exit 0, 1042 s; no Homebrew or LZMA linkage.
- Debug END: `launch`, `configurationDone`, `pause`, 50 symbolised frames, variables, `evaluate` with a function call; `attach` to a running Debug END, 56 threads, 20 frames. Extracted UUID equals the staged UUID `48165739-BB8F-39F5-9EB3-60F6216C487F`. No new `whatdbg-*.ips`.
- Chain: no-op run 3 s; missing dylib restored in 29 s, byte-identical; `--debug` and `--no-sign` exit 0.
- After the last audit fixes: both lanes exit 0; a run with `~/Library/whatdbg` absent extracted a dylib identical to the staged one; `launch` and `pause` pass. `attach` was not repeated.

### Audit
- First pass F1-F10: all applied, except the file-tree part of F10 (the sibling `gh.cmake` is not in the tree).
- Second pass F1-F8: all applied (`Source/Main.cpp`, `liblldb/cast/cmake.cast`, `CLAUDE.md`, `README.md`, `ARCHITECTURE.md`).

### State for Continuation
- Windows build and smoke: not run. Check `Source/Main.cpp:113-129` on Windows.
- Signed lane (`cast cast/spell.md`): not run.
- macOS smoke: 22/22 twice before the slim rows and the audit fixes; not run after. Each rebuilt fixture asks for the Documents permission (`kTCCServiceSystemPolicyDocumentsFolder`), and an unanswered dialog stalls the run. `fixture_load` was rebuilt and asks once more.
- The install copy runs only after a relink (`cast/cmake.cast:271-272`). A switch from `--debug` to `--no-sign` with no source change leaves the Debug binary in `~/.local/bin`.
- x86_64 macOS: no sidecar in the tree. A lane on an Intel host builds it.
- Doxygen pass for the new `Source/Main.cpp` functions: not done. `Source/Main.cpp:1-23` holds the file block.

### Debts Paid
- None

### Debts Deferred
- None

## Sprint 39: MCP Server Mode (`whatdbg --mcp`) ✅

**Date:** 2026-11-22
**Duration:** 01:03 (`jam/carol/SPRINT-LOG.md` Sprint 188 is the primary record.)

### Agents Participated
- COUNSELOR: Part 7 (`PLAN-model-context-protocol-7-whatdbg.md`) delegation, Design by Contract Filter validation, Close 1 audit resolution, Close 2 doxygen validation, this log.
- Engineer (inherit): linked `jam_model_context_protocol`, wrote `Source/tools.json`, `Session.h/.cpp`, `ToolServer.h/.cpp`, `Main.cpp`, `HELP.md`, and `tests/mcp/` + `benchmark/mcp.md`/`mcp.sh`; resolved Auditor findings 1, 2, and 4.
- Pathfinder (flash): discovery reads, Close 2 doxygen pass on `Source/Session.h` and `Source/ToolServer.h`, Close 3 `scout` runs (`benchmark/mcp.md` and `benchmark/smoke.md`).
- Auditor (inherit): Close 1 audit — 3 `whatdbg` findings reported, all 3 resolved.

### Files Modified (15 total)
- `project-info.md:133,180` — added `jam_model_context_protocol` to `## user module` and `tools` (`Source/tools.json`) to `## binary`.
- `cast/files.md:19` — added `whatdbgTools` (`tools.json`).
- `cast/identifiers.md:42,77,80,84,158` — added `events`, `mcpOption`, `nextSeq`, `pending`, `timeoutMs`.
- `Source/tools.json` (new) — 18 MCP tool schemas (16 DAP commands, `launch`/`attach`, and `events`).
- `Source/Session.h`, `Source/Session.cpp` (new) — child DAP process bridge over `jam::StdioClient` + `jam::StdioProtocol`, `jam::Model` row state, event queue with wait timer and cancellation, `const getQueuedEventsJson()`, boundary `jassert` in `open`.
- `Source/ToolServer.h`, `Source/ToolServer.cpp` (new) — `JUCEApplicationBase` MCP stdio server registering all 18 tools on `jam::ModelContextServer` and managing per-handle `Session` ownership.
- `Source/Main.cpp:27,239-250,279-280` — added `--mcp` dispatch (`runToolServer`) before macOS sidecar re-exec.
- `Source/HELP.md:14` — added `whatdbg --mcp` usage line.
- `tests/mcp/run_mcp.lua`, `tests/mcp/baseline/macos.txt`, `tests/mcp/baseline/windows.txt`, `benchmark/mcp.md`, `benchmark/mcp.sh` (new) — 10-scenario MCP suite and scout manifest.

### Alignment Check
- [x] BLESSED principles followed
- [x] NAMES.md adhered
- [x] MANIFESTO.md principles applied

### Problems Solved
- Exposed whatdbg DAP debugging as 18 schema-validated MCP tools without modifying the existing DAP adapter or smoke suite (ruling R12).
- Resolved Auditor findings: made `Session::getQueuedEventsJson() const` with caller-side queue clearing (NAMES.md Rule 1); replaced 12 callback null guards with one `jassert` in `Session::open` (MANIFESTO **B** / **D**); replaced literal `eventType` with `Id::event` (MANIFESTO **S**).
- Verified `scout whatdbg/benchmark/mcp.md` (exit 0) and `scout whatdbg/benchmark/smoke.md` (7 epochs, exit 0) on macOS.

### State for Continuation
- ARCHITECT runs `whatdbg/benchmark/mcp.md` and `whatdbg/benchmark/smoke.md` on Windows (ruling R4).

### Debts Paid
- None

### Debts Deferred
- None

## Sprint 38: The adapter ends its run at the end of stdin — no orphan whatdbg after its client exits ✅

**Date:** 2026-11-18
**Duration:** one session, continued across context compactions
**Scope:** `PLAN-stdin-end.md` Steps 1-6, through `/goplan`. ARCHITECT's words: *"why it's inconsistent?"* (nvim `<leader>bb` failed after the first session); *"so no defect with current whatdbg engine on windows? wrong config? /truth"*; *"now more consistent, always open dap. but still if whatdbg has defects must be fixed"*; plan approval; *"rebuild and run smoke suite, all must be green. the harness using nvim headless"*; *"just delete whatdbg.old, why keeping old binary? this must work and replace that"*; *"never leave stale agents on bg"*.

### Agents Participated
- COUNSELOR: the nvim-dap diagnosis, the MACHINIST instructions, the plan, every brief, the read of each return, the audit filter, the F1 placement, ARCHITECTURE.md and SPEC.md, this log.
- Pathfinder (haiku): the reads of nvim-dap, libuv and Neovim, the jam and whatdbg inventory, the scout builds, the smoke runs, the stdin-close and nvim-dap checks, the process reads, the doxygen pass and the XML regeneration.
- Librarian (haiku): the nvim-dap terminal-buffer pool and the Neovim `requires unmodified buffer` check.
- Engineer (haiku): Step 2, the F1/F2 fix, the end of PID 26148 and the delete of `whatdbg.old`.
- Auditor (opus): one audit, 8 findings.
- MACHINIST (separate session): the nvim `TermClose` autocmd in `~/.config/nvim/lua/dap/dapui_config.lua`, which deletes each `dap-type` terminal buffer when its job exits.

### Files Modified (11 in the tree, plus `docs/` regenerated)
- `cast/identifiers.md:65` — the `isInputClosed` row in the `is*` family.
- `Source/generated/Identifiers.h`, `Source/generated/Generated.cpp` — cast output for `Id::isInputClosed`.
- `Source/WHATDBGModel.cpp:25` — the SESSION row `Id::isInputClosed`, default 0. The flag is Model state (MANIFESTO S).
- `Source/Processor.cpp:22-29` — the stdin callback stores 1 to `Id::isInputClosed` with release order when `numRead < 0`, then notifies as before.
- `Source/Processor.cpp:72` — `process` calls `drainInputClosed` after `applyPendingRequests` and before the mailbox request. In the `releaseResources` pass it thus runs before `onReleaseResources` shuts the session down (audit F1).
- `Source/Processor.cpp:387-397` — `drainInputClosed`: an acquire load of the flag, `applyPendingRequests`, then `isRunning` to 0 when `terminateDeadlineMs` is 0 and `isBreakInPending` is 0 (audit F2).
- `Source/Processor.h` — the declaration and the doxygen of `drainInputClosed`; the constructor, `process`, `applyPendingRequests` and `stdio` docs state the end-of-stdin rule.
- `ARCHITECTURE.md:53`, `:63`, `:72`, `:79`, `:82`, `:251-267`, `:282-286`, SESSION table — the readiness store, the memory order, the `process` statements (now 8), the End rules, and the table rows in constructor order (`isBreakInPending`, `isRunInTerminalSupported`, `launchSequenceNumber` added).
- `SPEC.md:34`, `:36` — the readiness context owns the release store; the end-of-stdin data path.
- `benchmark/smoke-windows-report.md`, `smoke-samples.md` — scout output.
- `docs/` — regenerated XML and `tagfile.xml`.
- `PLAN-stdin-end.md` — the locked plan, still at the project root.

### Alignment Check
- [x] BLESSED principles followed
- [x] NAMES.md adhered
- [x] MANIFESTO.md principles applied
- [ ] macOS build and `tests/smoke` against `baseline/macos/` did not run. The change is not inside `#if JUCE_WINDOWS`.

### Problems Solved
- nvim `<leader>bb` failed after the first session with `requires unmodified buffer`. nvim-dap reuses its `[dap-terminal]` buffer (session.lua:188-229), and Neovim refuses `jobstart (term=true)` in a modified buffer. MACHINIST's `TermClose` autocmd fixes it in the nvim config. whatdbg was not the cause.
- The adapter exit code 1 in nvim-dap is nvim-dap's own kill: libuv `TerminateProcess (h, 1)` (process.c:1304).
- whatdbg ran on after its client exited (PID 26148, from 21:17). The end of stdin did not end the run. MANIFESTO B: no object outlives its owner. The end of stdin now ends the run, unless a terminate or a break-in is pending.
- Audit F1: `drainInputClosed` after `session.shutdown` could reach a null `control` (Session.cpp:637-641) on a `systemRequestedQuit` path (Whatdbg.cpp:48-51). The call moved before the mailbox request.
- Audit F2: a terminate queued behind a deferred break-in was lost. `drainInputClosed` now waits while `isBreakInPending` is set.
- Audit F3-F8: document drift in ARCHITECTURE.md, SPEC.md and the Processor.h docs. All fixed.
- The post-build step failed: `rm -f whatdbg.old` (CMakeLists.txt:467) cannot delete the image of a running process. PID 26148 held it. ARCHITECT's instruction ended PID 26148 and deleted `whatdbg.old`.

### Verification
- Windows `tests/smoke`: `== SUMMARY == pass=22 fail=0`, nvim headless, on the 23:42:55 binary.
- stdin close: an idle adapter exits in 9 ms; an adapter with a running target exits in 519 ms; both with code 0.
- Three nvim-dap sessions in a row: each ends; afterwards no whatdbg or fixture process runs.
- Doxygen: 0 warnings, run from `docs/`.

### State for Continuation
- macOS: build and run `tests/smoke` against `baseline/macos/`. Check `Processor.cpp:22-29` and `:387-397` there.
- `PLAN-stdin-end.md` is still at the project root.
- The post-build step (CMakeLists.txt:467, from `cast/cmake.cast`) still fails when `whatdbg.old` belongs to a running process.

### Debts Paid
- None

### Debts Deferred
- None

## Sprint 37: Windows runInTerminal — the launch completes without a later message; the attached target exits in under a second ✅

**Date:** 2026-11-17
**Duration:** one session
**Scope:** `RFC-windows-run-in-terminal-wake.md` (MACHINIST), through `PLAN-windows-run-in-terminal-wake.md` Steps 1-8. Both files were deleted at the end of the sprint. ARCHITECT's rulings: *"machinist rfc told you current whatdbg failed, jam has changed. need to be fixed. you need to gather facts, write plan to fix it. that's simple."*; *"are there options? or only ONE SOLUTION?"*; on the RFC options, *"option b contract violation"* and *"option c revert everything ... BREAK EVERYTHING ELSE. break mac, break other project."*; on the relative target path, *"what's the point of this sprint"*; on the slow exit, *"exit attached app, DAP not immediately killed. it takes ~30s until eventually kill itself. why so long? why not instant?"*, then *"profile with scout"*, *"eve"*, *"release build not debug"*, *"eve's table probably stale, just conform to skill"*, then `/go`; *"plan and rfc hygiene. what are already completed/supersed? delete all"*.

### Agents Participated
- COUNSELOR: the plan, every brief, the validation of each return by read, the launcher-path and exit-time diagnoses, the scout workloads and manifests, both audit filters, the doxygen validation, ARCHITECTURE.md and CLAUDE.md, this log.
- Pathfinder (haiku): the inventory reads of whatdbg and jam, the git history of the launch path, the launcher probe, the scout runs, the doxygen passes and regenerations, `git status`.
- Engineer (haiku): Steps 1, 2, 2b and 6, both audit fixes, the builds and the smoke runs, the file deletions.
- Librarian (haiku): the Windows debug heap: when ntdll selects it, `_NO_DEBUG_HEAP`, the dbgeng create and attach options, and what other debuggers do.
- Auditor (opus): two audits, one of Steps 1-2b (2 findings) and one of Step 6 and the workloads (5 findings).

### Files Modified (by `git status`: 5 source, 2 documents, `docs/` regenerated, 13 benchmark files added, 13 RFC and PLAN files deleted)
- `Source/debug/Session.cpp` — `createSuspendedProcess` takes the client handles; `launchCaptured` connects each output pipe's client before its stream opens. `createCommFile` starts an overlapped `ConnectNamedPipe` and opens `launcherOutput` in `connectSource.onReady`, when the Launcher connects (`:358-377`). The source asserts a valid `connectEvent` (`:369`). `drainLauncherOutput` closes `connectSource` before `launcherOutput` (`:444-448`). `shutdown` closes `connectSource` first, cancels and waits for a pending connect, and resets `launcherInput` and `connectEvent` (`:604-620`).
- `Source/debug/Session.h` — the Windows members `connectEvent`, `connectOverlapped` and `connectSource`, with doxygen. The `createCommFile`, `shutdown`, `drainLauncherOutput`, `launchCaptured` and `launcherOutput` docs now state the connect order.
- `Source/Launcher.cpp:19-28` — the Windows constructor resolves the first target element against the working directory, the same expression as `Session.cpp:148-151`.
- `Source/Launcher.h` — the constructor doc states the path resolution.
- `Source/Main.cpp` — `enabledValue` (`:41`) and `noDebugHeapVariable` (`:47-49`); `main` sets `_NO_DEBUG_HEAP=1` on Windows before the dispatch (`:241-245`); `setenv (reexecMarker, enabledValue, 1)`; `#ifdef _WIN32` becomes `#if JUCE_WINDOWS`; the `@file` startup list gains the Windows step, and its Loader sentence names `dbgeng.dll`.
- `ARCHITECTURE.md:440` — the `Main.cpp` line names the `_NO_DEBUG_HEAP` step and `runLauncher`.
- `CLAUDE.md` — Current State; the table rows of the deleted RFC and PLAN files removed.
- `docs/` — regenerated XML and `tagfile.xml`.
- `benchmark/exit-windows.lua`, `.cmd`, `.md`, `exit-windows-sample.md` — the EVE close-and-exit workload through nvim-dap and whatdbg, on the `smoke.cmd` / `smoke-windows.md` / `smoke-sample.md` pattern. `exit-windows-control.lua`, `.cmd`, `.md` — the same close with no debugger.
- `benchmark/exit-windows-report.md`, `-report-baseline.md` (the 24.94 s run), `-sample-report.md`, `-control-report.md`, `-no-debug-heap-report.md`, `-samples.md` — scout outputs.
- Deleted: `RFC.md`, `RFC-message-loop-model.md`, `RFC-windows-run-in-terminal-wake.md`, `PLAN-audio-architecture-discipline-0` to `-7`, `PLAN-windows-conformance-audit.md`, `PLAN-windows-run-in-terminal-wake.md`. Each was implemented or completed, except `PLAN-windows-conformance-audit.md`: its Step 20 targets code that Sprints 35 and 36 rewrote.

### Alignment Check
- [x] BLESSED principles followed
- [x] NAMES.md adhered
- [x] MANIFESTO.md principles applied
- [ ] The Sprint 37 code is inside `#if JUCE_WINDOWS`, except `enabledValue`, which the macOS `setenv` call now uses (`Main.cpp:169`). The macOS build did not run in this session.

### Problems Solved
- The launch response waited for the next client message. `jam::AsyncOutputStream::open` arms at once (`jam_AsyncOutputStream_windows.cpp:168-171`). On a pipe with no client, the zero-byte read fails and the count is -1 (`:73-77`, `:99-101`). `onReady` arms again only on a count of 0 (`:38-45`), so the source stopped for good. `Session` now connects each pipe before the stream opens on it. jam is unchanged.
- The Windows Launcher could not start a relative target. `CreateProcessW ("build/fixture.exe")` failed with error 2 on every binary. The absolute path worked. The adapter launch already resolved the path (`Session.cpp:148-161`).
- The attached EVE took about 20 s to exit. A target that starts with the debugger attached gets the Windows debug heap. dbgeng's `DEBUG_CREATE_PROCESS_NO_DEBUG_HEAP` does not apply to `AttachProcess`. `_NO_DEBUG_HEAP=1` in `main` reaches each target through the null environment of `CreateProcessW` (`Launcher.cpp:137`, `Session.cpp:270-272`).
- Audit 1: `connectEvent` not asserted (`Session.cpp:369`); `launcherInput` not reset in `shutdown` (`:618`). Both fixed. The shared resolve-and-quote helper and the base directory of a relative program were not findings.
- Audit 2: the dead `exit-windows-no-debug-heap` workload deleted (its report kept); the control baseline set to `exit-windows-report-baseline.md`; the default `vim.wait` interval removed; `#if JUCE_WINDOWS` throughout `Main.cpp`. The doxygen pass found the `"1"` literal twice (`Main.cpp:169`, `:242`), now `enabledValue`.

### Verification
- Windows `tests/smoke`: pass=22 fail=0 after each code step and after each audit fix. Scenario 22 matches `baseline/windows/22_run_in_terminal.txt`.
- scout, Release, 5 epochs, 5 s settle in each epoch: EVE under whatdbg 24.94 s (user 21.45 s) before, 6.05 s (user 1.19 s, −75.8 %) after; EVE with no debugger 5.60 s (user 0.80 s).
- The sampling run before the fix put EVE's threads in the ntdll heap frames (`rtl size heap`, `rtl free heap`, `rtl get user info heap`, `rtl compare memory ulong`).
- Doxygen: 0 warnings. The docs config does not define `JUCE_WINDOWS`, so the Windows-only blocks of `Session.h` are not in the XML.

### State for Continuation
- macOS build and `tests/smoke` against `baseline/macos/` are not run after Sprint 37. Check `Main.cpp:41`, `:169`.
- `_NO_DEBUG_HEAP=1` also reaches the children of each target, and it overrides a user's `_NO_DEBUG_HEAP=0` (`Main.cpp:241-245`).
- The cast build copies the artefact to `~/.local/bin/whatdbg.exe`. `~/.local/bin/whatdbg.old` is the 03:12 binary that the RFC tested.

### Debts Paid
- None

### Debts Deferred
- None

