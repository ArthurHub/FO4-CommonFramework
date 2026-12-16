#include "Console.h"

#include <atomic>
#include <mutex>

#include "core/common/CommonUtils.h"

namespace f4cf::game::console
{
    namespace
    {
        ConsoleLines s_lines;
        std::atomic_bool s_installed = false;
        std::atomic_bool s_installFailed = false;
    }

    /**
     * Starts copying the console's output, once: the runtime's side installs the copy (internal::installCapture). Game
     * thread. Returns whether output is captured; a failed install is logged once and not tried again.
     */
    bool startCapture()
    {
        if (s_installed.load(std::memory_order_acquire)) {
            return true;
        }
        if (s_installFailed.load(std::memory_order_acquire)) {
            return false;
        }

        static std::mutex installMutex;
        std::scoped_lock lock(installMutex);
        if (s_installed.load(std::memory_order_acquire)) {
            return true;
        }
        const bool installed = internal::installCapture();
        s_installFailed.store(!installed, std::memory_order_release);
        s_installed.store(installed, std::memory_order_release);
        return installed;
    }

    /**
     * Whether the console's output is copied. Any thread.
     */
    bool isCapturing()
    {
        return s_installed.load(std::memory_order_acquire);
    }

    /**
     * The lines the console printed since capture started, and those waiting in its buffer then. Any thread.
     */
    const ConsoleLines& lines()
    {
        return s_lines;
    }

    /**
     * Gives a console command, in UTF-8, to the game as typed into the console, after starting the capture. The game
     * prints it at once and runs it on a later frame, against the console's selected reference, so what it prints comes
     * later, in lines(). Returns the number of the last line before it, which its lines come after. Game thread.
     */
    std::uint64_t executeCommand(const std::string_view command)
    {
        startCapture();
        const auto before = s_lines.lastNumber();
        RE::Console::ExecuteCommand(common::utf8ToAnsi(command).c_str());
        return before;
    }

    /**
     * Keeps text the console printed, in the game's ANSI code page, as UTF-8 lines: the runtime's copy hands each print
     * here, from whatever thread prints it.
     */
    void internal::addPrinted(const std::string_view gameText)
    {
        s_lines.add(common::ansiToUtf8(gameText));
    }
}
