#include "calculator_translator.h"

#include <cstdlib>
#include <string>

#include <rime/candidate.h>
#include <rime/context.h>
#include <rime/engine.h>
#include <rime/segmentation.h>
#include <rime/translation.h>

#include "calculator_expression.h"
#include "calculator_help.h"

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
constexpr char kHelpCandidateType[] = "calculator_help";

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

void AppendHelpCandidate(FifoTranslation* translation,
                         const Segment& segment,
                         const std::string& text,
                         const std::string& description) {
  AppendCandidate(translation, kHelpCandidateType, segment, text, description);
}

an<Translation> BuildHelpTranslation(const std::string& expression,
                                     const Segment& segment) {
  std::string query;
  bool list_all = false;
  if (ParseHelpRequest(expression, &query, &list_all)) {
    auto translation = New<FifoTranslation>();
    if (list_all) {
      for (const HelpEntry& entry : BuiltinHelpEntries()) {
        AppendHelpCandidate(translation.get(), segment, entry.usage,
                            entry.description);
      }
    } else if (const HelpEntry* entry = FindHelpEntry(query)) {
      AppendHelpCandidate(translation.get(), segment, entry->usage,
                          entry->description);
    } else {
      const char* reason = UnsupportedHelpReason(query);
      AppendHelpCandidate(
          translation.get(), segment, query,
          reason ? reason : "未知函数；输入 Vhelp 查看全部函数");
    }
    return translation->size() > 0 ? an<Translation>(translation) : nullptr;
  }

  std::string function_name;
  if (FindEmptyFunctionCall(expression, &function_name) ||
      ParseBareFunctionHelp(expression, &function_name)) {
    auto translation = New<FifoTranslation>();
    if (const HelpEntry* entry = FindHelpEntry(function_name)) {
      AppendHelpCandidate(translation.get(), segment, entry->usage,
                          entry->description);
    } else {
      const char* reason = UnsupportedHelpReason(function_name);
      AppendHelpCandidate(
          translation.get(), segment, function_name,
          reason ? reason : "未知函数；输入 Vhelp 查看全部函数");
    }
    return translation;
  }
  return nullptr;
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
  if (auto help = BuildHelpTranslation(expression, segment)) {
    return help;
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
  Context* ctx = engine_ ? engine_->context() : nullptr;
  const std::string base_text =
      ctx ? ctx->get_property(kCalculatorBaseProperty) : std::string();
  if (base_text.empty()) {
    return nullptr;
  }
  char* end = nullptr;
  const double base = std::strtod(base_text.c_str(), &end);
  if (!end || *end != '\0') {
    return nullptr;
  }

  AccumulatorResult parsed = ParseAccumulatorWithBase(base, input);
  if (!parsed.valid || !parsed.complete || parsed.operator_count == 0) {
    return nullptr;
  }
  const std::string result = FormatNumber(parsed.value);

  auto translation = New<FifoTranslation>();
  // The equation candidate keeps the full expression so the selected text
  // documents the calculation and can seed the next one. The bare result is
  // offered second for when only the number is wanted.
  AppendCandidate(translation.get(), config_.tag, segment, input + "=" + result,
                  config_.tips);
  AppendCandidate(translation.get(), config_.tag, segment, result,
                  config_.tips);
  return translation;
}

}  // namespace calculator
}  // namespace rime
