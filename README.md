# Tiny Vortex

Learn GPU microarchitecture by building small, verifiable hardware blocks.
This is an independent teaching project inspired by
[Vortex GPGPU](https://github.com/vortexgpgpu/vortex).

## Architecture

Read the [high-level architecture](docs/architecture.md) first. It defines the
software stack, proposed SIMT core, memory and verification contracts. All
modules in the development roadmap build toward this design.

## Milestone 0.1 — Two-warp round-robin selector

One SystemVerilog module, one C++ behavioral model and a common test suite.
The current selector proposes at most one warp per cycle and updates its
priority only when the consumer accepts the proposal.

Start with [Lesson 1](docs/01-warp-selector.md), then read the RTL and model.

| File | Language | Purpose |
| --- | --- | --- |
| rtl/warp_selector.sv | SystemVerilog | Combinational arbitration and clocked priority state |
| model/warp_selector.hpp | C++17 | Independent behavioral reference |
| tests/test_model.cpp | C++17 | Model tests |
| tests/test_rtl.cpp | C++17 | Cycle-by-cycle Verilator comparison |
| tests/test_cases.hpp | C++17 | Shared directed, exhaustive and randomized stimuli |

## Run the tests

Use a Linux environment with a C++17 compiler, Make and Verilator.
For Ubuntu, install the dependencies if they are absent.

```sh
sudo apt-get update
sudo apt-get install -y build-essential verilator
```

From the project root:

```sh
make test-model
make lint
make test-rtl
```

Run both test suites with `make test`. The RTL check requires Verilator.
The included GitHub Actions workflow is ready to run when this source is
pushed to a GitHub repository with Actions enabled.

### Initial validation

- C++ model: passed 10,133 checked cycles with GCC 14.2.
- SystemVerilog lint and simulation: passed in [GitHub Actions](https://github.com/yiliu30/tiny-vertox/actions/runs/51912738289).
  The RTL and C++ model agreed for all 10,133 checked cycles.
  Verification covers the current two-warp selector and its test cases.
- Upstream Vortex integration and hardware synthesis: pending.
- No upstream GPU code has been copied into this project.

## Roadmap

The order is driven by learning objectives. Each new block needs a written
contract, a model or independent expected results, and repeatable tests.

| Stage | Hardware and software | Completion criterion |
| --- | --- | --- |
| 0.1 | Two-warp selector and model | RTL agrees with model for all tests |
| 0.2 | FIFO, ready/valid interface and scoreboard | Correct stalls, RAW/WAW handling and writeback |
| 0.3 | Vortex integration | Compare scheduling behavior with the upstream tinygpu baseline using the existing runtime and vecadd |
| 0.4 | Standalone two-warp, two-lane integer core | Fetch, decode, issue, execute and commit a small documented instruction subset |
| 0.5 | Shared memory and tagged variable-latency loads | Other eligible warps can progress during a memory stall. Masked vector addition works for odd lengths |
| 0.6 | INT8 dot product and optional MXFP4 datapath | Verify integer and low-precision arithmetic against independent numerical references |
| 0.7 | Attention-score experiment | Compare cycles, memory traffic and numerical error against a documented baseline |

The standalone core is an educational machine. Vortex's full RISC-V
instruction support, compiler and runtime remain available via an upstream
reference checkout. Full binary compatibility is outside the first milestone.
Later integration should pin a specific upstream revision and preserve the
baseline. Use a separate tensor-enabled configuration for Vortex tensor-core
experiments.

Working assumption for 2027 is 5–6 hours per week. Finish the basic core and
memory system before attempting the optional attention experiment.
