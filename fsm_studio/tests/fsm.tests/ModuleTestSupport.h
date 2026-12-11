// Shared helpers for the module-native (import fsm.*) domain unit tests.
//
// These tests exercise the de-Qt'd core directly in the project that builds the
// modules, so there is no Qt here: words are std::vector<std::string>, assertions
// use CppUnitTest. Keep this header free of `import` directives — each test .cpp
// imports the modules it needs at file scope (CppUnitTest convention).
#pragma once

#include "CppUnitTest.h"

#include <string>
#include <vector>

namespace fsmtestsupport {

using Word = std::vector<std::string>;          // a single input word (symbol list)
using Words = std::vector<std::vector<std::string>>;  // a list of words

// Diagnostic-only widening (labels in tests are ASCII; a stray UTF-8 byte just
// renders as its code units in the failure message, which is acceptable here).
inline std::wstring widen(const std::string &s)
{
    return std::wstring(s.begin(), s.end());
}

inline std::wstring joinWord(const Word &w)
{
    std::wstring out = L"[";
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (i) out += L", ";
        out += L'"' + widen(w[i]) + L'"';
    }
    return out + L"]";
}

inline std::wstring joinWords(const Words &ws)
{
    std::wstring out = L"{";
    for (std::size_t i = 0; i < ws.size(); ++i) {
        if (i) out += L", ";
        out += joinWord(ws[i]);
    }
    return out + L"}";
}

// Vector-of-strings equality with a readable failure message (CppUnitTest has no
// Assert::AreEqual overload for std::vector).
inline void assertWord(const Word &expected, const Word &actual, const wchar_t *ctx = L"word")
{
    if (expected != actual) {
        const std::wstring msg = std::wstring(L"expected ") + joinWord(expected)
                                 + L" but got " + joinWord(actual) + L" (" + ctx + L")";
        Microsoft::VisualStudio::CppUnitTestFramework::Assert::Fail(msg.c_str());
    }
}

inline void assertWords(const Words &expected, const Words &actual, const wchar_t *ctx = L"words")
{
    if (expected != actual) {
        const std::wstring msg = std::wstring(L"expected ") + joinWords(expected)
                                 + L" but got " + joinWords(actual) + L" (" + ctx + L")";
        Microsoft::VisualStudio::CppUnitTestFramework::Assert::Fail(msg.c_str());
    }
}

}  // namespace fsmtestsupport
