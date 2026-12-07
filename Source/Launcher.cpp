#include "Launcher.h"
#include "generated/Generated.h"

#if JUCE_MAC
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
#if JUCE_WINDOWS
    jassert (not launchTarget.isEmpty ());

    launchTarget.set (0, jam::String { juce::File::getCurrentWorkingDirectory ().getChildFile (launchTarget.at (0).toJuceString ()).getFullPathName () });

    for (int i { 0 }; i < launchTarget.size (); ++i)
    {
        const auto element { launchTarget.getView (i) };

        if (element.find (' ') != std::string_view::npos and element.at (0) != '"')
            launchTarget.set (i, jam::String { element }.quoted ());
    }
#endif
}

void Launcher::sendPid (std::uint32_t processId)
{
    jam::String json;

    jam::JsonWriter::appendObject (json, [processId] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::kind);
        jam::JsonWriter::appendString (members, jam::Strings::getView (Id::pid.toString ()));
        jam::JsonWriter::appendKey (members, Id::pid);
        jam::String::appendDecimal (members, static_cast<int> (processId));
    });

    json.pushBack ('\n');
    writeLine (json);
}

void Launcher::sendError (std::string_view text)
{
    jam::String json;

    jam::JsonWriter::appendObject (json, [text] (jam::String& members)
    {
        jam::JsonWriter::appendKey (members, Id::kind);
        jam::JsonWriter::appendString (members, jam::Strings::getView (Id::error.toString ()));
        jam::JsonWriter::appendKey (members, Id::error);
        jam::JsonWriter::appendString (members, text);
    });

    json.pushBack ('\n');
    writeLine (json);
}

void Launcher::writeLine (std::string_view line)
{
#if JUCE_WINDOWS
    DWORD bytesWritten { 0 };
    const BOOL isWritten { WriteFile (pipe.get (), line.data (), static_cast<DWORD> (line.size ()), &bytesWritten, nullptr) };

    jassert (isWritten);
    juce::ignoreUnused (isWritten);
#endif

#if JUCE_MAC
    const int writeFifo { open (juce::File (commFile.toJuceString ()).getFullPathName ().toRawUTF8 (), O_WRONLY) };

    jassert (writeFifo >= 0);

    const auto bytesWritten { write (writeFifo, line.data (), line.size ()) };

    jassert (bytesWritten == static_cast<decltype (bytesWritten)> (line.size ()));
    juce::ignoreUnused (bytesWritten);
    close (writeFifo);
#endif
}

jam::String Launcher::getLine ()
{
    jam::String line;

#if JUCE_WINDOWS
    char character { 0 };
    DWORD bytesRead { 0 };

    while (ReadFile (pipe.get (), &character, 1, &bytesRead, nullptr) and bytesRead == 1 and character != '\n')
        line.pushBack (character);
#endif

#if JUCE_MAC
    for (int character { fgetc (readFifo.get ()) };
         character != '\n' and (character != EOF or (ferror (readFifo.get ()) != 0 and errno == EINTR));
         character = fgetc (readFifo.get ()))
    {
        if (character == EOF)
            clearerr (readFifo.get ());
        else
            line.pushBack (static_cast<char> (character));
    }
#endif

    return line;
}

bool Launcher::isAttached (std::string_view line)
{
    const auto document (jam::JsonDocument::read (line));

    if (document != nullptr)
    {
        return document->contains (*document->getRoot ()->firstChild, jam::Strings::getView (Id::kind.toString ())) and jam::Identifier { document->getString (document->get (*document->getRoot ()->firstChild, jam::Strings::getView (Id::kind.toString ()))) } == Id::didAttach;
    }

    return false;
}

