/** @file Main.cpp
 *  @brief Entry point of whatdbg: the help page, the launcher mode, the MCP server, the macOS re-exec, and the adapter startup.
 *
 *  Startup sequence:
 *  1. [Windows] Set _NO_DEBUG_HEAP to 1. Each target that whatdbg creates inherits the variable.
 *     A target that starts with a debugger attached gets the Windows debug heap.
 *     That heap checks each allocation and free, so the target runs and exits slowly.
 *  2. --help: write the rendered help page to stdout and return.
 *  3. --comm-file and --launch-target: run the Launcher and return its exit code. The
 *     adapter does not start. The client runs this command in a terminal (Processor::launchInTerminal).
 *  4. --mcp: run the ToolServer and return its exit code.
 *  5. [macOS] Without the re-exec marker, extract liblldb.dylib and re-exec the
 *     process with DYLD_LIBRARY_PATH set to the sidecar folder, so that dyld
 *     resolves the liblldb SB API symbols on the second invocation.
 *  6. [Windows] Extract the sidecar binaries into the sidecar folder.
 *  7. [Debug builds] Open whatdbg.log in the config folder and install the crash
 *     and terminate handlers.
 *  8. Call jam::ApplicationBase::main with the program path and the sidecar path.
 *     It then calls Whatdbg::initialise.
 *
 *  Sidecar folders, under files::configDirectory in the home directory:
 *  - Windows: dbgeng DLLs in dbgeng/. Loader loads dbgeng.dll from that folder.
 *  - macOS:   liblldb.dylib in liblldb/.
 */
#include <jam.h>
#include "Whatdbg.h"
#include "Launcher.h"
#include "ToolServer.h"
#include "generated/Generated.h"

#if JAM_MAC
#include <unistd.h>
#include <cerrno>
#endif

static jam::File getConfigDirectory() noexcept
{
    return jam::File::getUserHomeDirectory().getChildFile (files::configDirectory);
}

#if JAM_DEBUG
static void onApplicationCrash (void* context) noexcept
{
    jam::ignoreUnused (context);
    jam::Logger::write (text::Diagnostics::crashed);
    jam::Logger::write (jam::SystemStats::getStackBacktrace());
}

static void onApplicationTerminate() noexcept
{
    const auto activeException { std::current_exception() };

    if (activeException != nullptr)
    {
        try
        {
            std::rethrow_exception (activeException);
        }
        catch (const std::exception& exception)
        {
            jam::Logger::write (text::Diagnostics::terminatedByException, exception.what());
        }
        catch (...)
        {
            jam::Logger::write (text::Diagnostics::terminatedByUnknown);
        }
    }
    else
    {
        jam::Logger::write (text::Diagnostics::terminated);
    }

    jam::Logger::write (jam::SystemStats::getStackBacktrace());

    std::abort();
}
#endif

static bool hasSidecarBinary (const jam::File& sidecarFile, const BinaryData::Raw& binary) noexcept
{
    const jam::MemoryMappedFile mappedFile { sidecarFile, jam::MemoryMappedFile::AccessMode::readOnly };

    return mappedFile.isValid()
           and mappedFile.getSize() == static_cast<size_t> (binary.size)
           and std::memcmp (mappedFile.getData(), binary.data, static_cast<size_t> (binary.size)) == 0;
}

static bool setSidecarBinary (const jam::File& sidecarDirectory, const jam::Identifier& name) noexcept
{
    const BinaryData::Raw binary { name };
    EXPECT (binary.exists());

    const jam::File sidecarFile { sidecarDirectory.getChildFile (name) };

    return hasSidecarBinary (sidecarFile, binary)
           or sidecarFile.replaceWithData (jam::Span<const uint8_t> { reinterpret_cast<const uint8_t*> (binary.data), static_cast<size_t> (binary.size) }).wasOk();
}

#if JAM_WINDOWS
static jam::File getOrCreateSidecar() noexcept
{
    const jam::File sidecarDirectory { jam::File::getOrCreateDirectory (getConfigDirectory(), files::dbgengDirectory) };

    const bool isWritten { setSidecarBinary (sidecarDirectory, files::dbgengBinary)
                           and setSidecarBinary (sidecarDirectory, files::dbghelpBinary)
                           and setSidecarBinary (sidecarDirectory, files::dbgcoreBinary)
                           and setSidecarBinary (sidecarDirectory, files::symsrvBinary) };

    return isWritten ? sidecarDirectory : jam::File {};
}
#endif

#if JAM_MAC
static jam::File getOrCreateSidecar() noexcept
{
    const jam::File sidecarDirectory { jam::File::getOrCreateDirectory (getConfigDirectory(), files::liblldbDirectory) };

    return setSidecarBinary (sidecarDirectory, files::liblldbBinary) ? sidecarDirectory : jam::File {};
}

