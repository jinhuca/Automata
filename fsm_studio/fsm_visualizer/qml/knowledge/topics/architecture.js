// Knowledge topics (data only) — see KnowledgeContent.qml. Markdown bodies are
// template literals; keep the 12-space indentation (KnowledgePage.dedent strips
// the common indent, so prose and the ~~~ diagram fence must share it).
// "Under the hood": how the Studio is built from the C++20 module core, and how
// to build it / keep the generated header twins in sync. Concatenated just before
// the Appendix so this developer-facing category sits near the bottom.
var topics = [
        {
            id: "arch-overview", category: "Under the hood", glyph: "⚙",
            title: "Under the hood · Architecture",
            summary: "One C++20-module core, a generated header twin, two consumers (MSVC & Qt).",
            body: `The Studio is a thin Qt/QML shell over a **toolkit-free core**. All the automata
            logic — parsing, simulation, NFA→DFA, minimization, regex↔FSM, closure, grammars,
            analysis — lives in **C++20 modules** written in pure \`std\` (no Qt). Those modules
            are the *single source of truth*.

            Qt's MinGW compiler can't consume C++20 modules yet, so each module is mirrored by a
            **header-only twin** generated mechanically from it. Nothing is written twice: you edit
            the \`.ixx\`, regenerate, and both worlds see the same code.

            ~~~
            SINGLE SOURCE OF TRUTH           C++20 modules (.ixx, pure std)
                src/fsm/fsm.ixx              generic fsm::dfa / fsm::nfa engine
                src/core/*.ixx               domain: analyze, regex, minimize,
                                             convert, equiv, grammar, closure, …
                       |
                       |   scripts/gen_fsm_hpp.py   (.ixx  ->  header twin)
                       v
            HEADER TWINS                     fsm.hpp, FsmAnalyze.h, FsmRegex.h, …
                   /                   \\
             import|                     |#include
                   v                     v
            MSVC  (modules)             Qt 6 / MinGW  (no module support)
            FiniteStateMachine.sln      fsm_visualizer  ->  appFsmStudio
            fsm.lib + demo +            QML UI + Qt view-models;
            fsm.tests (import fsm.*)    std <-> Qt converted at CoreBridge.h
            ~~~

            ## The two consumers
            - **MSVC** builds the modules directly. \`FiniteStateMachine.sln\` compiles every \`.ixx\`
            into \`fsm.lib\`, and the demos and the \`fsm.tests\` unit tests \`import fsm.*\`. This is
            where the core is compiled *as modules* and tested.
            - **Qt / QML** (\`fsm_visualizer\`, the \`appFsmStudio\` executable) \`#include\`s the
            generated twins instead. The QML view-models stay Qt-typed and convert to/from the
            pure-\`std\` core at one seam — **CoreBridge.h** (\`QString\`↔\`std::string\`, QVariant
            mirrors for QML, etc.). Qt-only pieces that can't be pure \`std\` (PDF export, file I/O)
            stay on the Qt side.

            ## Why a twin, not a port
            The twin is produced by stripping the \`export module\` / \`import\` lines and prepending a
            \`#pragma once\` + the equivalent \`#include\`s — a purely mechanical transform. Because it
            is generated, the two builds can never drift in behaviour: there is exactly one
            implementation, in the \`.ixx\`. See *Building & syncing* for the regenerate/verify loop.`
        },
        {
            id: "arch-build", category: "Under the hood", glyph: "⚙",
            title: "Under the hood · Building & syncing",
            summary: "Build with MSVC (modules) or Qt (twins), and keep the twins in sync after an edit.",
            body: `Two build paths, one rule: **edit the \`.ixx\`, never the generated twin.**

            ## Build — MSVC (the module core, library + tests)
            Open \`fsm_studio/FiniteStateMachine.sln\` in Visual Studio 2022/2026 (toolset v145,
            \`/std:c++23\` with C++20 modules), or from a *x64 Native Tools* prompt:

            ~~~
            msbuild FiniteStateMachine.sln /t:Build /p:Configuration=Debug /p:Platform=x64
            ~~~

            This compiles every \`.ixx\` into \`fsm.lib\` and builds \`demo\`, \`console_demo\` and the
            \`fsm.tests\` unit tests (CppUnitTest, run via \`vstest.console\` or the Test Explorer).

            ## Build — Qt (the GUI)
            Configure \`fsm_visualizer\` with CMake against Qt 6.12.x (reference kit:
            \`C:/Qt/6.12.0/mingw_64\`); it pulls in the shared **UiKit** (\`ui_repo\`) automatically and
            \`#include\`s the twins. The build also runs the sync check below as a step, so a stale
            twin fails the Qt build too.

            ## Sync — regenerate the header twins
            After editing any \`.ixx\`, regenerate its twin so the Qt side matches:

            ~~~
            cd fsm_studio
            py -I scripts/gen_fsm_hpp.py            # rewrite all twins from the .ixx sources
            py -I scripts/gen_fsm_hpp.py --check    # verify in sync (exit != 0 if drifted)
            ~~~

            \`--check\` is the drift guard: CMake runs it on every GUI build, so forgetting to
            regenerate is caught, not shipped. When you add a \`std\` facility or a sibling \`import\`
            to an \`.ixx\`, add the matching \`#include\` in that module's entry in \`gen_fsm_hpp.py\`
            (the generator substitutes \`import\` lines with \`#include\`s in the twin).

            ## Non-ASCII in the core
            Symbols like **ε** and **∅** are written as explicit UTF-8 byte escapes (e.g.
            \`"\\xCE\\xB5"\` = ε) so the sources compile the same under MSVC and MinGW regardless of
            the host code page. Keep new non-ASCII literals in that form rather than raw bytes.`
        }
]
