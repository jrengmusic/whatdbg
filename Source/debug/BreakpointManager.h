#pragma once
#include <jam.h>
#include "Session.h"

namespace debug
{
/*____________________________________________________________________________*/

/** Persistent record for a single breakpoint known to the DAP client.
 *
 *  Created by onSetBreakpoints and kept alive until the client removes it
 *  or sends a new setBreakpoints for the same source file (which replaces all
 *  breakpoints for that file).
 */
struct BreakpointInfo
{
    /** Source path from the DAP client, with each backslash replaced by a slash. Session converts it to the native form. */
    jam::String   sourcePath;

    /** Requested source line number from the DAP client. */
    int line { 0 };

    /** Resolved source line number, which may differ from the requested line.
     *
     *  The engine resolves breakpoints to the nearest valid instruction, so the
     *  actual line may be offset from what the client requested. 0 until resolved.
     */
    int resolvedLine { 0 };

    /** Engine-assigned breakpoint ID. Empty until the engine has assigned one.
     *
     *  Used to match a stop or a location change to its entry, and to call
     *  Session::removeBreakpoint during cleanup.
     */
    std::optional<std::int32_t> engineId {};
};

/** Manages the full lifecycle of DAP breakpoints against a debug engine session.
 *
 *  Responsibilities:
 *  - Translate DAP setBreakpoints requests into engine breakpoint objects.
 *  - Retry unresolved breakpoints when a module loads or symbols reload.
 *  - Match incoming engine Breakpoint callbacks to DAP IDs for stopped events.
 *  - Remove stale breakpoints when a source file's breakpoint set is replaced.
 *
 *  The manager holds a reference to Session (does not own it). Session must
 *  outlive BreakpointManager.
 */
class BreakpointManager
{
public:
    /** Construct a BreakpointManager operating against the given Session.
     *
     *  @param session  The active debug session. Must outlive this object.
     */
    explicit BreakpointManager (Session& session);

    /** Processes a DAP setBreakpoints request for one source file, and appends the response breakpoints.
     *
     *  Entries for the file whose line is not in the new set are removed through
     *  Session::removeBreakpoint. An entry whose line is still requested keeps its DAP id.
     *  Each new line goes to addBreakpoint, which resolves it through
     *  Session::addBreakpointByLocation. On Windows, a line that does not resolve keeps an empty engineId,
     *  and onReload and onModuleLoad retry it later. This method does not reload symbols.
     *  Processor::onSetBreakpoints calls onReload after it writes the response.
     *
     *  @param json                  Output text that receives the breakpoint objects, as array elements.
     *  @param rawSourcePath         Raw source path from the DAP client (may use any separator).
     *  @param document              Request document that holds requestedBreakpoints.
     *  @param requestedBreakpoints  Array of DAP breakpoint objects, each with a line member. Null when the request has none.
     */
    void onSetBreakpoints (jam::String& json,
                           const jam::String& rawSourcePath,
                           const jam::JsonDocument& document,
                           const jam::Document::Element* requestedBreakpoints);

    /** Reloads the symbols of one module and resolves the breakpoints that are still unresolved.
     *
     *  Calls Session::loadModuleSymbols for imageName only when an entry has an empty
     *  engineId. Then resolves every unresolved entry through onSymbolsLoaded.
     *  StopManager calls it when a moduleLoad stop is drained.
     *
     *  @param imageName  Image file name of the module that loaded, from the moduleLoad event.
     *  @return One DAP breakpoint changed event for each entry that resolved.
     */
    jam::Strings onModuleLoad (const jam::String& imageName);

    /** Reloads all symbols and resolves the breakpoints that are still unresolved.
     *
     *  Calls Session::forceReloadAllSymbols only when an entry has an empty engineId.
     *  Then resolves every unresolved entry through onSymbolsLoaded. Called by
     *  Processor::onSetBreakpoints, by StopManager::drainStepCompleted, and by
     *  StopManager::resumeAfterInitialBreak.
     *
     *  @return One DAP breakpoint changed event for each entry that resolved.
     */
    jam::Strings onReload();

    /** Appends a DAP stopped event for a breakpoint or step stop, to json.
     *
     *  Gives reason breakpoint with hitBreakpointIds when an entry holds engineId.
     *  Gives reason step when no entry holds engineId.
     *
     *  @param json      Output text that receives the event object.
     *  @param engineId  Engine breakpoint id of the breakpoint that stopped the target.
     *  @param threadId  OS thread id of the thread that stopped.
     */
    void appendBreakpointStoppedEvent (jam::String& json, std::int32_t engineId, std::uint32_t threadId) const;

