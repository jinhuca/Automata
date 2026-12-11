pragma ComponentBehavior: Bound
import QtQuick

// The topic data lives in per-category data files (topics/*.js) and is concatenated
// into `topics` below; this keeps each file a readable size.
import "topics/intro.js" as Intro
import "topics/guide.js" as Guide
import "topics/overview.js" as Overview
import "topics/machines.js" as Machines
import "topics/conversions.js" as Conversions
import "topics/applications.js" as Applications
import "topics/examples.js" as Examples
import "topics/architecture.js" as Architecture
import "topics/appendix.js" as Appendix

// Data for the FSM Knowledge workspace: a flat list of topics grouped by
// `category`. Each article `body` is Markdown (rendered by KnowledgePage via
// Text.MarkdownText). Example topics carry a `def` — the Σ/S/δ/s₀/F form fields
// — so "Open in Studio" can build and run them, and `exampleFiles` names the file
// each one corresponds to (in the examples/ folder); opening uses that name as the
// document's title so each example lives in exactly one window. Content only; no logic.
QtObject {
    // Example topic id -> the matching file in examples/ (basename). "Open in Studio"
    // opens the example under this name, so repeat clicks raise the one window.
    readonly property var exampleFiles: ({
        "ex-even-ones": "even_number_of_ones.json",
        "ex-ends-ab": "ends_with_ab.json",
        "ex-div3": "divisible_by_three.json",
        "ex-turnstile": "turnstile.json",
        "ex-vending": "vending_machine.json",
        "ex-tcp": "tcp_connection.json",
        "ex-keypad": "keypad_lock.json",
        "ex-nfa-ends-ab": "nfa_ends_with_ab.json",
        "ex-nfa-contains-ab": "nfa_contains_ab.json",
        "ex-nfa-eps": "nfa_eps_a_star_b_star.json",
        "ex-nfa-eps-union": "nfa_eps_all_a_or_all_b.json",
        "ex-nfa-substring-cat": "nfa_substring_cat.json",
        "ex-nfa-file-ext": "nfa_file_ext_png_jpg.json",
        "ex-nfa-second-last": "nfa_second_last_is_a.json",
        "ex-conv-third-last": "third_last_is_a.json",
        "ex-min-ends-a": "redundant_ends_with_a.json"
    })

    // Flat topic list in display order, assembled from the per-category data files.
    // Order fixes the category order in the browser (grouped by first appearance):
    // Introduction first, Appendix last.
    readonly property var topics: Intro.topics.concat(
        Guide.topics, Overview.topics, Machines.topics, Conversions.topics,
        Applications.topics, Examples.topics, Architecture.topics, Appendix.topics)
}
