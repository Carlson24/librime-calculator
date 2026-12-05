#include <rime/component.h>
#include <rime/registry.h>
#include <rime_api.h>

#include "calculator_processor.h"
#include "calculator_segmentor.h"
#include "calculator_translator.h"

using namespace rime;

static void rime_calculator_initialize() {
  Registry& r = Registry::instance();
  r.Register("calculator_processor",
             new Component<calculator::CalculatorProcessor>);
  r.Register("calculator_segmentor",
             new Component<calculator::CalculatorSegmentor>);
  r.Register("calculator_translator",
             new Component<calculator::CalculatorTranslator>);
}

static void rime_calculator_finalize() {}

RIME_REGISTER_MODULE(calculator)
