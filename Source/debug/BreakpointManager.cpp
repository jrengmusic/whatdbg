/** @file BreakpointManager.cpp
 *  @brief Breakpoint registry for DAP setBreakpoints, resolution, and DAP event builders.
 *
 *  Implements all of BreakpointManager. It maps DAP breakpoint requests (file:line)
 *  to engine breakpoint IDs, keeps unresolved entries and retries them on symbol
 *  reload or module load, builds the setBreakpoints response, and builds the stopped
 *  event for a breakpoint or step stop. Path normalization helpers are file-local.
 */

#include <JuceHeader.h>
#include "BreakpointManager.h"

namespace debug
{

BreakpointManager::BreakpointManager (Session& newSession)
    : session { newSession }
{
}

bool BreakpointManager::hasUnresolvedBreakpoints () const noexcept
{
    return std::any_of (breakpoints.begin (), breakpoints.end (), [] (const auto& breakpointEntry)
    {
        const auto& [entryDapId, entryInfo] { breakpointEntry };
        return not entryInfo.engineId.has_value ();
    });
}

void BreakpointManager::setBreakpointLocation (BreakpointInfo& entryInfo) noexcept
{
    const auto location { session.addBreakpointByLocation (entryInfo.sourcePath, entryInfo.line) };

    if (location.has_value ())
    {
        const auto [engineId, resolvedLine] { *location };
        entryInfo.engineId     = engineId;
        entryInfo.resolvedLine = resolvedLine;

#if JUCE_DEBUG
        jam::debug::Log::write ("WHATDBG: breakpoint set dapId="
                                 + jam::String (static_cast<int> (entryInfo.dapId))
                                 + " line=" + jam::String (static_cast<int> (resolvedLine))
                                 + " engineId=" + jam::String (engineId));
#endif
    }
}

void BreakpointManager::appendBreakpointStoppedEvent (jam::String& json, std::int32_t engineId, std::uint32_t threadId) const
{
    const auto breakpointEntry { std::find_if (breakpoints.begin (), breakpoints.end (),
        [engineId] (const auto& entry)
        {
            const auto& [entryDapId, entryInfo] { entry };
            return entryInfo.engineId == engineId;
        }) };
    const bool isBreakpoint { breakpointEntry != breakpoints.end () };

    dap::appendEvent (json, jam::Strings::getView (Id::stopped.toString ()), [isBreakpoint, threadId, breakpointEntry] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::threadId);
        jam::String::appendDecimal (body, static_cast<int> (threadId));
        jam::JsonWriter::appendKey (body, Id::allThreadsStopped);
        jam::JsonWriter::appendBoolean (body, true);
        jam::JsonWriter::appendKey (body, Id::reason);
        jam::JsonWriter::appendString (body, jam::Strings::getView ((isBreakpoint ? Id::breakpoint : Id::step).toString ()));

        if (isBreakpoint)
        {
            const auto& [matchedDapId, matchedInfo] { *breakpointEntry };
            const int hitBreakpointId { static_cast<int> (matchedDapId) };

            jam::JsonWriter::appendKey (body, Id::hitBreakpointIds);
            jam::JsonWriter::appendArray (body, [hitBreakpointId] (jam::String& hitIds) { jam::String::appendDecimal (hitIds, hitBreakpointId); });
        }
    });
}

jam::Strings BreakpointManager::onBreakpointLocationFound (std::int32_t  engineId,
                                                           std::uint16_t resolvedLine)
{
    jam::Strings events;

    const auto breakpointEntry { std::find_if (breakpoints.begin (), breakpoints.end (),
        [engineId] (auto& entry)
        {
            const auto& [entryDapId, entryInfo] { entry };
            return entryInfo.engineId == engineId;
        }) };

    if (breakpointEntry != breakpoints.end ())
    {
        auto& [matchedDapId, matchedInfo] { *breakpointEntry };
        matchedInfo.resolvedLine = resolvedLine;

        jam::String event;
        dap::appendBreakpointChangedEvent (event, static_cast<int> (matchedDapId), static_cast<int> (resolvedLine));
        events.add (event);
    }

    return events;
}

static jam::String normalizePath (std::string_view path) noexcept
{
    return jam::String { path }.replace ("\\", "/");
}

std::unordered_map<std::uint16_t, std::uint16_t> BreakpointManager::removeOrphanedBreakpoints (
    const jam::String&                normalizedKey,
    const std::vector<std::uint16_t>& requestedLines)
{
    std::unordered_map<std::uint16_t, std::uint16_t> existingLines;
    std::vector<std::uint16_t> orphanedDapIds;

    for (const auto& [entryDapId, entryInfo] : breakpoints)
    {
        if (normalizePath (entryInfo.sourcePath).compare (normalizedKey) == 0)
        {
            if (std::find (requestedLines.begin (), requestedLines.end (), entryInfo.line) != requestedLines.end ())
                existingLines.insert_or_assign (entryInfo.line, entryDapId);
            else
                orphanedDapIds.push_back (entryDapId);
        }
    }

    for (const auto orphanedDapId : orphanedDapIds)
    {
        const auto& info { breakpoints.at (orphanedDapId) };

        if (info.engineId.has_value ())
            juce::ignoreUnused (session.removeBreakpoint (*info.engineId));

        breakpoints.erase (orphanedDapId);
    }

    return existingLines;
}

