# tests/fadcr_parity — simulator ↔ firmware FADCR parity

Proves **same inputs → same routing decision** between the simulator's FADCR
(`simulation/fadcr.py`) and the firmware port (`firmware/src/fadcr_router.h`).

## Files

| File | Role |
|---|---|
| `generate_fixtures.py` | Runs deterministic scenarios through the **simulator** (source of truth) and emits the op sequences + expected decisions as a C++ header and JSON. |
| `fixtures/fadcr_fixtures.hpp` | Generated C++ header compiled into the native suite (do not hand-edit). 6 scenarios, 152 ops: link ETX, degradation prediction (incl. a finite positive extrapolation), route cache/selection/expiry/failover, ADV cost accumulation, two-path selection + failover, and the bounded-cache drop-worst behavior. |
| `fixtures/fadcr_fixtures.json` | Human-readable copy of the same data. |
| `run_parity.py` | The gate: (1) snapshots the committed fixture, regenerates it from the simulator and diffs — a difference means **sim drift**; (2) builds and runs the native suite, whose `test_fadcr_parity_fixtures` replays every op against the firmware router and asserts it reproduces the sim's decisions. Exit 0 = parity holds. |

## How to run

```bash
python tests/fadcr_parity/run_parity.py     # full parity gate (Windows: uses the MSVC runner)
python tests/fadcr_parity/generate_fixtures.py   # regenerate fixtures deliberately
```

The parity replay also runs inside the normal native suite
(`cd firmware && test\run_native_msvc.bat`) as `test_fadcr_parity_fixtures`.

## When to regenerate

Only when the simulator's routing behavior legitimately changes (a deliberate
FADCR change, not a refactor). After regenerating, the firmware must still
match — otherwise the parity test fails and the drift must be reconciled
before merging.

## Divergences that are NOT covered by parity (firmware-side only)

See `docs/FADCR_TRACEABILITY.md` §5: bounded tables (sim uses unbounded
dicts), last-heard aliveness (sim has global omniscience), millisecond time,
and passive link observation (the sim also observes transmission *failures*;
the firmware has no per-hop ACK yet, so it observes successes only — the
`observeLink(neighbor, success)` API is ready for an ACK layer).
