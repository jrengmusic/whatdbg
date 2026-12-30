#include "Launcher.h"
#include "generated/Generated.h"

#if JAM_MAC
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <spawn.h>
#include <signal.h>
#include <sys/event.h>
#include <sys/wait.h>

extern char** environ;
#endif

Launcher::Launcher (std::string_view newCommFile, jam::Strings newLaunchTarget)
    : commFile (newCommFile), launchTarget (std::move (newLaunchTarget))
{
#if JAM_WINDOWS
    EXPECT (not launchTarget.isEmpty());

    launchTarget.set (0, jam::File::getCurrentWorkingDirectory().getChildFile (launchTarget.getView (0)).getFullPathName());
#endif
}

void Launcher::sendPid (std::uint32_t processId)
{
    jam::String json;

    jam::JsonWriter::appendObject (json, [processId] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::type);
        jam::JsonWriter::appendString (members, Id::pid);
        jam::JsonWriter::appendKey (members, Id::pid);
        jam::String::appendDecimal (members, static_cast<int64_t> (processId));
    });

    json.pushBack (static_cast<char> (Chars::newline));
    writeLine (json);
}

void Launcher::sendError (std::string_view text)
{
    jam::String json;

    jam::JsonWriter::appendObject (json, [text] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::type);
        jam::JsonWriter::appendString (members, Id::error);
        jam::JsonWriter::appendKey (members, Id::error);
        jam::JsonWriter::appendString (members, text);
    });

    json.pushBack (static_cast<char> (Chars::newline));
    writeLine (json);
}

void Launcher::writeLine (std::string_view line)
{
#if JAM_WINDOWS
    DWORD bytesWritten { 0 };
    const BOOL isWritten { WriteFile (pipe.get(), line.data(), static_cast<DWORD> (line.size()), &bytesWritten, nullptr) };

    EXPECT (isWritten);
    jam::ignoreUnused (isWritten);
#endif

#if JAM_MAC
    const int writeFifo { open (jam::File { commFile }.getFullPathName().c_str(), O_WRONLY) };

    EXPECT (writeFifo >= 0);

    const auto bytesWritten { write (writeFifo, line.data(), line.size()) };

    EXPECT (bytesWritten == static_cast<decltype (bytesWritten)> (line.size()));
    jam::ignoreUnused (bytesWritten);
    close (writeFifo);
#endif
}

jam::String Launcher::getLine()
{
    jam::String line;

#if JAM_WINDOWS
    char character { 0 };
    DWORD bytesRead { 0 };

    while (ReadFile (pipe.get(), &character, 1, &bytesRead, nullptr) and bytesRead == 1 and character != static_cast<char> (Chars::newline))
        line.pushBack (character);
#endif

#if JAM_MAC
    for (int character { fgetc (readFifo.get()) };
         character != static_cast<char> (Chars::newline) and (character != EOF or (ferror (readFifo.get()) != 0 and errno == EINTR));
         character = fgetc (readFifo.get()))
    {
        if (character == EOF)
            clearerr (readFifo.get());
        else
            line.pushBack (static_cast<char> (character));
    }
#endif

    return line;
}

bool Launcher::isAttached (std::string_view line)
{
    const auto document { jam::JsonDocument::read (line) };

    if (document != nullptr)
    {
        return document->contains (*document->getRoot()->firstChild, Id::type) and jam::Identifier { document->getString (document->get (*document->getRoot()->firstChild, Id::type)) } == Id::didAttach;
    }

    return false;
}

#if JAM_WINDOWS
static std::unique_ptr<void, decltype (&CloseHandle)> createLauncherJob() noexcept
{
    std::unique_ptr<void, decltype (&CloseHandle)> job { CreateJobObjectW (nullptr, nullptr), &CloseHandle };

    if (job != nullptr)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits {};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        const BOOL isConfigured { SetInformationJobObject (job.get(), JobObjectExtendedLimitInformation, &limits, sizeof (limits)) };
        EXPECT (isConfigured != FALSE);

        if (isConfigured != FALSE)
            return job;
    }

    return { nullptr, &CloseHandle };
}

static bool createSuspendedTarget (std::wstring& commandLine, PROCESS_INFORMATION& processInformation) noexcept
{
    STARTUPINFOW startupInfo { sizeof (STARTUPINFOW) };
    return CreateProcessW (nullptr, commandLine.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &startupInfo, &processInformation) != FALSE;
}

static DWORD waitForTargetExit (HANDLE process, DWORD fallbackExitCode) noexcept
{
    DWORD exitCode { fallbackExitCode };
    const DWORD waitResult { WaitForSingleObject (process, INFINITE) };
    EXPECT (waitResult == WAIT_OBJECT_0);
    jam::ignoreUnused (waitResult);

    const BOOL hasExitCode { GetExitCodeProcess (process, &exitCode) };
    EXPECT (hasExitCode != FALSE);
    jam::ignoreUnused (hasExitCode);

    return exitCode;
}

