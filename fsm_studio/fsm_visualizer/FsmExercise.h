#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

// Random practice-exercise generator on the shared regex grammar.
//
// A pure, QObject-free value producer (no QObject / QSettings) so it is
// unit-testable: each template builds a *reference regular expression* (the same
// syntax the Regex field / fsmregex use) plus a prose prompt, and the grader
// (FsmViewModel::gradeAgainstRegex) checks the learner's machine against that
// reference by language equivalence — so the generator needs only to emit a correct
// reference + a matching description. Everything is derived deterministically from a
// seed, which makes the output reproducible and testable.
namespace fsmexercise {

struct Exercise {
    QString level;      // "easy" | "medium" | "hard"
    QString kind;       // template id (e.g. "contains", "length_mod")
    QString title;      // short label
    QString prompt;     // Markdown task description
    QString reference;  // regex — the grader's source of truth
    QString symbols;    // alphabet as the Build form wants it, e.g. "a, b"
    QStringList hints;  // 1–2 hints, revealed on demand
    QVariantMap params; // structured parameters (for reproducibility / tests)
};

// Generate one exercise at `level` ("easy"/"medium"/"hard"; anything else = any
// tier) deterministically from `seed`. The returned reference is always a valid
// regex whose language is exactly the described one.
Exercise generate(const QString& level, quint32 seed);

}  // namespace fsmexercise
