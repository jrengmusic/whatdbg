#pragma once
#include <jam.h>

#if JAM_WINDOWS
#include <dbgeng.h>
#include <wrl/client.h>

namespace debug
{
/*____________________________________________________________________________*/

/** Loads dbgeng.dll from a sidecar directory and exposes DebugCreate.
 *
 *  Loader loads the DLL explicitly from a caller-supplied sidecar directory, so the
 *  DLL that Main.cpp extracted is the one that runs, whatever is installed system-wide.
 *
 *  Usage sequence:
 *  1. Call load() to load the DLL with LoadLibraryExW and resolve the DebugCreate export.
 *  2. Call createDebugClient() to obtain an IDebugClient5 pointer.
 *  3. Loader's destructor intentionally does NOT call FreeLibrary — dbgeng.dll
 *     spawns symsrv threads and holds COM state that cannot be safely torn
 *     down at module unload, and FreeLibrary on it hangs or crashes. The
 *     loaded module lives for the entire process lifetime; OS process
 *     teardown reclaims it.
 */
class Loader
{
public:
    Loader() = default;
    ~Loader();

    /** Load dbgeng.dll from the given sidecar directory.
     *
     *  Calls LoadLibraryExW on the dbgeng.dll file in sidecarDirectory and resolves the
     *  DebugCreate export. The search flags add the folder of the DLL, so its dependencies load
     *  from sidecarDirectory. If the export is missing, the module is freed. On success
     *  createDebugClient() may be called.
     *
     *  @param sidecarDirectory  Directory containing dbgeng.dll and its dependencies.
     *  @return true if the DLL was loaded and DebugCreate was resolved successfully.
     *
     *  @note A second call replaces the DebugCreate pointer and does not free the first module.
     */
    bool load (const jam::File& sidecarDirectory) noexcept;

    /** Call DebugCreate to obtain an IDebugClient5 interface pointer.
     *
     *  Delegates to the resolved DebugCreate function pointer.
     *
     *  @return The IDebugClient5 pointer, or a null ComPtr when DebugCreate fails.
     *
     *  @note Requires a prior successful call to load(). Asserts if not loaded.
     */
    Microsoft::WRL::ComPtr<IDebugClient5> createDebugClient() const noexcept;

private:
    /** Signature of dbgeng.dll's exported DebugCreate function. */
    using DebugCreateFn = HRESULT (STDAPICALLTYPE*) (REFIID, PVOID*);

    /** Address of the resolved "DebugCreate" export, or nullptr before a successful load(). */
    DebugCreateFn debugCreateFn { nullptr };

    JAM_DECLARE_NON_COPYABLE (Loader)
};

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug

#endif
