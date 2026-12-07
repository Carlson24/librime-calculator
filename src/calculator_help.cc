#include "calculator_help.h"

#include <algorithm>
#include <cctype>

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

std::vector<HelpEntry> MakeHelpEntries() {
  std::vector<HelpEntry> entries = {
      {"abs", "abs(x)", "绝对值"},
      {"acos", "acos(x)", "反余弦（弧度，x∈[-1,1]）"},
      {"acosh", "acosh(x)", "反双曲余弦"},
      {"asin", "asin(x)", "反正弦（弧度，x∈[-1,1]）"},
      {"asinh", "asinh(x)", "反双曲正弦"},
      {"atan", "atan(x)", "反正切（弧度）"},
      {"atan2", "atan2(y,x)", "反正切 y/x（弧度）"},
      {"atanh", "atanh(x)", "反双曲正切"},
      {"avg", "avg(a,b,...)", "平均值（可变参数）"},
      {"ceil", "ceil(x)", "向上取整"},
      {"clamp", "clamp(lo,x,hi)", "把 x 限制在 [lo,hi]"},
      {"cos", "cos(x)", "余弦（弧度）"},
      {"cosh", "cosh(x)", "双曲余弦"},
      {"cot", "cot(x)", "余切（x 为弧度）"},
      {"csc", "csc(x)", "余割（x 为弧度）"},
      {"deg2grad", "deg2grad(x)", "角度转百分度"},
      {"deg2rad", "deg2rad(x)", "角度转弧度"},
      {"equal", "equal(a,b)", "带容差的相等判断"},
      {"erf", "erf(x)", "误差函数"},
      {"erfc", "erfc(x)", "互补误差函数"},
      {"exp", "exp(x)", "e 的 x 次方"},
      {"expm1", "expm1(x)", "e^x-1（x 很小时更精确）"},
      {"floor", "floor(x)", "向下取整"},
      {"frac", "frac(x)", "小数部分"},
      {"grad2deg", "grad2deg(x)", "百分度转角度"},
      {"hypot", "hypot(x,y)", "直角三角形斜边 sqrt(x^2+y^2)"},
      {"iclamp", "iclamp(lo,x,hi)", "区间外返回 x，区间内取最近边界"},
      {"if", "if(cond,a,b)", "条件选择：cond 为真取 a，否则取 b"},
      {"inrange", "inrange(lo,x,hi)", "判断 x 是否在 [lo,hi]"},
      {"log", "log(x)", "自然对数"},
      {"log10", "log10(x)", "以 10 为底的对数"},
      {"log1p", "log1p(x)", "ln(1+x)（x 很小时更精确）"},
      {"log2", "log2(x)", "以 2 为底的对数"},
      {"logn", "logn(x,base)", "以 base 为底的对数"},
      {"mand", "mand(a,b,...)", "多输入逻辑与"},
      {"max", "max(a,b,...)", "最大值（可变参数）"},
      {"min", "min(a,b,...)", "最小值（可变参数）"},
      {"mod", "mod(x,y)", "取模 x % y"},
      {"mor", "mor(a,b,...)", "多输入逻辑或"},
      {"mul", "mul(a,b,...)", "乘积（可变参数）"},
      {"ncdf", "ncdf(x)", "标准正态分布累积函数"},
      {"not", "not(x)", "逻辑非"},
      {"not_equal", "not_equal(a,b)", "带容差的不等判断"},
      {"pow", "pow(x,y)", "x 的 y 次方"},
      {"rad2deg", "rad2deg(x)", "弧度转角度"},
      {"root", "root(x,n)", "x 的 n 次方根"},
      {"round", "round(x)", "四舍五入到整数"},
      {"roundn", "roundn(x,n)", "四舍五入到 n 位小数"},
      {"sec", "sec(x)", "正割（x 为弧度）"},
      {"sgn", "sgn(x)", "符号函数（-1/0/1）"},
      {"shl", "shl(x,n)", "左移 n 位"},
      {"shr", "shr(x,n)", "右移 n 位"},
      {"sin", "sin(x)", "正弦（弧度）"},
      {"sinc", "sinc(x)", "sinc 函数"},
      {"sinh", "sinh(x)", "双曲正弦"},
      {"sqrt", "sqrt(x)", "平方根"},
      {"sum", "sum(a,b,...)", "求和（可变参数）"},
      {"tan", "tan(x)", "正切（弧度）"},
      {"tanh", "tanh(x)", "双曲正切"},
      {"trunc", "trunc(x)", "整数部分"},
  };
  std::sort(entries.begin(), entries.end(),
            [](const HelpEntry& lhs, const HelpEntry& rhs) {
              return lhs.name < rhs.name;
            });
  return entries;
}

bool IsSingleIdentifier(const std::string& text) {
  if (text.empty()) {
    return false;
  }
  unsigned char first = static_cast<unsigned char>(text.front());
  if (!std::isalpha(first) && text.front() != '_') {
    return false;
  }
  for (char ch : text) {
    unsigned char c = static_cast<unsigned char>(ch);
    if (!std::isalnum(c) && ch != '_') {
      return false;
    }
  }
  return true;
}

