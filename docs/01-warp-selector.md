# Lesson 1 — Build a two-warp scheduler

**Goal:** understand combinational logic, sequential logic and the connection
between C++ architecture models and hardware.

## 1. What are we designing?

A GPU warp is a group of threads. Several warps can be resident in one core.
If more than one warp is eligible to proceed, arbitration chooses one.
This exercise models just that selection. The rest of the future core will
decide which warps are eligible.

```text
            eligible[1:0]
                  |
                  v
           +-------------+
  clk ---->| round-robin |----> grant_valid
  reset -->|  selector   |----> grant_wid
  accept ->|             |----> fire
           +-------------+
                  |
                  v
             next_warp
            (1-bit state)
```

| Signal | Width | Meaning |
| --- | --- | --- |
| clk_i | 1 | Rising edge advances state |
| rst_ni | 1 | Active-low synchronous state reset; also suppresses grants while low |
| eligible_i | 2 | Bit 0 is warp 0, bit 1 is warp 1 |
| accept_i | 1 | The consumer can accept the current proposal |
| grant_valid_o | 1 | A warp is eligible and reset is deasserted |
| grant_wid_o | 1 | Selected warp ID, zero when invalid |
| fire_o | 1 | A valid grant is accepted |

The output is an arbitration proposal. If eligibility changes under a
stall, the proposal may change, but priority must remain unchanged. A later
pipeline buffer will implement a full ready/valid interface that holds a
pending valid request stable until consumed.

## 2. Predict before reading the code

At reset, priority starts at warp 0. Suppose both warps remain eligible.

| Cycle | Eligible mask | Accept | Proposed warp | Accepted warp | Priority after edge |
| --- | --- | --- | --- | --- | --- |
| 1 | 11 | 1 | 0 | 0 | 1 |
| 2 | 11 | 0 | 1 | — | 1 |
| 3 | 11 | 1 | 1 | 1 | 0 |
| 4 | 11 | 1 | 0 | 0 | 1 |
| 5 | 00 | 1 | — | — | 1 |
| 6 | 01 | 1 | 0 | 0 | 1 |

The scheduler has only one bit of persistent state. If the preferred
warp is unavailable, select the other eligible warp. Following an accepted
request, the next preferred warp is always the successor of the actual
winner.

Try predicting what happens if only warp 1 stays eligible for five
accepted requests. Then both become eligible. Which warp should win?

## 3. Read the implementation

Open [the SystemVerilog module](../rtl/warp_selector.sv).

- `logic [1:0]` is a two-bit signal; `logic next_warp` is one bit.
- `always_comb` describes combinational logic. It reacts to inputs and
  current state. Assign defaults to every output so no unintended storage
  is inferred.
- `always_ff @(posedge clk_i)` describes updates at a rising clock edge.
  The single-bit state can synthesize to a flip-flop.
- `<=` is a nonblocking assignment in this clocked block. State is updated
  after the current edge's decision is evaluated.
- The handshake `fire_o = grant_valid_o && accept_i` separates selection
  from consumption.

Draw the circuit yourself: one flip-flop, an eligible-bit selector, a
fallback choice, and a feedback path gated by fire.

## 4. Understand the C++ model

Open [the reference model](../model/warp_selector.hpp).

It stores the last accepted warp and scans candidates in circular order.
Each call to `cycle()` represents one clock cycle: evaluate the proposal,
then update its state if the proposal is accepted. This is a model of the
selector, not host code for a GPU kernel.

The RTL uses a preferred-warp bit and direct selection. The reference uses
a circular scan and last-accepted ID. These equivalent representations
make the comparison useful.

## 5. Verify behavior

Read [the shared test cases](../tests/test_cases.hpp). The checks cover:

- Reset and empty eligibility.
- A continuously eligible pair with stalls.
- The fallback to a single eligible warp.
- All 16 possible combinations of current priority, mask and acceptance,
  including their next-state transitions.
- Deterministic random stimuli for 10,000 cycles.

The RTL test samples the outputs before the rising edge, compares them to
the model's cycle result, and then applies the edge. This keeps the two
simulations aligned. The directed expected results and exhaustive truth
table are independent checks of both implementations.
Run `make test-model` and `make test-rtl` when the tools are available.

## 6. Your first coding exercise

1. Modify the selector locally to always select warp 0 whenever it is eligible.
2. Predict the accepted warp IDs for mask 11 and the acceptance sequence 1011.
3. Run the test suite. Identify the first cycle whose actual grant differs
   from the reference.
4. Restore round-robin behavior, and confirm the tests pass.
5. Explain why changing priority on an unaccepted proposal would fail the
   backpressure test.

This deliberately broken policy is an experiment. Keep the working
round-robin baseline in Git. The next lesson adds a FIFO and the distinction
between a proposed grant and a buffered transaction.
