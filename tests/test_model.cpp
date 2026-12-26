#include "tests/test_cases.hpp"

#include <exception>
#include <iostream>

int main() {
    try {
        tiny_vortex::WarpSelector model;
        auto cycles = tiny_vortex::test::run_suite(
            [&](tiny_vortex::Request request) {
                return model.cycle(request);
            });
        std::cout << "PASS: C++ model, " << cycles << " checked cycles\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
