/** @file Callbacks.cpp
 *  @brief Windows dbgeng COM callback implementations.
 *
 *  Implements the IDebugEventCallbacks, IDebugOutputCallbacks, and IDebugOutputCallbacks2
 *  methods declared in Callbacks.h and the exception handlers that EventCallbacks::Exception
 *  dispatches to. dbgeng invokes the callbacks during WaitForEvent
 *  on the engine context. They fire events on Session::events. None writes to stdout.
 */

#include "Callbacks.h"
#include "../WHATDBGModel.h"

#if JAM_WINDOWS

static HRESULT onBreakpoint (const DWORD& /*exceptionCode*/, WHATDBGModel* model, debug::Events& events, PEXCEPTION_RECORD64 exception, ULONG /*firstChance*/)
{
    if (static_cast<debug::ExecutionState> (model->getParameters().load<int> (model->sessionTag, Id::executionState)) == debug::ExecutionState::launching)
    {
        events.get (Id::initialBreak);
    }
    else
    {
        static const std::array<std::pair<jam::Identifier, jam::Identifier>, 2> pendingEvents { {
            { Id::isPausePending, Id::pause },
            { Id::isBreakInPending, Id::breakIn }
        } };

        const auto pending { std::find_if (pendingEvents.begin(), pendingEvents.end(), [model] (const auto& pendingEvent)
        {
            const auto& [pendingId, eventId] { pendingEvent };
            return model->getParameters().load<int> (model->sessionTag, pendingId) != 0;
        }) };

        if (pending != pendingEvents.end())
        {
            const auto& [pendingId, eventId] { *pending };
            events.get (eventId);
        }
        else
        {
            events.get (Id::exception,
                        static_cast<int64_t> (static_cast<std::uint32_t> (exception->ExceptionCode)),
                        static_cast<int64_t> (exception->ExceptionAddress),
                        0);
        }
    }

    return DEBUG_STATUS_BREAK;
}

static HRESULT onThreadName (const DWORD& /*exceptionCode*/, WHATDBGModel* /*model*/, debug::Events& /*events*/, PEXCEPTION_RECORD64 /*exception*/, ULONG /*firstChance*/)
{
    return DEBUG_STATUS_GO_NOT_HANDLED;
}

static HRESULT onUnknownException (debug::Events& events, PEXCEPTION_RECORD64 exception, ULONG firstChance)
{
    HRESULT result { DEBUG_STATUS_BREAK };

    if (firstChance != 0)
    {
        result = DEBUG_STATUS_GO_NOT_HANDLED;
    }
    else
    {
        events.get (Id::exception,
                    static_cast<int64_t> (static_cast<std::uint32_t> (exception->ExceptionCode)),
                    static_cast<int64_t> (exception->ExceptionAddress),
                    0);
    }

    return result;
}

