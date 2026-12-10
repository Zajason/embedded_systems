# Lab 5: High-Level Synthesis of a KNN movie recommender on the AUP-ZU3

Assignment: [NewExercise5_HLS.pdf](NewExercise5_HLS.pdf). Tool install: [Vitis_Unified_IDE_Introduction.pdf](Vitis_Unified_IDE_Introduction.pdf).
Setup steps and work plan: [CLAUDE.md](CLAUDE.md).

`calcDistancesHW` (Euclidean distances between MovieLens rating vectors) is synthesized with Vitis HLS
2026.2 into a PL accelerator on the xczu3eg, and run bare-metal on the A53 against the software version.

```
lab/Lab5/
├── q1_baseline/     calcDist.cpp/.h without directives (Q1A, Q1B)
├── q1_optimized/    with HLS directives (Q1C, Q1D)
├── q2_fixed/        ap_fixed DTYPE1 (Q2)
├── q4/              faster by other means (Q4)
├── results/         synthesis reports, design-space CSV, UART output from the board
└── report/          report (Overleaf, pdfLaTeX)
```

**Status:** not started; tools being installed.
