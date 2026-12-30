/**
 * @file Session.h
 * @brief Child DAP session bridge between MCP tool calls and a whatdbg adapter process.
 */

#pragma once
#include <jam.h>
#include "generated/Generated.h"

/**
 * @class Session
 * @brief Message-thread MCP-to-DAP session multiplexer supervising one isolated child `whatdbg` adapter subprocess.
 *
 * Running each debug session inside its own child `whatdbg` process isolates native debugger state (`dbgeng` COM
 * globals and `liblldb` target memory) per session. `Session` frames outbound MCP tool arguments as Content-Length
 * DAP requests over `jam::StdioClient`, marshals reader-thread byte-readiness and process-exit signals onto the
 * `ToolServer` message thread through `jam::Parameters::Attachment` slots, and buffers asynchronous DAP events for
 * bounded-timeout polling via `requestEvents()`.
 *
 * @code{.cpp}
 * auto session { std::make_unique<Session> (model, sessionHandle) };
 * session->onResponse = [&] (const jam::String& id, std::string_view json) { reply (id, json); };
 * session->onToolError = [&] (const jam::String& id, std::string_view err) { fail (id, err); };
 * session->open (whatdbgExecutable, workingDir);
 * @endcode
 *
 * @see ToolServer, Processor
 */
class Session : private jam::Timer
{
public:
    /**
     * @brief Registers a new session row and child trees under the shared Model.
     *
     * @param model   Shared Model whose properties own this session row.
     * @param handle  Unique UUID string identifying this debug session.
     */
    Session (jam::Model& model, const jam::String& handle);

    /**
     * @brief Detaches this session row from the Model. The timer base stops the events wait.
     */
    ~Session() override;

    /**
     * @brief Binds stdio reader callbacks and launches the child whatdbg adapter process.
     *
     * Callers must assign onResponse and onToolError before this call.
     *
     * @param whatdbgFile       Executable file for the child whatdbg adapter process.
     * @param workingDirectory  Working directory for the child adapter process.
     * @return True when the child process opens.
     */
    bool open (const jam::File& whatdbgFile, const jam::File& workingDirectory);

    /**
     * @brief Sends DAP initialize and queues the follow-up launch or attach request.
     *
     * Forces launch requests to use internalConsole so the adapter skips runInTerminal.
     *
     * @param requestId        MCP JSON-RPC request identifier for the handshake response.
     * @param followUpCommand  DAP command name to send after initialize succeeds.
     * @param document         Parsed JSON document holding the tool call arguments.
     * @param arguments        JSON object element containing the follow-up command arguments.
     */
    void startHandshake (const jam::String& requestId,
                         const jam::Identifier& followUpCommand,
                         const jam::JsonDocument& document,
                         const jam::Document::Element& arguments);

    /**
     * @brief Forwards one MCP tool call as a DAP request, omitting the session handle.
     *
     * A session whose child process ended gets an error.
     *
     * @param requestId  MCP JSON-RPC request identifier for the tool response.
     * @param command    DAP command name to dispatch to the adapter.
     * @param document   Parsed JSON document holding the tool call arguments.
     * @param arguments  JSON object element containing the tool call arguments.
     */
    void send (const jam::String& requestId,
               std::string_view command,
               const jam::JsonDocument& document,
               const jam::Document::Element& arguments);

    /**
     * @brief Delivers queued DAP events immediately or arms a wait timer up to timeoutMilliseconds.
     *
     * Gives an error when another events request already waits on this session.
     *
     * @param requestId            MCP JSON-RPC request identifier for the events response.
     * @param timeoutMilliseconds  Maximum milliseconds to wait for an event; zero returns immediately.
     * @return True while the child process is open. False lets the caller close the session.
     */
    bool requestEvents (const jam::String& requestId, int timeoutMilliseconds);

    /**
     * @brief Cancels the events wait or the pending request of requestId.
     *
     * A cancelled start of the target ends the target: terminate for a launch, disconnect for an attach.
     * The client gets no response for a cancelled request.
     *
     * @param requestId  MCP JSON-RPC request identifier from a cancellation notification.
     */
    void cancelRequest (const jam::String& requestId);

    /**
     * @brief Drains complete Content-Length frames from stdio.
     *
     * @return False when a handshake step failed, or when one frame is larger than bufferSize,
     *         so the caller closes the session.
     */
    bool setPendingMessages();

    /**
     * @brief Drains remaining stdio frames, fails pending requests, and flushes any waiting events call.
     *
     * @return True when events are still queued, so the caller keeps the session for an events call.
     */
    bool setClosed();

    /** @brief Runs on the message thread with the request id and JSON response payload. */
    jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (const jam::String&, std::string_view)> onResponse;

    /** @brief Runs on the message thread with the request id and error text on failure. */
    jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, void (const jam::String&, std::string_view)> onToolError;

    /** @brief Invoked on the message thread once a closed session's post-exit event retention window expires with no queued events. */
    jam::FixedSizeFunction<jam::Function::pointerCapacity * 8, void()> onExpired;

private:
    /**
     * @brief Answers an expired events wait with the queued events, which is an empty JSON array.
     */
    void timerCallback() override;

