#pragma once
#include <jam.h>
#include "../generated/Generated.h"

namespace dap
{
/*____________________________________________________________________________*/

/** Return the next DAP sequence number and store the value after it.
 *
 *  Responses, events, and requests share one sequence. The stored value starts at 1.
 *
 *  @return The sequence number of the message being built.
 */
int nextSeq() noexcept;

/** Sequence number of a request that the adapter writes for itself. Such a request does not go to the client. */
static constexpr int internalSeq { 0 };

/** Append the members of a response object: seq, type, request_seq, command, and success.
 *
 *  The caller opens and closes the object.
 *
 *  @param json        Output text that receives the members.
 *  @param requestSeq  Sequence number of the request that this response answers.
 *  @param command     DAP command name.
 *  @param isSuccess   Value of the success member.
 */
void appendResponseMembers (jam::String& json, int requestSeq, std::string_view command, bool isSuccess);

/** Append the members of an event object: seq, type, and event.
 *
 *  The caller opens and closes the object.
 *
 *  @param json   Output text that receives the members.
 *  @param event  DAP event name.
 */
void appendEventMembers (jam::String& json, std::string_view event);

/** Append the members of a request object: seq, type, and command.
 *
 *  The caller opens and closes the object.
 *
 *  @param json     Output text that receives the members.
 *  @param seq      Sequence number of the request.
 *  @param command  DAP command name.
 */
void appendRequestMembers (jam::String& json, int seq, std::string_view command);

/** Append a response object that has a body.
 *
 *  @tparam Function  Callable that takes a jam::String& and appends the body members.
 *  @param json        Output text that receives the response object.
 *  @param requestSeq  Sequence number of the request that this response answers.
 *  @param command     DAP command name.
 *  @param isSuccess   Value of the success member.
 *  @param appendBody  Appends the members of the body object.
 */
template <typename Function>
void appendResponse (jam::String& json, int requestSeq, std::string_view command, bool isSuccess, const Function& appendBody)
{
    jam::JsonWriter::appendObject (json, [requestSeq, command, isSuccess, &appendBody] (jam::String& members)
    {
        appendResponseMembers (members, requestSeq, command, isSuccess);
        jam::JsonWriter::appendKey (members, Id::body);
        jam::JsonWriter::appendObject (members, appendBody);
    });
}

/** Append a response object without a body.
 *
 *  @param json        Output text that receives the response object.
 *  @param requestSeq  Sequence number of the request that this response answers.
 *  @param command     DAP command name.
 *  @param isSuccess   Value of the success member.
 */
void appendResponse (jam::String& json, int requestSeq, std::string_view command, bool isSuccess);

/** Append a failed response object with a message member.
 *
 *  @param json        Output text that receives the response object.
 *  @param requestSeq  Sequence number of the request that this response answers.
 *  @param command     DAP command name.
 *  @param message     Failure text, written to the message member.
 */
void appendErrorResponse (jam::String& json, int requestSeq, std::string_view command, std::string_view message);

/** Append an event object that has a body.
 *
 *  @tparam Function  Callable that takes a jam::String& and appends the body members.
 *  @param json        Output text that receives the event object.
 *  @param event       DAP event name.
 *  @param appendBody  Appends the members of the body object.
 */
template <typename Function>
void appendEvent (jam::String& json, std::string_view event, const Function& appendBody)
{
    jam::JsonWriter::appendObject (json, [event, &appendBody] (jam::String& members)
    {
        appendEventMembers (members, event);
        jam::JsonWriter::appendKey (members, Id::body);
        jam::JsonWriter::appendObject (members, appendBody);
    });
}

/** Append an event object without a body.
 *
 *  @param json   Output text that receives the event object.
 *  @param event  DAP event name.
 */
void appendEvent (jam::String& json, std::string_view event);

/** Append a request object that has an arguments object.
 *
 *  @tparam Function        Callable that takes a jam::String& and appends the argument members.
 *  @param json             Output text that receives the request object.
 *  @param seq              Sequence number of the request.
 *  @param command          DAP command name.
 *  @param appendArguments  Appends the members of the arguments object.
 */
template <typename Function>
void appendRequest (jam::String& json, int seq, std::string_view command, const Function& appendArguments)
{
    jam::JsonWriter::appendObject (json, [seq, command, &appendArguments] (jam::String& members)
    {
        appendRequestMembers (members, seq, command);
        jam::JsonWriter::appendKey (members, Id::arguments);
        jam::JsonWriter::appendObject (members, appendArguments);
    });
}

/** Return a request document with a command and an arguments object. Its sequence number is internalSeq.
 *
 *  @tparam Function       Callable that takes a jam::String& and appends the argument members.
 *  @param command         DAP command name.
 *  @param appendArguments Appends the members of the arguments object.
 *  @return The parsed request document.
 */
template <typename Function>
jam::JsonDocument getRequest (std::string_view command, const Function& appendArguments)
{
    jam::String json;

    appendRequest (json, internalSeq, command, appendArguments);

    return std::move (*jam::JsonDocument::parse (std::move (json)));
}

/** Return a request document with a command and no arguments member. Its sequence number is internalSeq.
 *
 *  @param command  DAP command name.
 *  @return The parsed request document.
 */
jam::JsonDocument getRequest (std::string_view command);

/** Append a breakpoint changed event that reports a verified breakpoint at a line.
 *
 *  @param json   Output text that receives the event object.
 *  @param dapId  DAP breakpoint id.
 *  @param line   Resolved source line.
 */
void appendBreakpointChangedEvent (jam::String& json, int dapId, int line);

/** Append a source object with a name and a path.
 *
 *  @param json  Output text that receives the source object.
 *  @param name  File name.
 *  @param path  Full path of the file.
 */
void appendSource (jam::String& json, std::string_view name, std::string_view path);

/** Append the capability flags of the initialize response.
 *
 *  Only the capabilities that the adapter has are written, each one with the value true. DAP reads an
 *  absent flag as false. The caller opens and closes the object.
 *
 *  @param json  Output text that receives the flags.
 */
void appendCapabilities (jam::String& json);

/** Append the members of the arguments object of a runInTerminal request: kind, cwd, and args.
 *
 *  The caller opens and closes the object. cwd is always written, because DAP requires it.
 *
 *  @param json  Output text that receives the members.
 *  @param type  Terminal type that the client uses, such as external or integrated.
 *  @param cwd   Working directory of the target: the launch cwd, or the working directory of the adapter when the launch has none.
 *  @param args  Command line of the Launcher, one element for each argument.
 */
void appendRunInTerminalArguments (jam::String& json, jam::Identifier type, std::string_view cwd, const jam::Strings& args);

/** Return a stopped event for a stop reason on one thread, with allThreadsStopped set to true.
 *
 *  @param reason    DAP stop reason, for example step or pause.
 *  @param threadId  OS thread id of the thread that stopped.
 *  @return The serialized event.
 */
jam::String getStoppedEvent (std::string_view reason, std::uint32_t threadId);

/** Return the text of an exception: its code and its address, in hexadecimal.
 *
 *  @param exceptionCode     Platform exception or signal code.
 *  @param exceptionAddress  Address where the exception occurred.
 *  @return Text in the form 0x\<code\> at 0x\<address\>, in hexadecimal digits.
 */
jam::String getExceptionDescription (int64_t exceptionCode, int64_t exceptionAddress);

/** Return a stopped event with reason exception.
 *
 *  @param exceptionName  Name from debug::getExceptionName.
 *  @param description    Text from getExceptionDescription.
 *  @param threadId       OS thread id of the thread that stopped.
 *  @return The serialized event.
 */
jam::String getExceptionStoppedEvent (std::string_view exceptionName, std::string_view description, std::uint32_t threadId);

/** Return an output event on standard error that reports an unhandled exception.
 *
 *  @param exceptionName  Name from debug::getExceptionName.
 *  @param description    Text from getExceptionDescription.
 *  @return The serialized event.
 */
jam::String getExceptionOutputEvent (std::string_view exceptionName, std::string_view description);

/** Return a process event for the target process.
 *
 *  @param name         Program name or attach label.
 *  @param processId    OS process id.
 *  @param startMethod  DAP start method, launch or attach.
 *  @return The serialized event.
 */
jam::String getProcessEvent (std::string_view name, std::uint32_t processId, std::string_view startMethod);

/** Return an output event with a category and a text.
 *
 *  @param category  DAP output category. Processor passes the name of the Id that fired the stream event.
 *  @param output    Output text.
 *  @return The serialized event.
 */
jam::String getOutputEvent (std::string_view category, std::string_view output);

/**______________________________END OF NAMESPACE______________________________*/
} // namespace dap
