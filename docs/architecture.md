# Tiny Vertox architecture

Status — proposed learning architecture, December 2026. The current implemented
block is the two-warp selector. All other blocks described here are planned.

## 1. End goal

Build a small general-purpose SIMT GPU core that executes a programmable
integer kernel, explain its behavior at the instruction and clock-cycle levels,
and extend it gradually toward tensor and low-precision execution. The
standalone implementation is inspired by upstream Vortex. Compatibility with
the full Vortex ISA, runtime and compiler is a separate future integration goal.

### System overview

```mermaid
flowchart TD
    K["Kernel / workload"]
    A["Small assembler and program loader<br/>Python / C++"]
    H["Host test harness<br/>C++"]
    SPEC["Shared ISA and behavior specification"]
    F["Functional reference<br/>C++"]
    C["Cycle-level architecture model<br/>C++"]
    R["GPU RTL<br/>SystemVerilog"]
    V["Verilator + C++ testbench"]
    T["Compare retirement, memory and timing traces"]
    K --> A --> H
    SPEC --> F
    SPEC --> C
    SPEC --> R
    H --> F
    H --> C
    H --> V --> R
    F --> T
    C --> T
    R --> T
```

The same program image, launch configuration and input memory feed the two
models and the RTL. The ISA specifies what instructions do. The microarchitecture
specifies how the hardware carries them out. The functional reference is
independent of pipeline timing. The cycle-level model additionally captures
timing policies, queues and handshakes.

The initial host harness loads a small program into instruction memory,
initializes data memory and starts warps. A complete compiler, device driver,
OS and PCIe interface can wait.

## 2. V1 core configuration

| Property | Initial value |
| --- | --- |
| Cores | 1 |
| Resident warps per core | 2 |
| Lanes per warp | 2 |
| Maximum resident threads | 4 |
| Register width | 32-bit integer |
| Architectural registers | 32 per lane per warp, x0 hardwired to zero |
| Warp state | PC, active flag, 2-bit lane mask, fetch/execute state |
| Issue | At most one warp instruction per cycle across the core |
| Outstanding instructions | At most one per warp, including any buffered/fetching instruction |
| Instruction memory | Small read-only program memory during execution |
| Data memory | Small shared, byte-addressed RAM, aligned 32-bit loads/stores |
| Initial instructions | ADD, ADDI, SLLI, LW, SW, project-specific EXIT |
| Control flow | Straight-line kernels initially; branch and reconvergence later |

The two resident warps have independent PCs and masks. Each issued instruction
is shared by both lanes of its selected warp. Each active lane reads its own
registers, computes its own result and produces its own memory address if
applicable. Inactive lanes never modify registers or memory.

The initial arithmetic instructions use RV32I encodings and semantics.
EXIT is a project-specific instruction in an allocated custom opcode space;
its encoding will be defined in a separate ISA document before implementation.
The core does not implement the full RV32I or Vortex ISA.

## 3. Hardware microarchitecture

```mermaid
flowchart TD
    subgraph CORE["Tiny Vertox — 1 SIMT core"]
        WS["Warp state<br/>PC, active flag, lane mask"]
        IM["Instruction memory"]
        FE["Fetch arbiter and fetch"]
        IB["Per-warp instruction slots<br/>one entry each"]
        ID["Decode candidates"]
        IS["Issue arbiter<br/>round-robin selector"]
        SB["Warp busy / dependency tracking"]
        RF["Register file<br/>2 warps × 2 lanes × 32 registers"]
        ALU["Integer ALUs<br/>2 lanes"]
        LSU["Load/store unit<br/>per-lane requests and tags"]
        WB["Completion / commit<br/>writeback, PC update"]
        WS --> FE
        IM --> FE --> IB --> ID --> IS
        WS --> IS
        SB --> IS
        IS --> RF
        RF --> ALU
        RF --> LSU
        ALU --> WB
        LSU --> WB
        WB --> RF
        WB --> SB
        WB --> WS
    end
    MEM["Data memory"]
    LSU <-->|request / response| MEM
    HOST["Launch and completion interface"] --> WS
    WB --> HOST
```

### Data and control

1. **Launch.** The host supplies the program entry PC, initial lane registers
   and active masks. Each warp begins at the same entry PC, with lane-specific
   thread IDs and data.
2. **Fetch.** A round-robin fetch arbiter chooses an active warp that has no
   outstanding instruction. Read the instruction at its PC and place it in that
   warp's instruction slot.
3. **Decode.** Identify the operation, immediate, source registers and
   destination register for each occupied slot so issue can see which execution
   unit is needed. The buffered instruction remains stable until accepted.
4. **Issue.** The existing two-warp selector can arbitrate between eligible
   buffered warps when connected to execution readiness. An accepted grant
   consumes the instruction slot and marks its warp as executing.
5. **Operands and execute.** Read the selected warp's registers. Broadcast the
   decoded opcode to the active lanes. Integer instructions use lane ALUs;
   memory instructions go to the load/store unit.
