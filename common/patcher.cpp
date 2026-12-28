#include "patcher.hpp"

#include <chrono>
#include <format>
#include <optional>
#include <thread>

using namespace fatigue;

namespace patcher {
    using Clock = std::chrono::steady_clock;

    Image::Image(pid_t pid, const std::string& executable) : m_pid(pid)
    {
        proc::Map map = proc::findMapEndsWith(pid, executable);
        if (!map.isValid()) throw Mismatch(executable + " is not loaded");
        pe::PeMap pe(map);
        if (!pe.isValid()) throw Mismatch(executable + " is not a Windows program");
        m_sections = pe.getSections();
    }

    uintptr_t Image::find(const std::string& section, const std::string& pattern) const
    {
        for (const Region& region : m_sections) {
            if (region.name != section) continue;
            const std::vector<uintptr_t> found = region.find(pattern);
            if (found.empty()) throw Mismatch("not found");
            if (found.size() > 1) throw Mismatch(std::format("found {} times instead of once", found.size()));
            return region.start + found.front();
        }
        throw Mismatch("no section " + section);
    }

    void Image::readBytes(uintptr_t address, void* buffer, size_t size) const
    {
        if (Region(m_pid, address, address + size).tryRead(0, buffer, size) != static_cast<ssize_t>(size))
            throw Mismatch(std::format("can't read {:#x}", address));
    }

    CommonArgs::CommonArgs(TCLAP::CmdLine& cmd)
        : m_check("n", "check", "Only check if everything can be patched, without changing anything", cmd),
          m_verbose("v", "verbose", "Verbose output", cmd),
          m_timeout("T", "timeout", "Seconds to wait for the game to start, and then for it to load", false, 30, "int", cmd),
          m_delay("D", "delay", "Milliseconds to wait after the game starts", false, 1000, "int", cmd) {}

    Settings CommonArgs::settings() const
    {
        if (m_timeout.getValue() < 0) throw TCLAP::ArgException("Can't be negative", "timeout");
        if (m_delay.getValue() < 0) throw TCLAP::ArgException("Can't be negative", "delay");
        return {m_verbose.getValue(), m_check.getValue(), m_timeout.getValue(), m_delay.getValue()};
    }

    namespace {
        /** Stops the game while it exists */
        class Attached {
            pid_t m_pid;

        public:
            explicit Attached(pid_t pid) : m_pid(pid)
            {
                std::string error;
                if (!proc::attach(pid, &error)) throw std::runtime_error(std::format("Can't attach to the game: {}", error));
            }
            ~Attached() { proc::detach(m_pid); }
            Attached(const Attached&) = delete;
            Attached& operator=(const Attached&) = delete;
        };

        struct Located {
            std::vector<Write> writes;
            /** Why some features don't fit, one for each */
            std::vector<std::string> problems;
        };

        Located locate(pid_t pid, const std::string& executable, const std::vector<Feature>& features)
        {
            Located result;
            try {
                const Image image(pid, executable);
                for (const Feature& feature : features) {
                    try {
                        for (Write& write : feature.locate(image)) result.writes.push_back(std::move(write));
                    } catch (const Mismatch& error) {
                        result.problems.push_back(std::format("{}: {}", feature.name, error.what()));
                    }
                }
            } catch (const Mismatch& error) {
                result.problems.push_back(error.what());
            }
            return result;
        }

        bool write(pid_t pid, uintptr_t address, const std::vector<uint8_t>& bytes)
        {
            // IO ignores page protections, so it can change code
            return mem::io::write(pid, address, bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size());
        }

        /** Write everything, or put back what was there */
        void apply(pid_t pid, const std::vector<Write>& writes)
        {
            std::vector<Write> originals;
            for (const Write& one : writes) {
                Write original = one;
                const auto size = static_cast<ssize_t>(one.bytes.size());
                const bool isRead = mem::io::read(pid, one.address, original.bytes.data(), original.bytes.size()) == size;
                if (isRead) originals.push_back(original);
                if (isRead && write(pid, one.address, one.bytes)) continue;

                bool isRestored = true;
                for (auto it = originals.rbegin(); it != originals.rend(); ++it)
                    isRestored = write(pid, it->address, it->bytes) && isRestored;
                throw std::runtime_error(std::format("Can't write to {:#x}. {}", one.address,
                    isRestored ? "Nothing was changed" : "Some changes could not be undone, so restart the game"));
            }
        }

        void patch(const std::string& executable, const std::vector<Feature>& features, const Settings& settings)
        {
            logInfo(std::format("Waiting for {}", executable));
            const pid_t pid = proc::waitForProcess(
                [&] { return proc::getProcessIdByStatusName(executable); }, settings.timeout);
            if (pid <= 0) throw std::runtime_error(std::format("{} is not running", executable));
            const uint64_t startTime = proc::getStartTime(pid);
            { Attached attached(pid); } // Not being allowed to is an error now, and not a pattern that isn't found later
            logInfo(std::format("Found {} ({})", executable, pid));
            proc::wait(settings.delay);

            // The code of many games is only unpacked after they start, so keep looking
            const auto deadline = Clock::now() + std::chrono::seconds(settings.timeout);
            while (true) {
                Located located = locate(pid, executable, features);
                if (proc::getStartTime(pid) != startTime) throw std::runtime_error("The game was closed");
                if (located.problems.empty()) {
                    if (settings.check) break;
                    Attached attached(pid);
                    located = locate(pid, executable, features); // It may have changed before it was stopped
                    if (located.problems.empty()) {
                        apply(pid, located.writes);
                        break;
                    }
                }
                if (Clock::now() >= deadline) {
                    std::string message = "This doesn't fit the game, so nothing was changed:";
                    for (const std::string& problem : located.problems) message += "\n  " + problem;
                    throw std::runtime_error(message + "\nIt may be another version of the game, or already be patched");
                }
                proc::wait(200);
            }
            for (const Feature& feature : features)
                logInfo(std::format("{}: {}", feature.name, settings.check ? "can be patched" : "ok"));
        }
    }

    int run(const std::string& executable, const std::vector<Feature>& features, const Settings& settings)
    {
        log::setLogFormat(log::LogFormat::NoLabel);
        log::setLogLevel(settings.verbose || settings.check ? log::LogLevel::Info : log::LogLevel::Warning);
        try {
            if (features.empty()) throw std::runtime_error("Nothing to do. See --help for the options");
            patch(executable, features, settings);
        } catch (const std::exception& error) {
            logError(error.what());
            return 1;
        }
        logInfo(settings.check ? "Nothing was changed" : "Done, enjoy!");
        return 0;
    }
}
