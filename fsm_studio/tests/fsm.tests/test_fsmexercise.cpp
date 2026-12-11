// Module-native unit tests for fsmexercise::generate (random practice-exercise
// generator). Ported from the QtTest suite tst_fsmexercise.cpp to CppUnitTest +
// `import fsm.*`; no Qt.
//
// SKIPPED relative to the Qt original: referencesAreCorrect_data /
// referencesAreCorrect. Those drove an independent membership oracle off the
// exercise's structured parameters (the Qt Exercise.params QVariantMap). The
// de-Qt'd core fsmexercise::Exercise (fsm.exercise) deliberately drops that map —
// its own doc comment says "the QML-facing structured-parameter map (QVariantMap
// params) ... is NOT part of this core value: the view-model rebuilds it". With no
// params exposed, the independent oracle (and the fsmregex-based language check it
// fed) cannot be reconstructed from the public struct, so those two methods have no
// faithful port. (They also relied on QTest's data-driven QFETCH tables, which
// CppUnitTest has no equivalent for.) The helpers that served only that path
// (accepts/epsClose/wordsUpTo/oracle/sigmaOf/referenceMatchesOracle, and the
// fsm.definition/fsm.derivation/fsm.regex imports) were dropped with it.
#include "ModuleTestSupport.h"

#include <cstdint>
#include <string>

import fsm.exercise;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace fsm_domain_tests {

TEST_CLASS(FsmExerciseTests) {
 public:
    TEST_METHOD(FieldsArePopulated) {
        for (int seed = 0; seed < 100; ++seed) {
            const fsmexercise::Exercise e = fsmexercise::generate("any", std::uint32_t(seed));
            Assert::IsFalse(e.title.empty());
            Assert::IsFalse(e.prompt.empty());
            Assert::IsFalse(e.reference.empty());
            Assert::IsFalse(e.symbols.empty());
            Assert::IsFalse(e.hints.empty());
            Assert::IsTrue(e.level == "easy" || e.level == "medium" || e.level == "hard");
        }
    }

    TEST_METHOD(LevelIsRespected) {
        for (int seed = 0; seed < 60; ++seed) {
            Assert::AreEqual(std::string("easy"),
                             fsmexercise::generate("easy", std::uint32_t(seed)).level);
            Assert::AreEqual(std::string("medium"),
                             fsmexercise::generate("medium", std::uint32_t(seed)).level);
            Assert::AreEqual(std::string("hard"),
                             fsmexercise::generate("hard", std::uint32_t(seed)).level);
        }
    }

    TEST_METHOD(DeterministicFromSeed) {
        const fsmexercise::Exercise a = fsmexercise::generate("any", 12345u);
        const fsmexercise::Exercise b = fsmexercise::generate("any", 12345u);
        Assert::AreEqual(a.reference, b.reference);
        Assert::AreEqual(a.prompt, b.prompt);
    }
};

}  // namespace fsm_domain_tests