namespace debug
{
/*____________________________________________________________________________*/

OutputCallbacks::OutputCallbacks (Events& newEvents)
    : events { newEvents }
{
}

ULONG OutputCallbacks::AddRef() noexcept
{
    return ++refCount;
}

ULONG OutputCallbacks::Release() noexcept
{
    return --refCount;
}

HRESULT OutputCallbacks::QueryInterface (REFIID interfaceId, PVOID* outInterface)
{
    HRESULT result { E_NOINTERFACE };
    *outInterface = nullptr;

    if (interfaceId == IID_IUnknown)
    {
        *outInterface = static_cast<IUnknown*> (static_cast<IDebugOutputCallbacks2*> (this));
        AddRef();
        result = S_OK;
    }
    else if (interfaceId == IID_IDebugOutputCallbacks)
    {
        *outInterface = static_cast<IDebugOutputCallbacks*> (this);
        AddRef();
        result = S_OK;
    }
    else if (interfaceId == IID_IDebugOutputCallbacks2)
    {
        *outInterface = static_cast<IDebugOutputCallbacks2*> (this);
        AddRef();
        result = S_OK;
    }

    return result;
}

HRESULT OutputCallbacks::Output (ULONG /*mask*/, PCSTR text)
{
    jam::ignoreUnused (text);
#if JAM_DEBUG
    if (text != nullptr)
        jam::Logger::write (text);
#endif
    return S_OK;
}

HRESULT OutputCallbacks::GetInterestMask (PULONG mask)
{
    *mask = DEBUG_OUTCBI_TEXT;
    return S_OK;
}

HRESULT OutputCallbacks::Output2 (ULONG which, ULONG flags, ULONG64 arg, PCWSTR text)
{
    jam::ignoreUnused (flags);

    const bool isText { which == DEBUG_OUTCB_TEXT };

    if (isText and text != nullptr)
    {
        const ULONG mask { static_cast<ULONG> (arg) };
        const bool isDebuggeeOutput { (mask bitand DEBUG_OUTPUT_DEBUGGEE) != 0 };

        if (isDebuggeeOutput)
        {
            events.get (Id::console, jam::Codec::Utf16::fromWideString (text));
        }
    }

    return S_OK;
}

EventCallbacks::EventCallbacks (Events& newEvents, const std::optional<std::int32_t>& newStepOutBreakpointEngineId)
    : events { newEvents }
    , stepOutBreakpointEngineId { newStepOutBreakpointEngineId }
{
}

ULONG EventCallbacks::AddRef() noexcept
{
    return ++refCount;
}

ULONG EventCallbacks::Release() noexcept
{
    return --refCount;
}

HRESULT EventCallbacks::QueryInterface (REFIID interfaceId, PVOID* outInterface)
{
    HRESULT result { E_NOINTERFACE };
    *outInterface = nullptr;

    if (interfaceId == IID_IUnknown)
    {
        *outInterface = static_cast<IUnknown*> (this);
        AddRef();
        result = S_OK;
    }
    else if (interfaceId == IID_IDebugEventCallbacks)
    {
        *outInterface = static_cast<IDebugEventCallbacks*> (this);
        AddRef();
        result = S_OK;
    }

    return result;
}

HRESULT EventCallbacks::GetInterestMask (PULONG mask)
{
    *mask = DEBUG_EVENT_BREAKPOINT
          | DEBUG_EVENT_EXCEPTION
          | DEBUG_EVENT_CREATE_PROCESS
          | DEBUG_EVENT_EXIT_PROCESS
          | DEBUG_EVENT_LOAD_MODULE;
    return S_OK;
}

HRESULT EventCallbacks::Breakpoint (PDEBUG_BREAKPOINT bp)
{
    EXPECT (bp != nullptr);

    ULONG engineId { 0 };
    const HRESULT result { bp->GetId (&engineId) };
    EXPECT (SUCCEEDED (result));

    if (SUCCEEDED (result)
        and (not stepOutBreakpointEngineId.has_value()
             or engineId != static_cast<ULONG> (*stepOutBreakpointEngineId)))
    {
        events.get (Id::breakpoint, static_cast<int> (engineId));

#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::breakpointHit, engineId);
#endif
    }

    return DEBUG_STATUS_BREAK;
}

HRESULT EventCallbacks::Exception (PEXCEPTION_RECORD64 exception, ULONG firstChance)
{
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::exceptionRaised, jam::Codec::Hex::getPrefixed (static_cast<std::uint64_t> (exception->ExceptionCode)), firstChance);
#endif

    static const auto exceptions { []
    {
        static constexpr DWORD msvcThreadNameException { 0x406d1388 };
        jam::Function::Map<DWORD, jam::Function::pointerCapacity, HRESULT (WHATDBGModel*, debug::Events&, PEXCEPTION_RECORD64, ULONG)> map {};

        map.add (EXCEPTION_BREAKPOINT,    onBreakpoint);
        map.add (msvcThreadNameException, onThreadName);
        return map;
    }() };

    const auto exceptionEntry { exceptions.find (exception->ExceptionCode) };

