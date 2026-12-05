// Generator-console FSM simulator — driver.
//
//   console_sim <script.txt>   run a script of channel:symbol tokens
//   console_sim                read tokens from stdin
//   console_sim --emit-json    print the FSM Studio document for the model
//
// A script is whitespace/newline-separated tokens; '#' starts a line comment.
// Tokens are the model's input alphabet, e.g.  usr:prepare  dev:fault
// tmr:charge_done  flag:pace_on . See console_model.hpp / README.md.

#include "console_model.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

// Tokenise a stream: drop '#'..EOL comments, split the rest on whitespace.
std::vector<std::string> readTokens(std::istream& in)
{
    std::vector<std::string> toks;
    std::string line;
    while (std::getline(in, line)) {
        const auto hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        std::istringstream ls(line);
        std::string t;
        while (ls >> t) toks.push_back(t);
    }
    return toks;
}

}  // namespace

int main(int argc, char** argv)
{
    std::vector<std::string> args(argv + 1, argv + argc);

    if (!args.empty() && args[0] == "--emit-json") {
        console_sim::ConsoleModel model([](const std::string&) {});
        model.emitStudioJson(std::cout);
        return 0;
    }

    std::vector<std::string> tokens;
    std::string scriptName = "<stdin>";
    if (!args.empty()) {
        scriptName = args[0];
        std::ifstream f(scriptName);
        if (!f) {
            std::cerr << "error: cannot open script '" << scriptName << "'\n";
            return 2;
        }
        tokens = readTokens(f);
    } else {
        tokens = readTokens(std::cin);
    }

    std::cout << "=== generator-console simulation (" << scriptName << ") ===\n";
    console_sim::ConsoleModel model([](const std::string& line) { std::cout << line << "\n"; });
    std::cout << "start: " << model.current() << "\n";
    for (const std::string& tok : tokens) {
        std::cout << "[in] " << tok << "\n";
        model.apply(tok);
    }
    std::cout << "---\n";
    std::cout << "final: " << model.current() << (model.accepted() ? "  (accepting)" : "") << "\n";
    return 0;
}
