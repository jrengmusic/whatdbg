#include "Session.h"

Session::Session (jam::Model& model, const jam::String& handle)
{
    row.setProperty (Id::id.toJuceIdentifier(), handle.toJuceString(), nullptr);
    row.setProperty (Id::nextSeq.toJuceIdentifier(), 1, nullptr);
    row.setProperty (Id::events.toJuceIdentifier(), juce::String {}, nullptr);
    row.setProperty (Id::numMessages.toJuceIdentifier(), 0, nullptr);
    row.setProperty (Id::isOpen.toJuceIdentifier(), 1, nullptr);
    row.appendChild (eventsTree, nullptr);
    row.appendChild (pendingTree, nullptr);
    model.state.appendChild (row, nullptr);
}

Session::~Session()
{
    stopTimer();

    auto parent { row.getParent() };

    if (parent.isValid())
        parent.removeChild (row, nullptr);
}

bool Session::open (const juce::File& whatdbgFile, const juce::File& workingDirectory)
{
    jassert (onResponse != nullptr and onToolError != nullptr and onFailed != nullptr);

    client.onBytesReady = [this] (int)
    {
        numMessages.setValue (numMessages.getValue() + 1);
    };

    client.onExit = [this] (int)
    {
        isOpen.setValue (0);
    };

    return client.open (jam::Strings { whatdbgFile.getFullPathName() },
                        workingDirectory,
                        jam::StdioClient::wantStdOut,
                        nullptr,
                        bufferSize,
                        maximumPeriodMilliseconds);
}

void Session::startHandshake (const jam::String& requestId,
                              std::string_view followUpCommand,
                              const jam::JsonDocument& document,
                              const jam::Document::Element& arguments)
{
    static constexpr std::string_view adapterIdKey { "adapterID" };
    static constexpr std::string_view adapterIdValue { "whatdbg-mcp" };

    jam::String followUpArguments;

    jam::JsonWriter::appendObject (followUpArguments, [followUpCommand, &document, &arguments] (jam::String& members)
    {
        appendObjectMembers (members, document, arguments, {});

        if (followUpCommand.compare (jam::Strings::getView (Id::launch.toString())) == 0)
        {
            jam::JsonWriter::appendKey (members, Id::console);
            jam::JsonWriter::appendString (members, jam::Strings::getView (Id::internalConsole.toString()));
        }
    });

    jam::String initializeArguments;

    jam::JsonWriter::appendObject (initializeArguments, [] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, adapterIdKey);
        jam::JsonWriter::appendString (members, adapterIdValue);
        jam::JsonWriter::appendKey (members, Id::supportsRunInTerminalRequest);
        jam::JsonWriter::appendBoolean (members, false);
    });

    sendRequest (requestId,
                 jam::Strings::getView (Id::initialize.toString()),
                 initializeArguments,
                 followUpCommand,
                 followUpArguments,
                 {});
}

void Session::send (const jam::String& requestId,
                    std::string_view command,
                    const jam::JsonDocument& document,
                    const jam::Document::Element& arguments)
{
    jam::String argumentsJson;

    jam::JsonWriter::appendObject (argumentsJson, [&document, &arguments] (jam::String& members)
    {
        appendObjectMembers (members, document, arguments, jam::Strings::getView (Id::session.toString()));
    });

    sendRequest (requestId, command, argumentsJson, {}, {}, {});
}

void Session::requestEvents (const jam::String& requestId, int timeoutMs)
{
    static constexpr std::string_view eventsAlreadyWaitingMessage { "events already waiting" };

    if (eventsTree.getNumChildren() > 0)
    {
        const auto json { getQueuedEventsJson() };
        eventsTree.removeAllChildren (nullptr);
        onResponse (requestId, json);
    }
    else if (row[Id::events.toJuceIdentifier()].toString().isNotEmpty())
    {
        onToolError (requestId, eventsAlreadyWaitingMessage);
    }
    else if (timeoutMs == 0)
    {
        onResponse (requestId, emptyArray);
    }
    else
    {
        row.setProperty (Id::events.toJuceIdentifier(), requestId.toJuceString(), nullptr);
        startTimer (timeoutMs);
    }
}

void Session::cancelRequest (const jam::String& requestId)
{
    if (jam::String { row[Id::events.toJuceIdentifier()].toString() }.compare (requestId) == 0)
    {
        stopTimer();
        row.setProperty (Id::events.toJuceIdentifier(), juce::String {}, nullptr);
    }
}

