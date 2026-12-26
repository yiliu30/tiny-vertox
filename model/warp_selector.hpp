#pragma once

#include <cstdint>

namespace tiny_vortex {

struct Request {
    std::uint8_t eligible;  // Bit i: warp i may run.
    bool accept;            // Consumer can accept a grant this cycle.
    bool reset_n = true;
};

struct Grant {
    bool valid = false;
    unsigned wid = 0;       // Defined as zero when invalid.
    bool fire = false;
};

inline bool operator==(const Grant& a, const Grant& b) {
    return a.valid == b.valid && a.wid == b.wid && a.fire == b.fire;
}

// Independent behavioral model of the same scheduling contract.
// Keep the last accepted ID and scan circularly from its successor.
class WarpSelector {
public:
    Grant cycle(Request request) {
        if (!request.reset_n) {
            last_accepted_ = 1;
            return {};
        }

        Grant result;
        for (unsigned offset = 1; offset <= 2; ++offset) {
            const unsigned candidate = (last_accepted_ + offset) % 2;
            if (request.eligible & (1u << candidate)) {
                result = {true, candidate, request.accept};
                break;
            }
        }
        if (result.fire) {
            last_accepted_ = result.wid;
        }
        return result;
    }

private:
    unsigned last_accepted_ = 1;
};

}  // namespace tiny_vortex
