# Generator-console FSM simulator

A **standalone simulation** of the FaraStar Generator GUI's therapy control loop
(`cap_gui_commercial_dev` → `MainScreen::ControlState`), expressed with the generic
`fsm::dfa` library in [`../fsm/fsm.hpp`](../fsm/fsm.hpp). It is **not** linked to
or part of the production GUI — it models the console's behaviour so the lifecycle
can be replayed, reviewed, visualised, and turned into test vectors.

The two real input classes drive it:
- **Console messages** (`dev:*`) — UART/CAN events from the generator board / TxM.
- **User interactions** (`usr:*`) — GUI buttons and the hardware footswitch.
- plus the internal **timers** (`tmr:*`) and the guard-flag toggles (`flag:*`).

## Build & run

```sh
# one-liner (any C++20 compiler):
g++ -std=c++20 -I ../fsm console_sim.cpp -o console_sim
# or via CMake (Ninja):
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=<g++> -DCMAKE_MAKE_PROGRAM=<ninja>
cmake --build build

./console_sim scripts/normal_cycle.txt      # run a scripted scenario
./console_sim                               # read tokens from stdin
./console_sim --emit-json > ../../fsm_visualizer/examples/generator_console.json
```

Each line of a script is whitespace-separated tokens; `#` starts a comment.

## States (`MainScreen::ControlState`)

`CATHETER_DISCONNECTED → SYSTEM_READY → CHARGING → CHARGED → ABLATE_READY →
ABLATE_ACTIVE → ABLATE_COMPLETE → COOLDOWN` (then back to `CHARGED`).
`PACE_CAPTURE` is a defined-but-unused threshold in the GUI and is **not** a
visited state here. `ABLATE_COMPLETE` is marked *accepting* (a delivery occurred)
so the Studio shows it with a ring.

## Input alphabet

| Channel | Symbols | Maps to (MainScreen) |
|---|---|---|
| `usr:` | `prepare` `confirm` `deliver` `cancel` `continue` `dismiss` | `prepareButton/confirmButton/deliverButton/cancelButton/resetAblateReadyTimeout/closePopupTherapy` (also `startCommand/stopCommand` from the footswitch) |
| `dev:` | `cath_connected` `cath_disconnected` `charging` `system_ready` `ablate_complete` `fault` `error` `estop` `dump_start` `dump_stop` | UART `0x31` control-state remaps, `0x02` fault, `0x03` error/E-STOP, `0x04` dump; catheter status |
| `tmr:` | `charge_done` `ablate_done` `complete_done` `cooldown_done` `charged_timeout` `ablate_ready_timeout` | `chargeTimer/ablateTimer/ablateFinishedTimer/cooldownTimer/chargedTimeout/ablateReadyTimeout` |
| `flag:` | `pace_on/off` `sync/async` `cqm_pass/fail` | `m_paceEnable` / `m_syncMode` / `cqmPassed` (guard inputs, not transitions; `cath`/`dump` set by the `dev:*` events) |

## Guards (mirror `isAblationAllowed()` / `therapyButtonAllowed()`)

- **Prepare**: `(pace || !sync) && cqm && !dump`
- **Confirm**: `(pace || !sync) && cqm && cath && !dump`
- **Deliver**: `cath && cqm && !dump`

A guard-blocked input is a no-op (the sim logs the reason, e.g. "must enable
pacing"), matching the GUI's disabled buttons / `displayNotification`.

## Two artifacts, one source of truth

`console_model.hpp` holds a single transition table (`kEdges`) that drives **both**:
- the live `fsm::dfa` (with guards + entry-action logging), and
- the FSM Studio document emitted by `--emit-json`
  (`../../fsm_visualizer/examples/generator_console.json`).

The **Studio `.json` is structural only** — a plain DFA can't encode guards or
side-effect actions, so it shows states + transitions for visual review/replay;
the **C++ simulator is the guard-faithful artifact**. Load the `.json` in FSM
Studio and press play to walk the preloaded normal-cycle word.

## Fidelity & caveats (a dated hypothesis — 2026-12-01)

Reconciled against the current source: `screens/Therapy/mainscreen.{h,cpp}`,
`communication/uart/appuarthandler.cpp` (`0x31/0x02/0x03/0x04`),
`screens/Therapy/therapyscreensyncmanager.cpp`.

- `returnToIdle` is modeled as `→ SYSTEM_READY`; losing the catheter is the
  distinct `dev:cath_disconnected` event (`→ CATHETER_DISCONNECTED`). The GUI
  picks the target from `m_cathConnected`; splitting it keeps the model a clean DFA.
- `dev:error`/`dev:estop` **strand** the loop in place (self-loop) until
  `usr:dismiss` → `returnToChargedAfterMessage` (`→ CHARGED`, or `→ SYSTEM_READY`
  from `CHARGING`). `dev:fault` self-recovers to idle.
- `dev:charging` applies the Prepare guard (the device path goes through
  `prepareButton`). The sim does not simulate the generator board — it only
  *accepts* `dev:*` symbols to represent the bidirectional co-ownership.
- Out of scope (possible follow-up sub-FSMs): contact-sense calibration, and the
  pure TxM-CAN mirror fields (`rsmConnected`, `opalConnectedState`, …).
- CAN payload byte layouts are intentionally **not** modeled (symbolic events);
  see the FARASTAR CAN Protocol doc referenced in the cap_gui repo.
