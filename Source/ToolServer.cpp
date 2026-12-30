#include "ToolServer.h"

ToolServer::ToolServer()
{
    for (const auto& command : { Id::launch, Id::attach })
    {
        server.addTool (command,
                        [this] (const jam::Identifier& name, const jam::String& requestId, const jam::JsonDocument& document, const jam::Document::Element& arguments)
                        {
                            startSession (requestId, name, document, arguments);
                        });
    }

    for (const auto& command : { Id::setBreakpoints, Id::configurationDone, Id::threads, Id::stackTrace,
                                 Id::scopes, Id::variables, Id::continueCommand, Id::next, Id::stepIn,
                                 Id::stepOut, Id::pause, Id::exceptionInfo, Id::evaluate, Id::disconnect,
                                 Id::terminate })
    {
        server.addTool (command,
                        [this] (const jam::Identifier& name, const jam::String& requestId, const jam::JsonDocument& document, const jam::Document::Element& arguments)
                        {
                            sendToSession (requestId, name, document, arguments);
                        });
    }

    server.addTool (Id::events,
                    [this] (const jam::Identifier&, const jam::String& requestId, const jam::JsonDocument& document, const jam::Document::Element& arguments)
                    {
                        requestSessionEvents (requestId, document, arguments);
                    });

    server.onCancelled = [this] (const jam::String& requestId)
    {
        for (auto& [handle, session] : sessions)
        {
            jam::ignoreUnused (handle);
            session->cancelRequest (requestId);
        }
    };

    server.onInputClosed = [this]
    {
        quit();
    };

    model.getProperties().addListener (this);
}

ToolServer::~ToolServer()
{
    model.getProperties().removeListener (this);
}

const jam::String ToolServer::getApplicationName()
{
    return jam::String { ProjectInfo::projectName };
}

const jam::String ToolServer::getApplicationVersion()
{
    return jam::String { ProjectInfo::versionString };
}

void ToolServer::initialise (const jam::String&)
{
    server.start();
}

void ToolServer::shutdown()
{
}

void ToolServer::propertyChanged (jam::Properties& tree, const jam::Identifier& property)
{
    if (tree.hasType (jam::Identifier::toType (Id::session)))
    {
        const jam::String handle { jam::PropertyConvert::toString (tree.getProperty (Id::id)) };

        const auto sessionEntry { sessions.find (handle) };

        if (sessionEntry != sessions.end())
        {
            const auto& [sessionHandle, session] { *sessionEntry };
            jam::ignoreUnused (sessionHandle);

            if (property == Id::numMessages)
            {
                if (not session->setPendingMessages())
                {
                    if (not session->setClosed())
                        closeSession (handle);
                }
            }
            else if (property == Id::isOpen and jam::PropertyConvert::toInt (tree.getProperty (property)) == 0)
            {
                if (not session->setClosed())
                    closeSession (handle);
            }
        }
    }
}

void ToolServer::handleAsyncUpdate()
{
    closedSessions.clear();
}

void ToolServer::closeSession (const jam::String& handle)
{
    const auto sessionEntry { sessions.find (handle) };

    if (sessionEntry != sessions.end())
    {
        auto& [sessionHandle, session] { *sessionEntry };
        jam::ignoreUnused (sessionHandle);
        closedSessions.add (std::move (session));
        sessions.erase (sessionEntry);
        triggerAsyncUpdate();
    }
}

void ToolServer::startSession (const jam::String& requestId,
                               const jam::Identifier& command,
                               const jam::JsonDocument& document,
                               const jam::Document::Element& arguments)
{
    const auto workingDirectory { document.contains (arguments, Id::cwd)
                                      ? jam::File { document.getString (document.get (arguments, Id::cwd)) }
                                      : jam::File::getCurrentWorkingDirectory() };
    const jam::String handle { jam::UUID {}.value };
    auto session { std::make_unique<Session> (model, handle) };

    session->onResponse = [this] (const jam::String& id, std::string_view content)
    {
        server.sendResponse (id, content);
    };

    session->onToolError = [this] (const jam::String& id, std::string_view text)
    {
        server.sendToolError (id, text);
    };

    session->onExpired = [this, handle]
    {
        closeSession (handle);
    };

    const bool isOpened { session->open (jam::File::getCurrentExecutableFile(), workingDirectory) };

    if (isOpened)
    {
        const auto [sessionEntry, isAdded] { sessions.emplace (handle, std::move (session)) };
        EXPECT (isAdded);
        jam::ignoreUnused (isAdded);
        const auto& [sessionHandle, openedSession] { *sessionEntry };
        openedSession->startHandshake (requestId, command, document, arguments);
    }
    else
    {
        server.sendToolError (requestId, text::Diagnostics::failSessionOpen);
    }
}

void ToolServer::sendToSession (const jam::String& requestId,
                                std::string_view command,
                                const jam::JsonDocument& document,
                                const jam::Document::Element& arguments)
{
    const jam::String handle { document.getString (document.get (arguments, Id::session)) };

    const auto sessionEntry { sessions.find (handle) };

    if (sessionEntry != sessions.end())
    {
        const auto& [sessionHandle, session] { *sessionEntry };
        session->send (requestId, command, document, arguments);
    }
    else
    {
        sendUnknownSessionError (requestId, handle);
    }
}

void ToolServer::requestSessionEvents (const jam::String& requestId,
                                       const jam::JsonDocument& document,
                                       const jam::Document::Element& arguments)
{
    const jam::String handle { document.getString (document.get (arguments, Id::session)) };
    const auto timeoutMilliseconds { jam::String::getNumber<int> (document.getView (document.get (arguments, Id::timeoutMs))) };

    const auto sessionEntry { sessions.find (handle) };

    if (sessionEntry != sessions.end())
    {
        const auto& [sessionHandle, session] { *sessionEntry };

        if (not session->requestEvents (requestId, timeoutMilliseconds))
            closeSession (handle);
    }
    else
    {
        sendUnknownSessionError (requestId, handle);
    }
}

void ToolServer::sendUnknownSessionError (const jam::String& requestId, std::string_view handle)
{
    jam::String errorText { text::Diagnostics::failUnknownSession };

    errorText.append (handle);
    server.sendToolError (requestId, errorText);
}
