#include "calculator_expression.h"

#include <cctype>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>

#include <exprtk.hpp>

namespace rime {
namespace calculator {

namespace {

constexpr size_t kMaxVExpressionLength = 256;

std::string Trim(const std::string& text) {
  size_t begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return std::string();
  }
  size_t end = text.find_last_not_of(" \t\r\n");
  return text.substr(begin, end - begin + 1);
}

std::string ToLowerAscii(const std::string& text) {
  std::string result = text;
  for (char& ch : result) {
    if (ch >= 'A' && ch <= 'Z') {
      ch = static_cast<char>(ch - 'A' + 'a');
    }
  }
  return result;
}

bool IsVModeAllowedCharImpl(char ch) {
  unsigned char c = static_cast<unsigned char>(ch);
  if (std::isalnum(c) || ch == '_' || ch == ' ' || ch == '\t') {
    return true;
  }
  switch (ch) {
    case '+':
    case '-':
    case '*':
    case '/':
    case '%':
    case '^':
    case '(':
    case ')':
    case ',':
    case '.':
    case '<':
    case '>':
    case '=':
    case '!':
    case '&':
    case '|':
    case '~':
    case '?':
    case ':':
      return true;
    default:
      return false;
  }
}

bool IsBannedToken(const std::string& token) {
  static const char* kBannedTokens[] = {
      "var",     "const",  "let",      "while",  "for",    "repeat",
      "until",   "break",  "continue", "return", "switch", "case",
      "default", "assert", "import",   "class",  "struct", "function",
      "lambda",  "typeof", "sizeof",   "new",    "delete", "else"};
  for (const char* banned : kBannedTokens) {
    if (token == banned) {
      return true;
    }
  }
  return false;
}

bool ValidateVExpressionSyntax(const std::string& expression,
                               std::string* error) {
  if (expression.size() > kMaxVExpressionLength) {
    if (error) {
      *error = "expression too long";
    }
    return false;
  }
  for (char ch : expression) {
    if (!IsVModeAllowedCharImpl(ch)) {
      if (error) {
        *error = std::string("unsupported character: ") + ch;
      }
      return false;
    }
  }

  static const char* kAssignmentOps[] = {
      ":=", "+=", "-=", "*=", "/=", "%=", "^=", "&=", "|=", "<<=", ">>="};
  for (const char* op : kAssignmentOps) {
    if (expression.find(op) != std::string::npos) {
      if (error) {
        *error = "assignment is not allowed";
      }
      return false;
    }
  }

  // Reject statement/control-flow/declaration keywords. Identifiers are
  // examined as whole tokens so function names such as "format" are safe.
  for (size_t i = 0; i < expression.size();) {
    unsigned char c = static_cast<unsigned char>(expression[i]);
    if (std::isalpha(c) || expression[i] == '_') {
      size_t start = i++;
      while (i < expression.size()) {
        unsigned char d = static_cast<unsigned char>(expression[i]);
        if (std::isalnum(d) || expression[i] == '_') {
          ++i;
        } else {
          break;
        }
      }
      std::string token = ToLowerAscii(expression.substr(start, i - start));
      if (IsBannedToken(token)) {
        if (error) {
          *error = "syntax is not allowed: " + token;
        }
        return false;
      }
    } else {
      ++i;
    }
  }
  return true;
}

exprtk::parser<double>& Parser() {
  thread_local exprtk::parser<double> parser;
  return parser;
}

void ApplyOperator(double* lhs, char op, double rhs) {
  switch (op) {
    case '+':
      *lhs += rhs;
      break;
    case '-':
      *lhs -= rhs;
      break;
    case '*':
      *lhs *= rhs;
      break;
    case '/':
      *lhs /= rhs;
      break;
    case '%':
      *lhs = std::fmod(*lhs, rhs);
      break;
    case '^':
      *lhs = std::pow(*lhs, rhs);
      break;
    default:
      break;
  }
}

}  // namespace

bool EvaluateVExpression(const std::string& expression,
                         double* value,
                         std::string* error) {
  if (!value) {
    return false;
  }
  std::string trimmed = Trim(expression);
  if (trimmed.empty()) {
    if (error) {
      *error = "empty expression";
    }
    return false;
  }
  if (!ValidateVExpressionSyntax(trimmed, error)) {
    return false;
  }

  exprtk::symbol_table<double> symbol_table;
  symbol_table.add_constants();
  exprtk::expression<double> expr;
  expr.register_symbol_table(symbol_table);

  exprtk::parser<double>& parser = Parser();
  parser.settings().set_max_stack_depth(200);
  parser.settings().set_max_node_depth(200);
  if (!parser.compile(trimmed, expr)) {
    if (error) {
      *error = parser.error();
    }
    return false;
  }
  *value = expr.value();
  return true;
}

namespace {

AccumulatorResult ParseAccumulatorImpl(const std::string& input,
                                       bool has_base,
                                       double base) {
  AccumulatorResult result;
  const size_t n = input.size();
  size_t pos = 0;
  std::string term_text;
  double term_value = 0.0;

  auto parse_term = [&](size_t* p, std::string* text, double* value) -> bool {
    size_t start = *p;
    if (*p < n && (input[*p] == '-' || input[*p] == '+')) {
      ++*p;
    }
    bool has_digit = false;
    bool has_dot = false;
    while (*p < n) {
      char ch = input[*p];
      if (ch >= '0' && ch <= '9') {
        has_digit = true;
        ++*p;
      } else if (ch == '.' && !has_dot) {
        has_dot = true;
        ++*p;
      } else {
        break;
      }
    }
    if (!has_digit) {
      *p = start;
      return false;
    }
    *text = input.substr(start, *p - start);
    size_t index = 0;
    bool negative = false;
    if (index < text->size() &&
        ((*text)[index] == '-' || (*text)[index] == '+')) {
      negative = ((*text)[index] == '-');
      ++index;
    }
    double integer_part = 0.0;
    double fraction_part = 0.0;
    double fraction_scale = 1.0;
    bool after_dot = false;
    for (; index < text->size(); ++index) {
      char digit = (*text)[index];
      if (digit == '.') {
        after_dot = true;
        continue;
      }
      int digit_value = digit - '0';
      if (after_dot) {
        fraction_scale /= 10.0;
        fraction_part += digit_value * fraction_scale;
      } else {
        integer_part = integer_part * 10.0 + digit_value;
      }
    }
    *value = integer_part + fraction_part;
    if (negative) {
      *value = -*value;
    }
    return true;
  };

  if (has_base) {
    result.valid = true;
    result.value = base;
  } else {
    if (n == 0) {
      return result;
    }
    if (!parse_term(&pos, &term_text, &term_value)) {
      return result;
    }
    result.valid = true;
    result.value = term_value;
    if (pos == n) {
      result.complete = true;
      return result;
    }
  }

  while (pos < n) {
    if (!IsAnywhereOperator(input[pos])) {
      result.valid = false;
      return result;
    }
    char op = input[pos++];
    if (pos == n) {
      result.complete = false;
      result.last_operator = op;
      result.last_operand.clear();
      return result;
    }
    if (!parse_term(&pos, &term_text, &term_value)) {
      result.complete = false;
      result.last_operator = op;
      result.last_operand.clear();
      return result;
    }
    ApplyOperator(&result.value, op, term_value);
    ++result.operator_count;
    result.last_operator = op;
    result.last_operand = term_text;
    if (pos == n) {
      result.complete = true;
      return result;
    }
  }
  result.complete = true;
  return result;
}

}  // namespace

AccumulatorResult ParseAccumulator(const std::string& input) {
  return ParseAccumulatorImpl(input, false, 0.0);
}

AccumulatorResult ParseAccumulatorWithBase(double base,
                                           const std::string& input) {
  return ParseAccumulatorImpl(input, true, base);
}

std::string FormatNumber(double value) {
  if (std::isnan(value)) {
    return "NaN";
  }
  if (std::isinf(value)) {
    return value > 0 ? "\xE2\x88\x9E" : "-\xE2\x88\x9E";  // ∞ / -∞
  }
  std::ostringstream oss;
  oss << std::setprecision(15) << std::defaultfloat << value;
  std::string text = oss.str();
  if (text.find('e') == std::string::npos &&
      text.find('E') == std::string::npos) {
    size_t dot = text.find('.');
    if (dot != std::string::npos) {
      while (!text.empty() && text.back() == '0') {
        text.pop_back();
      }
      if (!text.empty() && text.back() == '.') {
        text.pop_back();
      }
    }
  }
  if (text.empty() || text == "-0") {
    return "0";
  }
  return text;
}

std::string FormatNumberForExpression(double value) {
  if (!std::isfinite(value)) {
    return std::string();
  }
  std::ostringstream oss;
  oss << std::setprecision(std::numeric_limits<double>::max_digits10)
      << std::defaultfloat << value;
  std::string text = oss.str();
  if (text == "-0") {
    return "0";
  }
  return text;
}

bool IsVModeAllowedChar(char ch) {
  return IsVModeAllowedCharImpl(ch) && ch != ' ' && ch != '\t';
}

bool IsAnywhereOperator(char ch) {
  return ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '%' ||
         ch == '^';
}

}  // namespace calculator
}  // namespace rime
