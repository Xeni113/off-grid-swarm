# Recovery Manager

Search-and-recovery beacon: LED strobe, buzzer tone, or both, activated only by an explicit authorized event.

## Modes & power policy
| Mode | Current | Allowed at |
|---|---|---|
| `LED` | ~1–3 mA | CONSERVE and above |
| `BUZZER` / `LED_BUZZER` | ~15–30 mA | HEALTHY only (rejected below with a log line) |
| `OFF` | 0 | default |

- Every activation is time-bounded (default 15 min) and auto-deactivates, so a lost node cannot drain itself beaconing forever.
- Symmetric strobe at `_periodMs` (500 ms) — visible and audible without complex patterns.

## Activation sources
1. **Mesh command** `{"cmd":"RECOVER","node":"<id>","nonce":N}` — handled in `telemetry_manager.handleCommand`; addressed to this node or `*`.
2. **Local serial** `RECOVER=1` / `RECOVER=0` — field staff via USB.
3. Deactivate: `BEACON_OFF` / `RECOVER_OFF`; re-arm: `REARM`.

## Honest limitation
The buzzer needs HEALTHY energy to run — a node at 2.9 V can only strobe its LED. The emergency-save state (`battery_recovery_manager`) is the durable recovery datum when even the LED battery is gone.
