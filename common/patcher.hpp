#pragma once

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>
#include <tclap/CmdLine.h>
#include "fatigue.hpp"

/** What the patchers for all games have in common */
namespace patcher {
    /** Something isn't where it should be, or isn't what it should be */
    struct Mismatch : std::runtime_error {
        using std::runtime_error::runtime_error;
    };

    /** Bytes to write at an absolute address */
    struct Write {
        uintptr_t address;
        std::vector<uint8_t> bytes;

        Write(uintptr_t address, const std::string& hex) : address(address), bytes(fatigue::hex::parse(hex)) {}
        /** Not for arrays, because text like "90 90" is one too */
        template <typename T>
        Write(uintptr_t address, const T& value)
            requires(std::is_trivially_copyable_v<T> && (std::is_arithmetic_v<T> || std::is_class_v<T>))
            : address(address), bytes(fatigue::hex::parse(&value, sizeof(T))) {}
    };

    /** The memory of the game's executable */
    class Image {
        pid_t m_pid;
        std::vector<fatigue::Region> m_sections;

    public:
        /** @throws Mismatch if it isn't loaded (yet) */
        Image(pid_t pid, const std::string& executable);

        /**
         * Find the absolute address of a pattern in a section like .text
         * @throws Mismatch unless there is exactly one, because a second match means that the pattern can't be trusted
         */
        uintptr_t find(const std::string& section, const std::string& pattern) const;

        /** @throws Mismatch if it can't be read */
        template <typename T>
        T read(uintptr_t address) const
        {
            T value;
            readBytes(address, &value, sizeof(T));
            return value;
        }
        void readBytes(uintptr_t address, void* buffer, size_t size) const;

        /** Follow the 4 byte offset in an instruction, that counts from the end of the offset */
        uintptr_t follow(uintptr_t address) const { return address + 4 + read<int32_t>(address); }
    };

    /** Something that the user asked for. All of its writes are needed for it to work */
    struct Feature {
        /** For messages, like "FPS to 120" */
        std::string name;
        /** Finds what to write, without writing it. @throws Mismatch */
        std::function<std::vector<Write>(const Image&)> locate;
    };

    struct Settings {
        bool verbose = false;
        bool check = false;
        int timeout = 30;
        int delay = 1000;
    };

    /** The options that every patcher has. Create this after the options of the game, because that is the order in --help */
    class CommonArgs {
        TCLAP::SwitchArg m_check, m_verbose;
        TCLAP::ValueArg<int> m_timeout, m_delay;

    public:
        explicit CommonArgs(TCLAP::CmdLine& cmd);
        /** @throws TCLAP::ArgException */
        Settings settings() const;
    };

    /**
     * Wait for the game, and apply everything, or nothing if anything doesn't fit
     * @return exit code
     */
    int run(const std::string& executable, const std::vector<Feature>& features, const Settings& settings);
}
