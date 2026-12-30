#include "Session.h"

Session::Session (jam::Model& model, const jam::String& handle)
{
    row.setProperty (Id::id, jam::PropertyValue { handle });
    row.setProperty (Id::nextSequenceNumber, jam::PropertyValue { 1 });
    row.setProperty (Id::events, jam::PropertyValue { jam::String {} });
    row.setProperty (Id::numMessages, jam::PropertyValue { 0 });
    row.setProperty (Id::isOpen, jam::PropertyValue { 1 });
    row.appendChild (eventsTree);
    row.appendChild (pendingTree);
    model.getProperties().appendChild (row);
}

Session::~Session()
{
    auto parent { row.getParent() };

    if (parent.isValid())
        parent.removeChild (row);
}

bool Session::open (const jam::File& whatdbgFile, const jam::File& workingDirectory)
{
    static constexpr double maximumPeriodMilliseconds { 0.0 };

    EXPECT (onResponse != nullptr and onToolError != nullptr);

    client.onBytesReady = [this] (int)
    {
        parameters.store (numMessagesSlot, parameters.load<int> (numMessagesSlot) + 1);
    };

    client.onExit = [this] (int)
    {
        parameters.store (isOpenSlot, 0);
    };

    return client.open (jam::Strings { whatdbgFile.getFullPathName() },
                        workingDirectory,
                        jam::StdioClient::wantStdOut,
                        nullptr,
                        bufferSize,
                        maximumPeriodMilliseconds);
}

void Session::startHandshake (const jam::String& requestId,
                              const jam::Identifier& followUpCommand,
                              const jam::JsonDocument& document,
                              const jam::Document::Element& arguments)
{
    jam::String followUpArguments;

    jam::JsonWriter::appendObject (followUpArguments, [&followUpCommand, &document, &arguments] (jam::String& members)
    {
        appendObjectMembers (members, document, arguments, {});

        if (followUpCommand == Id::launch)
        {
            jam::JsonWriter::appendKey (members, Id::console);
            jam::JsonWriter::appendString (members, Id::internalConsole);
        }
    });

    jam::String initializeArguments;

    jam::JsonWriter::appendObject (initializeArguments, [] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::adapterId);
        jam::JsonWriter::appendString (members, text::Tokens::adapterName);
        jam::JsonWriter::appendKey (members, Id::supportsRunInTerminalRequest);
        jam::JsonWriter::appendBoolean (members, false);
    });

    sendRequest (requestId,
                 Id::initialize,
                 initializeArguments,
                 followUpCommand,
                 followUpArguments);
}

void Session::send (const jam::String& requestId,
                    std::string_view command,
                    const jam::JsonDocument& document,
                    const jam::Document::Element& arguments)
{
    if (jam::PropertyConvert::toInt (row.getProperty (Id::isOpen)) != 0)
    {
        jam::String argumentsJson;

        jam::JsonWriter::appendObject (argumentsJson, [&document, &arguments] (jam::String& members)
        {
            appendObjectMembers (members, document, arguments, Id::session);
        });

        sendRequest (requestId, command, argumentsJson, {}, {});
    }
    else
    {
        onToolError (requestId, text::Diagnostics::failSessionEnded);
    }
}

bool Session::requestEvents (const jam::String& requestId, int timeoutMilliseconds)
{
    if (eventsTree.getNumChildren() > 0)
    {
        sendQueuedEvents (requestId);
    }
    else if (jam::PropertyConvert::toString (row.getProperty (Id::events)).isNotEmpty())
    {
        onToolError (requestId, text::Diagnostics::failEventsWaiting);
    }
    else if (timeoutMilliseconds == 0)
    {
        onResponse (requestId, text::Tokens::emptyArray);
    }
    else
    {
        row.setProperty (Id::events, jam::PropertyValue { requestId });
        startTimer (timeoutMilliseconds);
    }

    return jam::PropertyConvert::toInt (row.getProperty (Id::isOpen)) != 0;
}

