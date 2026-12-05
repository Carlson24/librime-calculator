#include "calculator_config.h"

#include <algorithm>

#include <rime/config.h>
#include <rime/context.h>
#include <rime/engine.h>
#include <rime/schema.h>
#include <rime/ticket.h>

namespace rime {
namespace calculator {

std::string DefaultCalculatorNamespace(const Ticket& ticket) {
  if (ticket.name_space.empty() || ticket.name_space == "processor" ||
      ticket.name_space == "segmentor" || ticket.name_space == "translator") {
    return "calculator";
  }
  return ticket.name_space;
}

void LoadCalculatorConfig(const Ticket& ticket,
                          std::string* name_space,
                          CalculatorConfig* config) {
  if (name_space) {
    *name_space = DefaultCalculatorNamespace(ticket);
  }
  if (!config) {
    return;
  }
  Engine* engine = ticket.engine;
  if (!engine || !engine->schema()) {
    return;
  }
  Config* conf = engine->schema()->config();
  if (!conf) {
    return;
  }

  const std::string ns = name_space ? *name_space : std::string("calculator");
  std::string value;
  if (conf->GetString(ns + "/prefix", &value)) {
    config->prefix = value;
  }
  if (conf->GetString(ns + "/tag", &value) && !value.empty()) {
    config->tag = value;
  }
  if (conf->GetString(ns + "/tips", &value)) {
    config->tips = value;
  }

  double seconds = 0.0;
  if (conf->GetDouble(ns + "/timeout", &seconds)) {
    config->timeout_seconds = (std::max)(0.0, seconds);
  }

  bool flag = false;
  if (conf->GetBool(ns + "/is_t9_mode", &flag)) {
    config->is_t9_mode = flag;
  }
  if (conf->GetBool(ns + "/anywhere", &flag)) {
    config->anywhere = flag;
  }

  if (config->tag.empty()) {
    config->tag = "calculator";
  }
}

bool StartsWith(const std::string& text, const std::string& prefix) {
  return !prefix.empty() && text.size() >= prefix.size() &&
         text.compare(0, prefix.size(), prefix) == 0;
}

bool IsAsciiMode(Context* ctx) {
  return ctx && ctx->get_option("ascii_mode");
}

}  // namespace calculator
}  // namespace rime