    /** Stores a new resolved line of the breakpoint that holds engineId, and returns its changed event.
     *
     *  Processor calls it when the session fires breakpointLocationFound. Only the macOS
     *  session fires that event, after liblldb adds or resolves a location. liblldb sends
     *  both for one breakpoint, so a line that the entry already holds gives no event.
     *
     *  @param engineId      The engine breakpoint ID.
     *  @param resolvedLine  The source line the engine resolved the breakpoint to.
     *  @return One DAP breakpoint changed event when the resolved line changes, or an empty
     *          array when no entry holds engineId or the line is the same.
     */
    jam::Strings onBreakpointLocationFound (std::int32_t engineId, int resolvedLine);

private:
    /** Return true if any tracked breakpoint has not yet been assigned an engine ID. */
    bool hasUnresolvedBreakpoints() const noexcept;

    /** Resolve every entry without an engineId through setBreakpointLocation.
     *
     *  @return Array of DAP breakpoint(changed) events, one per entry that resolved.
     */
    jam::Strings onSymbolsLoaded();

    /** Resolve entryInfo's pending breakpoint location and update it in place.
     *
     *  Calls Session::addBreakpointByLocation with entryInfo.sourcePath and entryInfo.line.
     *  On success, writes engineId and resolvedLine into entryInfo. When the session returns
     *  no location, entryInfo is left unchanged. addBreakpoint calls it for a new entry, and
     *  onSymbolsLoaded calls it for each unresolved entry.
     *
     *  @param entryInfo  Breakpoint entry to resolve and update in place.
     */
    void setBreakpointLocation (BreakpointInfo& entryInfo) noexcept;

    /** Remove breakpoints for normalizedKey that are no longer in requestedLines,
     *  and return the requested-line -> DAP-ID map for the lines that remain.
     *
     *  Scans the primary breakpoint registry for entries whose normalized
     *  sourcePath matches normalizedKey. The match ignores case when
     *  jam::File::areFileNamesCaseSensitive is false. Entries whose requested line is not in
     *  requestedLines are removed from the engine (Session::removeBreakpoint)
     *  and from the registry. Entries whose requested line is in requestedLines
     *  are returned so the caller can reuse their existing DAP ID.
     *
     *  @param normalizedKey    Normalized source path key for the file being processed.
     *  @param requestedLines   Requested lines from the current setBreakpoints call.
     *  @return Map of requested line -> DAP ID for breakpoints that remain registered.
     */
    jam::HashMap<int, std::uint16_t> removeOrphanedBreakpoints (const jam::String& normalizedKey, const jam::Array<int>& requestedLines);

    /** Create and register a new breakpoint for a single requested line.
     *
     *  Resolves via Session::addBreakpointByLocation and records the entry in the
     *  primary registry under dapId. An entry whose location is not found keeps an
     *  empty engineId.
     *
     *  @param normalizedKey  Normalized source path key for the file.
     *  @param line           Requested one-based source line number.
     *  @param dapId          DAP breakpoint ID assigned to this entry.
     */
    void addBreakpoint (const jam::String& normalizedKey, int line, std::uint16_t dapId);

    /** Returns the line of each requested breakpoint, in request order.
     *
     *  @param document              Request document that holds requestedBreakpoints.
     *  @param requestedBreakpoints  Array of DAP breakpoint objects. Null gives no lines.
     *  @return The requested lines.
     */
    jam::Array<int> getRequestedLines (const jam::JsonDocument& document,
                                       const jam::Document::Element* requestedBreakpoints) const;

    /** Appends the DAP setBreakpoints response object for one breakpoint entry, to json.
     *
     *  The entry is verified when resolvedLine is not zero. An unverified entry also gets
     *  a message that names the source file and the requested line.
     *
     *  @param json           Output text that receives the breakpoint object.
     *  @param dapId          DAP breakpoint ID of the entry.
     *  @param info           Breakpoint entry to describe.
     *  @param rawSourcePath  Raw source path from the DAP client, echoed in the response.
     */
    void appendBreakpoint (jam::String& json,
                           std::uint16_t dapId,
                           const BreakpointInfo& info,
                           const jam::String&    rawSourcePath) const noexcept;

    /** The debug session breakpoints are created against. Not owned — must outlive this object. */
    Session& session;

    /** Primary breakpoint registry: DAP ID -> BreakpointInfo. */
    jam::HashMap<std::uint16_t, BreakpointInfo> breakpoints;

    /** Next DAP breakpoint ID to assign. Starts at 1. The type is std::uint16_t, so it wraps after 65535. */
    std::uint16_t nextDapId { 1 };

    JAM_DECLARE_NON_COPYABLE (BreakpointManager)
};

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