    /**
     * @brief Writes one framed DAP request to the child process and records it in pendingTree.
     *
     * @param requestId         MCP JSON-RPC request identifier awaiting this DAP response.
     * @param command           DAP command name for the outbound request.
     * @param argumentsJson     Serialized JSON object string for the DAP arguments field.
     * @param prepareCommand    Follow-up DAP command to chain after initialize, or empty.
     * @param prepareArguments  Serialized JSON arguments for prepareCommand, or empty.
     */
    void sendRequest (const jam::String& requestId,
                      std::string_view command,
                      std::string_view argumentsJson,
                      std::string_view prepareCommand,
                      std::string_view prepareArguments);

    /**
     * @brief Routes one parsed DAP message as either a response or a queued event.
     *
     * @param body  Raw JSON body of one Content-Length frame from the child adapter.
     * @return True to continue draining messages; false when a handshake step fails.
     */
    bool setMessage (std::string_view body);

    /**
     * @brief Matches a DAP response to pendingTree and advances handshakes or completes the MCP call.
     *
     * @param document  Parsed JSON document containing the DAP response message.
     * @param root      Root JSON object element of the DAP response message.
     * @return True to continue draining messages; false when a handshake step fails.
     */
    bool setResponse (const jam::JsonDocument& document, const jam::Document::Element& root);

    /**
     * @brief Serializes all buffered event entries in eventsTree into one JSON array string.
     *
     * @return JSON array text holding the queued DAP event objects in arrival order.
     */
    jam::String getQueuedEventsJson() const;

    /**
     * @brief Answers an events request with the queued events, empties the queue, and ends the events wait.
     *
     * @param requestId  MCP JSON-RPC request identifier for the events response.
     */
    void sendQueuedEvents (const jam::String& requestId);

    /**
     * @brief Appends serialized key-value members from object into members, skipping excludedKey.
     *
     * @param members      Destination JSON member buffer.
     * @param document     Parsed JSON document backing object.
     * @param object       JSON object element whose members to copy.
     * @param excludedKey  Member key to omit, or empty to copy all members.
     */
    static void appendObjectMembers (jam::String& members,
                                     const jam::JsonDocument& document,
                                     const jam::Document::Element& object,
                                     std::string_view excludedKey);

    /**
     * @brief Returns the raw JSON source slice for a scalar token or compound child element.
     *
     * @param document    Parsed JSON document owning container and valueToken.
     * @param container   Parent JSON element containing the value.
     * @param valueToken  Token representing the value within container.
     * @return View of the raw JSON text for the value.
     */
    static std::string_view getValueView (const jam::JsonDocument& document,
                                          const jam::Document::Element& container,
                                          const jam::Document::Token& valueToken);

    /** @brief Byte capacity of the stdio rings of the child process. A DAP frame must fit in it. */
    static constexpr int bufferSize { 1 << 20 };
    /** @brief Grace period in milliseconds (`5000`) keeping a closed session's unread DAP exit events available before `onExpired` fires. */
    static constexpr int closedDrainTimeoutMs { 5000 };

    /** @brief Properties row storing session handle, sequence counter, waiting events id, and status. */
    jam::Properties row { jam::Identifier::toType (Id::session) };

    /** @brief Child row holding raw DAP event payloads in arrival order until drained. */
    jam::Properties eventsTree { jam::Identifier::toType (Id::events) };

    /** @brief Child row mapping in-flight DAP sequence numbers to MCP request ids and handshake state. */
    jam::Properties pendingTree { jam::Identifier::toType (Id::pending) };

    /** @brief Parameters that the stdio callbacks write off the message thread, and that the attachments read on it. */
    jam::Parameters parameters;

    /** @brief Slot of the read-batch counter; client.onBytesReady increments it off the message thread. */
    const int numMessagesSlot { parameters.addInt (Id::session, Id::numMessages, 0) };

    /** @brief Slot of the open flag; client.onExit sets it to zero when the child process exits. */
    const int isOpenSlot { parameters.addInt (Id::session, Id::isOpen, 1) };

    /** @brief Message-thread attachment syncing numMessages onto row to wake ToolServer draining. */
    jam::Parameters::Attachment numMessagesAttachment { parameters,
                                                        Id::session,
                                                        Id::numMessages,
                                                        [this] (const jam::PropertyValue& value)
                                                        {
                                                            row.setProperty (Id::numMessages, value);
                                                        } };

    /** @brief Message-thread attachment syncing isOpen onto row to trigger ToolServer session cleanup. */
    jam::Parameters::Attachment isOpenAttachment { parameters,
                                                   Id::session,
                                                   Id::isOpen,
                                                   [this] (const jam::PropertyValue& value)
                                                   {
                                                       row.setProperty (Id::isOpen, value);
                                                   } };

    /** @brief Stdio subprocess client owning the child whatdbg DAP process and pipes. */
    jam::StdioClient client;

    JAM_DECLARE_NON_COPYABLE (Session)
};