static void terminateTargetProcess (HANDLE process, DWORD exitCode) noexcept
{
    const BOOL isTerminated { TerminateProcess (process, exitCode) };
    EXPECT (isTerminated != FALSE);
    jam::ignoreUnused (isTerminated);
}

int Launcher::run()
{
    const HANDLE handle { CreateFileW (jam::Codec::Utf16::toWideString (commFile).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr) };
    pipe.reset (handle != INVALID_HANDLE_VALUE ? handle : nullptr);
    EXPECT (pipe != nullptr);
    std::wstring commandLine { jam::Codec::Utf16::toWideString (jam::ChildProcess::getCommandLine (launchTarget.getView (0), launchTarget)) };
    PROCESS_INFORMATION processInformation {};
    DWORD exitCode { static_cast<DWORD> (failedLaunchExitCode) };

    if (createSuspendedTarget (commandLine, processInformation))
    {
        const std::unique_ptr<void, decltype (&CloseHandle)> process { processInformation.hProcess, &CloseHandle };
        const std::unique_ptr<void, decltype (&CloseHandle)> thread { processInformation.hThread, &CloseHandle };
        const auto job { createLauncherJob() };

        if (job != nullptr and AssignProcessToJobObject (job.get(), process.get()) != FALSE)
        {
            sendPid (processInformation.dwProcessId);

            if (isAttached (getLine()))
                exitCode = waitForTargetExit (process.get(), exitCode);
            else
                terminateTargetProcess (process.get(), exitCode);
        }
        else
        {
            terminateTargetProcess (process.get(), exitCode);
            sendError (text::Diagnostics::failLaunchTarget);
        }
    }
    else
    {
        sendError (text::Diagnostics::failLaunchTarget);
    }

    return static_cast<int> (exitCode);
}
#endif

#if JAM_MAC
static bool spawnSuspendedTarget (const jam::Strings& launchTarget, pid_t& processId)
{
    jam::Array<jam::String> ownedArguments {};
    ownedArguments.ensureStorageAllocated (launchTarget.size());

    for (auto element : launchTarget)
        ownedArguments.add (std::move (element));

    jam::Array<char*> argumentPointers {};
    argumentPointers.ensureStorageAllocated (ownedArguments.size() + 1);

    for (auto& owned : ownedArguments)
        argumentPointers.add (owned.rawData());

    argumentPointers.add (nullptr);

    posix_spawnattr_t attributes {};
    posix_spawnattr_init (&attributes);
    const jam::ScopeGuard attributesDestroy { [&attributes] { posix_spawnattr_destroy (&attributes); } };
    posix_spawnattr_setflags (&attributes, POSIX_SPAWN_START_SUSPENDED);

    return posix_spawnp (&processId, argumentPointers.first(), nullptr, &attributes, argumentPointers.data(), environ) == 0;
}

static int waitForTargetExit (int queue)
{
    static constexpr int signalExitBase { 128 };
    struct kevent exitEvent {};
    int numEvents { 0 };

    do
    {
        numEvents = kevent (queue, nullptr, 0, &exitEvent, 1, nullptr);
    } while (numEvents == -1 and errno == EINTR);

    EXPECT (numEvents == 1);

    const int status { static_cast<int> (exitEvent.data) };
    return WIFEXITED (status) ? WEXITSTATUS (status) : signalExitBase + WTERMSIG (status);
}

int Launcher::run()
{
    int exitCode { failedLaunchExitCode };
    const jam::File readFile { jam::File { commFile }.withFileExtension (Id::didAttach) };
    // The spawned target inherits each open descriptor of this process that is not close-on-exec.
    // The target must not hold the reply FIFO.
    const int replyFifo { open (readFile.getFullPathName().c_str(), O_RDONLY | O_CLOEXEC) };

    if (replyFifo >= 0)
    {
        readFifo.reset (fdopen (replyFifo, text::Tokens::readMode.data()));
        pid_t processId { 0 };

        if (spawnSuspendedTarget (launchTarget, processId))
        {
            // When the debugger attaches, the kernel makes the debugger the parent of the target.
            // Then waitpid in this process fails, because the target is not its child.
            // When the debugger reaps the target, the kernel gives it back and posts this exit event.
            const int queue { kqueue() };
            EXPECT (queue >= 0);
            const jam::ScopeGuard queueClose { [queue] { close (queue); } };

            struct kevent exitWatch {};
            EV_SET (&exitWatch, static_cast<uintptr_t> (processId), EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT | NOTE_EXITSTATUS, 0, nullptr);

            const bool isWatched { kevent (queue, &exitWatch, 1, nullptr, 0, nullptr) == 0 };
            EXPECT (isWatched);
            jam::ignoreUnused (isWatched);

            sendPid (static_cast<std::uint32_t> (processId));

            if (isAttached (getLine()))
                exitCode = waitForTargetExit (queue);
            else
                kill (processId, SIGKILL);
        }
        else
        {
            sendError (text::Diagnostics::failLaunchTarget);
        }
    }
    else
    {
        fprintf (stderr, text::Tokens::formatStringPairLine.data(), text::Diagnostics::failAttachTarget, std::strerror (errno));
    }

    return exitCode;
}
#endif
