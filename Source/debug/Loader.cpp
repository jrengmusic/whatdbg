/** @file Loader.cpp
 *  @brief Windows dbgeng.dll explicit loader via LoadLibraryExW + GetProcAddress.
 *
 *  Loads the sidecar dbgeng.dll from the extraction directory and resolves
 *  the DebugCreate export. All other debug interfaces (IDebugControl,
 *  IDebugSymbols, etc.) are obtained via COM QueryInterface from the root
 *  IDebugClient5 pointer.
 */
#include "Loader.h"
#include "../generated/Generated.h"

#if JAM_WINDOWS

namespace debug
{
/*____________________________________________________________________________*/

// Intentionally leaks the module that load opens: FreeLibrary on dbgeng.dll hangs or crashes
// because dbgeng spawns symsrv threads and holds COM state that cannot be safely
// torn down at module unload. The HMODULE lives for the entire process lifetime,
// so OS process teardown reclaims it. Named threat: FreeLibrary(dbgeng) hang.
Loader::~Loader() = default;

bool Loader::load (const jam::File& sidecarDirectory) noexcept
{
    const jam::File dllPath { sidecarDirectory.getChildFile (files::dbgengBinary) };
    HMODULE loadedModule { LoadLibraryExW (jam::Codec::Utf16::toWideString (dllPath.getFullPathName()).c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS) };

    if (loadedModule != nullptr)
    {
        FARPROC procAddress { GetProcAddress (loadedModule, Id::debugCreate.toString().c_str()) };

        if (procAddress != nullptr)
        {
            debugCreateFn = reinterpret_cast<DebugCreateFn> (procAddress);
            return true;
        }

        FreeLibrary (loadedModule);
    }

    return false;
}

Microsoft::WRL::ComPtr<IDebugClient5> Loader::createDebugClient() const noexcept
{
    EXPECT (debugCreateFn != nullptr);

    Microsoft::WRL::ComPtr<IDebugClient5> client;
    const HRESULT result { debugCreateFn (IID_PPV_ARGS (client.GetAddressOf())) };

    if (FAILED (result))
    {
#if JAM_DEBUG
        jam::String message { text::Diagnostics::failDebugCreate };
        jam::Codec::Hex::appendEncoded (message, static_cast<std::uint64_t> (static_cast<unsigned long> (result)));
        jam::Logger::write (message);
#endif
    }

    return client;
}

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug

#endif
