#ifndef RIME_CALCULATOR_CALCULATOR_PROCESSOR_H_
#define RIME_CALCULATOR_CALCULATOR_PROCESSOR_H_

#include <chrono>
#include <string>

#include <rime/common.h>
#include <rime/processor.h>

#include "calculator_config.h"

namespace rime {

class Context;
class KeyEvent;

namespace calculator {

class CalculatorProcessor : public Processor {
 public:
  explicit CalculatorProcessor(const Ticket& ticket);
  ~CalculatorProcessor() override;

  ProcessResult ProcessKeyEvent(const KeyEvent& key_event) override;

 private:
  enum class Mode {
    kIdle,
    kPrefixPending,
    kPrefix,
    kNumber,
    kAnywhere,
  };

  void Reset(Context* ctx);
  void SetMode(Context* ctx, Mode mode);
  void PushChar(Context* ctx, char ch);
  void UpdateTimestamp();
  bool Expired() const;
  void ExitKeepInput(Context* ctx);
  void CommitInput(Context* ctx);
  char KeyChar(const KeyEvent& key_event) const;
  bool AcceptsVModeChar(char ch) const;
  bool CanAppendDot(Context* ctx) const;
  bool ContainsOperator(const std::string& input) const;
  bool IsHelpMode(Context* ctx) const;

  ProcessResult ProcessIdle(const KeyEvent& key_event, Context* ctx);
  ProcessResult ProcessPrefixPending(const KeyEvent& key_event, Context* ctx);
  ProcessResult ProcessPrefix(const KeyEvent& key_event, Context* ctx);
  ProcessResult ProcessNumber(const KeyEvent& key_event, Context* ctx);
  ProcessResult ProcessAnywhere(const KeyEvent& key_event, Context* ctx);

  CalculatorConfig config_;
  std::string name_space_;
  Mode mode_ = Mode::kIdle;
  size_t prefix_progress_ = 0;
  std::chrono::steady_clock::time_point last_activity_;
  connection commit_connection_;
  connection abort_connection_;
  connection select_connection_;
};

}  // namespace calculator
}  // namespace rime

#endif  // RIME_CALCULATOR_CALCULATOR_PROCESSOR_H_
