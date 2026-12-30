#ifndef SMOKE_TESTS_H
#define SMOKE_TESTS_H

// Runs the automated headless regression suite (44 scenarios covering M1-M5 & Save V2-V12).
// Returns 0 on success, non-zero on failure.
int RunSmokeTest();

// M5-2: Runs multi-seed headless 100-day economy/survival Monte Carlo balance telemetry (--balance-sim).
// Returns 0 if all runs pass zero-deadlock & low unpaid-wage thresholds.
int RunBalanceSim(int days = 100, int runs = 3);

#endif // SMOKE_TESTS_H
