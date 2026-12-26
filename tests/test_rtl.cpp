#include "Vwarp_selector.h"
#include "verilated.h"

#include "tests/test_cases.hpp"

#include <exception>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Vwarp_selector dut;
    tiny_vortex::WarpSelector model;
    std::size_t cycle = 0;

    try {
        const auto cycles = tiny_vortex::test::run_suite(
            [&](tiny_vortex::Request request) -> tiny_vortex::Grant {
                // Drive inputs while the clock is low and sample the
                // combinational decision before the active clock edge.
                dut.clk_i = 0;
                dut.rst_ni = request.reset_n;
                dut.eligible_i = request.eligible;
                dut.accept_i = request.accept;
                dut.eval();

                tiny_vortex::Grant actual{
                    dut.grant_valid_o != 0,
                    static_cast<unsigned>(dut.grant_wid_o),
                    dut.fire_o != 0};
                tiny_vortex::test::expect(actual, model.cycle(request),
                    "RTL/reference cycle " + std::to_string(cycle++));

                // Rising edge commits the arbitration state.
                dut.clk_i = 1;
                dut.eval();
                dut.clk_i = 0;
                dut.eval();
                return actual;
            });
        std::cout << "PASS: RTL and C++ agree for " << cycles << " cycles\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        dut.final();
        return 1;
    }
    dut.final();
    return 0;
}
