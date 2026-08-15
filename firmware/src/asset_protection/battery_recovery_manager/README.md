# Battery Recovery Manager

What happens when the battery is nearly gone — because a lost node's battery is the retrieval clock.

## Sequence at CRITICAL entry (3.0 V, one-shot per episode)
1. **Emergency save** → NVS (`batt_recov`): last known position + fix quality, save epoch, fault summary, tamper summary.
2. **Final telemetry** → exactly ONE fault-flagged packet (`FAULT_LOW_BATTERY`) before radio gating takes effect; `collectAndSend(true)` permits this single CRITICAL TX.
3. **Hibernation** → 1 h deep-sleep wakes, no TX, no forwarding; VEXT/radio off.

## Re-arm
- Energy recovering above the CONSERVE exit threshold (3.15 V) clears the final-packet latch; normal duty resumes from the power manager's hysteresis state.
- `shouldSendFinalTelemetry(criticalNow, recovered)` is pure and unit-tested (one-shot semantics).

## Rationale
- One packet per episode, not one per wake: the last 3% of charge belongs to the emergency save and the recovery beacon, not to repeated doomed transmissions.
- The save state is the authoritative "here is where I was" record even if the node never wakes again.
- Hibernation cadence matches POWER_MANAGEMENT.md (3600 s at CRITICAL and BROWNOUT_GUARD).

## Honest limitation
Below BROWNOUT_GUARD (<3.0 V) no transmission happens at all — if the node crosses that line without a save, the last persisted save is from the previous minute's rate-limited persist. The persist cadence (1/min) bounds this gap.
