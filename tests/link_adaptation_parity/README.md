# tests/link_adaptation_parity — simulator ↔ firmware adaptive-link parity

Proves **same inputs → same adaptation decision** between the simulator's
adaptive engine (`simulation/link_adaptation.py`) and the firmware port
(`firmware/src/link_adaptation.h`).

## Files

| File | Role |
|---|---|
| `generate_fixtures.py` | Runs deterministic metric sequences through the **simulator** (source of truth) and emits the op sequences + expected decisions as a C++ header and JSON. |
| `fixtures/link_adaptation_fixtures.hpp` | Generated C++ header compiled into the native suite (do not hand-edit). 13 scenarios, 61 ops: cold start, SAVE via RSSI/SNR/ETX+samples, BOOST via weak RSSI / degraded ETX / retries, min-hold + consecutive persistence, flip-flop anti-oscillation, first-change exemption, MID fallback, non-canonical provisioned start points, and `reset()`. |
| `fixtures/link_adaptation_fixtures.json` | Human-readable copy of the same data. |
| `run_parity.py` | The gate: (1) snapshots the committed fixture, regenerates it from the simulator and diffs — a difference means **sim drift**; (2) builds and runs the native suite, whose `test_link_adaptation_parity_fixtures` replays every op against the firmware engine and asserts it reproduces the sim's decisions. Exit 0 = parity holds. |

## How to run

```bash
python tests/link_adaptation_parity/run_parity.py     # full parity gate (Windows: uses the MSVC runner)
python tests/link_adaptation_parity/generate_fixtures.py   # regenerate fixtures deliberately
```

The parity replay also runs inside the normal native suite
(`cd firmware && test\run_native_msvc.bat`) as
`test_link_adaptation_parity_fixtures`.

## When to regenerate

Only when the simulator's adaptation behavior legitimately changes (a
deliberate change to `simulation/link_adaptation.py`, not a refactor). After
regenerating, the firmware must still match — otherwise the parity test fails
and the drift must be reconciled before merging.

## Knowledge horizon (not covered by parity)

The ENGINE is a pure function of (metrics, now_ms) and its own state; parity
replays the exact inputs. Where the inputs come from is firmware-side:
`LoRaManager::adaptLinkToHop` feeds FADCR ETX + observation count for the
target link; RSSI/SNR stay at the unknown defaults and `retries` stays 0
until an ACK layer exists (same documented horizon as FADCR's successes-only
ETX — see `docs/LINK_ADAPTATION_REPORT.md` §4). The simulator twin feeds the
identical metric set.