    if (exceptionEntry != exceptions.end())
    {
        const auto& [exceptionKey, exceptionCallback] { *exceptionEntry };
        return exceptionCallback (exceptionKey, WHATDBGModel::getInstance(), events, exception, firstChance);
    }

    return onUnknownException (events, exception, firstChance);
}

HRESULT EventCallbacks::CreateThread (ULONG64 /*handle*/, ULONG64 /*dataOffset*/, ULONG64 /*startOffset*/)
{
    return DEBUG_STATUS_NO_CHANGE;
}

HRESULT EventCallbacks::ExitThread (ULONG /*exitCode*/)
{
    return DEBUG_STATUS_NO_CHANGE;
}

HRESULT EventCallbacks::CreateProcess (ULONG64 /*imageFileHandle*/, ULONG64 handle,
                                       ULONG64 /*baseOffset*/, ULONG /*moduleSize*/,
                                       PCSTR moduleName, PCSTR /*imageName*/,
                                       ULONG /*checkSum*/, ULONG /*timeDateStamp*/,
                                       ULONG64 /*initialThreadHandle*/, ULONG64 /*threadDataOffset*/,
                                       ULONG64 /*startOffset*/)
{
    jam::ignoreUnused (moduleName);
    const HANDLE processHandle { reinterpret_cast<HANDLE> (static_cast<ULONG_PTR> (handle)) };
    const DWORD pid { GetProcessId (processHandle) };

    events.get (Id::targetProcessId, static_cast<int64_t> (pid));

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::processCreated,
                        moduleName != nullptr ? std::string_view { moduleName } : text::Tokens::noName,
                        static_cast<int64_t> (pid));
#endif

    return DEBUG_STATUS_NO_CHANGE;
}

HRESULT EventCallbacks::ExitProcess (ULONG exitCode)
{
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::processExited, static_cast<int64_t> (exitCode));
#endif
    events.get (Id::exited, static_cast<int> (exitCode));
    return DEBUG_STATUS_NO_CHANGE;
}

HRESULT EventCallbacks::LoadModule (ULONG64 /*imageFileHandle*/, ULONG64 /*baseOffset*/,
                                    ULONG /*moduleSize*/, PCSTR moduleName, PCSTR imageName,
                                    ULONG /*checkSum*/, ULONG /*timeDateStamp*/)
{
    jam::ignoreUnused (moduleName);
    auto* model { WHATDBGModel::getInstance() };
#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::moduleLoaded,
                        moduleName != nullptr ? std::string_view { moduleName } : text::Tokens::noName,
                        imageName != nullptr ? std::string_view { imageName } : text::Tokens::noName);
#endif

    if (model->getParameters().load<int> (model->sessionTag, Id::isStepPending) != 0)
        return DEBUG_STATUS_NO_CHANGE;

    events.get (Id::moduleLoad, imageName != nullptr ? jam::String { imageName } : jam::String {});
    return DEBUG_STATUS_BREAK;
}

HRESULT EventCallbacks::UnloadModule (PCSTR /*imageBaseName*/, ULONG64 /*baseOffset*/)
{
    return DEBUG_STATUS_NO_CHANGE;
}

HRESULT EventCallbacks::SystemError (ULONG /*error*/, ULONG /*level*/)
{
    return DEBUG_STATUS_NO_CHANGE;
}

HRESULT EventCallbacks::SessionStatus (ULONG /*status*/)
{
    return S_OK;
}

HRESULT EventCallbacks::ChangeDebuggeeState (ULONG /*flags*/, ULONG64 /*argument*/)
{
    return S_OK;
}

HRESULT EventCallbacks::ChangeEngineState (ULONG /*flags*/, ULONG64 /*argument*/)
{
    return S_OK;
}

HRESULT EventCallbacks::ChangeSymbolState (ULONG /*flags*/, ULONG64 /*argument*/)
{
    return S_OK;
}

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug

#endif
