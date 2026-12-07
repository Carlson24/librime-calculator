#ifndef RIME_CALCULATOR_CALCULATOR_CONFIG_H_
#define RIME_CALCULATOR_CALCULATOR_CONFIG_H_

#include <string>

#include <rime/common.h>

namespace rime {

class Context;
struct Ticket;

namespace calculator {

// Persisted in the context while the calculator owns the composition.
// Empty means inactive.
constexpr char kCalculatorModeProperty[] = "_calculator_mode";
constexpr char kCalculatorBaseProperty[] = "_calculator_base";
constexpr char kCalculatorModePrefix[] = "prefix";
constexpr char kCalculatorModeAnywhere[] = "anywhere";
constexpr char kCalculatorModePrefixPending[] = "prefix_pending";

struct CalculatorConfig {
  std::string prefix = "V";
  std::string tag = "calculator";
  // 〔计算器〕
  std::string tips =
      "\xE3\x80\x94\xE8\xAE\xA1\xE7\xAE\x97\xE5\x99\xA8\xE3\x80\x95";
  double timeout_seconds = 5.0;
  bool is_t9_mode = false;
  bool anywhere = true;
};

std::string DefaultCalculatorNamespace(const Ticket& ticket);

void LoadCalculatorConfig(const Ticket& ticket,
                          std::string* name_space,
                          CalculatorConfig* config);

bool StartsWith(const std::string& text, const std::string& prefix);
bool IsAsciiMode(Context* ctx);

}  // namespace calculator
}  // namespace rime

#endif  // RIME_CALCULATOR_CALCULATOR_CONFIG_H_
