#include "Console.h"

#include <atomic>
#include <memory>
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
     * Compiles and runs a console command, in UTF-8, at once, against `target` and not the console's selected reference:
     * null for a command on the game itself, which some, as tai, take a selected actor in place of. False where it does not
     * compile. Not for a command that leaves the world (load, coc, qqq), which hangs the game run in place: executeCommand
     * queues it. Game thread.
     */
    bool runCommand(const std::string_view command, RE::TESObjectREFR* target)
    {
        const auto factory = RE::ConcreteFormFactory<RE::Script>::GetFormFactory();
        const std::unique_ptr<RE::Script> script(factory ? factory->Create() : nullptr);
        if (!script) {
            return false;
        }
        RE::ScriptCompiler compiler;
        script->SetText(common::utf8ToAnsi(command));
        script->CompileAndRun(&compiler, RE::COMPILER_NAME::kSystemWindow, target);
        return script->header.isCompiled;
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