6. **Completion and commit.** Aggregate the results for the active lanes,
   update architectural registers if needed, advance the PC by four bytes
   except for EXIT, and release the warp for the next fetch. EXIT makes the
   warp inactive. The commit path arbitrates simultaneous completions and holds
   results stable until accepted.

PCs advance at commit in V1. This deliberately limits each warp to one
instruction in flight so retirement order and the reference model are easy to
understand. A warp awaiting memory does not block the other eligible warp.
Later, decoupled fetch, instruction queues, and a real register scoreboard can
permit more than one instruction in flight per warp while preserving the
specified dependency and retirement behavior.

### Memory and latency hiding

The initial RAM is a simple GPU data memory shared by both warps. It is not
a separate CUDA-style per-workgroup scratchpad. A load/store instruction
generates a request for each active lane. The LSU can serialize lane requests
onto a narrow memory port. For load responses and store acknowledgements,
the pair (warp ID, lane ID) identifies the pending operation. No tag is reused
until its original operation completes. Track completion for all active
lanes; stores and loads perform no accesses for masked-off lanes.

Start with fixed-latency memory. Add variable latency and allow requests
from either warp to progress. A data memory response must remain valid
until the LSU accepts it. Test that the other warp can execute while its
peer's load waits.

### Major learning modules

| Block | Key subject | Implementation |
| --- | --- | --- |
| Warp state | Clocked registers, PC, mask | SystemVerilog + C++ model |
| Fetch and instruction slot | Arbitration, stable ready/valid transactions | SystemVerilog + C++ model |
| Decode | ISA fields, combinational control | SystemVerilog + C++ model |
| Issue | Round-robin policy, eligibility, stalls | Existing selector extended with an integration wrapper |
| Scoreboard | RAW/WAW dependencies, writeback | Standalone exercise first; register-level tracking when issue is pipelined |
| Register file | Per-lane state, indexed read/write | SystemVerilog + C++ model |
| ALU | Datapath, arithmetic, masking | SystemVerilog + C++ model |
| LSU | Addresses, request queue, tags, memory latency | SystemVerilog + C++ model |
| Commit | Completion arbitration, retirement and state updates | SystemVerilog + C++ model |

## 4. Workload and correctness

The first full-core target is integer vector addition, C[i] = A[i] + B[i].
A hand-assembled straight-line program uses SLLI to calculate the word offset,
ADD to form addresses, LW to read A and B, ADD to compute the result, SW to
write C, and EXIT to stop. The host initializes each active lane's global
thread index and the three array base addresses in registers. All four
resident threads can work on different elements.

For 17 elements, the host can perform five batches of at most four threads,
with one active lane in the final batch. No inactive lane may access memory
out of bounds. Each batch completes before the next launch. A later launch
controller and runtime can automate this.

### Verification contracts

- **Functional correctness:** compare the per-warp retired PC/instruction,
  active mask, register writes and memory accesses/values with an independent
  instruction interpreter. Check final memory, masks and completion status.
- **Cycle-level consistency:** where the timing contract is defined, compare
  accepted fetches and issues, requests/responses, stalls and commits with
  the architectural timing model. Use identical deterministic memory latency
  and backpressure stimuli. Functional correctness alone is insufficient to
  establish timing equivalence.
- **Protocol checks:** no transfer without valid and ready, stable buffered
  payload during stalls, no lost or duplicate transactions, no write to x0,
  no memory effect from masked lanes, no tag reuse while outstanding.
- **Ordering:** V1 retires instructions in order within each warp. Schedule
  interleavings can differ across warps. Initial workloads use disjoint output
  addresses. For overlapping shared-memory accesses, the future ISA/memory
  specification must define ordering before differential tests rely on it.

The current warp selector is a combinational grant proposal with state
updated only when accepted. A buffered ready/valid transaction has a stricter
stability contract and will be introduced in the next lesson.

## 5. Development sequence

| Milestone | Target |
| --- | --- |
| A | Agree on this high-level architecture and define the minimal ISA and interface contracts |
| B | Selector (verified), ready/valid buffer and scoreboard exercises |
| C | Warp state, instruction memory, fetch/decode and register file |
| D | Integer ALU, issue/commit; execute straight-line arithmetic |
| E | LSU, masks and host launch; run vecadd including odd lengths |
| F | Variable-latency memory, counters, deeper pipelining and register-level scoreboard |
| G | Branch divergence/reconvergence, explicit shared scratchpad/cache, larger configurations |
| H | Integer dot-product and optional block-scaled MXFP4 unit; explore an attention QK tile |
| I | Runtime/compiler compatibility and FPGA synthesis experiments as appropriate |

Upstream Vortex is a separately runnable reference. Establish its tinygpu
baseline and a small scheduling experiment in parallel with the standalone
lessons. Use upstream compiler/runtime infrastructure for that project first.
The first Tiny Vertox core uses its own small documented program image.
A future Vortex-compatible design must explicitly implement the required ISA,
ABI and runtime interface before attempting binary compatibility.

See the [2027 project roadmap](https://github.com/yiliu30/tiny-vertox/issues/1).
