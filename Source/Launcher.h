/**
 * @file Launcher.h
 * @brief Suspended-target helper executed inside a client terminal for DAP `runInTerminal` launches.
 */
#pragma once
#include <jam.h>

/**
 * @class Launcher
 * @brief Spawns a debuggee suspended inside a client-owned terminal, exchanges its PID with the adapter, and mirrors its exit status.
 *
 * Interactive TUI or console targets launched via DAP `runInTerminal` must inherit the client terminal's TTY handles
 * while still allowing the main `whatdbg` adapter process to attach before `main()` executes. `Launcher` starts the
 * target suspended (`CREATE_SUSPENDED` on Windows, `POSIX_SPAWN_START_SUSPENDED` on macOS), writes a JSON `pid` line
 * over the named-pipe or FIFO `commFile`, waits for the adapter's `didAttach` confirmation (killing the target if
 * attach fails), and blocks until target exit.
 *
 * @code{.cpp}
 * Launcher launcher { commChannelName, targetArgs };
 * const int exitCode { launcher.run() };
 * @endcode
 *
 * @see Processor, debug::Session
 */
class Launcher
{
public:
    /** Stores the channel name and the target command line.
     *
     *  On Windows, the first element is resolved to a full path against the working directory.
     *  CreateProcessW fails with error 2 for a relative target such as build/fixture.exe.
     *
     *  @param newCommFile      Channel name from the adapter: a pipe name on Windows, a FIFO path on macOS.
     *  @param newLaunchTarget  Target program and its arguments, one element for each.
     */
    Launcher (std::string_view newCommFile, jam::Strings newLaunchTarget);

    /** Starts the target and returns its exit code.
     *
     *  Windows creates the target suspended, sends its process ID, and reads the reply. When the
     *  reply says didAttach, it waits for the target to exit. Otherwise it terminates the target.
     *  When the target cannot be created, it sends an error message.
     *  macOS opens the reply FIFO with close-on-exec. When the open fails, it writes the error text to stderr.
     *  It spawns the target with POSIX_SPAWN_START_SUSPENDED.
     *  It watches the exit of the target with a kqueue.
     *  It sends the process ID of the target.
     *  When the reply says didAttach, it waits for the exit event and returns the exit code of the target.
     *  A target that a signal killed gives 128 plus the signal number.
     *  Otherwise it kills the target with SIGKILL.
     *  When the spawn fails, it sends an error message.
     *
     *  @return The exit code of the target on both platforms. failedLaunchExitCode when the target does not
     *          start or does not attach.
     */
    int run();

private:
    /** Writes the process ID message: a JSON object with type pid and the process ID, on one line.
     *
     *  @param processId  Process ID of the target.
     */
    void sendPid (std::uint32_t processId);

    /** Writes the error message: a JSON object with type error and the text, on one line.
     *
     *  @param text  Failure text that the adapter shows in the failed launch response.
     */
    void sendError (std::string_view text);

    /** Writes one line to the channel. Windows writes to the pipe. macOS opens the FIFO for writing,
     *  writes the line, and closes the FIFO.
     *
     *  @param line  Bytes to write. The callers include the trailing newline.
     */
    void writeLine (std::string_view line);

    /** Reads one line from the channel and returns it without the newline.
     *
     *  Reads one byte at a time. On macOS, when fgetc fails with EINTR, the function clears the error and reads again.
     *  On macOS, reading stops at a newline, at the end of the channel, or at another read error.
     *  On Windows, reading stops at a newline or at a failed read.
     *
     *  @return The line text. Empty when the channel ends before any byte arrives.
     */
    jam::String getLine();

    /** Tells whether a reply line is the didAttach message.
     *
     *  @param line  Reply line from the adapter.
     *  @return true when the type member of the JSON object is didAttach. false when the line
     *          does not parse as JSON, or when type is absent or has another value.
     */
    static bool isAttached (std::string_view line);

    /** Exit code that run returns when the target does not start or does not attach. */
    static constexpr int failedLaunchExitCode { 1 };

    /** Channel name from the adapter. Windows opens it as a pipe. macOS writes to it, and reads the
     *  reply from the FIFO with the didAttach extension.
     */
    jam::String commFile;

    /** Target program and its arguments. Windows joins them with jam::ChildProcess::getCommandLine.
     *  macOS passes them to posix_spawnp.
     */
    jam::Strings launchTarget;

#if JAM_WINDOWS
    /** Handle of the channel pipe that run opens. Closed when the member is destroyed. Windows only. */
    std::unique_ptr<void, decltype (&CloseHandle)> pipe { nullptr, &CloseHandle };
#endif

#if JAM_MAC
    /** Stream of the reply FIFO that run opens with close-on-exec, so the target does not inherit it.
     *  Closed when the member is destroyed. macOS only.
     */
    std::unique_ptr<FILE, decltype (&fclose)> readFifo { nullptr, &fclose };
#endif

    JAM_DECLARE_NON_COPYABLE (Launcher)
};