void Session::cancelRequest (const jam::String& requestId)
{
    if (jam::PropertyConvert::toString (row.getProperty (Id::events)).compare (requestId) == 0)
    {
        stopTimer();
        row.setProperty (Id::events, jam::PropertyValue { jam::String {} });
    }

    const auto pendingRow { pendingTree.getChildWithProperty (Id::id, jam::PropertyValue { requestId }) };

    if (pendingRow.isValid())
    {
        const jam::String prepareCommand { jam::PropertyConvert::toString (pendingRow.getProperty (Id::prepare)) };
        const jam::Identifier startCommand { prepareCommand.isNotEmpty()
                                                 ? prepareCommand
                                                 : jam::PropertyConvert::toString (pendingRow.getProperty (Id::command)) };

        pendingTree.removeChild (pendingRow);

        if (startCommand == Id::launch)
            sendRequest (requestId, Id::terminate, text::Tokens::emptyObject, {}, {});
        else if (startCommand == Id::attach)
            sendRequest (requestId, Id::disconnect, text::Tokens::emptyObject, {}, {});
    }
}

bool Session::setPendingMessages()
{
    bool hasFailed { false };

    client.applyPendingData ([this, &hasFailed] (const char* data, int size)
    {
        const int numConsumed { jam::StdioProtocol::applyMessages (data, size, [this, &hasFailed] (std::string_view body)
        {
            if (setMessage (body)) return true;

            hasFailed = true;
            return false;
        }) };

        if (numConsumed == 0 and size >= bufferSize)
            hasFailed = true;

        return numConsumed;
    });

    return not hasFailed;
}

bool Session::setClosed()
{
    jam::ignoreUnused (setPendingMessages());
    client.close();

    while (pendingTree.getNumChildren() > 0)
    {
        const auto pendingRow { pendingTree.getChild (0) };
        const jam::String requestId { jam::PropertyConvert::toString (pendingRow.getProperty (Id::id)) };

        pendingTree.removeChild (0);
        onToolError (requestId, text::Diagnostics::failSessionEnded);
    }

    const jam::String waitingId { jam::PropertyConvert::toString (row.getProperty (Id::events)) };

    if (waitingId.isNotEmpty())
        sendQueuedEvents (waitingId);

    if (eventsTree.getNumChildren() > 0)
    {
        startTimer (closedDrainTimeoutMs);
        return true;
    }

    return false;
}

void Session::timerCallback()
{
    const jam::String waitingId { jam::PropertyConvert::toString (row.getProperty (Id::events)) };

    if (waitingId.isNotEmpty())
    {
        sendQueuedEvents (waitingId);
    }
    else
    {
        stopTimer();
        eventsTree.removeAllChildren();

        if (onExpired != nullptr)
            onExpired();
    }
}

void Session::sendRequest (const jam::String& requestId,
                           std::string_view command,
                           std::string_view argumentsJson,
                           std::string_view prepareCommand,
                           std::string_view prepareArguments)
{
    const int sequenceNumber { jam::PropertyConvert::toInt (row.getProperty (Id::nextSequenceNumber)) };
    row.setProperty (Id::nextSequenceNumber, jam::PropertyValue { sequenceNumber + 1 });

    jam::String json;

    jam::JsonWriter::appendObject (json, [sequenceNumber, command, argumentsJson] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::seq);
        jam::String::appendDecimal (members, sequenceNumber);
        jam::JsonWriter::appendKey (members, Id::type);
        jam::JsonWriter::appendString (members, Id::request);
        jam::JsonWriter::appendKey (members, Id::command);
        jam::JsonWriter::appendString (members, command);
        jam::JsonWriter::appendKey (members, Id::arguments);
        jam::String::appendBytes (members, argumentsJson);
    });

    jam::StdioProtocol::writeMessage (client, json);

    jam::Properties pendingRow { jam::Identifier::toType (Id::row) };

    pendingRow.setProperty (Id::requestSeq, jam::PropertyValue { sequenceNumber });
    pendingRow.setProperty (Id::id, jam::PropertyValue { requestId });
    pendingRow.setProperty (Id::command, jam::PropertyValue { jam::String { command } });

    if (not prepareCommand.empty())
    {
        pendingRow.setProperty (Id::prepare, jam::PropertyValue { jam::String { prepareCommand } });
        pendingRow.setProperty (Id::arguments, jam::PropertyValue { jam::String { prepareArguments } });
    }

    pendingTree.appendChild (pendingRow);
}

