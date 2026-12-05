#include "calculator_segmentor.h"

#include <string>

#include <rime/context.h>
#include <rime/engine.h>
#include <rime/segmentation.h>

namespace rime {
namespace calculator {

CalculatorSegmentor::CalculatorSegmentor(const Ticket& ticket)
    : Segmentor(ticket) {
  LoadCalculatorConfig(ticket, &name_space_, &config_);
}

bool CalculatorSegmentor::Proceed(Segmentation* segmentation) {
  if (!segmentation) {
    return false;
  }
  Context* ctx = engine_ ? engine_->context() : nullptr;
  if (!ctx) {
    return true;
  }
  const std::string& mode = ctx->get_property(kCalculatorModeProperty);
  if (mode.empty()) {
    return true;
  }
  const bool active =
      mode == kCalculatorModePrefix || mode == kCalculatorModeAnywhere;
  const bool pending =
      mode == kCalculatorModeNumber || mode == kCalculatorModePrefixPending;
  if (!active && !pending) {
    return true;
  }
  const std::string& input = segmentation->input();
  if (input.empty()) {
    return true;
  }
  size_t start = segmentation->GetCurrentStartPosition();
  if (start >= input.size()) {
    return true;
  }

  Segment segment(static_cast<int>(start), static_cast<int>(input.size()));
  segment.tags.insert(config_.tag);
  if (active) {
    segment.prompt = config_.tips;
  }
  if (!segmentation->AddSegment(segment)) {
    return true;
  }
  if (active && !segmentation->empty()) {
    segmentation->back().prompt = config_.tips;
  }
  // The calculator owns the whole active input, including the pending number
  // or partially typed prefix, so other segmentors cannot split it.
  return false;
}

}  // namespace calculator
}  // namespace rime
