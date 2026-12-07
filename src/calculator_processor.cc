#include "calculator_processor.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>

#include <rime/context.h>
#include <rime/engine.h>
#include <rime/key_event.h>
#include <rime/key_table.h>

#include "calculator_expression.h"
#include "calculator_help.h"

namespace rime {
namespace calculator {

namespace {

constexpr size_t kMaxRecentNumberLength = 64;

bool IsModifierKey(int code) {
  switch (code) {
    case XK_Shift_L:
    case XK_Shift_R:
    case XK_Control_L:
    case XK_Control_R:
    case XK_Alt_L:
    case XK_Alt_R:
    case XK_Super_L:
    case XK_Super_R:
      return true;
    default:
      return false;
  }
}

bool ParseRecentNumber(const std::string& text, double* value) {
  if (text.empty() || !value) {
    return false;
  }
  char* end = nullptr;
  const double parsed = std::strtod(text.c_str(), &end);
  if (end == text.c_str() || !end || *end != '\0') {
    return false;
  }
  *value = parsed;
  return true;
}

}  // namespace

CalculatorProcessor::CalculatorProcessor(const Ticket& ticket)
    : Processor(ticket) {
  LoadCalculatorConfig(ticket, &name_space_, &config_);
  Context* ctx = engine_ ? engine_->context() : nullptr;
  if (ctx) {
    commit_connection_ =
        ctx->commit_notifier().connect([this](Context* c) { OnCommit(c); });
    abort_connection_ =
        ctx->abort_notifier().connect([this](Context* c) { Reset(c); });
    select_connection_ =
        ctx->select_notifier().connect([this](Context* c) { OnSelect(c); });
  }
}

CalculatorProcessor::~CalculatorProcessor() {
  commit_connection_.disconnect();
  abort_connection_.disconnect();
  select_connection_.disconnect();
}

ProcessResult CalculatorProcessor::ProcessKeyEvent(const KeyEvent& key_event) {
  // A select/commit pair is synchronous. Do not let the seed flag leak into a
  // later key event if no select notification was delivered.
  recent_seeded_ = false;

  if (key_event.release()) {
    return kNoop;
  }
  if (key_event.ctrl() || key_event.alt() || key_event.super()) {
    ClearRecentNumber();
    return kNoop;
  }
  Context* ctx = engine_ ? engine_->context() : nullptr;
  if (!ctx) {
    return kNoop;
  }

  if (mode_ == Mode::kAnywhere && Expired()) {
    // Timeout only leaves calculator mode. The composition is kept as raw
    // input; the current key is handed back to the normal processors.
    ExitKeepInput(ctx);
    return kNoop;
  }

  const std::string& input = ctx->input();
  if (mode_ == Mode::kPrefixPending && input.empty()) {
    Reset(ctx);
  } else if (mode_ == Mode::kPrefix && !StartsWith(input, config_.prefix)) {
    Reset(ctx);
    return kNoop;
  } else if (mode_ == Mode::kAnywhere && input.empty()) {
    Reset(ctx);
  } else if (mode_ == Mode::kAnywhere && !IsAnywhereOperator(input.front())) {
    Reset(ctx);
    return kNoop;
  }

  switch (mode_) {
    case Mode::kIdle:
      return ProcessIdle(key_event, ctx);
    case Mode::kPrefixPending:
      return ProcessPrefixPending(key_event, ctx);
    case Mode::kPrefix:
      return ProcessPrefix(key_event, ctx);
    case Mode::kAnywhere:
      return ProcessAnywhere(key_event, ctx);
  }
  return kNoop;
}

ProcessResult CalculatorProcessor::ProcessIdle(const KeyEvent& key_event,
                                               Context* ctx) {
  if (ctx->IsComposing() || IsAsciiMode(ctx)) {
    ClearRecentNumber();
    return kNoop;
  }

  const int code = key_event.keycode();
  if (code == XK_BackSpace) {
    PopRecentNumber();
    return kNoop;
  }

  char ch = KeyChar(key_event);
  if (!ch) {
    if (!IsModifierKey(code)) {
      ClearRecentNumber();
    }
    return kNoop;
  }

  if (!config_.prefix.empty()) {
    if (config_.prefix.size() == 1) {
      if (ch == config_.prefix[0]) {
        ClearRecentNumber();
        SetMode(ctx, Mode::kPrefix);
        PushChar(ctx, ch);
        return kAccepted;
      }
    } else if (ch == config_.prefix[0]) {
      ClearRecentNumber();
      SetMode(ctx, Mode::kPrefixPending);
      PushChar(ctx, ch);
      prefix_progress_ = 1;
      return kAccepted;
    }
  }

  if (!config_.anywhere || config_.is_t9_mode) {
    ClearRecentNumber();
    return kNoop;
  }

  if (ch >= '0' && ch <= '9') {
    if (recent_number_.size() < kMaxRecentNumberLength) {
      recent_number_.push_back(ch);
    } else {
      recent_number_.clear();
    }
    last_number_time_ = std::chrono::steady_clock::now();
    CommitDirect(std::string(1, ch));
    return kAccepted;
  }

  if (ch == '.') {
    if (CanAppendRecentDot()) {
      recent_number_.push_back('.');
      last_number_time_ = std::chrono::steady_clock::now();
      CommitDirect(".");
      return kAccepted;
    }
    ClearRecentNumber();
    return kNoop;
  }

  // A leading minus is committed normally but remembered as the sign of the
  // upcoming number, so "-5+3" calculates from -5.
  if (ch == '-' && recent_number_.empty()) {
    recent_number_ = "-";
    last_number_time_ = std::chrono::steady_clock::now();
    return kNoop;
  }

  if (IsAnywhereOperator(ch)) {
    if (!recent_number_.empty() && !RecentNumberExpired()) {
      double recent_value = 0.0;
      if (ParseRecentNumber(recent_number_, &recent_value)) {
        base_value_ = recent_value;
        SetBase(ctx, recent_number_);
        ClearRecentNumber();
        SetMode(ctx, Mode::kAnywhere);
        UpdateTimestamp();
        PushChar(ctx, ch);
        return kAccepted;
      }
    }
    ClearRecentNumber();
    return kNoop;
  }

  ClearRecentNumber();
  return kNoop;
}

ProcessResult CalculatorProcessor::ProcessPrefixPending(
    const KeyEvent& key_event,
    Context* ctx) {
  int code = key_event.keycode();
  if (code == XK_Escape) {
    ctx->Clear();
    Reset(ctx);
    return kAccepted;
  }
  if (code == XK_BackSpace) {
    if (ctx->input().empty()) {
      Reset(ctx);
      return kAccepted;
    }
    ctx->PopInput(1);
    if (prefix_progress_ > 0) {
      --prefix_progress_;
    }
    if (prefix_progress_ == 0) {
      SetMode(ctx, Mode::kIdle);
    }
    return kAccepted;
  }

  char ch = KeyChar(key_event);
  if (!ch) {
    return kNoop;
  }
  if (prefix_progress_ < config_.prefix.size() &&
      ch == config_.prefix[prefix_progress_]) {
    if (prefix_progress_ + 1 == config_.prefix.size()) {
      SetMode(ctx, Mode::kPrefix);
      PushChar(ctx, ch);
      prefix_progress_ = config_.prefix.size();
    } else {
      PushChar(ctx, ch);
      ++prefix_progress_;
    }
    return kAccepted;
  }

  // The typed characters no longer look like the configured prefix. Commit
  // the partial prefix as raw text and let the normal processors handle the
  // current key.
  CommitInput(ctx);
  return kNoop;
}

ProcessResult CalculatorProcessor::ProcessPrefix(const KeyEvent& key_event,
                                                 Context* ctx) {
  int code = key_event.keycode();
  if (code == XK_Escape) {
    ctx->Clear();
    Reset(ctx);
    return kAccepted;
  }
  if (code == XK_BackSpace) {
    if (ctx->input().size() <= config_.prefix.size()) {
      ctx->Clear();
      Reset(ctx);
    } else {
      ctx->PopInput(1);
    }
    return kAccepted;
  }

  if (IsHelpMode(ctx) && ctx->HasMenu()) {
    // While browsing the help list, common paging keys should page instead of
    // being appended to the "Vhelp" expression.
    if (code == XK_minus || code == XK_comma) {
      if (engine_) {
        engine_->ProcessSyntheticKey(KeyEvent(XK_Page_Up, 0));
      }
      return kAccepted;
    }
    if (code == XK_equal || code == XK_period) {
      if (engine_) {
        engine_->ProcessSyntheticKey(KeyEvent(XK_Page_Down, 0));
      }
      return kAccepted;
    }
    // Let the selector handle digit selection for the visible help menu.
    if ((code >= XK_0 && code <= XK_9) ||
        (code >= XK_KP_0 && code <= XK_KP_9)) {
      return kNoop;
    }
  }

  char ch = KeyChar(key_event);
  if (!ch || ch == ' ') {
    // Space, Enter, navigation keys and other non-printable keys are left to
    // the editor so the selected candidate can be confirmed normally.
    return kNoop;
  }
  if (AcceptsVModeChar(ch)) {
    PushChar(ctx, ch);
    return kAccepted;
  }

  // A printable character outside the V-mode grammar ends the calculation
  // and is then processed normally by the following processors.
  CommitInput(ctx);
  return kNoop;
}

ProcessResult CalculatorProcessor::ProcessAnywhere(const KeyEvent& key_event,
                                                   Context* ctx) {
  int code = key_event.keycode();
  if (code == XK_Escape) {
    ctx->Clear();
    Reset(ctx);
    return kAccepted;
  }
  if (code == XK_BackSpace) {
    if (ctx->input().empty()) {
      Reset(ctx);
      return kAccepted;
    }
    ctx->PopInput(1);
    if (ctx->input().empty()) {
      Reset(ctx);
    } else {
      UpdateTimestamp();
    }
    return kAccepted;
  }

  char ch = KeyChar(key_event);
  if (!ch || ch == ' ') {
    return kNoop;
  }
  if (ch >= '0' && ch <= '9') {
    PushChar(ctx, ch);
    UpdateTimestamp();
    return kAccepted;
  }
  if (ch == '.') {
    if (CanAppendDot(ctx)) {
      PushChar(ctx, ch);
      UpdateTimestamp();
    }
    return kAccepted;
  }
  if (IsAnywhereOperator(ch)) {
    const std::string& input = ctx->input();
    if (!input.empty() && IsAnywhereOperator(input.back())) {
      char last = input.back();
      if (ch == '-' &&
          (last == '*' || last == '/' || last == '%' || last == '^')) {
        // Allow a negative operand after a multiplicative operator.
        PushChar(ctx, ch);
      } else {
        // Consecutive operators replace the previous one.
        std::string updated =
            input.substr(0, input.size() - 1) + std::string(1, ch);
        ctx->set_input(updated);
      }
      UpdateTimestamp();
      return kAccepted;
    }

    AccumulatorResult parsed = ParseAccumulatorWithBase(base_value_, input);
    if (parsed.valid && parsed.complete && parsed.operator_count > 0) {
      if (std::isfinite(parsed.value)) {
        CommitRawAndStart(ctx, ch, parsed.value);
        return kAccepted;
      }
      // Do not carry inf/nan into the next term.
      CommitRawAndReset(ctx);
      return kNoop;
    }

    PushChar(ctx, ch);
    UpdateTimestamp();
    return kAccepted;
  }

  // A printable character outside the basic calculator grammar ends the
  // calculation. Commit the raw expression if it is complete, then let the
  // normal processors handle the key.
  if (CompleteAnywhereInput(ctx) && engine_) {
    engine_->CommitText(ctx->input());
  }
  ctx->Clear();
  Reset(ctx);
  return kNoop;
}

void CalculatorProcessor::OnCommit(Context* ctx) {
  std::string resume;
  if (ctx && mode_ == Mode::kAnywhere) {
    const std::string commit_text = ctx->GetCommitText();
    // Only the equation candidate ("+45=70") resumes the calculation. The
    // bare result candidate ("70") has no '=' and simply ends the chain.
    if (commit_text.find('=') != std::string::npos) {
      AccumulatorResult parsed =
          ParseAccumulatorWithBase(base_value_, ctx->input());
      if (parsed.valid && parsed.complete && parsed.operator_count > 0 &&
          std::isfinite(parsed.value)) {
        resume = FormatNumberForExpression(parsed.value);
      }
    }
  }
  Reset(ctx);
  if (!resume.empty()) {
    recent_number_ = resume;
    last_number_time_ = std::chrono::steady_clock::now();
    recent_seeded_ = true;
  }
}

void CalculatorProcessor::OnSelect(Context* ctx) {
  if (recent_seeded_) {
    // OnCommit has already reset the calculator mode and seeded the result of
    // the selected equation. Keep that result so the next operator continues
    // from it. The flag is cleared at the next key event or by Reset.
    return;
  }
  Reset(ctx);
}

void CalculatorProcessor::Reset(Context* ctx) {
  mode_ = Mode::kIdle;
  prefix_progress_ = 0;
  base_value_ = 0.0;
  recent_seeded_ = false;
  ClearRecentNumber();
  ClearBase(ctx);
  if (ctx && !ctx->get_property(kCalculatorModeProperty).empty()) {
    ctx->set_property(kCalculatorModeProperty, "");
  }
}

void CalculatorProcessor::SetMode(Context* ctx, Mode mode) {
  mode_ = mode;
  if (!ctx) {
    return;
  }
  std::string value;
  if (mode == Mode::kPrefix) {
    value = kCalculatorModePrefix;
  } else if (mode == Mode::kAnywhere) {
    value = kCalculatorModeAnywhere;
  } else if (mode == Mode::kPrefixPending) {
    value = kCalculatorModePrefixPending;
  }
  if (ctx->get_property(kCalculatorModeProperty) != value) {
    ctx->set_property(kCalculatorModeProperty, value);
  }
}

void CalculatorProcessor::PushChar(Context* ctx, char ch) {
  if (ctx) {
    ctx->PushInput(ch);
  }
}

void CalculatorProcessor::UpdateTimestamp() {
  last_activity_ = std::chrono::steady_clock::now();
}

bool CalculatorProcessor::Expired() const {
  if (config_.timeout_seconds <= 0.0 || mode_ != Mode::kAnywhere) {
    return false;
  }
  const auto elapsed = std::chrono::duration<double>(
                           std::chrono::steady_clock::now() - last_activity_)
                           .count();
  return elapsed > config_.timeout_seconds;
}

void CalculatorProcessor::ExitKeepInput(Context* ctx) {
  SetMode(ctx, Mode::kIdle);
  prefix_progress_ = 0;
  base_value_ = 0.0;
  ClearBase(ctx);
  ClearRecentNumber();
  if (ctx && ctx->IsComposing()) {
    // Re-run segmentation without the calculator tag. The composition is
    // cleared first because re-segmenting the same input would otherwise keep
    // the old calculator segment and its candidates.
    const std::string input = ctx->input();
    ctx->set_composition(Composition());
    ctx->set_input(input);
  }
}

void CalculatorProcessor::CommitInput(Context* ctx) {
  if (ctx && ctx->IsComposing()) {
    ctx->Commit();
  } else {
    Reset(ctx);
  }
}

void CalculatorProcessor::CommitDirect(const std::string& text) {
  if (engine_) {
    engine_->CommitText(text);
  }
}

void CalculatorProcessor::ClearRecentNumber() {
  recent_number_.clear();
}

void CalculatorProcessor::PopRecentNumber() {
  if (!recent_number_.empty()) {
    recent_number_.pop_back();
    last_number_time_ = std::chrono::steady_clock::now();
  }
}

bool CalculatorProcessor::RecentNumberExpired() const {
  if (config_.timeout_seconds <= 0.0 || recent_number_.empty()) {
    return false;
  }
  const auto elapsed = std::chrono::duration<double>(
                           std::chrono::steady_clock::now() - last_number_time_)
                           .count();
  return elapsed > config_.timeout_seconds;
}

bool CalculatorProcessor::CanAppendRecentDot() const {
  return !recent_number_.empty() &&
         recent_number_.find('.') == std::string::npos &&
         !RecentNumberExpired();
}

void CalculatorProcessor::SetBase(Context* ctx, const std::string& base) {
  if (ctx) {
    ctx->set_property(kCalculatorBaseProperty, base);
  }
}

void CalculatorProcessor::ClearBase(Context* ctx) {
  if (ctx && !ctx->get_property(kCalculatorBaseProperty).empty()) {
    ctx->set_property(kCalculatorBaseProperty, "");
  }
}

bool CalculatorProcessor::CompleteAnywhereInput(Context* ctx) const {
  if (!ctx) {
    return false;
  }
  AccumulatorResult parsed =
      ParseAccumulatorWithBase(base_value_, ctx->input());
  return parsed.valid && parsed.complete && parsed.operator_count > 0;
}

void CalculatorProcessor::CommitRawAndReset(Context* ctx) {
  if (!ctx) {
    return;
  }
  const std::string input = ctx->input();
  if (!input.empty() && engine_) {
    engine_->CommitText(input);
  }
  ctx->Clear();
  Reset(ctx);
}

void CalculatorProcessor::CommitRawAndStart(Context* ctx,
                                            char op,
                                            double result) {
  if (!ctx) {
    return;
  }
  const std::string input = ctx->input();
  if (!input.empty() && engine_) {
    engine_->CommitText(input);
  }
  ctx->Clear();
  base_value_ = result;
  SetBase(ctx, FormatNumberForExpression(result));
  SetMode(ctx, Mode::kAnywhere);
  UpdateTimestamp();
  PushChar(ctx, op);
}

char CalculatorProcessor::KeyChar(const KeyEvent& key_event) const {
  const int code = key_event.keycode();
  if (code >= 0x20 && code < 0x7f) {
    char ch = static_cast<char>(code);
    if (key_event.shift() != key_event.caps() && ch >= 'a' && ch <= 'z') {
      ch = static_cast<char>(ch - 'a' + 'A');
    }
    if (key_event.shift()) {
      switch (ch) {
        case '1':
          return '!';
        case '5':
          return '%';
        case '6':
          return '^';
        case '7':
          return '&';
        case '8':
          return '*';
        case '9':
          return '(';
        case '0':
          return ')';
        case '=':
          return '+';
        case '[':
          return '{';
        case ']':
          return '}';
        case ';':
          return ':';
        case '\'':
          return '"';
        case ',':
          return '<';
        case '.':
          return '>';
        case '/':
          return '?';
        case '\\':
          return '|';
        case '`':
          return '~';
        case '-':
          return '_';
        default:
          break;
      }
    }
    return ch;
  }

  switch (code) {
    case XK_KP_Add:
      return '+';
    case XK_KP_Subtract:
      return '-';
    case XK_KP_Multiply:
      return '*';
    case XK_KP_Divide:
      return '/';
    case XK_KP_Decimal:
      return '.';
    case XK_KP_0:
      return '0';
    case XK_KP_1:
      return '1';
    case XK_KP_2:
      return '2';
    case XK_KP_3:
      return '3';
    case XK_KP_4:
      return '4';
    case XK_KP_5:
      return '5';
    case XK_KP_6:
      return '6';
    case XK_KP_7:
      return '7';
    case XK_KP_8:
      return '8';
    case XK_KP_9:
      return '9';
    default:
      return 0;
  }
}

bool CalculatorProcessor::AcceptsVModeChar(char ch) const {
  return IsVModeAllowedChar(ch);
}

bool CalculatorProcessor::CanAppendDot(Context* ctx) const {
  if (!ctx) {
    return false;
  }
  const std::string& input = ctx->input();
  size_t start = input.size();
  while (start > 0 && !IsAnywhereOperator(input[start - 1])) {
    --start;
  }
  return input.find('.', start) == std::string::npos;
}

bool CalculatorProcessor::IsHelpMode(Context* ctx) const {
  if (!ctx) {
    return false;
  }
  std::string expression = ctx->input();
  if (!config_.prefix.empty() && StartsWith(expression, config_.prefix)) {
    expression.erase(0, config_.prefix.size());
  }
  std::string query;
  bool list_all = false;
  if (ParseHelpRequest(expression, &query, &list_all)) {
    return true;
  }
  std::string function_name;
  return FindEmptyFunctionCall(expression, &function_name) ||
         ParseBareFunctionHelp(expression, &function_name);
}

}  // namespace calculator
}  // namespace rime
