#include "calculator_translator.h"

#include <string>

#include <rime/candidate.h>
#include <rime/context.h>
#include <rime/engine.h>
#include <rime/segmentation.h>
#include <rime/translation.h>

#include "calculator_expression.h"

namespace rime {
namespace calculator {

namespace {

std::string Trim(const std::string& text) {
  size_t begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return std::string();
  }
  size_t end = text.find_last_not_of(" \t\r\n");
  return text.substr(begin, end - begin + 1);
}

constexpr double kCalculatorCandidateQuality = 1e9;

void AppendCandidate(FifoTranslation* translation,
                     const std::string& type,
                     const Segment& segment,
                     const std::string& text,
                     const std::string& comment) {
  auto candidate =
      New<SimpleCandidate>(type, segment.start, segment.end, text, comment);
  candidate->set_quality(kCalculatorCandidateQuality);
  translation->Append(candidate);
}

}  // namespace

CalculatorTranslator::CalculatorTranslator(const Ticket& ticket)
    : Translator(ticket) {
  LoadCalculatorConfig(ticket, &name_space_, &config_);
}

an<Translation> CalculatorTranslator::Query(const std::string& input,
                                            const Segment& segment) {
  if (!segment.HasTag(config_.tag) || input.empty()) {
    return nullptr;
  }
  Context* ctx = engine_ ? engine_->context() : nullptr;
  const std::string mode =
      ctx ? ctx->get_property(kCalculatorModeProperty) : std::string();
  if (mode == kCalculatorModePrefix) {
    std::string expression = input;
    if (!config_.prefix.empty() && StartsWith(expression, config_.prefix)) {
      expression.erase(0, config_.prefix.size());
    }
    return TranslateFullExpression(expression, segment);
  }
  if (mode == kCalculatorModeAnywhere) {
    return TranslateAccumulator(input, segment);
  }
  return nullptr;
}

an<Translation> CalculatorTranslator::TranslateFullExpression(
    const std::string& input,
    const Segment& segment) {
  const std::string expression = Trim(input);
  if (expression.empty()) {
    return nullptr;
  }
  double value = 0.0;
  std::string error;
  if (!EvaluateVExpression(expression, &value, &error)) {
    DLOG(INFO) << "calculator: cannot evaluate '" << expression
               << "': " << error;
    return nullptr;
  }
  const std::string result = FormatNumber(value);
  auto translation = New<FifoTranslation>();
  AppendCandidate(translation.get(), config_.tag, segment, result,
                  config_.tips);
  AppendCandidate(translation.get(), config_.tag, segment,
                  expression + "=" + result, config_.tips);
  return translation;
}

an<Translation> CalculatorTranslator::TranslateAccumulator(
    const std::string& input,
    const Segment& segment) {
  AccumulatorResult parsed = ParseAccumulator(input);
  if (!parsed.valid || !parsed.complete || parsed.operator_count == 0) {
    return nullptr;
  }
  const std::string result = FormatNumber(parsed.value);
  std::string operand = parsed.last_operand;
  if (!operand.empty() && operand[0] == '-') {
    operand = "(" + operand + ")";
  }
  std::string incremental(1, parsed.last_operator);
  incremental += operand;
  incremental += "=";
  incremental += result;

  auto translation = New<FifoTranslation>();
  AppendCandidate(translation.get(), config_.tag, segment, result,
                  config_.tips);
  AppendCandidate(translation.get(), config_.tag, segment, incremental,
                  config_.tips);
  return translation;
}

}  // namespace calculator
}  // namespace rime
