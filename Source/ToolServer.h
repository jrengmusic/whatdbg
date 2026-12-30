/**
 * @file ToolServer.h
 * @brief MCP server application that routes whatdbg tool calls to child DAP sessions.
 */

#pragma once
#include <jam.h>
#include "Session.h"

/**
 * @class ToolServer
 * @brief Root MCP stdio application supervising per-session child `whatdbg` DAP processes on the message thread.
 *
 * Exposes `whatdbg_*` debugging tools to AI and IDE MCP clients over `jam::ModelContextServer`, spawning one dedicated
 * `Session` subprocess per `whatdbg_launch` or `whatdbg_attach` call so multiple concurrent debuggees stay isolated.
 * Closed sessions move into `closedSessions` and are destroyed asynchronously in `handleAsyncUpdate()` so a session
 * never deletes itself while its own callback is on the call stack.
 *
 * @code{.cpp}
 * ToolServer app;
 * app.initialise ({});
 * @endcode
 *
 * @see Session, Processor
 */
class ToolServer : public jam::ApplicationBase,
                   private jam::Properties::Listener,
                   private jam::AsyncUpdater
{
public:
    /**
     * @brief Registers all whatdbg MCP tools, binds server callbacks, and listens to model state.
     */
    ToolServer();

    /**
     * @brief Detaches this listener from the properties of the model before destroying sessions and server.
     */
    ~ToolServer() override;

    /**
     * @brief Returns the application name from ProjectInfo.
     *
     * @return The project name string.
     */
    const jam::String getApplicationName() override;

    /**
     * @brief Returns the application version from ProjectInfo.
     *
     * @return The project version string.
     */
    const jam::String getApplicationVersion() override;

    /**
     * @brief Starts the stdio MCP server loop on application startup.
     *
     * @param commandLine  Unused startup command line text.
     */
    void initialise (const jam::String& commandLine) override;

    /**
     * @brief Performs no extra shutdown work; input closure and destructors release state.
     */
    void shutdown() override;

private:
    /**
     * @brief Handles message-thread notifications when a session row updates numMessages or closes.
     *
     * @param tree      Modified row inside the properties of the model.
     * @param property  Identifier of the changed property on tree.
     */
    void propertyChanged (jam::Properties& tree, const jam::Identifier& property) override;

    /** @brief Destroys the sessions in closedSessions, after the callback that closed them has returned. */
    void handleAsyncUpdate() override;

    /**
     * @brief Moves a session to closedSessions and triggers its destruction.
     *
     * A callback of the session can be on the stack, so the destruction waits for handleAsyncUpdate.
     *
     * @param handle  Session handle. An unknown handle does nothing.
     */
    void closeSession (const jam::String& handle);

    /**
     * @brief Spawns a child whatdbg session and begins its DAP initialize handshake.
     *
     * @param requestId  MCP JSON-RPC request identifier for the start tool call.
     * @param command    Follow-up DAP command name, either launch or attach.
     * @param document   Parsed JSON document holding the tool call arguments.
     * @param arguments  JSON object element containing target options and optional cwd.
     */
    void startSession (const jam::String& requestId,
                       const jam::Identifier& command,
                       const jam::JsonDocument& document,
                       const jam::Document::Element& arguments);

    /**
     * @brief Looks up the target session by handle and forwards a DAP command.
     *
     * @param requestId  MCP JSON-RPC request identifier for the tool call.
     * @param command    DAP command name to send to the child session.
     * @param document   Parsed JSON document holding the tool call arguments.
     * @param arguments  JSON object element containing the session handle and command fields.
     */
    void sendToSession (const jam::String& requestId,
                        std::string_view command,
                        const jam::JsonDocument& document,
                        const jam::Document::Element& arguments);

    /**
     * @brief Looks up the target session by handle and forwards an events wait request.
     *
     * @param requestId  MCP JSON-RPC request identifier for the events call.
     * @param document   Parsed JSON document holding the tool call arguments.
     * @param arguments  JSON object element containing session and timeoutMs.
     */
    void requestSessionEvents (const jam::String& requestId,
                               const jam::JsonDocument& document,
                               const jam::Document::Element& arguments);

    /**
     * @brief Sends a tool error reporting that handle matches no active session.
     *
     * @param requestId  MCP JSON-RPC request identifier for the failing tool call.
     * @param handle     Unknown session handle string from the tool arguments.
     */
    void sendUnknownSessionError (const jam::String& requestId, std::string_view handle);

    /** @brief Shared Model owning the child session rows for message-thread dispatch. */
    jam::Model model { Id::session };

    /** @brief JSON-RPC stdio server exposing tools from embedded whatdbgTools metadata. */
    jam::ModelContextServer server { BinaryData::getString (files::whatdbgTools),
                                     ProjectInfo::projectName,
                                     ProjectInfo::versionString };

    /** @brief Active child debug sessions keyed by UUID session handle. */
    jam::HashMap<jam::String, std::unique_ptr<Session>> sessions;

    /** @brief Closed sessions that wait for handleAsyncUpdate to destroy them. */
    jam::Array<std::unique_ptr<Session>> closedSessions;

    JAM_DECLARE_NON_COPYABLE (ToolServer)
};