bool IsKnownConstantName(const std::string& name) {
  return name == "pi" || name == "epsilon" || name == "inf" || name == "true" ||
         name == "false" || name == "null";
}

}  // namespace

const std::vector<HelpEntry>& BuiltinHelpEntries() {
  static const std::vector<HelpEntry> kEntries = MakeHelpEntries();
  return kEntries;
}

std::string ToLowerAscii(const std::string& text) {
  std::string result = text;
  for (char& ch : result) {
    if (ch >= 'A' && ch <= 'Z') {
      ch = static_cast<char>(ch - 'A' + 'a');
    }
  }
  return result;
}

const HelpEntry* FindHelpEntry(const std::string& name) {
  std::string query = ToLowerAscii(Trim(name));
  while (query.size() >= 2 && query.compare(query.size() - 2, 2, "()") == 0) {
    query = Trim(query.substr(0, query.size() - 2));
  }
  if (query.empty()) {
    return nullptr;
  }
  for (const HelpEntry& entry : BuiltinHelpEntries()) {
    if (entry.name == query) {
      return &entry;
    }
  }
  return nullptr;
}

bool ParseHelpRequest(const std::string& expression,
                      std::string* query,
                      bool* list_all) {
  if (query) {
    query->clear();
  }
  if (list_all) {
    *list_all = false;
  }

  const std::string trimmed = Trim(expression);
  const std::string lower = ToLowerAscii(trimmed);
  if (lower.empty()) {
    return false;
  }

  if (lower == "help") {
    if (list_all) {
      *list_all = true;
    }
    return true;
  }

  if (lower.compare(0, 5, "help(") == 0) {
    if (lower.back() != ')') {
      return false;
    }
    std::string inner = Trim(trimmed.substr(5, trimmed.size() - 6));
    while (inner.size() >= 2 && inner.compare(inner.size() - 2, 2, "()") == 0) {
      inner = Trim(inner.substr(0, inner.size() - 2));
    }
    if (inner.empty()) {
      if (list_all) {
        *list_all = true;
      }
    } else if (query) {
      *query = ToLowerAscii(inner);
    }
    return true;
  }

  if (lower.size() > 4 && std::isspace(static_cast<unsigned char>(lower[4]))) {
    std::string rest = Trim(lower.substr(4));
    if (rest.empty()) {
      if (list_all) {
        *list_all = true;
      }
    } else if (query) {
      *query = rest;
    }
    return true;
  }

  return false;
}

bool FindEmptyFunctionCall(const std::string& expression, std::string* name) {
  const size_t n = expression.size();
  for (size_t i = 0; i < n;) {
    unsigned char ch = static_cast<unsigned char>(expression[i]);
    if (std::isalpha(ch) || expression[i] == '_') {
      const size_t start = i++;
      while (i < n) {
        unsigned char next = static_cast<unsigned char>(expression[i]);
        if (std::isalnum(next) || expression[i] == '_') {
          ++i;
        } else {
          break;
        }
      }
      std::string candidate = ToLowerAscii(expression.substr(start, i - start));
      size_t pos = i;
      while (pos < n &&
             std::isspace(static_cast<unsigned char>(expression[pos]))) {
        ++pos;
      }
      if (pos < n && expression[pos] == '(') {
        ++pos;
        while (pos < n &&
               std::isspace(static_cast<unsigned char>(expression[pos]))) {
          ++pos;
        }
        if (pos < n && expression[pos] == ')') {
          if (name) {
            *name = candidate;
          }
          return true;
        }
      }
    } else {
      ++i;
    }
  }
  return false;
}

bool ParseBareFunctionHelp(const std::string& expression, std::string* name) {
  const std::string trimmed = Trim(expression);
  if (!IsSingleIdentifier(trimmed)) {
    return false;
  }
  const std::string lower = ToLowerAscii(trimmed);
  // Constants such as "pi" are valid expressions by themselves, so the help
  // text must not take over their evaluation.
  if (IsKnownConstantName(lower)) {
    return false;
  }
  if (!FindHelpEntry(lower) && !UnsupportedHelpReason(lower)) {
    return false;
  }
  if (name) {
    *name = lower;
  }
  return true;
}

const char* UnsupportedHelpReason(const std::string& name) {
  std::string query = ToLowerAscii(Trim(name));
  while (query.size() >= 2 && query.compare(query.size() - 2, 2, "()") == 0) {
    query = Trim(query.substr(0, query.size() - 2));
  }
  if (query == "like" || query == "ilike" || query == "in") {
    return "V 模式不支持字符串函数";
  }
  if (query == "swap") {
    return "V 模式不支持变量交换";
  }
  if (query == "ln") {
    return "请使用 log(x) 表示自然对数";
  }
  if (query == "fact" || query == "factorial") {
    return "ExprTk 不支持阶乘函数";
  }
  if (query == "e") {
    return "e 不是内置常量，请用 exp(1)";
  }
  if (query == "nan") {
    return "nan 不是内置常量";
  }
  if (query == "pi" || query == "epsilon" || query == "inf" ||
      query == "true" || query == "false" || query == "null") {
    return "这是常量，不需要参数";
  }
  return nullptr;
}

}  // namespace calculator
}  // namespace rime
