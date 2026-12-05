# NFA sample machines

Load any of these in **FSM Studio** via the title-bar **Load** action (or Home →
open a workspace → Load), then press **play** on the canvas to run the preloaded
word. Each is nondeterministic, so several states light up at once (watch the
`Active: {…}` badge). Press **Convert to DFA** to see the subset construction turn
it into an equivalent deterministic machine. Files live in the [`nfa/`](nfa)
subfolder.

## Textbook languages (Σ = {a, b})

| File | Language | Shows | Preloaded word |
|---|---|---|---|
| `nfa/nfa_ends_with_ab.json` | strings ending in `ab` | branching on `a` (`q0` → `{q0, q1}`) | `a a b` ✓ |
| `nfa/nfa_contains_ab.json` | strings containing `ab` | a "sink" accepting state | `b a a b a` ✓ |
| `nfa/nfa_second_last_is_a.json` | 2nd-from-last symbol is `a` | hard as a DFA, tiny as an NFA — convert to see the blow-up | `b a b` ✓ |
| `nfa/nfa_eps_a_star_b_star.json` | `aⁱbʲ` (some a's then some b's) | an **ε-move** joining the two phases | `a a b b` ✓ |
| `nfa/nfa_eps_all_a_or_all_b.json` | all `a`s **or** all `b`s | **ε-union** of two branches | `a a a` ✓ |

## Real-world pattern matching

Regular expressions compile to NFAs, so substring/suffix search is the natural
real-world use. These "guess" where a match begins by branching.

| File | Matches | Shows | Preloaded word |
|---|---|---|---|
| `nfa/nfa_substring_cat.json` | any string **containing** `cat` | the classic substring-search NFA: `q0` loops on every symbol and also *guesses* the `c` that starts a match | `x c a t x` ✓ |
| `nfa/nfa_file_ext_png_jpg.json` | filenames **ending in** `.png` or `.jpg` | a suffix matcher branching on `.` into two extension arms (`dot` = `.`, `a` = any body char) | `a a dot p n g` (= `aa.png`) ✓ |

Notes:
- The empty-string symbol is written **ε** in the transitions (you can also type
  `eps`, `epsilon`, `lambda`, or `λ`); ε is a move, not an input symbol, so it is
  never part of Σ.
- Nondeterminism is expressed by repeating a `(from, symbol)` with different
  targets — e.g. `q0, a, q0` and `q0, a, q1`.
- Try editing the run word (e.g. `b a` for *ends_with_ab*, or `d o g` for
  *substring_cat*) to watch a rejecting run.

See [`README_dfa.md`](README_dfa.md) for the deterministic machines.
