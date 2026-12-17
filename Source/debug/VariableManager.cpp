/** @file VariableManager.cpp
 *  @brief Frame-id and variables-reference registries for the stack, scopes, and variables requests.
 */

#include "VariableManager.h"

namespace debug
{
/*____________________________________________________________________________*/

static constexpr int localsSymbolIndex { -1 };

VariableManager::VariableManager (Session& newSession)
    : session { newSession }
{
}

void VariableManager::resetVariablesState() noexcept
{
    nextVariablesRef = 1;
    variablesRefMap.clear();
    nextFrameId = 1;
    frameIdMap.clear();
    session.resetSymbolGroupCache();
}

int VariableManager::onStackTrace (jam::String& json, std::uint32_t threadId)
{
    static constexpr int maxStackFrames { 50 };

    return session.appendStackFrames (json, maxStackFrames, [this, threadId] (int frameIndex)
    {
        const int frameId { nextFrameId++ };

        frameIdMap.set (frameId, std::pair<std::uint32_t, int> { threadId, frameIndex });

        return frameId;
    });
}

std::pair<std::uint32_t, int> VariableManager::selectFrameFromId (int frameId)
{
    std::uint32_t threadSystemId { 0 };
    int frameIndex { frameId };

    const auto frameEntry { frameIdMap.find (frameId) };

    if (frameEntry != frameIdMap.end())
    {
        const auto& [frameKey, frameLocation] { *frameEntry };
        const auto& [entryThreadSystemId, entryFrameIndex] { frameLocation };
        threadSystemId = entryThreadSystemId;
        frameIndex = entryFrameIndex;

        if (threadSystemId > 0)
        {
            session.setCurrentThreadBySystemId (threadSystemId);
        }
    }

    return { threadSystemId, frameIndex };
}

int VariableManager::onScopes (int frameId)
{
    const auto [threadSystemId, frameIndex] { selectFrameFromId (frameId) };

    const int localsRef { nextVariablesRef++ };
    variablesRefMap.set (localsRef, std::tuple<std::uint32_t, int, int> { threadSystemId, frameIndex, localsSymbolIndex });

    return localsRef;
}

void VariableManager::onVariables (jam::String& json, int ref)
{
    const auto variablesEntry { variablesRefMap.find (ref) };

    if (variablesEntry != variablesRefMap.end())
    {
        const auto& [variablesKey, variablesLocation] { *variablesEntry };
        const auto [threadSystemId, frameIndex, symbolIndex] { variablesLocation };

        if (threadSystemId > 0)
            session.setCurrentThreadBySystemId (threadSystemId);

        const auto appendLocal = [this, &json, variableThreadId = threadSystemId, variableFrameIndex = frameIndex] (std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int childSymbolIndex)
        {
            appendVariable (json, name, value, type, hasChildren, childSymbolIndex, variableThreadId, variableFrameIndex);
        };

        if (symbolIndex == localsSymbolIndex)
            session.applyToLocals (frameIndex, appendLocal);
        else
            session.applyToVariableChildren (frameIndex, symbolIndex, appendLocal);
    }
}

void VariableManager::appendVariable (jam::String& json, std::string_view name, std::string_view value, std::string_view type, bool hasChildren, int symbolIndex, std::uint32_t threadSystemId, int frameIndex)
{
    int childRef { 0 };

    if (hasChildren)
    {
        childRef = nextVariablesRef++;
        variablesRefMap.set (childRef, std::tuple<std::uint32_t, int, int> { threadSystemId, frameIndex, symbolIndex });
    }

    jam::JsonWriter::appendSeparator (json);
    jam::JsonWriter::appendObject (json, [name, value, type, childRef] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::name);
        jam::JsonWriter::appendString (members, name);
        jam::JsonWriter::appendKey (members, Id::value);
        jam::JsonWriter::appendString (members, value);
        jam::JsonWriter::appendKey (members, Id::type);
        jam::JsonWriter::appendString (members, type);
        jam::JsonWriter::appendKey (members, Id::variablesReference);
        jam::String::appendDecimal (members, childRef);
    });
}

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
