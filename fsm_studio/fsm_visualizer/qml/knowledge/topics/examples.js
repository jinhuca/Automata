// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep them verbatim (indentation is part of the markdown).
var topics = [
        {
            id: "ex-even-ones", category: "Examples · DFA", glyph: "▸",
            title: "Even number of 1s",
            summary: "Σ = {0,1}; accept an even count of 1s.",
            body: `Over Σ = {0, 1}, accept strings with an **even number of 1s**. Two states:
            \`even\` (start **and** accepting) and \`odd\`. A 0 keeps the state; a 1 flips it.

            ~~~
            δ(even, 0) = even      δ(even, 1) = odd
            δ(odd,  0) = odd       δ(odd,  1) = even
            ~~~

            So \`1 0 1\` ends in *even* (accepted), while \`1 1 1\` ends in *odd* (rejected).
            Press **Open in Studio** to build and run it.`,
            def: {
                symbols: "0, 1",
                states: "even, odd",
                transitions: "even, 0, even\neven, 1, odd\nodd, 0, odd\nodd, 1, even",
                initial: "even",
                accept: "even"
            }
        },
        {
            id: "ex-ends-ab", category: "Examples · DFA", glyph: "▸",
            title: "Ends with “ab”",
            summary: "Σ = {a,b}; accept strings ending in ab.",
            body: `Over Σ = {a, b}, accept strings that **end with \`ab\`**. Track how much of the
            suffix we have seen: \`s0\` (nothing), \`sA\` (just saw an a), \`sAB\` (accepting).

            ~~~
            δ(s0,  a) = sA     δ(s0,  b) = s0
            δ(sA,  a) = sA     δ(sA,  b) = sAB
            δ(sAB, a) = sA     δ(sAB, b) = s0
            ~~~

            Press **Open in Studio** to try words like \`a a b\` (accepted) or \`a b a\`
            (rejected).`,
            def: {
                symbols: "a, b",
                states: "s0, sA, sAB",
                transitions: "s0, a, sA\ns0, b, s0\nsA, a, sA\nsA, b, sAB\nsAB, a, sA\nsAB, b, s0",
                initial: "s0",
                accept: "sAB"
            }
        },
        {
            id: "ex-div3", category: "Examples · DFA", glyph: "▸",
            title: "Binary number divisible by 3",
            summary: "Σ = {0,1}; MSB-first; accept multiples of 3.",
            body: `Over Σ = {0, 1}, read a binary number most-significant-bit first and accept it
            when it is **divisible by 3**. The state tracks the value so far **mod 3**:
            reading bit *b* updates the remainder to (2·r + b) mod 3. States \`r0\` (start
            **and** accepting), \`r1\`, \`r2\`.

            ~~~
            δ(r0, 0) = r0      δ(r0, 1) = r1
            δ(r1, 0) = r2      δ(r1, 1) = r0
            δ(r2, 0) = r1      δ(r2, 1) = r2
            ~~~

            So \`1 1 0\` (= 6) ends in *r0* (accepted); \`1 0\` (= 2) ends in *r2* (rejected).`,
            def: {
                symbols: "0, 1",
                states: "r0, r1, r2",
                transitions: "r0, 0, r0\nr0, 1, r1\nr1, 0, r2\nr1, 1, r0\nr2, 0, r1\nr2, 1, r2",
                initial: "r0",
                accept: "r0"
            }
        },
        {
            id: "ex-turnstile", category: "Examples · DFA", glyph: "▸",
            title: "Turnstile controller",
            summary: "Σ = {coin, push}; Locked ⇄ Unlocked, with actions.",
            body: `A coin-operated **turnstile**: it stays \`Locked\` until you drop a coin, then
            \`Unlocked\` lets one person push through and re-locks behind them.

            ~~~
            δ(Locked,   coin) = Unlocked    δ(Locked,   push) = Locked
            δ(Unlocked, push) = Locked      δ(Unlocked, coin) = Unlocked
            ~~~

            \`Unlocked\` is marked accepting ("may pass"). The entry actions (**engage barrier** /
            **release barrier**) show up as \`≫ entry\` lines in the **Log** tab as each step
            fires. Press **Open in Studio** and play the preloaded \`coin push coin\`.`,
            def: {
                symbols: "coin, push",
                states: "Locked, Unlocked",
                transitions: "Locked, push, Locked\nLocked, coin, Unlocked\nUnlocked, coin, Unlocked\nUnlocked, push, Locked",
                initial: "Locked",
                accept: "Unlocked",
                actions: "Locked : engage barrier : \nUnlocked : release barrier : ",
                word: "coin push coin"
            }
        },
        {
            id: "ex-vending", category: "Examples · DFA", glyph: "▸",
            title: "Vending machine (25¢)",
            summary: "Σ = {nickel, dime}; accumulate 25¢, then dispense.",
            body: `A drink machine that costs **25¢** and takes \`nickel\` (5¢) and \`dime\` (10¢). Each
            state is the amount banked so far; once it reaches 25¢ it moves to the accepting
            \`Dispense\` state and resets for the next sale.

            ~~~
            δ(c0, nickel)=c5   δ(c0, dime)=c10   …   δ(c15, dime)=Dispense
            δ(c20, nickel)=Dispense   δ(c20, dime)=Dispense   (overpay still dispenses)
            ~~~

            Press **Open in Studio** and play \`dime dime nickel\` (10 + 10 + 5 = 25¢) to reach
            \`Dispense\`.`,
            def: {
                symbols: "nickel, dime",
                states: "c0, c5, c10, c15, c20, Dispense",
                transitions: "c0, nickel, c5\nc0, dime, c10\nc5, nickel, c10\nc5, dime, c15\nc10, nickel, c15\nc10, dime, c20\nc15, nickel, c20\nc15, dime, Dispense\nc20, nickel, Dispense\nc20, dime, Dispense\nDispense, nickel, c5\nDispense, dime, c10",
                initial: "c0",
                accept: "Dispense",
                actions: "Dispense : dispense drink : ",
                word: "dime dime nickel"
            }
        },
        {
            id: "ex-tcp", category: "Examples · DFA", glyph: "▸",
            title: "TCP connection lifecycle",
            summary: "Client-side connect → established → teardown.",
            body: `The client side of a **TCP connection**, from the active open to the timed close:

            ~~~
            δ(Closed, connect) = SynSent       δ(SynSent, synack) = Established
            δ(Established, close) = FinWait     δ(FinWait, finack) = TimeWait
            δ(TimeWait, timeout) = Closed
            ~~~

            \`Established\` is accepting ("connection open"). The preloaded run
            \`connect synack close finack timeout\` passes **through** \`Established\` and then
            tears the connection down — a good reminder that acceptance is about the *final*
            state, so this run legitimately ends un-accepted back at \`Closed\`.`,
            def: {
                symbols: "connect, synack, close, finack, timeout",
                states: "Closed, SynSent, Established, FinWait, TimeWait",
                transitions: "Closed, connect, SynSent\nSynSent, synack, Established\nEstablished, close, FinWait\nFinWait, finack, TimeWait\nTimeWait, timeout, Closed",
                initial: "Closed",
                accept: "Established",
                actions: "SynSent : send SYN : \nEstablished : open socket : close socket\nTimeWait : wait 2·MSL : ",
                word: "connect synack close finack timeout"
            }
        },
        {
            id: "ex-keypad", category: "Examples · DFA", glyph: "▸",
            title: "Keypad door lock",
            summary: "Σ = {1,2,3,4}; opens only for the code 1 2 3 4.",
            body: `A door keypad that **opens only for the exact code \`1 2 3 4\`**. It is a *partial*
            DFA — a wrong digit has no transition, so the run simply rejects and the token
            stops:

            ~~~
            δ(Start, 1) = G1    δ(G1, 2) = G2    δ(G2, 3) = G3    δ(G3, 4) = Unlocked
            ~~~

            Press **Open in Studio** and play \`1 2 3 4\` to reach the accepting \`Unlocked\`
            state; edit the word to e.g. \`1 3\` to watch it reject. Partial-but-deterministic
            is still a DFA.`,
            def: {
                symbols: "1, 2, 3, 4",
                states: "Start, G1, G2, G3, Unlocked",
                transitions: "Start, 1, G1\nG1, 2, G2\nG2, 3, G3\nG3, 4, Unlocked",
                initial: "Start",
                accept: "Unlocked",
                actions: "Unlocked : open door : ",
                word: "1 2 3 4"
            }
        },
        {
            id: "ex-nfa-ends-ab", category: "Examples · NFA", glyph: "▸",
            title: "NFA: ends with “ab”",
            summary: "Σ = {a,b}; the same language as the DFA, nondeterministically.",
            body: `The same "ends with \`ab\`" language, built as an **NFA** — compare it with the
            3-state DFA above. State \`q0\` loops on everything and *guesses* when the final
            \`ab\` begins:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, b) = {q2}
            q2 is accepting
            ~~~

            Open it and step through \`a a b\`: reading the first \`a\` lights up **both** \`q0\`
            and \`q1\` (watch the \`Active: {…}\` badge). The word is accepted because one branch
            reaches \`q2\`. Then press **Convert to DFA** to see the subset construction turn it
            back into a deterministic machine.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, b, q2",
                initial: "q0",
                accept: "q2"
            }
        },
        {
            id: "ex-nfa-contains-ab", category: "Examples · NFA", glyph: "▸",
            title: "NFA: contains “ab”",
            summary: "Σ = {a,b}; accept any string with ab somewhere inside.",
            body: `Accept any string that **contains \`ab\`** as a substring. \`q0\` loops while it
            waits, *guesses* the \`a\` that begins the match into \`q1\`, and once \`ab\` is seen the
            machine parks in the accepting sink \`q2\` and stays there:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, b) = {q2}
            δ(q2, a) = {q2}        δ(q2, b) = {q2}
            q2 is accepting
            ~~~

            Step through \`b a a b a\`: the match locks in at the first \`ab\`, after which every
            further symbol keeps \`q2\` lit. Words with no \`ab\` (e.g. \`b b b\`) are rejected.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, b, q2\nq2, a, q2\nq2, b, q2",
                initial: "q0",
                accept: "q2"
            }
        },
        {
            id: "ex-nfa-eps", category: "Examples · NFA", glyph: "▸",
            title: "ε-NFA: aⁱbʲ",
            summary: "Σ = {a,b}; some a’s then some b’s, joined by an ε-move.",
            body: `Accept strings of the form \`a…a b…b\` (zero or more \`a\`s followed by zero or more
            \`b\`s). An **ε-move** stitches the "reading a’s" phase to the "reading b’s" phase
            without consuming a symbol:

            ~~~
            δ(q0, a) = {q0}
            δ(q0, ε) = {q1}        ← jump to the b-phase for free
            δ(q1, b) = {q1}
            q1 is accepting
            ~~~

            Because the ε-closure of \`q0\` always includes \`q1\`, the empty string and pure
            \`a\`-strings are accepted too. Try \`a a b b\` (accepted) and \`b a\` (rejected).`,
            def: {
                symbols: "a, b",
                states: "q0, q1",
                transitions: "q0, a, q0\nq0, ε, q1\nq1, b, q1",
                initial: "q0",
                accept: "q1"
            }
        },
        {
            id: "ex-nfa-eps-union", category: "Examples · NFA", glyph: "▸",
            title: "ε-NFA: all a’s or all b’s",
            summary: "Σ = {a,b}; a union of two languages built with ε-moves.",
            body: `Accept strings that are **all \`a\`s or all \`b\`s** (including the empty string). Two
            ε-moves out of the start state split the run into two guesses — one branch that
            only reads \`a\`s, one that only reads \`b\`s:

            ~~~
            δ(q0, ε) = {qa, qb}    ← branch, consuming nothing
            δ(qa, a) = {qa}        qa is accepting
            δ(qb, b) = {qb}        qb is accepting
            ~~~

            Because the ε-closure of \`q0\` is \`{q0, qa, qb}\`, the empty string is accepted
            immediately. Reading an \`a\` kills the \`qb\` branch (and vice-versa), so a mixed
            string like \`a b\` gets stuck and is rejected. This is the automaton form of the
            regular expression \`a* | b*\`.`,
            def: {
                symbols: "a, b",
                states: "q0, qa, qb",
                transitions: "q0, ε, qa\nq0, ε, qb\nqa, a, qa\nqb, b, qb",
                initial: "q0",
                accept: "qa, qb"
            }
        },
        {
            id: "ex-nfa-substring-cat", category: "Examples · NFA", glyph: "▸",
            title: "NFA: contains “cat”",
            summary: "Σ = {c,a,t,x}; substring search (regex → NFA).",
            body: `Accept any string that **contains \`cat\`** as a substring — the classic
            substring-search NFA that a regex like \`.*cat.*\` compiles to. \`q0\` loops on every
            symbol and *guesses* the \`c\` that begins a match:

            ~~~
            δ(q0, c) = {q0, q1}    δ(q0, a) = δ(q0, t) = δ(q0, x) = {q0}
            δ(q1, a) = {q2}        δ(q2, t) = {q3}
            δ(q3, ·) = {q3}        q3 is the accepting sink
            ~~~

            Play \`x c a t x\`: reading the \`c\` lights up **both** \`q0\` and \`q1\` (watch the
            \`Active: {…}\` badge); the match branch reaches \`q3\` and parks there. Words without
            \`cat\` (e.g. \`t a c\`) are rejected.`,
            def: {
                symbols: "c, a, t, x",
                states: "q0, q1, q2, q3",
                transitions: "q0, c, q0\nq0, a, q0\nq0, t, q0\nq0, x, q0\nq0, c, q1\nq1, a, q2\nq2, t, q3\nq3, c, q3\nq3, a, q3\nq3, t, q3\nq3, x, q3",
                initial: "q0",
                accept: "q3",
                word: "x c a t x"
            }
        },
        {
            id: "ex-nfa-file-ext", category: "Examples · NFA", glyph: "▸",
            title: "NFA: ends in .png or .jpg",
            summary: "Σ = {a, dot, p, n, g, j}; a filename suffix matcher.",
            body: `A filename **suffix matcher**: accept names that **end in \`.png\` or \`.jpg\`**. Here
            \`dot\` is the \`.\` and \`a\` stands for any other filename character. \`q0\` scans the
            name and *guesses* the \`.\` that starts the final extension, which branches into a
            \`png\` arm and a \`jpg\` arm:

            ~~~
            δ(q0, ·)   = {q0}          (scan any character)
            δ(q0, dot) = {q0, d1}      (guess the extension dot)
            d1 —p→ p1 —n→ p2 —g→ acc   (.png)
            d1 —j→ j1 —p→ j2 —g→ acc   (.jpg)
            ~~~

            \`acc\` has no outgoing edges, so it only accepts when the string **ends** there.
            Play \`a a dot p n g\` (= \`aa.png\`). This is an NFA because \`q0\` on \`dot\` goes two
            ways at once.`,
            def: {
                symbols: "a, dot, p, n, g, j",
                states: "q0, d1, p1, p2, j1, j2, acc",
                transitions: "q0, a, q0\nq0, dot, q0\nq0, p, q0\nq0, n, q0\nq0, g, q0\nq0, j, q0\nq0, dot, d1\nd1, p, p1\np1, n, p2\np2, g, acc\nd1, j, j1\nj1, p, j2\nj2, g, acc",
                initial: "q0",
                accept: "acc",
                word: "a a dot p n g"
            }
        },
        {
            id: "ex-nfa-second-last", category: "Examples · Conversion", glyph: "▸",
            title: "Convert: second-from-last symbol is “a”",
            summary: "Σ = {a,b}; 3-state NFA → 4-state DFA.",
            body: `Accept strings whose **second-to-last symbol is \`a\`**. The NFA simply *guesses*
            which \`a\` is the second-from-last and then reads exactly one more symbol:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, a) = {q2}        δ(q1, b) = {q2}
            q2 is accepting
            ~~~

            Only three states — but the equivalent DFA needs **four** (it must remember the
            last two symbols). Build it, run \`b a b\` (accepted), then press **Convert to DFA**
            to watch the subset construction expand it.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, a, q2\nq1, b, q2",
                initial: "q0",
                accept: "q2"
            }
        },
        {
            id: "ex-conv-third-last", category: "Examples · Conversion", glyph: "▸",
            title: "Convert: third-from-last symbol is “a”",
            summary: "Σ = {a,b}; 4-state NFA → 8-state DFA (the blow-up).",
            body: `The same trick one position deeper: accept strings whose **third-from-last
            symbol is \`a\`**. The NFA guesses that \`a\`, then reads exactly two more symbols:

            ~~~
            δ(q0, a) = {q0, q1}    δ(q0, b) = {q0}
            δ(q1, a) = {q2}        δ(q1, b) = {q2}
            δ(q2, a) = {q3}        δ(q2, b) = {q3}
            q3 is accepting
            ~~~

            Four NFA states — but the equivalent DFA needs **eight** (it must remember the
            last three symbols). This is the **2ⁿ state blow-up** from the subset-construction
            page in miniature: run \`a b b\` (accepted), then **Convert to DFA** and count the
            \`{…}\` states.`,
            def: {
                symbols: "a, b",
                states: "q0, q1, q2, q3",
                transitions: "q0, a, q0\nq0, b, q0\nq0, a, q1\nq1, a, q2\nq1, b, q2\nq2, a, q3\nq2, b, q3",
                initial: "q0",
                accept: "q3"
            }
        },
        {
            id: "ex-min-ends-a", category: "Examples · Conversion", glyph: "▸",
            title: "Minimize: redundant “ends with a”",
            summary: "Σ = {a,b}; a 3-state DFA that collapses to 2.",
            body: `A DFA for "**ends with \`a\`**" written with **one accepting state too many**:
            \`A1\` and \`A2\` behave identically — both accept, both go to an accepting state on
            \`a\` and back to \`s0\` on \`b\` — so they are **equivalent** and can be merged.

            ~~~
            δ(s0, a) = A1     δ(s0, b) = s0
            δ(A1, a) = A2     δ(A1, b) = s0     (A1 accepting)
            δ(A2, a) = A1     δ(A2, b) = s0     (A2 accepting)
            ~~~

            Press **Open in Studio**, then **Minimize**: the **Steps** tab shows \`A1\` and \`A2\`
            sharing a colour and merging into a single state, leaving the minimal **2-state**
            DFA. Press **Apply result** to load it.`,
            def: {
                symbols: "a, b",
                states: "s0, A1, A2",
                transitions: "s0, a, A1\ns0, b, s0\nA1, a, A2\nA1, b, s0\nA2, a, A1\nA2, b, s0",
                initial: "s0",
                accept: "A1, A2",
                word: "a b a"
            }
        },
        {
            id: "ex-moore-mod3", category: "Examples · Transducer", glyph: "▸",
            title: "Moore: running value mod 3",
            summary: "Σ = {0,1}; emit the binary prefix’s remainder mod 3.",
            body: `A **Moore** transducer over {0, 1}: reading a binary number **most-significant
            bit first**, it emits — at each state — the value-so-far **modulo 3**. The three
            states are the residues 0, 1, 2; reading bit \`d\` moves residue \`r\` to \`(2r + d) mod 3\`.
            Because the output is attached to the **state**, a word of length n produces **n + 1**
            symbols (the start residue 0, then one after each bit).

            ~~~
            δ(r0,0)=r0  δ(r0,1)=r1      output(r0)=0
            δ(r1,0)=r2  δ(r1,1)=r0      output(r1)=1
            δ(r2,0)=r1  δ(r2,1)=r2      output(r2)=2
            ~~~

            Press **Open in Studio**, go to the **Transduce** tab (Moore is preselected) and play
            \`1 1 0\` — binary 110 = 6, and the emitted remainders end at **0** (6 mod 3 = 0). The
            residue is shown on each state on the canvas.`,
            def: {
                symbols: "0, 1",
                states: "r0, r1, r2",
                transitions: "r0, 0, r0\nr0, 1, r1\nr1, 0, r2\nr1, 1, r0\nr2, 0, r1\nr2, 1, r2",
                initial: "r0",
                accept: "r0",
                word: "1 1 0",
                transducer: { kind: "moore", overlay: true,
                              moore: "r0 : 0\nr1 : 1\nr2 : 2" }
            }
        },
        {
            id: "ex-mealy-increment", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: binary incrementer (+1)",
            summary: "Σ = {0,1}; read LSB-first, output the number plus one.",
            body: `A **Mealy** transducer that **adds 1** to a binary number read **least-significant
            bit first**. It carries the \`+1\` as long as it sees \`1\`s, flipping them to \`0\`; the
            first \`0\` becomes \`1\` and the carry is spent. Two states: **C** (carry still to add,
            the start) and **N** (no carry). The output is on the **transition**, so a word of
            length n emits exactly n symbols.

            ~~~
            C,0 → 1 (go N)    C,1 → 0 (stay C)     ← carrying
            N,0 → 0 (stay N)  N,1 → 1 (stay N)     ← done, copy through
            ~~~

            Press **Open in Studio**, open the **Transduce** tab (Mealy) and play \`1 1 0\`
            (binary 011 LSB-first = 3). The output \`0 0 1\` read LSB-first is 100 = **4** = 3 + 1.
            Each transition shows its output on the canvas.`,
            def: {
                symbols: "0, 1",
                states: "C, N",
                transitions: "C, 0, N\nC, 1, C\nN, 0, N\nN, 1, N",
                initial: "C",
                accept: "C, N",
                word: "1 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "C, 0 : 1\nC, 1 : 0\nN, 0 : 0\nN, 1 : 1" }
            }
        },
        {
            id: "ex-mealy-edge", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: edge detector",
            summary: "Σ = {0,1}; output 1 whenever a bit differs from the last.",
            body: `A **Mealy** transducer that emits **1 on a change** and **0 when the bit repeats**
            — a one-bit edge detector. The state remembers the **last bit seen** (the start state
            assumes a leading 0), and each transition’s output is whether the new bit differs.

            ~~~
            S0,0 → 0 (stay S0)   S0,1 → 1 (go S1)
            S1,0 → 1 (go S0)     S1,1 → 0 (stay S1)
            ~~~

            Press **Open in Studio**, open the **Transduce** tab and play \`0 0 1 1 0\`: the output
            \`0 0 1 0 1\` marks the two transitions (0→1 and 1→0). This is the kind of thing a Mealy
            machine does naturally that a Moore machine needs extra states for.`,
            def: {
                symbols: "0, 1",
                states: "S0, S1",
                transitions: "S0, 0, S0\nS0, 1, S1\nS1, 0, S0\nS1, 1, S1",
                initial: "S0",
                accept: "S0, S1",
                word: "0 0 1 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "S0, 0 : 0\nS0, 1 : 1\nS1, 0 : 1\nS1, 1 : 0" }
            }
        },
        {
            id: "ex-mealy-invert", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: bit inverter (compose · equivalence)",
            summary: "Σ = {0,1}; flip every bit — its own inverse.",
            body: `A one-state **Mealy** transducer that **flips every bit**: \`0\` out \`1\`, \`1\` out
            \`0\`. It maps {0,1} → {0,1}, and it is its **own inverse** — inverting twice gives back
            the original — which makes it the simplest way to see **composition** and **equivalence**
            in action.

            ~~~
            A,0 → 1 (stay A)    A,1 → 0 (stay A)
            ~~~

            Press **Open in Studio** and play \`0 1 1 0\` → \`1 0 0 1\`. Then:
            - **Compose:** open this example in a **second** window too (File ▸ New, Open in Studio
            again), and on the Transduce tab press **this ▸ other**. The cascade is the **identity**
            — \`0 1 1 0\` maps to \`0 1 1 0\`.
            - **Equivalence:** with a second inverter open, **Check output equivalence** reports
            **equivalent**; convert this one to Moore and it is still equivalent to the Mealy copy.`,
            def: {
                symbols: "0, 1",
                states: "A",
                transitions: "A, 0, A\nA, 1, A",
                initial: "A",
                accept: "A",
                word: "0 1 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "A, 0 : 1\nA, 1 : 0" }
            }
        },
        {
            id: "ex-mealy-redundant", category: "Examples · Transducer", glyph: "▸",
            title: "Mealy: redundant states (minimize)",
            summary: "Σ = {0,1}; two states behave identically and merge.",
            body: `A **Mealy** transducer with **one state too many**: after the first symbol it always
            emits \`q\`, but that behaviour is split across **two** states \`B\` and \`C\` that act
            identically — both emit \`q\` on either input and move the same way — so they are
            **equivalent** and can be merged. The start state \`A\` emits \`p\` on the first symbol.

            ~~~
            A,0 → p (go B)   A,1 → p (go C)
            B,0 → q (go B)   B,1 → q (go C)      ┐ B and C
            C,0 → q (go B)   C,1 → q (go C)      ┘ behave alike
            ~~~

            Press **Open in Studio**, play \`0 1 0\` → \`p q q\`, then **Minimize**: the **Steps** tab
            shows \`B\` and \`C\` sharing a colour and merging, leaving a **2-state** machine. Open the
            minimized machine and **Check output equivalence** against this one — they are **equal**,
            which is exactly what minimization guarantees.`,
            def: {
                symbols: "0, 1",
                states: "A, B, C",
                transitions: "A, 0, B\nA, 1, C\nB, 0, B\nB, 1, C\nC, 0, B\nC, 1, C",
                initial: "A",
                accept: "A, B, C",
                word: "0 1 0",
                transducer: { kind: "mealy", overlay: true,
                              mealy: "A, 0 : p\nA, 1 : p\nB, 0 : q\nB, 1 : q\nC, 0 : q\nC, 1 : q" }
            }
        }
];
