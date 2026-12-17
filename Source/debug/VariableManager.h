#pragma once
#include <jam.h>
#include "Session.h"

namespace debug
{
/*____________________________________________________________________________*/

/** Registry of the DAP ids for one stop: stack frame ids and variables references.
 *
 *  VariableManager is the only assigner of frame ids. Session::appendStackFrames calls
 *  addFrame for each frame and writes the returned id into the frame object. The
 *  registry is cleared when the target resumes, so an id from an earlier stop is not valid.
 */
class VariableManager
{
public:
    /** Creates the registry for the given session.
     *
     *  @param newSession  Session that answers the frame and variable queries. Not owned.
     */
    explicit VariableManager (Session& newSession);

    /** Clears every variables reference and frame id, and discards the session symbol cache.
     *
     *  StopManager::resumeExecution, Processor::onStep and Processor::onDisconnect call it before the target runs.
     */
    void resetVariablesState() noexcept;

    /** Appends the stack frames of the current thread to json, and registers each frame id.
     *
     *  Processor::onStackTrace makes the thread current before this call. Each registered
     *  id records threadId and the frame index.
     *
     *  @param json      Output text that receives the frame objects.
     *  @param threadId  OS thread id that is recorded with each frame id.
     *  @return Number of frame objects appended.
     */
    int onStackTrace (jam::String& json, std::uint32_t threadId);

    /** Creates a variables reference for the locals of a frame.
     *
     *  The reference records the thread and the index of the frame, so the references of two threads
     *  stay valid at the same time. An unknown frame id records thread 0.
     *
     *  @param frameId  Frame id from a stack trace response.
     *  @return Variables reference for the locals scope.
     */
    int onScopes (int frameId);

    /** Appends the variables that a variables reference names to json.
     *
     *  Makes the thread that the reference records current first. An unknown reference appends nothing.
     *
     *  @param json  Output text that receives the variable objects.
     *  @param ref   Variables reference from a scopes or variables response.
     */
    void onVariables (jam::String& json, int ref);

    /** Maps a frame id to its thread and frame index.
     *
     *  A registered id gives its OS thread id and frame index, and a nonzero thread id is made
     *  current through Session::setCurrentThreadBySystemId. An unknown id gives thread 0, and
     *  the id itself is the frame index.
     *
     *  @param frameId  Frame id to resolve.
     *  @return The OS thread id, or 0 when the id is unknown, and the frame index.
     */
    std::pair<std::uint32_t, int> selectFrameFromId (int frameId);

private:
    /** Appends one variable object to json, and registers a variables reference when the variable has children.
     *
     *  @param json            Output text that receives the object.
     *  @param name            Name of the variable.
     *  @param value           Display value.
     *  @param type            Type name.
     *  @param hasChildren     true when the variable can be expanded.
     *  @param symbolIndex     Symbol index that Session gave for the variable.
     *  @param threadSystemId  OS thread id that the reference records.
     *  @param frameIndex      Frame index that the reference records.
     */
    void appendVariable (jam::String& json, std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex, std::uint32_t threadSystemId, int frameIndex);

    Session& session;

    int nextVariablesRef { 1 };

    /** Maps a variables reference to its OS thread id, frame index, and symbol index. The symbol index is -1 for the locals scope. */
    jam::HashMap<int, std::tuple<std::uint32_t, int, int>> variablesRefMap;

    int nextFrameId { 1 };

    /** Maps a frame id to its OS thread id and frame index. */
    jam::HashMap<int, std::pair<std::uint32_t, int>> frameIdMap;

    JAM_DECLARE_NON_COPYABLE (VariableManager)
};

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
