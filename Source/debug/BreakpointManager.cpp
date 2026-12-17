/** @file BreakpointManager.cpp
 *  @brief Breakpoint registry for DAP setBreakpoints, resolution, and DAP event builders.
 *
 *  Implements all of BreakpointManager. It maps DAP breakpoint requests (file:line)
 *  to engine breakpoint IDs, keeps unresolved entries and retries them on symbol
 *  reload or module load, builds the setBreakpoints response, and builds the stopped
 *  event for a breakpoint or step stop. Path normalization helpers are file-local.
 */

#include "BreakpointManager.h"
#include "../dap/Types.h"

namespace debug
{
/*____________________________________________________________________________*/

BreakpointManager::BreakpointManager (Session& newSession)
    : session { newSession }
{
}

bool BreakpointManager::hasUnresolvedBreakpoints() const noexcept
{
    return std::any_of (breakpoints.begin(), breakpoints.end(), [] (const auto& breakpointEntry)
    {
        const auto& [entryDapId, entryInfo] { breakpointEntry };
        return not entryInfo.engineId.has_value();
    });
}

void BreakpointManager::setBreakpointLocation (BreakpointInfo& entryInfo) noexcept
{
    const auto location { session.addBreakpointByLocation (entryInfo.sourcePath, entryInfo.line) };

    if (location.has_value())
    {
        const auto [engineId, resolvedLine] { *location };
        entryInfo.engineId     = engineId;
        entryInfo.resolvedLine = resolvedLine;
    }
}

void BreakpointManager::appendBreakpointStoppedEvent (jam::String& json, std::int32_t engineId, std::uint32_t threadId) const
{
    const auto breakpointEntry { std::find_if (breakpoints.begin(), breakpoints.end(),
        [engineId] (const auto& entry)
        {
            const auto& [entryDapId, entryInfo] { entry };
            return entryInfo.engineId == engineId;
        }) };
    const bool isBreakpoint { breakpointEntry != breakpoints.end() };

    dap::appendEvent (json, Id::stopped, [isBreakpoint, threadId, breakpointEntry] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::threadId);
        jam::String::appendDecimal (body, static_cast<int64_t> (threadId));
        jam::JsonWriter::appendKey (body, Id::allThreadsStopped);
        jam::JsonWriter::appendBoolean (body, true);
        jam::JsonWriter::appendKey (body, Id::reason);
        jam::JsonWriter::appendString (body, isBreakpoint ? Id::breakpoint : Id::step);

        if (isBreakpoint)
        {
            const auto& [matchedDapId, matchedInfo] { *breakpointEntry };
            const int hitBreakpointId { static_cast<int> (matchedDapId) };

            jam::JsonWriter::appendKey (body, Id::hitBreakpointIds);
            jam::JsonWriter::appendArray (body, [hitBreakpointId] (jam::String& hitIds) { jam::String::appendDecimal (hitIds, hitBreakpointId); });
        }
    });
}

jam::Strings BreakpointManager::onBreakpointLocationFound (std::int32_t engineId, int resolvedLine)
{
    jam::Strings events;

    const auto breakpointEntry { std::find_if (breakpoints.begin(), breakpoints.end(),
        [engineId] (auto& entry)
        {
            const auto& [entryDapId, entryInfo] { entry };
            return entryInfo.engineId == engineId;
        }) };

    if (breakpointEntry != breakpoints.end() and resolvedLine != 0)
    {
        auto& [matchedDapId, matchedInfo] { *breakpointEntry };

        if (matchedInfo.resolvedLine != resolvedLine)
        {
            matchedInfo.resolvedLine = resolvedLine;

            jam::String event;
            dap::appendBreakpointChangedEvent (event, static_cast<int> (matchedDapId), resolvedLine);
            events.add (event);
        }
    }

    return events;
}

static jam::String normalizePath (std::string_view path) noexcept
{
    return jam::String { path }.replace (static_cast<char> (Chars::backslash), static_cast<char> (Chars::slash));
}

jam::HashMap<int, std::uint16_t> BreakpointManager::removeOrphanedBreakpoints (const jam::String& normalizedKey, const jam::Array<int>& requestedLines)
{
    jam::HashMap<int, std::uint16_t> existingLines;
    auto breakpointEntry { breakpoints.begin() };

    while (breakpointEntry != breakpoints.end())
    {
        const auto& [entryDapId, entryInfo] { *breakpointEntry };
        const bool isInFile { (jam::File::areFileNamesCaseSensitive() ? entryInfo.sourcePath.compare (normalizedKey) : entryInfo.sourcePath.compareIgnoreCase (normalizedKey)) == 0 };
        const bool isRequested { requestedLines.contains (entryInfo.line) };

        if (isInFile and not isRequested)
        {
            if (entryInfo.engineId.has_value())
                session.removeBreakpoint (*entryInfo.engineId);

            breakpointEntry = breakpoints.erase (breakpointEntry);
        }
        else
        {
            if (isInFile)
                existingLines.set (entryInfo.line, entryDapId);

            ++breakpointEntry;
        }
    }

    return existingLines;
}

