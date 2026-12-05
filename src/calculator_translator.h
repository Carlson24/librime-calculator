#ifndef RIME_CALCULATOR_CALCULATOR_TRANSLATOR_H_
#define RIME_CALCULATOR_CALCULATOR_TRANSLATOR_H_

#include <string>

#include <rime/translator.h>

#include "calculator_config.h"

namespace rime {
namespace calculator {

class CalculatorTranslator : public Translator {
 public:
  explicit CalculatorTranslator(const Ticket& ticket);
  an<Translation> Query(const std::string& input,
                        const Segment& segment) override;

 private:
  an<Translation> TranslateFullExpression(const std::string& input,
                                          const Segment& segment);
  an<Translation> TranslateAccumulator(const std::string& input,
                                       const Segment& segment);

  CalculatorConfig config_;
  std::string name_space_;
};

}  // namespace calculator
}  // namespace rime

#endif  // RIME_CALCULATOR_CALCULATOR_TRANSLATOR_H_
