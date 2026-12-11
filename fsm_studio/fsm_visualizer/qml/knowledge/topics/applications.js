// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep them verbatim (indentation is part of the markdown).
var topics = [
        {
            id: "applications", category: "Applications", glyph: "●",
            title: "Where FSMs are used",
            summary: "Lexers, regex, search, protocols, circuits.",
            body: `Finite-state machines appear wherever a system has a fixed set of modes and
            reacts to a stream of events:

            - **Lexical analysis** — compilers tokenise source code with DFAs (lex / flex).
            - **Regular expressions** — regex engines compile patterns to NFAs/DFAs.
            - **String search** — Knuth–Morris–Pratt and Aho–Corasick are finite automata.
            - **Protocol & UI state** — TCP connection state, dialog / wizard flow, game AI.
            - **Digital logic** — sequential circuits are Moore / Mealy machines.
            - **Input validation** — phone numbers, dates, identifiers, number formats.

            If the logic needs only *bounded* memory — essentially "which mode am I in?" —
            an FSM is usually the clearest and fastest model.`
        },
];
