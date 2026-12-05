#ifndef RIME_CALCULATOR_CALCULATOR_SEGMENTOR_H_
#define RIME_CALCULATOR_CALCULATOR_SEGMENTOR_H_

#include <string>

#include <rime/segmentor.h>

#include "calculator_config.h"

namespace rime {
namespace calculator {

class CalculatorSegmentor : public Segmentor {
 public:
  explicit CalculatorSegmentor(const Ticket& ticket);
  bool Proceed(Segmentation* segmentation) override;

 private:
  CalculatorConfig config_;
  std::string name_space_;
};

}  // namespace calculator
}  // namespace rime

#endif  // RIME_CALCULATOR_CALCULATOR_SEGMENTOR_H_