void BreakpointManager::addBreakpoint (const jam::String& rawSourcePath,
                                       std::uint16_t      line,
                                       std::uint16_t      dapId)
{
    BreakpointInfo info {};
    info.dapId      = dapId;
    info.sourcePath = rawSourcePath;
    info.line       = line;

    setBreakpointLocation (info);

#if JUCE_DEBUG
    if (not info.engineId.has_value ())
    {
        jam::debug::Log::write ("WHATDBG: breakpoint pending (module not loaded) " + rawSourcePath + ":"
                                 + jam::String (static_cast<int> (line)) + " dapId="
                                 + jam::String (static_cast<int> (dapId)));
    }
#endif

    breakpoints.insert_or_assign (dapId, std::move (info));
}

void BreakpointManager::appendBreakpoint (jam::String& json, const BreakpointInfo& info, const jam::String& rawSourcePath) const noexcept
{
    const bool isResolved { info.resolvedLine != 0 };

    jam::JsonWriter::appendSeparator (json);
    jam::JsonWriter::appendObject (json, [&info, &rawSourcePath, isResolved] (jam::String& breakpoint)
    {
        jam::JsonWriter::appendKey (breakpoint, Id::id);
        jam::String::appendDecimal (breakpoint, static_cast<int> (info.dapId));
        jam::JsonWriter::appendKey (breakpoint, Id::verified);
        jam::JsonWriter::appendBoolean (breakpoint, isResolved);
        jam::JsonWriter::appendKey (breakpoint, Id::line);
        jam::String::appendDecimal (breakpoint, isResolved ? static_cast<int> (info.resolvedLine) : static_cast<int> (info.line));

        if (not isResolved)
        {
            const jam::String pendingMessage { "WHATDBG: pending - module not loaded for " + rawSourcePath + ":" + jam::String (static_cast<int> (info.line)) };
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

std::vector<std::uint16_t> BreakpointManager::getRequestedLines (const jam::JsonDocument& document, const jam::Document::Element* requestedBreakpoints) const
{
    std::vector<std::uint16_t> requestedLines;

    if (requestedBreakpoints != nullptr)
    {
        for (auto* requested : *requestedBreakpoints)
        {
            const auto& line { document.get (*requested, jam::Strings::getView (Id::line.toString ())) };
            requestedLines.push_back (static_cast<std::uint16_t> (jam::String::getNumber<int> (document.getView (line))));
        }
    }

    return requestedLines;
}

void BreakpointManager::onSetBreakpoints (jam::String& json, const jam::String& rawSourcePath, const jam::JsonDocument& document, const jam::Document::Element* requestedBreakpoints)
{
    const jam::String normalizedKey { normalizePath (rawSourcePath) };
    const auto requestedLines (getRequestedLines (document, requestedBreakpoints));

    const auto existingLines { removeOrphanedBreakpoints (normalizedKey, requestedLines) };

    for (const auto line : requestedLines)
    {
        std::uint16_t dapId { nextDapId };

        const auto existingEntry { existingLines.find (line) };

        if (existingEntry != existingLines.end ())
        {
            const auto& [existingLine, existingDapId] { *existingEntry };
            dapId = existingDapId;
        }
        else
        {
            addBreakpoint (rawSourcePath, line, nextDapId);
            ++nextDapId;
        }

        appendBreakpoint (json, breakpoints.at (dapId), rawSourcePath);
    }
}

jam::Strings BreakpointManager::onModuleLoad (const jam::String& imageName)
{
    jam::Strings events;

    if (hasUnresolvedBreakpoints ())
    {
        juce::ignoreUnused (session.loadModuleSymbols (imageName));
        events = onSymbolsLoaded ();
    }

    return events;
}

jam::Strings BreakpointManager::onReload ()
{
    jam::Strings events;

    if (hasUnresolvedBreakpoints ())
    {
        juce::ignoreUnused (session.forceReloadAllSymbols ());
        events = onSymbolsLoaded ();
    }

    return events;
}

jam::Strings BreakpointManager::onSymbolsLoaded ()
{
    jam::Strings events;

    for (auto& [entryDapId, entryInfo] : breakpoints)
    {
        if (not entryInfo.engineId.has_value ())
        {
            setBreakpointLocation (entryInfo);

            if (entryInfo.engineId.has_value ())
            {
                jam::String event;
                dap::appendBreakpointChangedEvent (event, static_cast<int> (entryDapId), static_cast<int> (entryInfo.resolvedLine));
                events.add (event);

#if JUCE_DEBUG
                jam::debug::Log::write ("WHATDBG: deferred breakpoint resolved on module load"
                                         " dapId=" + jam::String (static_cast<int> (entryDapId))
                                         + " requested=" + jam::String (static_cast<int> (entryInfo.line))
                                         + " resolved=" + jam::String (static_cast<int> (entryInfo.resolvedLine)));
#endif
            }
        }
    }

    return events;
}

} // namespace debug
