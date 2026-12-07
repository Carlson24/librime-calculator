#ifndef RIME_CALCULATOR_CALCULATOR_HELP_H_
#define RIME_CALCULATOR_CALCULATOR_HELP_H_

#include <string>
#include <vector>

namespace rime {
namespace calculator {

struct HelpEntry {
  std::string name;
  std::string usage;
  std::string description;
};

// Help entries for the scalar functions supported by the V mode.
const std::vector<HelpEntry>& BuiltinHelpEntries();

// Case-insensitive lookup by function name.
const HelpEntry* FindHelpEntry(const std::string& name);

// Recognizes "help", "help()", "help(name)" and "help name".
bool ParseHelpRequest(const std::string& expression,
                      std::string* query,
                      bool* list_all);

// Finds the first empty function call such as "sin()", "sin( )" or an
// embedded "max()" inside a larger expression.
bool FindEmptyFunctionCall(const std::string& expression, std::string* name);

// Recognizes an expression that is exactly a function name, such as "sin", so
// that the help text appears without typing the parentheses. Known constants
// are excluded because they are valid expressions on their own.
bool ParseBareFunctionHelp(const std::string& expression, std::string* name);

// Explanation for names that ExprTk knows but the V mode does not support,
// or common non-function names such as constants.
const char* UnsupportedHelpReason(const std::string& name);

std::string ToLowerAscii(const std::string& text);

}  // namespace calculator
}  // namespace rime

#endif  // RIME_CALCULATOR_CALCULATOR_HELP_H_
