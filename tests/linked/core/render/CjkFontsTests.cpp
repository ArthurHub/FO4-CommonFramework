#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include <windows.h>

#include "core/render/CjkFonts.h"
#include "core/render/TextFont.h"

using namespace f4cf::render::internal;

namespace f4cf::render::internal
{
    // Roboto-Medium.ttf, embedded by the build
    extern const std::uint8_t TEXT_FONT_TTF[];
    extern const std::size_t TEXT_FONT_TTF_SIZE;
}

namespace
{
    bool windowsHasCjkFonts()
    {
        const char* windows = std::getenv("WINDIR");
        return windows && std::filesystem::exists(std::filesystem::path(windows) / "Fonts" / "msyh.ttc");
    }

    /**
     * Waits for the load the pool runs, a few seconds at most.
     */
    bool waitReady()
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!CjkFonts::get().ready() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return CjkFonts::get().ready();
    }

    /**
     * The jobs the framework gave Windows' thread pool, each as a work object, which can be waited for.
     */
    struct PoolJobs
    {
        std::mutex mutex;
        std::vector<PTP_WORK> works;
    };

    PoolJobs& poolJobs()
    {
        static PoolJobs jobs;
        return jobs;
    }

    struct PoolJob
    {
        PTP_SIMPLE_CALLBACK callback;
        void* context;
    };

    void CALLBACK runPoolJob(const PTP_CALLBACK_INSTANCE instance, void* context, PTP_WORK)
    {
        const std::unique_ptr<PoolJob> job(static_cast<PoolJob*>(context));
        job->callback(instance, job->context);
    }

    /**
     * TrySubmitThreadpoolCallback for this executable: the job runs on the same pool, but as a work object that is kept.
     */
    BOOL WINAPI submitPoolJob(const PTP_SIMPLE_CALLBACK callback, void* context, const PTP_CALLBACK_ENVIRON environment)
    {
        auto job = std::make_unique<PoolJob>(callback, context);
        const auto work = CreateThreadpoolWork(&runPoolJob, job.get(), environment);
        if (!work) {
            return FALSE;
        }
        job.release();
        const std::scoped_lock lock(poolJobs().mutex);
        poolJobs().works.push_back(work);
        SubmitThreadpoolWork(work);
        return TRUE;
    }

    /**
     * Ends the run only once the framework's own threads are done with the text: the worker that draws glyphs, and the pool's
     * jobs, which load the CJK fonts (CjkFonts::ready() comes before their end). An executable destroys its statics and the C
     * runtime's locks while other threads still run, and one caught at work crashes. A mod is a DLL: Windows ends the other
     * threads before it is torn down.
     */
    class TextThreadsWait : public Catch::EventListenerBase
    {
    public:
        using EventListenerBase::EventListenerBase;

        void testRunEnded(const Catch::TestRunStats&) override
        {
            // the glyph worker starts with the first text, so one glyph is asked for: the wait then sees it started and idle
            f4cf::render::measureText("H", 1.0f);
            waitForGlyphs();

            std::vector<PTP_WORK> works;
            {
                const std::scoped_lock lock(poolJobs().mutex);
                works.swap(poolJobs().works);
            }
            for (const auto work : works) {
                WaitForThreadpoolWorkCallbacks(work, FALSE);
                CloseThreadpoolWork(work);
            }
        }
    };

    CATCH_REGISTER_LISTENER(TextThreadsWait)
}

// the import the framework's call goes through: defined here, it is taken before kernel32's import library
extern "C" decltype(&TrySubmitThreadpoolCallback) __imp_TrySubmitThreadpoolCallback = &submitPoolJob;

TEST_CASE("CjkFonts: the embedded Roboto's tables read as a TrueType font")
{
    const auto tables = readFontTables(std::span(TEXT_FONT_TTF, TEXT_FONT_TTF_SIZE));
    REQUIRE(tables);
    CHECK(tables->unitsPerEm == 2048);
    CHECK(tables->trueTypeOutlines);
}

TEST_CASE("CjkFonts: Windows' fonts load on the pool, ordered by the language and reordered by a new one")
{
    if (!windowsHasCjkFonts()) {
        SKIP("this Windows has no Microsoft YaHei");
    }

    auto& fonts = CjkFonts::get();
    fonts.setLanguage("ja");
    CHECK(fonts.languageIsCjk());
    fonts.requestLoad();
    REQUIRE(waitReady());

    const auto regular = fonts.fonts(false);
    REQUIRE(regular.size() == 4);
    CHECK(regular[0].font == CjkFont::Japanese);
    CHECK(regular[0].name == "YuGothM.ttc");
    for (const auto& file : regular) {
        CHECK(file.tables.trueTypeOutlines);
        CHECK_FALSE(file.bytes.empty());
    }
    CHECK(fonts.fonts(true)[0].name == "YuGothB.ttc");

    const auto before = fonts.generation();
    fonts.setLanguage("cn");
    CHECK(fonts.generation() != before);
    CHECK(fonts.fonts(false)[0].name == "msjhbd.ttc");

    // English after German orders the same, so nothing rebuilds
    fonts.setLanguage("de");
    const auto german = fonts.generation();
    fonts.setLanguage("en");
    CHECK(fonts.generation() == german);
    CHECK_FALSE(fonts.languageIsCjk());
}
