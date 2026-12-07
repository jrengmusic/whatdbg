/** @file Types.cpp
 *  @brief DAP message builders: sequence numbers, the response and event envelopes, the capability list, and the stopped, process, output, and exception events.
 */

#include "Types.h"
#include "../WHATDBGModel.h"

namespace dap
{

int nextSeq () noexcept
{
    auto& model { *WHATDBGModel::getInstance () };
    auto* sequenceNumber { model.getParameter<jam::Parameter<int>> (model.sessionTag, Id::nextSequenceNumber) };
    const int value { sequenceNumber->getValue () };

    model.storeValue (model.sessionTag, Id::nextSequenceNumber, value + 1);

    return value;
}

void appendMessageMembers (jam::String& json, std::string_view type)
{
    jam::JsonWriter::appendKey (json, Id::seq);
    jam::String::appendDecimal (json, nextSeq ());
    jam::JsonWriter::appendKey (json, Id::type);
    jam::JsonWriter::appendString (json, type);
}

void appendResponseMembers (jam::String& json, int requestSeq, std::string_view command, bool isSuccess)
{
    appendMessageMembers (json, jam::Strings::getView (Id::response.toString ()));
    jam::JsonWriter::appendKey (json, Id::requestSeq);
    jam::String::appendDecimal (json, requestSeq);
    jam::JsonWriter::appendKey (json, Id::command);
    jam::JsonWriter::appendString (json, command);
    jam::JsonWriter::appendKey (json, Id::success);
    jam::JsonWriter::appendBoolean (json, isSuccess);
}

void appendEventMembers (jam::String& json, std::string_view event)
{
    appendMessageMembers (json, jam::Strings::getView (Id::event.toString ()));
    jam::JsonWriter::appendKey (json, Id::event);
    jam::JsonWriter::appendString (json, event);
}

void appendRequestMembers (jam::String& json, std::string_view command)
{
    appendMessageMembers (json, jam::Strings::getView (Id::request.toString ()));
    jam::JsonWriter::appendKey (json, Id::command);
    jam::JsonWriter::appendString (json, command);
}

void appendResponse (jam::String& json, int requestSeq, std::string_view command, bool isSuccess)
{
    jam::JsonWriter::appendObject (json, [requestSeq, command, isSuccess] (jam::String& members)
    {
        appendResponseMembers (members, requestSeq, command, isSuccess);
    });
}

void appendErrorResponse (jam::String& json, int requestSeq, std::string_view command, std::string_view message)
{
    jam::JsonWriter::appendObject (json, [requestSeq, command, message] (jam::String& members)
    {
        appendResponseMembers (members, requestSeq, command, false);
        jam::JsonWriter::appendKey (members, Id::message);
        jam::JsonWriter::appendString (members, message);
    });
}

void appendEvent (jam::String& json, std::string_view event)
{
    jam::JsonWriter::appendObject (json, [event] (jam::String& members)
    {
        appendEventMembers (members, event);
    });
}

jam::JsonDocument getRequest (std::string_view command)
{
    jam::String json;

    jam::JsonWriter::appendObject (json, [command] (jam::String& members)
    {
        appendRequestMembers (members, command);
    });

    return std::move (*jam::JsonDocument::parse (std::move (json)));
}

void appendBreakpointChangedEvent (jam::String& json, int dapId, int line)
{
    appendEvent (json, jam::Strings::getView (Id::breakpoint.toString ()), [dapId, line] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::reason);
        jam::JsonWriter::appendString (body, jam::Strings::getView (Id::changed.toString ()));
        jam::JsonWriter::appendKey (body, Id::breakpoint);
        jam::JsonWriter::appendObject (body, [dapId, line] (jam::String& breakpoint)
        {
            jam::JsonWriter::appendKey (breakpoint, Id::id);
            jam::String::appendDecimal (breakpoint, dapId);
            jam::JsonWriter::appendKey (breakpoint, Id::verified);
            jam::JsonWriter::appendBoolean (breakpoint, true);
            jam::JsonWriter::appendKey (breakpoint, Id::line);
            jam::String::appendDecimal (breakpoint, line);
        });
    });
}

void appendSource (jam::String& json, std::string_view name, std::string_view path)
{
    jam::JsonWriter::appendObject (json, [name, path] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::name);
        jam::JsonWriter::appendString (members, name);
        jam::JsonWriter::appendKey (members, Id::path);
        jam::JsonWriter::appendString (members, path);
    });
}