void BreakpointManager::addBreakpoint (const jam::String& normalizedKey, int line, std::uint16_t dapId)
{
    BreakpointInfo info {};
    info.sourcePath = normalizedKey;
    info.line       = line;

    setBreakpointLocation (info);

#if JAM_DEBUG
    if (info.engineId.has_value())
        jam::Logger::write (text::Diagnostics::breakpointSet, dapId, info.resolvedLine, *info.engineId);
    else
        jam::Logger::write (text::Diagnostics::breakpointPending, normalizedKey, line, dapId);
#endif

    breakpoints.set (dapId, std::move (info));
}

void BreakpointManager::appendBreakpoint (jam::String& json, std::uint16_t dapId, const BreakpointInfo& info, const jam::String& rawSourcePath) const noexcept
{
    const bool isResolved { info.resolvedLine != 0 };

    jam::JsonWriter::appendSeparator (json);
    jam::JsonWriter::appendObject (json, [dapId, &info, &rawSourcePath, isResolved] (jam::String& breakpoint)
    {
        jam::JsonWriter::appendKey (breakpoint, Id::id);
        jam::String::appendDecimal (breakpoint, static_cast<int> (dapId));
        jam::JsonWriter::appendKey (breakpoint, Id::verified);
        jam::JsonWriter::appendBoolean (breakpoint, isResolved);
        jam::JsonWriter::appendKey (breakpoint, Id::line);
        jam::String::appendDecimal (breakpoint, isResolved ? info.resolvedLine : info.line);

        if (not isResolved)
        {
            jam::String pendingMessage { text::Diagnostics::modulePending };

            pendingMessage.append (rawSourcePath);
            pendingMessage.pushBack (static_cast<char> (Chars::colon));
            jam::String::appendDecimal (pendingMessage, info.line);

            jam::JsonWriter::appendKey (breakpoint, Id::message);
            jam::JsonWriter::appendString (breakpoint, pendingMessage);
        }

        jam::JsonWriter::appendKey (breakpoint, Id::source);
        jam::JsonWriter::appendObject (breakpoint, [&rawSourcePath] (jam::String& source)
        {
            jam::JsonWriter::appendKey (source, Id::path);
            jam::JsonWriter::appendString (source, rawSourcePath);
        });
    });
}

jam::Array<int> BreakpointManager::getRequestedLines (const jam::JsonDocument& document, const jam::Document::Element* requestedBreakpoints) const
{
    jam::Array<int> requestedLines;

    if (requestedBreakpoints != nullptr)
    {
        for (auto* requested : *requestedBreakpoints)
        {
            const auto& line { document.get (*requested, Id::line) };
            requestedLines.add (jam::String::getNumber<int> (document.getView (line)));
        }
    }

    return requestedLines;
}

void BreakpointManager::onSetBreakpoints (jam::String& json, const jam::String& rawSourcePath, const jam::JsonDocument& document, const jam::Document::Element* requestedBreakpoints)
{
    const jam::String normalizedKey { normalizePath (rawSourcePath) };
    const auto requestedLines (getRequestedLines (document, requestedBreakpoints));

    auto existingLines (removeOrphanedBreakpoints (normalizedKey, requestedLines));

    for (const auto line : requestedLines)
    {
        std::uint16_t dapId { nextDapId };

        const auto existingEntry { existingLines.find (line) };

        if (existingEntry != existingLines.end())
        {
            const auto& [existingLine, existingDapId] { *existingEntry };
            dapId = existingDapId;
        }
        else
        {
            addBreakpoint (normalizedKey, line, nextDapId);
            existingLines.set (line, nextDapId);
            ++nextDapId;
        }

        appendBreakpoint (json, dapId, breakpoints.at (dapId), rawSourcePath);
    }
}

jam::Strings BreakpointManager::onModuleLoad (const jam::String& imageName)
{
    jam::Strings events;

    if (hasUnresolvedBreakpoints())
    {
        session.loadModuleSymbols (imageName);
        events = onSymbolsLoaded();
    }

    return events;
}

jam::Strings BreakpointManager::onReload()
{
    jam::Strings events;

    if (hasUnresolvedBreakpoints())
    {
        session.forceReloadAllSymbols();
        events = onSymbolsLoaded();
    }

    return events;
}

jam::Strings BreakpointManager::onSymbolsLoaded()
{
    jam::Strings events;

    for (auto& [entryDapId, entryInfo] : breakpoints)
    {
        if (not entryInfo.engineId.has_value())
        {
            setBreakpointLocation (entryInfo);

            if (entryInfo.engineId.has_value() and entryInfo.resolvedLine != 0)
            {
                jam::String event;
                dap::appendBreakpointChangedEvent (event, static_cast<int> (entryDapId), entryInfo.resolvedLine);
                events.add (event);

#if JAM_DEBUG
                jam::Logger::write (text::Diagnostics::breakpointDeferred, entryDapId, entryInfo.line, entryInfo.resolvedLine);
#endif
            }
        }
    }

    return events;
}

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
