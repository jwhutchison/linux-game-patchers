#pragma once

#include <csignal>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include "fatigue.hpp"

/** A process that looks like a Windows game, with bytes at the places where the patches expect them */
class DummyGame {
public:
    static constexpr uintptr_t BASE = 0x140000000;
    static constexpr size_t SIZE = 0x4000, TEXT = 0x1000, RDATA = 0x2000, DATA = 0x3000;
    using Contents = std::map<size_t, std::string>;

    const std::string name;
    pid_t pid = 0;

    /** @param unpackAfter Milliseconds until the code is there, like in games that are packed */
    explicit DummyGame(const Contents& contents, int unpackAfter = 0, std::string process = "")
        // Not the name of a real game, so that tests never change one that is running
        : name(process.empty() ? "t" + std::to_string(getpid()) + ".exe" : process)
    {
        char folder[] = "/tmp/dummygameXXXXXX";
        if (!mkdtemp(folder)) throw std::runtime_error("mkdtemp");
        m_folder = folder;
        const std::string path = m_folder + "/" + name;
        std::vector<uint8_t> packed = headers(), unpacked;
        packed.resize(SIZE, 0xCC);
        unpacked = packed;
        for (const auto& [offset, text] : contents) {
            const auto bytes = fatigue::hex::parse(text);
            std::copy(bytes.begin(), bytes.end(), unpacked.begin() + static_cast<ssize_t>(offset));
            if (offset >= RDATA) std::copy(bytes.begin(), bytes.end(), packed.begin() + static_cast<ssize_t>(offset));
        }
        if (!unpackAfter) packed = unpacked;
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<char*>(packed.data()), SIZE);

        int ready[2];
        if (pipe(ready)) throw std::runtime_error("pipe");
        pid = fork();
        if (pid == 0) {
            prctl(PR_SET_PDEATHSIG, SIGKILL);
            prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY); // Wine does this too
            FILE* file = fopen(path.c_str(), "rb");
            void* image = mmap(reinterpret_cast<void*>(BASE), SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED_NOREPLACE, fileno(file), 0);
            if (image == MAP_FAILED) _exit(1);
            prctl(PR_SET_NAME, name.c_str());
            if (write(ready[1], "x", 1) != 1) _exit(1);
            if (unpackAfter) {
                usleep(unpackAfter * 1000);
                memcpy(static_cast<char*>(image) + TEXT, unpacked.data() + TEXT, RDATA - TEXT);
            }
            mprotect(image, DATA, PROT_READ | PROT_EXEC); // like real code
            while (true) pause();
        }
        char byte;
        close(ready[1]);
        if (::read(ready[0], &byte, 1) != 1) throw std::runtime_error("The dummy game doesn't start");
        close(ready[0]);
    }

    ~DummyGame()
    {
        stop();
        unlink((m_folder + "/" + name).c_str());
        rmdir(m_folder.c_str());
    }
    DummyGame(const DummyGame&) = delete;

    void stop()
    {
        if (pid <= 0) return;
        kill(pid, SIGKILL);
        waitpid(pid, nullptr, 0);
        pid = 0;
    }

    std::vector<uint8_t> memory() const
    {
        std::vector<uint8_t> bytes(SIZE);
        if (fatigue::mem::io::read(pid, BASE, bytes.data(), SIZE) != SIZE) throw std::runtime_error("Can't read the dummy game");
        return bytes;
    }

private:
    std::string m_folder;

    static std::vector<uint8_t> headers()
    {
        std::vector<uint8_t> bytes(TEXT);
        auto put = [&](size_t offset, auto value) { memcpy(bytes.data() + offset, &value, sizeof(value)); };
        const size_t pe = 0x80, optional = pe + 24, sections = optional + 240;
        put(0, uint16_t{0x5A4D});
        put(0x3C, uint32_t{pe});
        put(pe, uint32_t{0x4550});
        put(pe + 4, uint16_t{0x8664});
        put(pe + 6, uint16_t{3});
        put(pe + 20, uint16_t{240});
        put(optional, uint16_t{0x20B});
        put(optional + 56, uint32_t{SIZE});
        put(optional + 108, uint32_t{16});
        size_t at = sections;
        for (auto [title, address] : {std::pair{".text", TEXT}, {".rdata", RDATA}, {".data", DATA}}) {
            memcpy(bytes.data() + at, title, strlen(title));
            put(at + 8, uint32_t{0x1000});
            put(at + 12, static_cast<uint32_t>(address));
            put(at + 16, uint32_t{0x1000});
            put(at + 20, static_cast<uint32_t>(address));
            at += 40;
        }
        return bytes;
    }
};
