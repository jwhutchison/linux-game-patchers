#include "dummy_game.hpp"
#include "patches.hpp"
#include "test.hpp"

using patcher::Feature;

// The code around each patch, from the comments in patches.hpp
static const DummyGame::Contents SEKIRO = {
    {0x1100, "C7 43 18 89 88 88 3C 4C 89 AB 70 02 00 00"},
    {0x1200, "F3 0F 58 D0 0F C6 D2 00 0F 51 C2 F3 0F 59 05 ED 0D 00 00 0F 2F F8"}, // 1213 + DED = 2000
    {0x1300, "85 C9 74 47 47 8B 94 C7 1C 02 00 00 45 85 D2 74 3A"},
    {0x1400, "C6 86 A3 02 00 00 01 F3 0F 10 8E B4 02 00 00"},
    {0x1500, "C6 85 30 01 00 00 01 B0 01 EB 09 C6 85 30 01 00 00 00 32 C0"},
    {0x2000, "00 00 F0 41"}, // 30
    {0x3100, "00 05 00 00 D0 02 00 00 A0 05 00 00 2A 03 00 00"},
    {0x3200, "80 07 00 00 38 04 00 00 00 08 00 00 80 04 00 00"},
};

static const std::vector<Feature> ALL = {
    sekiro::fps(120), sekiro::resolution({3440, 1440}), sekiro::noCameraReset(), sekiro::autoloot()};

static DummyGame::Contents with(size_t offset, const std::string& bytes)
{
    auto contents = SEKIRO;
    contents[offset] = bytes;
    return contents;
}

static int run(const DummyGame& game, const std::vector<Feature>& features, bool check = false, int timeout = 0)
{
    return patcher::run(game.name, features, {.verbose = false, .check = check, .timeout = timeout, .delay = 0});
}

static std::vector<uint8_t> replaced(std::vector<uint8_t> memory, const DummyGame::Contents& changes)
{
    for (const auto& [offset, text] : changes) {
        const auto bytes = fatigue::hex::parse(text);
        std::copy(bytes.begin(), bytes.end(), memory.begin() + static_cast<ssize_t>(offset));
    }
    return memory;
}

static bool leavesAlone(const DummyGame::Contents& contents, const std::vector<Feature>& features)
{
    DummyGame game(contents);
    const auto before = game.memory();
    return run(game, features) == 1 && game.memory() == before;
}

TEST(everything)
{
    DummyGame game(SEKIRO);
    const auto before = game.memory();
    CHECK(run(game, ALL, true) == 0);
    CHECK(game.memory() == before);
    CHECK(run(game, ALL) == 0);

    CHECK(game.memory() == replaced(before, {
        {0x1103, "89 88 08 3C"}, // 1/120
        {0x2000, "00 00 70 42"}, // 60
        {0x3200, "70 0D 00 00 A0 05 00 00"},
        {0x1300, "90 90 EB"},
        {0x1406, "00"},
        {0x1512, "B0 01"},
    }));
}

TEST(only_what_was_asked_for)
{
    DummyGame game(SEKIRO);
    const auto before = game.memory();
    CHECK(run(game, {sekiro::autoloot()}) == 0);
    CHECK(game.memory() == replaced(before, {{0x1512, "B0 01"}}));
}

TEST(small_resolutions_replace_another_entry)
{
    DummyGame game(SEKIRO);
    CHECK(run(game, {sekiro::resolution({1280, 800})}) == 0);
    const auto after = game.memory();
    CHECK(after[0x3104] == 0x20 && after[0x3105] == 0x03);
    CHECK(after[0x3204] == 0x38);
}

TEST(waits_until_the_code_is_unpacked)
{
    DummyGame game(SEKIRO, 700);
    CHECK(run(game, ALL, false, 10) == 0);
    CHECK(game.memory()[0x1512] == 0xB0);
}

TEST(all_or_nothing)
{
    CHECK(leavesAlone(with(0x1500, "90 90"), ALL)); // only autoloot is missing
    CHECK(leavesAlone(with(0x1700, SEKIRO.at(0x1500)), ALL)); // twice
    CHECK(leavesAlone(with(0x2000, "00 00 00 00"), ALL)); // not a speed
    CHECK(leavesAlone(with(0x2000, "00 00 C0 7F"), ALL)); // NaN
    CHECK(leavesAlone(with(0x1103, "00 00 80 3F"), ALL)); // one frame each second
    CHECK(leavesAlone(with(0x120F, "00 00 00 70"), ALL)); // points to nothing
}

TEST(failed_writes_are_undone)
{
    const Feature broken{"Broken", [](const patcher::Image&) {
        return std::vector<patcher::Write>{{DummyGame::BASE + 0x1000, "01 02"}, {0x10, "00"}};
    }};
    CHECK(leavesAlone(SEKIRO, {sekiro::autoloot(), broken}));
}

TEST(patching_twice)
{
    DummyGame game(SEKIRO);
    CHECK(run(game, {sekiro::fps(120), sekiro::noCameraReset()}) == 0);
    CHECK(run(game, {sekiro::fps(60), sekiro::noCameraReset()}) == 0);
    CHECK(game.memory()[0x1106] == 0x3C && game.memory()[0x1105] == 0x88);
    CHECK(run(game, {sekiro::autoloot()}) == 0);
    CHECK(run(game, {sekiro::autoloot()}) == 1); // its pattern includes what is changed
}

TEST(no_game)
{
    DummyGame game(SEKIRO);
    game.stop();
    CHECK(run(game, ALL) == 1);
}

TEST(speed_fix)
{
    CHECK(sekiro::speedFix(30) == 15.0f);
    CHECK(sekiro::speedFix(60) == 30.0f);
    CHECK(sekiro::speedFix(144) == 67.0f);
    CHECK(sekiro::speedFix(165) == 84.0f);
    CHECK(sekiro::speedFix(300) == 150.0f);
}

int main() { return test::runAll(); }