void Session::setPendingMessages()
{
    bool hasFailed { false };

    client.applyPendingData ([this, &hasFailed] (const char* data, int size)
    {
        return jam::StdioProtocol::applyMessages (data, size, [this, &hasFailed] (std::string_view body)
        {
            if (not setMessage (body))
            {
                hasFailed = true;
                return false;
            }

            return true;
        });
    });

    if (hasFailed)
        onFailed (jam::String { row[Id::id.toJuceIdentifier()].toString() });
}

void Session::setClosed()
{
    static constexpr std::string_view sessionEndedMessage { "session ended" };

    stopTimer();

    client.applyPendingData ([this] (const char* data, int size)
    {
        return jam::StdioProtocol::applyMessages (data, size, [this] (std::string_view body)
        {
            return setMessage (body);
        });
    });

    while (pendingTree.getNumChildren() > 0)
    {
        const auto pendingRow { pendingTree.getChild (0) };
        const jam::String requestId { pendingRow[Id::id.toJuceIdentifier()].toString() };

        pendingTree.removeChild (0, nullptr);
        onToolError (requestId, sessionEndedMessage);
    }

    const jam::String waitingId { row[Id::events.toJuceIdentifier()].toString() };

    if (waitingId.isNotEmpty())
    {
        row.setProperty (Id::events.toJuceIdentifier(), juce::String {}, nullptr);
        const auto json { getQueuedEventsJson() };
        eventsTree.removeAllChildren (nullptr);
        onResponse (waitingId, json);
    }
}

void Session::timerCallback()
{
    stopTimer();

    const jam::String waitingId { row[Id::events.toJuceIdentifier()].toString() };

    if (waitingId.isNotEmpty())
    {
        row.setProperty (Id::events.toJuceIdentifier(), juce::String {}, nullptr);
        onResponse (waitingId, emptyArray);
    }
}

void Session::sendRequest (const jam::String& requestId,
                           std::string_view command,
                           std::string_view argumentsJson,
                           std::string_view prepareCommand,
                           std::string_view prepareArguments,
                           const jam::String& sessionHandle)
{
    const int seq { static_cast<int> (row[Id::nextSeq.toJuceIdentifier()]) };
    row.setProperty (Id::nextSeq.toJuceIdentifier(), seq + 1, nullptr);

    jam::String json;

    jam::JsonWriter::appendObject (json, [seq, command, argumentsJson] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::seq);
        jam::String::appendDecimal (members, seq);
        jam::JsonWriter::appendKey (members, Id::type);
        jam::JsonWriter::appendString (members, jam::Strings::getView (Id::request.toString()));
        jam::JsonWriter::appendKey (members, Id::command);
        jam::JsonWriter::appendString (members, command);
        jam::JsonWriter::appendKey (members, Id::arguments);
        jam::String::appendBytes (members, argumentsJson);
    });

    jam::StdioProtocol::writeMessage (client, json);

    juce::ValueTree pendingRow { jam::Identifier::toType (Id::row).toJuceIdentifier() };

    pendingRow.setProperty (Id::requestSeq.toJuceIdentifier(), seq, nullptr);
    pendingRow.setProperty (Id::id.toJuceIdentifier(), requestId.toJuceString(), nullptr);

    if (not prepareCommand.empty())
    {
        pendingRow.setProperty (Id::prepare.toJuceIdentifier(), jam::String { prepareCommand }.toJuceString(), nullptr);
        pendingRow.setProperty (Id::arguments.toJuceIdentifier(), jam::String { prepareArguments }.toJuceString(), nullptr);
    }

    if (sessionHandle.isNotEmpty())
        pendingRow.setProperty (Id::session.toJuceIdentifier(), sessionHandle.toJuceString(), nullptr);

    pendingTree.appendChild (pendingRow, nullptr);
}

bool Session::setMessage (std::string_view body)
{
    const auto document { jam::JsonDocument::read (body) };

    if (document != nullptr)
    {
        const auto* root { document->getChildByToken (*document->getRoot(), document->getValue()) };

        if (root != nullptr and root->id == Id::object and document->contains (*root, jam::Strings::getView (Id::type.toString())))
        {
            const auto type { document->getString (document->get (*root, jam::Strings::getView (Id::type.toString()))) };

            if (type.compare (jam::Strings::getView (Id::response.toString())) == 0)
                return setResponse (*document, *root);

            if (type.compare (jam::Strings::getView (Id::event.toString())) == 0)
            {
                juce::ValueTree entry { jam::Identifier::toType (Id::row).toJuceIdentifier() };

                entry.setProperty (Id::output.toJuceIdentifier(), juce::var { juce::MemoryBlock { body.data(), body.size() } }, nullptr);
                eventsTree.appendChild (entry, nullptr);

                const jam::String waitingId { row[Id::events.toJuceIdentifier()].toString() };

                if (waitingId.isNotEmpty())
                {
                    stopTimer();
                    row.setProperty (Id::events.toJuceIdentifier(), juce::String {}, nullptr);
                    const auto json { getQueuedEventsJson() };
                    eventsTree.removeAllChildren (nullptr);
                    onResponse (waitingId, json);
                }
            }
        }
    }

    return true;
}

