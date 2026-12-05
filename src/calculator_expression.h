#ifndef RIME_CALCULATOR_CALCULATOR_EXPRESSION_H_
#define RIME_CALCULATOR_CALCULATOR_EXPRESSION_H_

#include <string>

namespace rime {
namespace calculator {

struct AccumulatorResult {
  // The input is a syntactically valid number/operator sequence, even if it
  // currently ends with an operator (incomplete term).
  bool valid = false;
  // The input ends with a complete number and contains at least one operator.
  bool complete = false;
  int operator_count = 0;
  double value = 0.0;
  char last_operator = 0;
  std::string last_operand;
};

// Evaluates a V-mode expression through ExprTk. Statements, loops,
// assignments, variable declarations, strings and vector literals are
// rejected before ExprTk sees the expression.
bool EvaluateVExpression(const std::string& expression,
                         double* value,
                         std::string* error);

// Parses the anywhere-mode accumulator input. Evaluation is strictly
// left-to-right: every operator folds the previous result.
AccumulatorResult ParseAccumulator(const std::string& input);

// Parses an anywhere-mode input that continues from an already committed
// base value. The input normally starts with an operator, e.g. "+45".
AccumulatorResult ParseAccumulatorWithBase(double base,
                                           const std::string& input);

std::string FormatNumber(double value);

// Full-precision representation used when storing a base value in a context
// property for the translator.
std::string FormatNumberForExpression(double value);

bool IsVModeAllowedChar(char ch);
bool IsAnywhereOperator(char ch);

}  // namespace calculator
}  // namespace rime

#endif  // RIME_CALCULATOR_CALCULATOR_EXPRESSION_H_
