# Test Case Analysis: Heuristic vs. Exact Scheduling

## Overview

This README documents a test case designed to demonstrate the performance difference between the **heuristic scheduling algorithm (-h)** and the **exact ILP-based scheduling algorithm (-e)** in the ML-RCS tool.

## Test Case Details

### BLIF File: test_case.blif

The test case circuit contains **13 Boolean operations** (AND, OR, NOT gates) designed to expose scenarios where the heuristic list scheduling algorithm produces suboptimal results compared to the exact ILP-based solution.

#### Circuit Structure

- **Inputs**: 6 primary inputs (a, b, c, d, e, f)
- **Outputs**: 2 primary outputs (out1, out2)
- **Operations**: 13 total operations

The circuit is intentionally structured with multiple dependency paths and resource conflicts to create conditions where:
1. The greedy heuristic approach may make locally optimal decisions that prevent globally optimal scheduling
2. The ILP formulation can explore the entire solution space and find the true minimum latency

### Resource Constraints

```
AND constraint: 1
OR constraint:  1
NOT constraint: 2
```
These constraints are intentionally **strict** to force resource conflicts and expose the algorithmic differences.

## Expected Results

### Heuristic Scheduling (-h)
```
./mlrcs -h test_case.blif 1 1 2
```
**Latency: 10 cycles**

The heuristic algorithm uses list scheduling with a greedy approach. It prioritizes operations based on their critical path and available resources, but may not find the globally optimal schedule when faced with resource contention.

### Exact Scheduling (-e)
```
./mlrcs -e test_case.blif 1 1 2
```
**Latency: 9 cycles**

The exact ILP-based algorithm formulates the scheduling problem as an integer linear program and uses an ILP solver (Gurobi) to find the provably optimal solution within the given resource constraints.

## Performance Difference Analysis

### Latency Comparison

| Algorithm | Latency | Cycles Saved | Improvement |
|-----------|---------|--------------|-------------|
| Heuristic (-h) | 10 | NA | Baseline |
| Exact (-e) | 9 | 1 | 10% better |

### Key Observations

1. Algorithm Gap: The 1-cycle difference (10 vs. 9) represents the quality gap between the greedy heuristic and the optimal solution. This demonstrates that the heuristic, while fast, is not guaranteed to produce optimal results.
2. Resource Bottleneck: With only 1 AND gate and 1 OR gate available, the circuit experiences severe resource contention. The AND and OR operations form critical paths that determine the overall latency.
3. Heuristic Limitation: The list scheduling heuristic processes operations in a priority order but may allocate resources in a way that creates artificial delay chains. Once a suboptimal allocation is made early in the scheduling process, it cannot be easily corrected.
4. ILP Advantage: The ILP formulation considers all possible orderings and timings simultaneously, allowing it to find scheduling arrangements that satisfy all constraints while minimizing latency.

### Circuit Characteristics That Enable the Difference

1. Multiple Independent Paths: The circuit has multiple paths that compete for the single AND and OR gate
2. Shared Resources: Both output paths depend on gates that must share limited resources
3. Strategic Ordering: The ILP solver can determine that delaying certain operations allows better parallelization in later cycles
4. Critical Path Slack: Some operations have slack (flexible scheduling windows) that the ILP solver can exploit, while the heuristic greedily schedules them early (e.g., g6 and g7), which unnecessarily occupies resources and delays later critical operations.

## Execution Instructions

### Running the Heuristic Algorithm

```bash
./mlrcs -h test_case.blif 1 1 2
```

**Expected output:**
Heuristic Scheduling Result
1: {g1} {} {}
2: {g3} {} {}
3: {g6} {} {}
4: {g7} {} {}
5: {g2} {g9} {}
6: {g4} {} {g11}
7: {g8} {g5} {}
8: {} {g10} {}
9: {} {out1} {}
10: {} {out2} {}
LATENCY: 10
END

### Running the Exact Algorithm

```bash
./mlrcs -e test_case.blif 1 1 2
```

**Expected output:**
ILP-based Scheduling Result
1: {g1} {} {}
2: {g2} {} {}
3: {g3} {} {}
4: {g4} {} {g11}
5: {g6} {out2} {}
6: {g7} {g5} {}
7: {g8} {g9} {}
8: {} {g10} {}
9: {} {out1} {}
LATENCY: 9
END

### Reproducing Results

To verify the results:

1. Ensure the BLIF file is in the correct directory
2. Confirm resource constraints match: `1 1 2`
3. Run both commands and compare the LATENCY values
4. The exact solver should report latency of 9, while the heuristic reports 10