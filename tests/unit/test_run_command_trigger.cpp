// Run Command items run again when their step is restarted, unless a Run Command item did that.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/RunCommandTrigger.h"

#include <vector>

namespace {
constexpr size_t FRAME = 50;
constexpr size_t LENGTH = 1000;

// a step whose Run Command items all restart it, each after its own delay
struct Step {
    std::vector<size_t> delays;
    std::vector<RunCommandTrigger> items = std::vector<RunCommandTrigger>(delays.size());
    std::vector<int> runs = std::vector<int>(delays.size());

    void Restart() {
        for (auto& it : items) it.Restart();
    }
    // plays to the end, false if it never gets there
    bool Play() {
        size_t ms = 0;
        for (int frames = 0; frames < 1000; ++frames) {
            if (ms >= LENGTH) return true;
            bool restart = false;
            for (size_t i = 0; i < items.size(); ++i) {
                if (items[i].IsDue(ms, delays[i])) {
                    ++runs[i];
                    restart = true;
                }
            }
            ms += FRAME;
            if (restart) { // the command runs after the frame
                RunCommandTrigger::CommandScope scope(true);
                Restart();
                ms = 0;
            }
        }
        return false;
    }
};
} // namespace

TEST_CASE("A Run Command item runs once, after its delay, and again after a restart", "[playlist]") {
    RunCommandTrigger item;
    item.Start();
    CHECK_FALSE(item.IsDue(50, 100));
    CHECK(item.IsDue(100, 100));
    CHECK_FALSE(item.IsDue(150, 100));

    item.Restart();
    CHECK_FALSE(item.IsDue(0, 100));
    CHECK(item.IsDue(100, 100));

    item.Start(); // the step loops
    CHECK(item.IsDue(100, 100));
}

TEST_CASE("Run Command items that restart their own step don't go on forever", "[playlist]") {
    for (const auto& delays : std::vector<std::vector<size_t>>{ { 0 }, { 500 }, { 200, 500 }, { 500, 200 }, { 300, 300 } }) {
        Step step{ .delays = delays };
        REQUIRE(step.Play());
        CHECK(step.runs == std::vector<int>(delays.size(), 1));

        // somebody else restarts it: they all run once more
        step.Restart();
        REQUIRE(step.Play());
        CHECK(step.runs == std::vector<int>(delays.size(), 2));
    }
}

TEST_CASE("A command from elsewhere within a Run Command item's doesn't count as the item's", "[playlist]") {
    RunCommandTrigger item;
    CHECK(item.IsDue(0, 0));
    {
        RunCommandTrigger::CommandScope outer(true);
        {
            RunCommandTrigger::CommandScope inner(false);
        }
        item.Restart();
        CHECK_FALSE(item.IsDue(0, 0));
    }
    item.Restart();
    CHECK(item.IsDue(0, 0));
}