bool Session::setResponse (const jam::JsonDocument& document, const jam::Document::Element& root)
{
    static constexpr std::string_view emptyObject { "{}" };
    static constexpr std::string_view requestFailedMessage { "request failed" };

    if (document.contains (root, jam::Strings::getView (Id::requestSeq.toString())))
    {
        const auto requestSeq { jam::String::getNumber<int> (document.getView (document.get (root, jam::Strings::getView (Id::requestSeq.toString())))) };
        const auto pendingRow { pendingTree.getChildWithProperty (Id::requestSeq.toJuceIdentifier(), requestSeq) };

        if (pendingRow.isValid())
        {
            const jam::String requestId { pendingRow[Id::id.toJuceIdentifier()].toString() };
            const jam::String prepareCommand { pendingRow[Id::prepare.toJuceIdentifier()].toString() };
            const jam::String prepareArguments { pendingRow[Id::arguments.toJuceIdentifier()].toString() };
            const jam::String sessionHandle { pendingRow[Id::session.toJuceIdentifier()].toString() };

            pendingTree.removeChild (pendingRow, nullptr);

            const bool isSuccess { document.contains (root, jam::Strings::getView (Id::success.toString()))
                                   and document.getBoolean (document.get (root, jam::Strings::getView (Id::success.toString()))) };

            if (isSuccess)
            {
                if (prepareCommand.isNotEmpty())
                {
                    sendRequest (requestId,
                                 prepareCommand,
                                 prepareArguments,
                                 {},
                                 {},
                                 jam::String { row[Id::id.toJuceIdentifier()].toString() });
                }
                else if (sessionHandle.isNotEmpty())
                {
                    jam::String json;

                    jam::JsonWriter::appendObject (json, [&sessionHandle] (jam::String& members)
                    {
                        jam::JsonWriter::appendKey (members, Id::session);
                        jam::JsonWriter::appendString (members, sessionHandle);
                    });

                    onResponse (requestId, json);
                }
                else if (document.contains (root, jam::Strings::getView (Id::body.toString())))
                {
                    const auto bodyView { getValueView (document, root, document.get (root, jam::Strings::getView (Id::body.toString()))) };

                    onResponse (requestId, bodyView);
                }
                else
                {
                    onResponse (requestId, emptyObject);
                }
            }
            else
            {
                const auto errorMessage { document.contains (root, jam::Strings::getView (Id::message.toString()))
                                              ? document.getString (document.get (root, jam::Strings::getView (Id::message.toString())))
                                              : requestFailedMessage };

                onToolError (requestId, errorMessage);

                if (prepareCommand.isNotEmpty() or sessionHandle.isNotEmpty())
                    return false;
            }
        }
    }

    return true;
}

jam::String Session::getQueuedEventsJson() const
{
    jam::String json;

    jam::JsonWriter::appendArray (json, [this] (jam::String& entries)
    {
        for (int index { 0 }; index < eventsTree.getNumChildren(); ++index)
        {
            const auto entry { eventsTree.getChild (index) };

            if (const auto* block { entry[Id::output.toJuceIdentifier()].getBinaryData() }; block != nullptr)
            {
                jam::JsonWriter::appendSeparator (entries);
                jam::String::appendBytes (entries, std::string_view { static_cast<const char*> (block->getData()), block->getSize() });
            }
        }
    });

    return json;
}

void Session::appendObjectMembers (jam::String& members,
                                   const jam::JsonDocument& document,
                                   const jam::Document::Element& object,
                                   std::string_view excludedKey)
{
    const auto& tokens { *object.get<jam::Document::Tokens> (Id::tokens) };

    for (int index { 0 }; index < tokens.size(); index += jam::JsonDocument::numMemberTokens)
    {
        const auto key { document.getString (tokens.at (index)) };

        if (excludedKey.empty() or key.compare (excludedKey) != 0)
        {
            jam::JsonWriter::appendKey (members, key);
            jam::String::appendBytes (members, getValueView (document, object, tokens.at (index + 1)));
        }
    }
}

std::string_view Session::getValueView (const jam::JsonDocument& document,
                                        const jam::Document::Element& container,
                                        const jam::Document::Token& valueToken)
{
    const auto* valueElement { document.getChildByToken (container, valueToken) };

    return valueElement != nullptr ? document.getView (valueElement->get<jam::Document::Tokens> (Id::range)->at (0))
                                   : document.getView (valueToken);
}