static int execWithSidecar (char* argv[])
{
    const jam::File sidecarDirectory { getOrCreateSidecar() };

    if (sidecarDirectory != jam::File {})
    {
        setenv (Id::dyldLibraryPath.toString().c_str(), sidecarDirectory.getFullPathName().c_str(), 1);
        setenv (Id::reexecMarker.toString().c_str(), Id::enabledValue.toString().c_str(), 1);
        execv (jam::File::getCurrentExecutableFile().getFullPathName().c_str(), argv);

        fprintf (stderr, text::Tokens::formatStringPairLine.data(), text::Diagnostics::failReexec, std::strerror (errno));
    }
    else
    {
        fprintf (stderr, text::Tokens::formatStringLine.data(), text::Diagnostics::failSidecar);
    }

    return EXIT_FAILURE;
}
#endif

template <typename ApplicationType>
static std::unique_ptr<jam::ApplicationBase> createApplication()
{
    return std::make_unique<ApplicationType>();
}

static int runAdapter (const char* programPath)
{
    int exitCode { EXIT_FAILURE };

#if JAM_MAC
    const jam::File sidecarDirectory { jam::File::getOrCreateDirectory (getConfigDirectory(), files::liblldbDirectory) };
#else
    const jam::File sidecarDirectory { getOrCreateSidecar() };
#endif

#if JAM_DEBUG
    jam::Logger logger { getConfigDirectory().getChildFile (files::logFile) };
    jam::SystemStats::setApplicationCrashHandler (&onApplicationCrash);
    std::set_terminate (&onApplicationTerminate);

    jam::Logger::write (text::Diagnostics::started);
#endif

    if (sidecarDirectory != jam::File {})
    {
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::sidecarDirectory, sidecarDirectory.getFullPathName());
#endif

        const char* adapterArguments[] { programPath, sidecarDirectory.getFullPathName().c_str() };

        jam::ApplicationBase::createInstance = &createApplication<Whatdbg>;
        exitCode = jam::ApplicationBase::main (static_cast<int> (std::size (adapterArguments)), adapterArguments);
    }
    else
    {
        fprintf (stderr, text::Tokens::formatStringLine.data(), text::Diagnostics::failSidecar);
#if JAM_DEBUG
        jam::Logger::write (text::Diagnostics::failSidecar);
#endif
    }

#if JAM_DEBUG
    jam::Logger::write (text::Diagnostics::exitCode, exitCode);
#endif

    return exitCode;
}

#if JAM_WINDOWS
static jam::Strings getCommandLineArguments (int, char*[])
{
    return jam::ChildProcess::getArguments (jam::Codec::Utf16::fromWideString (GetCommandLineW()));
}
#endif

#if JAM_MAC
static jam::Strings getCommandLineArguments (int argc, char* argv[])
{
    return jam::Strings (argv, argc);
}
#endif

static int runLauncher (const jam::Strings& arguments)
{
    jam::Strings launchTarget;

    for (int index { arguments.indexOf (Id::launchTargetOption) + 1 }; index < arguments.size(); ++index)
        launchTarget.add (arguments.getView (index));

    return Launcher { arguments.getView (arguments.indexOf (Id::commFileOption) + 1), std::move (launchTarget) }.run();
}

static int runToolServer (const char* programPath)
{
    const char* toolArguments[] { programPath };

    jam::ApplicationBase::createInstance = &createApplication<ToolServer>;
    return jam::ApplicationBase::main (static_cast<int> (std::size (toolArguments)), toolArguments);
}

int main (int argc, char* argv[])
{
#if JAM_WINDOWS
    const BOOL isSet { SetEnvironmentVariableA (Id::noDebugHeap.toString().c_str(), Id::enabledValue.toString().c_str()) };
    EXPECT (isSet);
    jam::ignoreUnused (isSet);
#endif

    const jam::Strings arguments (getCommandLineArguments (argc, argv));

    if (arguments.contains (Id::helpOption))
    {
#if JAM_WINDOWS
        SetConsoleOutputCP (CP_UTF8);
#endif

        const BinaryData::Raw help { files::whatdbgHelp };
        EXPECT (help.exists());
        fwrite (help.data, sizeof (char), static_cast<size_t> (help.size), stdout);
        return EXIT_SUCCESS;
    }

    if (arguments.contains (Id::commFileOption) and arguments.contains (Id::launchTargetOption))
        return runLauncher (arguments);

    if (arguments.contains (Id::mcpOption))
        return runToolServer (argv[0]);

#if JAM_MAC
    if (jam::SystemStats::getEnvironmentVariable (Id::reexecMarker).isEmpty())
        return execWithSidecar (argv);
#endif

    return runAdapter (argv[0]);
}