bool Session::setMessage (std::string_view body)
{
    const auto document { jam::JsonDocument::read (body) };

    if (document != nullptr)
    {
        const auto* root { document->getChildByToken (*document->getRoot(), document->getValue()) };

        if (root != nullptr and root->id == Id::object and document->contains (*root, Id::type))
        {
            const jam::Identifier type { document->getString (document->get (*root, Id::type)) };

            if (type == Id::response)
                return setResponse (*document, *root);

            if (type == Id::event)
            {
                jam::Properties entry { jam::Identifier::toType (Id::row) };

                entry.setProperty (Id::output, jam::PropertyValue { std::make_shared<const jam::MemoryBlock> (body.data(), body.size()) });
                eventsTree.appendChild (entry);

                const jam::String waitingId { jam::PropertyConvert::toString (row.getProperty (Id::events)) };

                if (waitingId.isNotEmpty())
                    sendQueuedEvents (waitingId);
            }
        }
    }

    return true;
}

bool Session::setResponse (const jam::JsonDocument& document, const jam::Document::Element& root)
{
    if (document.contains (root, Id::requestSeq))
    {
        const int requestSeq { jam::String::getNumber<int> (document.getView (document.get (root, Id::requestSeq))) };
        const auto pendingRow { pendingTree.getChildWithProperty (Id::requestSeq, jam::PropertyValue { requestSeq }) };

        if (pendingRow.isValid())
        {
            const jam::String requestId { jam::PropertyConvert::toString (pendingRow.getProperty (Id::id)) };
            const jam::String prepareCommand { jam::PropertyConvert::toString (pendingRow.getProperty (Id::prepare)) };
            const jam::String prepareArguments { jam::PropertyConvert::toString (pendingRow.getProperty (Id::arguments)) };
            const jam::Identifier command { jam::PropertyConvert::toString (pendingRow.getProperty (Id::command)) };
            const bool isStarted { command == Id::launch or command == Id::attach };

            pendingTree.removeChild (pendingRow);

            const bool isSuccess { document.contains (root, Id::success)
                                   and document.getBoolean (document.get (root, Id::success)) };

            if (isSuccess)
            {
                if (prepareCommand.isNotEmpty())
                {
                    sendRequest (requestId,
                                 prepareCommand,
                                 prepareArguments,
                                 {},
                                 {});
                }
                else if (isStarted)
                {
                    const jam::String sessionHandle { jam::PropertyConvert::toString (row.getProperty (Id::id)) };
                    jam::String json;

                    jam::JsonWriter::appendObject (json, [&sessionHandle] (jam::String& members)
                    {
                        jam::JsonWriter::appendKey (members, Id::session);
                        jam::JsonWriter::appendString (members, sessionHandle);
                    });

                    onResponse (requestId, json);
                }
                else
                {
                    onResponse (requestId, document.contains (root, Id::body)
                                               ? getValueView (document, root, document.get (root, Id::body))
                                               : std::string_view { text::Tokens::emptyObject });
                }
            }
            else
            {
                const auto errorMessage { document.contains (root, Id::message)
                                              ? document.getString (document.get (root, Id::message))
                                              : std::string_view { text::Diagnostics::failRequest } };

                onToolError (requestId, errorMessage);

                if (prepareCommand.isNotEmpty() or isStarted)
                    return false;
            }
        }
    }

    return true;
}

void Session::sendQueuedEvents (const jam::String& requestId)
{
    stopTimer();
    row.setProperty (Id::events, jam::PropertyValue { jam::String {} });

    const auto json { getQueuedEventsJson() };
    eventsTree.removeAllChildren();
    onResponse (requestId, json);
}

jam::String Session::getQueuedEventsJson() const
{
    jam::String json;

    jam::JsonWriter::appendArray (json, [this] (jam::String& entries)
    {
        for (int index { 0 }; index < eventsTree.getNumChildren(); ++index)
        {
            const auto value { eventsTree.getChild (index).getProperty (Id::output) };

            if (const auto* block { std::get_if<std::shared_ptr<const jam::MemoryBlock>> (&value) }; block != nullptr and *block != nullptr)
            {
                jam::JsonWriter::appendSeparator (entries);
                jam::String::appendBytes (entries, (*block)->getView());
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