void appendCapabilities (jam::String& json)
{
    static const std::vector<std::pair<jam::Identifier, bool>> capabilityFlags
    {
        { Id::supportsConfigurationDoneRequest,   true },
        { Id::supportsFunctionBreakpoints,        false },
        { Id::supportsConditionalBreakpoints,     false },
        { Id::supportsHitConditionalBreakpoints,  false },
        { Id::supportsEvaluateForHovers,          true },
        { Id::supportsSetVariable,                false },
        { Id::supportsStepBack,                   false },
        { Id::supportsRestartFrame,               false },
        { Id::supportsGotoTargetsRequest,         false },
        { Id::supportsStepInTargetsRequest,       false },
        { Id::supportsCompletionsRequest,         false },
        { Id::supportsModulesRequest,             false },
        { Id::supportsExceptionOptions,           false },
        { Id::supportsValueFormattingOptions,     false },
        { Id::supportsExceptionInfoRequest,       true },
        { Id::supportTerminateDebuggee,           true },
        { Id::supportsDelayedStackTraceLoading,   false },
        { Id::supportsLoadedSourcesRequest,       false },
        { Id::supportsLogPoints,                  false },
        { Id::supportsTerminateThreadsRequest,    false },
        { Id::supportsSetExpression,              false },
        { Id::supportsTerminateRequest,           true },
        { Id::supportsDataBreakpoints,            false },
        { Id::supportsReadMemoryRequest,          false },
        { Id::supportsDisassembleRequest,         false },
        { Id::supportsCancelRequest,              false },
        { Id::supportsBreakpointLocationsRequest, false },
        { Id::supportsClipboardContext,           false },
        { Id::supportsSteppingGranularity,        false },
        { Id::supportsInstructionBreakpoints,     false },
        { Id::supportsExceptionFilterOptions,     false }
    };

    for (const auto& [capabilityName, isSupported] : capabilityFlags)
    {
        jam::JsonWriter::appendKey (json, capabilityName);
        jam::JsonWriter::appendBoolean (json, isSupported);
    }
}

void appendRunInTerminalArguments (jam::String& json, const jam::Identifier& type, std::string_view cwd, const jam::Strings& args)
{
    jam::JsonWriter::appendKey (json, Id::kind);
    jam::JsonWriter::appendString (json, jam::Strings::getView (type.toString ()));

    if (not cwd.empty ())
    {
        jam::JsonWriter::appendKey (json, Id::cwd);
        jam::JsonWriter::appendString (json, cwd);
    }

    jam::JsonWriter::appendKey (json, Id::args);
    jam::JsonWriter::appendArray (json, [&args] (jam::String& elements)
    {
        for (int i { 0 }; i < args.size (); ++i)
        {
            jam::JsonWriter::appendSeparator (elements);
            jam::JsonWriter::appendString (elements, args.getView (i));
        }
    });
}

jam::String getStoppedEvent (std::string_view reason, int threadId)
{
    jam::String json;

    appendEvent (json, jam::Strings::getView (Id::stopped.toString ()), [reason, threadId] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::reason);
        jam::JsonWriter::appendString (body, reason);
        jam::JsonWriter::appendKey (body, Id::threadId);
        jam::String::appendDecimal (body, threadId);
        jam::JsonWriter::appendKey (body, Id::allThreadsStopped);
        jam::JsonWriter::appendBoolean (body, true);
    });

    return json;
}

jam::String getExceptionDescription (juce::int64 exceptionCode, juce::int64 exceptionAddress)
{
    jam::String description { "0x" };
    jam::Codec::Hex::appendEncoded (description, static_cast<std::uint64_t> (exceptionCode));
    jam::String::appendBytes (description, " at 0x");
    jam::Codec::Hex::appendEncoded (description, static_cast<std::uint64_t> (exceptionAddress));

    return description;
}

jam::String getExceptionStoppedEvent (std::string_view exceptionName, std::string_view description, int threadId)
{
    jam::String json;

    appendEvent (json, jam::Strings::getView (Id::stopped.toString ()), [exceptionName, description, threadId] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::reason);
        jam::JsonWriter::appendString (body, jam::Strings::getView (Id::exception.toString ()));
        jam::JsonWriter::appendKey (body, Id::text);
        jam::JsonWriter::appendString (body, exceptionName);
        jam::JsonWriter::appendKey (body, Id::description);
        jam::JsonWriter::appendString (body, description);
        jam::JsonWriter::appendKey (body, Id::threadId);
        jam::String::appendDecimal (body, threadId);
        jam::JsonWriter::appendKey (body, Id::allThreadsStopped);
        jam::JsonWriter::appendBoolean (body, true);
    });

    return json;
}

jam::String getExceptionOutputEvent (std::string_view exceptionName, std::string_view description)
{
    jam::String json;

    appendEvent (json, jam::Strings::getView (Id::output.toString ()), [exceptionName, description] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::category);
        jam::JsonWriter::appendString (body, jam::Strings::getView (Id::standardError.toString ()));
        jam::JsonWriter::appendKey (body, Id::output);
        jam::JsonWriter::appendString (body, jam::String { "Unhandled exception: " } + exceptionName + " " + description + "\n");
    });

    return json;
}

jam::String getProcessEvent (std::string_view name, std::uint32_t processId, std::string_view startMethod)
{
    jam::String json;

    appendEvent (json, jam::Strings::getView (Id::process.toString ()), [name, processId, startMethod] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::name);
        jam::JsonWriter::appendString (body, name);
        jam::JsonWriter::appendKey (body, Id::systemProcessId);
        jam::String::appendDecimal (body, static_cast<int> (processId));
        jam::JsonWriter::appendKey (body, Id::isLocalProcess);
        jam::JsonWriter::appendBoolean (body, true);
        jam::JsonWriter::appendKey (body, Id::startMethod);
        jam::JsonWriter::appendString (body, startMethod);
    });

    return json;
}

jam::String getOutputEvent (std::string_view category, std::string_view output)
{
    jam::String json;

    appendEvent (json, jam::Strings::getView (Id::output.toString ()), [category, output] (jam::String& body)
    {
        jam::JsonWriter::appendKey (body, Id::category);
        jam::JsonWriter::appendString (body, category);
        jam::JsonWriter::appendKey (body, Id::output);
        jam::JsonWriter::appendString (body, output);
    });

    return json;
}

} // namespace dap