#if JUCE_WINDOWS
int Launcher::run ()
{
    pipe.reset (CreateFileW (commFile.toJuceString ().toWideCharPointer (), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr));
    jassert (pipe.get () != INVALID_HANDLE_VALUE);
    std::wstring commandLine { launchTarget.joinIntoString (" ").toJuceString ().toWideCharPointer () };
    STARTUPINFOW startupInfo { sizeof (STARTUPINFOW) };
    PROCESS_INFORMATION processInformation {};
    DWORD exitCode { static_cast<DWORD> (failedLaunchExitCode) };

    if (CreateProcessW (nullptr, commandLine.data (), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &startupInfo, &processInformation))
    {
        const std::unique_ptr<void, decltype (&CloseHandle)> process { processInformation.hProcess, &CloseHandle };
        const std::unique_ptr<void, decltype (&CloseHandle)> thread { processInformation.hThread, &CloseHandle };

        sendPid (processInformation.dwProcessId);

        if (isAttached (getLine ()))
        {
            WaitForSingleObject (process.get (), INFINITE);
            GetExitCodeProcess (process.get (), &exitCode);
        }
        else
        {
            TerminateProcess (process.get (), exitCode);
        }
    }
    else
    {
        sendError ("Failed to launch target process");
    }

    return static_cast<int> (exitCode);
}
#endif

#if JUCE_MAC
int Launcher::run ()
{
    static constexpr int signalExitBase { 128 };

    const juce::File readFile { juce::File (commFile.toJuceString ()).withFileExtension (Id::didAttach.toString ().toJuceString ()) };
    // The spawned target inherits each open descriptor of this process that is not close-on-exec.
    // The target must not hold the reply FIFO.
    readFifo.reset (fdopen (open (readFile.getFullPathName ().toRawUTF8 (), O_RDWR | O_CLOEXEC), "r"));
    std::vector<jam::String> ownedArguments;
    ownedArguments.reserve (static_cast<size_t> (launchTarget.size ()));
    std::vector<char*> argumentPointers;

    for (const auto element : launchTarget)
        ownedArguments.push_back (element);

    for (auto& owned : ownedArguments)
        argumentPointers.push_back (const_cast<char*> (owned.c_str ()));

    argumentPointers.push_back (nullptr);

    posix_spawnattr_t attributes {};
    posix_spawnattr_init (&attributes);
    const juce::ErasedScopeGuard attributesDestroy { [&attributes] { posix_spawnattr_destroy (&attributes); } };
    posix_spawnattr_setflags (&attributes, POSIX_SPAWN_START_SUSPENDED);

    pid_t processId { 0 };
    int exitCode { failedLaunchExitCode };

    if (posix_spawnp (&processId, argumentPointers.front (), nullptr, &attributes, argumentPointers.data (), environ) == 0)
    {
        // When the debugger attaches, the kernel makes the debugger the parent of the target.
        // Then waitpid in this process fails, because the target is not its child.
        // When the debugger reaps the target, the kernel gives it back and posts this exit event.
        const int queue { kqueue () };
        jassert (queue >= 0);
        const juce::ErasedScopeGuard queueClose { [queue] { close (queue); } };

        struct kevent exitWatch {};
        EV_SET (&exitWatch, static_cast<uintptr_t> (processId), EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT | NOTE_EXITSTATUS, 0, nullptr);

        const bool isWatched { kevent (queue, &exitWatch, 1, nullptr, 0, nullptr) == 0 };
        jassert (isWatched);
        juce::ignoreUnused (isWatched);

        sendPid (static_cast<std::uint32_t> (processId));

        if (isAttached (getLine ()))
        {
            struct kevent exitEvent {};
            const int numEvents { kevent (queue, nullptr, 0, &exitEvent, 1, nullptr) };
            jassert (numEvents == 1);
            juce::ignoreUnused (numEvents);

            const int status { static_cast<int> (exitEvent.data) };
            exitCode = WIFEXITED (status) ? WEXITSTATUS (status) : signalExitBase + WTERMSIG (status);
        }
        else
        {
            kill (processId, SIGKILL);
        }
    }
    else
    {
        sendError ("Failed to launch target process");
    }

    return exitCode;
}
#endif
