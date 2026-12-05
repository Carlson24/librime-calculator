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
    kAnywhere,
  };

  void Reset(Context* ctx);
  void OnCommit(Context* ctx);
  void OnSelect(Context* ctx);
  void SetMode(Context* ctx, Mode mode);
  void PushChar(Context* ctx, char ch);
  void UpdateTimestamp();
  bool Expired() const;
  void ExitKeepInput(Context* ctx);
  void CommitInput(Context* ctx);
  void CommitDirect(const std::string& text);
  void ClearRecentNumber();
  void PopRecentNumber();
  bool RecentNumberExpired() const;
  bool CanAppendRecentDot() const;
  void SetBase(Context* ctx, const std::string& base);
  void ClearBase(Context* ctx);
  bool CompleteAnywhereInput(Context* ctx) const;
  void CommitRawAndReset(Context* ctx);
  void CommitRawAndStart(Context* ctx, char op, double result);
  char KeyChar(const KeyEvent& key_event) const;
  bool AcceptsVModeChar(char ch) const;
  bool CanAppendDot(Context* ctx) const;
  bool IsHelpMode(Context* ctx) const;

  ProcessResult ProcessIdle(const KeyEvent& key_event, Context* ctx);
  ProcessResult ProcessPrefixPending(const KeyEvent& key_event, Context* ctx);
  ProcessResult ProcessPrefix(const KeyEvent& key_event, Context* ctx);
  ProcessResult ProcessAnywhere(const KeyEvent& key_event, Context* ctx);

  CalculatorConfig config_;
  std::string name_space_;
  Mode mode_ = Mode::kIdle;
  size_t prefix_progress_ = 0;
  std::string recent_number_;
  std::chrono::steady_clock::time_point last_number_time_;
  double base_value_ = 0.0;
  bool recent_seeded_ = false;
  std::chrono::steady_clock::time_point last_activity_;
  connection commit_connection_;
  connection abort_connection_;
  connection select_connection_;
};

}  // namespace calculator
}  // namespace rime

#endif  // RIME_CALCULATOR_CALCULATOR_PROCESSOR_H_
