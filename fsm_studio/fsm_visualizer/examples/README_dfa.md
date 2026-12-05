# DFA sample machines

Load any of these in **FSM Studio** via the title-bar **Load** action (or Home →
open a workspace → Load), then press **play** on the canvas to run the preloaded
word. Each is deterministic (exactly one move per state/symbol), so a single state
is active at a time and the token glides along one path. Watch the **Log** tab for
the step-by-step trace. Files live in the [`dfa/`](dfa) subfolder.

## Real-world controllers & recognizers

| File | Models | Σ | Preloaded word | Ends |
|---|---|---|---|---|
| `dfa/turnstile.json` | coin-operated turnstile (Locked ⇄ Unlocked) with entry actions | `coin, push` | `coin push coin` | `Unlocked` ✓ |
| `dfa/vending_machine.json` | a drink machine accumulating 25¢, then dispensing | `nickel, dime` | `dime dime nickel` | `Dispense` ✓ |
| `dfa/tcp_connection.json` | client-side TCP lifecycle (connect → established → teardown) | `connect, synack, close, finack, timeout` | `connect synack close finack timeout` | `Closed` (passes through the accepting `Established`) |
| `dfa/keypad_lock.json` | a door lock that opens only for the exact code `1 2 3 4` | `1, 2, 3, 4` | `1 2 3 4` | `Unlocked` ✓ |
| `dfa/traffic_light_actions.json` | a 3-phase traffic light with per-state lamp **entry/exit actions** (saved in 3D) | `tick` | `tick × 6` | cycles `Red→Green→Yellow` |
| `dfa/generator_sim01.json` | a medical-generator console lifecycle (9 states, fault/abort edges) | 15 control events | full prepare→ablate→cooldown run | `CatheterDisconnected` ✓ |

## Larger / performance fixtures

| File | Size | Purpose |
|---|---|---|
| `dfa/perf_30states_120edges.json` | 30 states, ~120 edges | stress-test layout, rendering and run performance |
| `dfa/perf_50states_250edges.json` | 50 states, ~250 edges | a denser stress fixture |

Notes:
- A **deterministic** machine may be *partial* — if a state has no transition for
  the next symbol, the run simply rejects there (e.g. a wrong digit on
  `keypad_lock`). That is still a DFA.
- A green ring marks **accepting** states; a run is accepted when the **final**
  state (after the whole word) is accepting. Controllers like `tcp_connection`
  pass through an accepting state mid-run and legitimately end elsewhere.
- Entry/exit **actions** (see `turnstile`, `traffic_light_actions`) show up as
  `≫ entry` / `≫ exit` lines in the **Log** tab as each step fires.
- Try editing the run word (toolbar field) to watch a different path or a
  rejecting run.

See [`README_nfa.md`](README_nfa.md) for the nondeterministic machines.
