#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of fsmtext.ixx (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. fsmtext.ixx is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif


#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

// Small std-only string helpers that replace the handful of QString/QStringList
// conveniences the de-Qt'd FSM core used (split / join / trim / case-fold /
// membership). Formatting is NOT here: `QString::arg` maps directly onto
// std::format at the call site. All functions are header-only (inline) because
// the generated twin (FsmText.h) is #included by several Qt translation units.
//
// Strings are UTF-8. The trim/case helpers scan bytes: UTF-8 continuation and
// lead bytes are all >= 0x80, which std::isspace/std::tolower never touch, so a
// byte-wise pass is correct for ASCII whitespace trimming and the ASCII-only
// case-folding the core needs (matching ε spellings: eps/epsilon/lambda).
namespace fsmtext {

// Trim leading/trailing ASCII whitespace.
inline std::string trim(std::string_view s) {
  const auto isWs = [](unsigned char c) { return std::isspace(c) != 0; };
  std::size_t b = 0, e = s.size();
  while (b < e && isWs(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && isWs(static_cast<unsigned char>(s[e - 1]))) --e;
  return std::string(s.substr(b, e - b));
}

// ASCII-lowercase a copy.
inline std::string toLower(std::string_view s) {
  std::string out(s);
  std::ranges::transform(out, out.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return out;
}

inline bool startsWith(std::string_view s, std::string_view prefix) {
  return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

inline bool endsWith(std::string_view s, std::string_view suffix) {
  return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

// Substring test (QString::contains).
inline bool contains(std::string_view s, std::string_view sub) {
  return s.find(sub) != std::string_view::npos;
}

// Membership test for a list of tokens (QStringList::contains).
inline bool contains(const std::vector<std::string>& v, std::string_view x) {
  return std::ranges::find(v, x) != v.end();
}

// Split on any character in `delims`. When `trimParts` is set, each token is
// trimmed; when `skipEmpty` is set, empty tokens (after trimming) are dropped.
// With both false the result has (count(delims)+1) tokens, preserving blanks so
// a caller can keep line numbers stable.
inline std::vector<std::string> split(std::string_view s, std::string_view delims,
                                      bool trimParts = false, bool skipEmpty = false) {
  std::vector<std::string> out;
  std::size_t start = 0;
  const auto flush = [&](std::size_t end) {
    std::string part(s.substr(start, end - start));
    if (trimParts) part = trim(part);
    if (!(skipEmpty && part.empty())) out.push_back(std::move(part));
  };
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (delims.find(s[i]) != std::string_view::npos) {
      flush(i);
      start = i + 1;
    }
  }
  flush(s.size());
  return out;
}

// Join tokens with a separator (QStringList::join).
inline std::string join(const std::vector<std::string>& parts, std::string_view sep) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    if (i) out += sep;
    out += parts[i];
  }
  return out;
}

}  // namespace fsmtext
