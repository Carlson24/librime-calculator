# rime-calculator

基于 [ExprTk](https://github.com/ArashPartow/exprtk) 的 librime 计算器插件。

提供两种模式：

- **V 前缀模式**：输入 `V` 后跟表达式，使用完整表达式求值。
- **随处算模式**：在中文、空闲输入状态下直接输入数字和运算符；初始数字直接上屏，按严格从左到右的累加器规则求值。

插件注册三个组件：

| 组件 | 注册名 |
| --- | --- |
| Processor | `calculator_processor` |
| Segmentor | `calculator_segmentor` |
| Translator | `calculator_translator` |

插件不依赖 `recognizer`，前缀由 Processor 自己识别。如果从旧的 Lua 计算器迁移，请移除 `recognizer/patterns/calculator`，避免重复分段。

前缀建议使用大写字母或非字母字符（默认 `V`），避免与拼音方案的普通编码冲突。

## 构建

`exprtk.hpp` 已直接内置在 `plugins/calculator/exprtk`（来源：上游 `ArashPartow/exprtk` commit `1e4a80b`，2025-01-01；许可证见同目录 `license.txt`），无需初始化子模块。构建 librime 时会自动编译本插件：

```bash
cmake -S . -B build -DBUILD_MERGED_PLUGINS=ON
cmake --build build -j$(nproc)
```

单独编译插件对象：

```bash
cmake --build build --target rime-calculator-objs -j$(nproc)
```

## 配置

在方案文件的 `calculator:` 块中配置：

```yaml
calculator:
  prefix: V          # 前缀，默认 V；设为空字符串可关闭前缀模式
  tag: calculator    # 段标签，默认 calculator
  tips: 〔计算器〕   # preedit 提示与候选 comment，默认 〔计算器〕
  timeout: 5         # 随处算超时，单位秒，默认 5；0 表示不超时
  is_t9_mode: false  # 为 true 时关闭随处算，数字继续作为编码
  anywhere: true     # 是否启用随处算，默认 true
```

`tips` 会同时显示在：

- preedit 区域的 prompt；
- 每个候选右侧的 comment。

## 方案配置

普通拼音方案示例：

```yaml
engine:
  processors:
    - ascii_composer
    - calculator_processor
    - recognizer
    - key_binder
    - speller
    - punctuator
    - selector
    - navigator
    - express_editor
  segmentors:
    - calculator_segmentor
    - ascii_segmentor
    - matcher
    - abc_segmentor
    - punct_segmentor
    - fallback_segmentor
  translators:
    - punct_translator
    - script_translator
    - calculator_translator

calculator:
  prefix: V
  tag: calculator
  tips: 〔计算器〕
  timeout: 5
  is_t9_mode: false
```

T9 方案示例：

```yaml
engine:
  processors:
    - ascii_composer
    - calculator_processor
    - recognizer
    - key_binder
    - speller
    - punctuator
    - selector
    - navigator
    - express_editor
  segmentors:
    - calculator_segmentor
    - ascii_segmentor
    - matcher
    - abc_segmentor
    - punct_segmentor
    - fallback_segmentor
  translators:
    - punct_translator
    - script_translator
    - calculator_translator

calculator:
  prefix: "="
  tag: calculator
  tips: 〔计算器〕
  timeout: 5
  is_t9_mode: true
```

`calculator_segmentor` 建议放在 segmentors 靠前的位置；`calculator_processor` 建议放在 `ascii_composer` 之后、`speller`/`punctuator` 之前。

如果方案中存在会抢先处理数字的 processor（例如 T9 的 `t9_processor`），需要把 `calculator_processor` 放在它前面，前缀模式才能接管数字和运算符。`is_t9_mode: true` 只关闭随处算，不影响前缀模式。

## V 前缀模式

输入：

```text
V25+45*2
```

候选：

```text
115
25+45*2=115
```

规则：

- 使用 ExprTk 按正常数学优先级求值；
- 候选 1 为结果；
- 候选 2 为完整表达式 = 结果；
- 前缀 `V` 不计入候选中的表达式；
- 前缀模式不超时；
- 与随处算一致，前缀模式不会在 `ascii_mode` 或已有组合输入时启动。

### 支持的 ExprTk 功能

支持标量数学表达式，包括：

- 四则运算、取模、幂：`+ - * / % ^`
- 比较与逻辑运算：`< <= == = != <> >= >`、`and or not xor nand nor xnor`、`& |`
- 三元表达式：`条件 ? 值1 : 值2`
- `if(条件, 值1, 值2)` 形式
- ExprTk 内置标量函数
- 常量：`pi`, `epsilon`, `inf`, `true`, `false`, `null`

完整函数列表、参数顺序和用法示例见
[FUNCTIONS.md](FUNCTIONS.md)。

注意：

- `log(x)` 是自然对数，`log10(x)` 是常用对数。
- 没有内置常量 `e`，自然常数请写 `exp(1)`。
- 位移使用 `shl(x,n)` / `shr(x,n)` 函数，不支持 `1 << n` 写法。

### 帮助

```text
Vhelp          列出所有可用函数及其用法
Vhelp(sin)     查看指定函数
Vsin           输入函数名即显示该函数说明，无需括号
Vhelp()        等价于 Vhelp
```

`Vsin()` 这类带空括号的写法仍然可用。

帮助列表可用方向键、空格、数字键选择候选，用 `-`/`=`、`,`/`.` 或 PageUp/PageDown 翻页。

`Vhelp` 只列出 V 模式支持的标量函数；字符串、向量、变量相关函数不在支持范围。帮助中的参数顺序是实际用法，例如：

```text
clamp(lo,x,hi)
iclamp(lo,x,hi)
inrange(lo,x,hi)
logn(x,base)
root(x,n)
roundn(x,n)
atan2(y,x)
```

### 明确禁止的语法

为避免执行非计算类逻辑，以下语法会在交给 ExprTk 之前被拒绝：

- 循环：`while`, `for`, `repeat`, `until`, `break`, `continue`
- 赋值：`:=`, `+=`, `-=`, `*=`, `/=`, `%=`, `^=`, `&=`, `|=`, `<<=`, `>>=`
- 变量/常量声明：`var`, `const`, `let`
- 语句与流程：`;`, `return`, `switch`, `case`, `default`, `assert`
- 字符串：单引号、双引号、反斜杠
- 向量/集合字面量：`[`, `]`, `{`, `}`

因此字符串函数、依赖向量字面量的函数不可用。非法或不完整表达式不会产生候选。

## 随处算模式

### 生效条件

- `calculator/anywhere: true`
- `calculator/is_t9_mode: false`
- 非 `ascii_mode`
- 当前没有其他组合输入
- 从数字开始，或从 `-` + 数字开始

不满足条件时不会拦截数字。如果数字本身是方案编码的一部分（例如 T9），请设置 `is_t9_mode: true` 或 `anywhere: false`。

### 初始数字直接上屏

```text
输入 2、5
屏幕：25
preedit：无
候选：无
```

初始数字和小数点会直接提交到应用，不再进入 preedit。支持：

```text
25
25.5
-5
```

初始小数请写成 `0.5`；单独输入 `.5` 不支持。

### 运算符触发计算器

```text
屏幕：25
输入 +
preedit：+
提示：〔计算器〕
```

此时还没有操作数，所以没有候选。

### 操作数与候选

```text
屏幕：25
preedit：+45
候选：+45=70
      70
```

候选 1 为等式 `+45=70`，候选 2 为裸结果 `70`。

选择候选 1：

```text
屏幕：25+45=70
```

选择候选 2：

```text
屏幕：2570
```

由于初始数字已经上屏，Rime 无法替换它，选择裸结果只会把结果追加到已上屏内容之后，也不会开启续算。因此默认候选仍是等式。

### 连续运算

不选择候选，继续输入 `+`：

```text
屏幕：25+45
preedit：+
```

再输入 `15`：

```text
屏幕：25+45
preedit：+15
候选：+15=85
      85
```

选择候选：

```text
屏幕：25+45+15=85
```

每输入一个新运算符时，当前项会先原样提交到屏幕，再以新运算符开始下一项。

### 选择候选后继续计算

选择等式候选后，结果会成为下一次计算的起点。在 `timeout` 内继续输入运算符即可：

```text
25+45
候选：+45=70
      70
选择候选
屏幕：25+45=70

输入 +5
preedit：+5
候选：+5=75
      75
选择候选
屏幕：25+45=70+5=75
```

可以继续：

```text
+10 → 候选 +10=85
选择 → 25+45=70+5=75+10=85
```

规则：

- 仅 anywhere 等式候选（含 `=`）提交后生效，裸结果候选不续算；
- V 模式提交后不自动续算；
- 使用完整精度结果继续计算，不使用屏幕上的四舍五入显示值；
- 超过 `timeout` 后不再续算；
- 结果为 `∞` / `NaN` 时不续算；
- 选择候选后如果输入数字，会追加到结果文本；输入字母、空格、前缀等会清空续算状态；
- 续算依赖候选提交行为；标准 `express_editor` 下正常，`fluid_editor` 下不保证。

### 严格左结合累加器

计算严格从左到右：

```text
25 + 45 * 2
= (25 + 45) * 2
= 140
```

实际输入过程：

```text
屏幕：25
preedit：+45
候选：+45=70
      70

输入 *：
屏幕：25+45
preedit：*

输入 2：
屏幕：25+45
preedit：*2
候选：*2=140
      140

选择候选：
屏幕：25+45*2=140
```

### 规则

- 支持字符：`0-9 . + - * / % ^`，其中 `%` 为取模，不是百分比
- 不支持函数、括号、字母常量；需要这些功能请使用 `V` 模式
- 随处算严格从左到右计算，不遵循标准运算优先级；例如 `25+45*2` 在随处算中等于 `140`
- 初始数字可带前导负号，例如 `-5+3` 会从 `-5` 开始计算
- 只跟踪最近逐键输入的数字；数字前如果有其他文本或括号，不会参与计算
- 粘贴或由程序插入的数字不会触发随处算
- 候选 1 为“当前运算符 + 操作数 = 结果”，例如 `+45=70`；候选 2 为裸结果，例如 `70`
- 选择候选后，候选文本会追加到已上屏内容后面
- 选择等式候选后，结果会在 `timeout` 内作为下一次计算的起点；裸结果候选不续算
- 当前操作数仍在 preedit 中，以便显示候选

### 编辑行为

- Backspace 删除 preedit 中的一个字符；
- preedit 退到空时退出计算器模式，屏幕上的初始数字保留；
- 连续输入两个运算符时，用新运算符替换旧运算符；
- 乘法/除法/取模/幂之后输入 `-` 时按负数操作数处理，例如 `25*-2`；
- 输入非计算按键时，如果当前项完整，会先原样提交到屏幕，再处理该按键；
- 如果 preedit 只有运算符，则直接清空，不提交孤立的运算符；
- 除以 0 等非有限结果显示 `∞` / `-∞` / `NaN`；如果继续输入新运算符，会结束当前计算，不把 `∞` / `NaN` 带入下一项。

### 超时

- `calculator/timeout` 同时用于最近数字和已激活的计算器；
- 最近数字输入后超过 `timeout` 再输入运算符，不会触发计算器；
- 选择等式候选后，续算起点也受 `timeout` 限制；
- 小数点也受最近数字超时影响：超时后输入 `.` 会按普通标点处理；
- 计算器激活后超时只退出计算器模式：不提交、不清空当前 preedit；
- 由于 librime 没有定时器回调，超时在下一个按键或上下文更新时惰性检查；
- 超时后当前 preedit 保留为普通 composition，后续按键交给普通处理器。

### 数字键

计算器激活时，数字键优先作为当前操作数输入，不用于选择候选。选择候选请使用空格、鼠标或方向键。


## 许可证

与 librime 插件保持一致；ExprTk 使用 MIT 许可证。
