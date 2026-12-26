#pragma once

#include "model/warp_selector.hpp"

#include <array>
#include <cstddef>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

namespace tiny_vortex::test {

inline std::string describe(Grant g) {
    std::ostringstream out;
    out << "{valid=" << g.valid << ", wid=" << g.wid
        << ", fire=" << g.fire << "}";
    return out.str();
}

inline void expect(Grant actual, Grant expected, const std::string& label) {
    if (!(actual == expected)) {
        throw std::runtime_error(label + ": expected " + describe(expected) +
                                 ", got " + describe(actual));
    }
}

inline void require(bool condition, const std::string& label) {
    if (!condition) {
        throw std::runtime_error(label);
    }
}

// Run the exact same stimuli on the software model and a clocked RTL DUT.
template <typename Cycle>
std::size_t run_suite(Cycle cycle) {
    std::size_t cycles = 0;
    auto tick = [&](Request request) {
        ++cycles;
        return cycle(request);
    };

    // Hand-calculated trace. Reset also suppresses a potential grant.
    struct Row {
        Request request;
        Grant expected;
    };
    constexpr std::array<Row, 12> trace = {{
        {{0b11, true, false}, {false, 0, false}},
        {{0b11, true},        {true,  0, true}},
        {{0b11, false},       {true,  1, false}},
        {{0b11, true},        {true,  1, true}},
        {{0b11, true},        {true,  0, true}},
        {{0b00, true},        {false, 0, false}},
        {{0b01, true},        {true,  0, true}},
        {{0b10, false},       {true,  1, false}},
        {{0b01, false},       {true,  0, false}},
        {{0b11, true},        {true,  1, true}},
        {{0b11, true, false}, {false, 0, false}},
        {{0b11, true},        {true,  0, true}},
    }};
    for (std::size_t i = 0; i < trace.size(); ++i) {
        expect(tick(trace[i].request), trace[i].expected,
               "directed cycle " + std::to_string(i));
    }

    // Every state (preferred warp 0/1), eligibility mask and accept value.
    // Independent truth table: -1 means no candidate.
    constexpr int winner[2][4] = {{-1, 0, 1, 0}, {-1, 0, 1, 1}};
    for (unsigned preferred = 0; preferred < 2; ++preferred) {
        for (unsigned mask = 0; mask < 4; ++mask) {
            for (bool accept : {false, true}) {
                expect(tick({0b11, true, false}), {}, "reset");
                if (preferred == 1) {
                    expect(tick({0b11, true}), {true, 0, true},
                           "set priority to warp 1");
                }
                int selected = winner[preferred][mask];
                const auto expected = selected < 0
                    ? Grant{}
                    : Grant{true, static_cast<unsigned>(selected), accept};
                const std::string label = "preferred=" +
                    std::to_string(preferred) + ", mask=" +
                    std::to_string(mask) + ", accept=" + std::to_string(accept);
                expect(tick({static_cast<std::uint8_t>(mask), accept}),
                       expected, label);

                // Probe the updated priority with both eligible, without
                // consuming another grant.
                unsigned next = expected.fire ? 1u - expected.wid : preferred;
                expect(tick({0b11, false}), {true, next, false},
                       label + " next priority");
            }
        }
    }

    // Both warps remain eligible. The accepted IDs must alternate even if
    // the consumer inserts stalls.
    expect(tick({0b11, true, false}), {}, "fairness reset");
    unsigned next = 0;
    for (unsigned i = 0; i < 64; ++i) {
        const bool accept = i % 3 == 0;
        expect(tick({0b11, accept}), {true, next, accept}, "fairness");
        if (accept) next = 1u - next;
    }

    // Random eligibility, acceptance and occasional resets.
    // Independent invariants, in addition to differential checking in RTL mode.
    std::mt19937 random(2027);
    for (unsigned i = 0; i < 10000; ++i) {
        Request input{static_cast<std::uint8_t>(random() % 4),
                      (random() % 2) != 0, (random() % 97) != 0};
        auto g = tick(input);
        require(g.valid == (input.reset_n && input.eligible != 0),
                "random valid");
        require(g.fire == (g.valid && input.accept), "random fire");
        if (g.valid) {
            require(g.wid < 2, "random ID range");
            require((input.eligible & (1u << g.wid)) != 0,
                    "random winner must be eligible");
        } else {
            require(g.wid == 0, "invalid ID must be zero");
        }
    }
    return cycles;
}

}  // namespace tiny_vortex::test
