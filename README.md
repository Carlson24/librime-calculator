# rime-calculator

基于 [ExprTk](https://github.com/ArashPartow/exprtk) 的 librime 计算器插件。

提供两种模式：

- **V 前缀模式**：输入 `V` 后跟表达式，使用完整表达式求值。
- **随处算模式**：在中文、空闲输入状态下直接输入数字和运算符，按严格从左到右的累加器规则求值。

插件注册三个组件：

| 组件 | 注册名 |
| --- | --- |
| Processor | `calculator_processor` |
| Segmentor | `calculator_segmentor` |
| Translator | `calculator_translator` |

插件不依赖 `recognizer`，前缀由 Processor 自己识别。如果从旧的 Lua 计算器迁移，请移除 `recognizer/patterns/calculator`，避免重复分段。

前缀建议使用大写字母或非字母字符（默认 `V`），避免与拼音方案的普通编码冲突。

## 构建

`exprtk` 已作为子模块放在 `plugins/calculator/exprtk`。构建 librime 时会自动编译本插件：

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
  tips: 计算器       # preedit 提示与候选 comment，默认 计算器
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
  tips: 计算器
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
  tips: 计算器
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
Vsin()         函数未输入参数时显示该函数说明
Vhelp()        等价于 Vhelp
```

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
- 从数字开始

不满足条件时不会拦截数字。

### 严格左结合累加器

每输入一个运算符就折叠当前结果，严格从左到右：

```text
25 + 45 * 2
= (25 + 45) * 2
= 140
```

候选：

```text
140
*2=140
```

连续加法：

```text
25 + 45 + 15
= (25 + 45) + 15
= 85
```

候选：

```text
85
+15=85
```

规则：

- 支持字符：`0-9 . + - * / % ^`，其中 `%` 为取模，不是百分比
- 不支持函数、括号、字母常量；需要这些功能请使用 `V` 模式
- 随处算必须从数字开始；需要输入负数时可以使用 `0-5` 这样的写法
- 候选 1 为当前结果
- 候选 2 为“最后一个运算符 + 最后一个操作数 = 当前结果”
- 候选 2 的 commit 文本就是增量算式本身
- preedit 显示完整输入，例如 `25+45+15 计算器`

### 编辑行为

- Backspace 删除一个字符并重新解析；
- 退回到只有数字时，自动回到普通数字状态并移除计算器候选；
- 连续输入两个运算符时，用新运算符替换旧运算符；
- 乘法/除法/取模/幂之后输入 `-` 时按负数操作数处理，例如 `25*-2`；
- 除以 0 等非有限结果显示 `∞` / `-∞` / `NaN`。

### 超时

- 仅对“随处算已激活”状态生效，默认 5 秒；
- 前缀模式、普通数字状态不超时；
- 超时只退出计算器模式：不提交、不清空当前输入；
- 由于 librime 没有定时器回调，超时在下一个按键或上下文更新时惰性检查；
- 超时后当前输入保留为普通 composition，后续按键交给普通处理器。

### 数字键

计算器激活时，数字键优先作为算式输入，不用于选择候选。选择候选请使用方向键、空格或鼠标。

## 许可证

与 librime 插件保持一致；ExprTk 使用 MIT 许可证。
