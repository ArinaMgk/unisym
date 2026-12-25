# 【ZH-CN】 Clover 广义中间表示与工具链参考手册

版本 0.1.0

Clover 是供软件编译、数字硬件描述和机器执行使用的广义中间表示框架。Magice、WEL 和 HDL 工具链尽可能共用相同的 Clover 类型、值、操作、符号、源位置、文本格式和验证器，但各自保留软件、硬件和执行环境特有的语义。对于固有差距不要求完全一样，但是IR不能具有多义性。

Clover IR 分为三个主要类别：

| IR 类别 | 主要用途 | 典型使用者 |
| :--- | :--- | :--- |
| Soft IR | 描述软件函数、数据、控制流和普通内存操作 | Magice、软件语言前端、AOT 后端 |
| Hard IR | 描述硬件模块、端口、连接、组合逻辑和时序状态 | Verilog、SystemVerilog、VHDL 前后端及综合、仿真工具 |
| Exec IR | 描述客户机寄存器、地址空间、指令语义、异常和执行块 | WEL、指令解释器和 JIT 后端 |


## 统一表示形式

Soft IR、Hard IR 和 Exec IR 应共享相同的词法风格和基本对象模型。一个通用操作可按自身语义记录操作码、结果、操作数、类型、属性、后继、嵌套区域和源位置；这些信息没有统一的排列顺序，也不要求每个操作全部具备。

三类 IR 都可以使用 `%name` 表示有类型的临时值、`@name` 表示模块级符号、`^name` 表示控制流块或命名区域，并沿用相同的注释、属性和文本解析规则。数据依赖尽量使用 SSA 值；对内存、客户机状态和硬件时序状态的修改必须由带有明确副作用的操作表示，不能仅根据操作数形式推测。

相同运算应尽量使用共享操作。例如软件计算、客户指令语义和硬件组合逻辑中的加法都可以采用统一的强类型形式：

```clover
%result = add i32 %left, %right
```

领域特有语义使用对应类别的操作，不能为了形式统一而丢失必要信息。例如：

```clover
%value = load i32, %address
%guest_value = exec.load i32, %guest_address
port @data b4 input
```

上述示例分别表示普通软件内存读取、可能经过地址转换、权限检查或 MMIO 的客户机读取，以及四位硬件输入端口。它们可以共享 Operation 容器和类型、属性机制，但具有不同的副作用、验证和 lowering 规则。

### 统一类型原则

当前 Soft IR 实现提供：

```text
void  i1  i8  i16  i32  i64  f32  f64  f128  ptr
```

`bN` 表示精确 N bit 的位向量，例如 `b3`、`b28`。数组类型采用 C 风格后缀；
`i32[10][20]` 表示外层 10 个元素、每个元素再包含 20 个 `i32`，等价于
LLVM IR 的 `[10 x [20 x i32]]`。数组后缀也可以用于命名类型，例如
`@Point[4]`。最外层 `[]` 表示长度未知，例如 `i32[][3]`；`[0]` 不是合法维度。未知长度数组可用于外部对象声明和 struct 的末尾具名数组成员，不能直接用于对象定义、`local` 分配或作为 `ptradd` 的步长类型。元素尺寸和对齐仍可确定，但整个未知长度数组不能求固定尺寸。

struct/union 类型定义格式如下：

```clover
type @Flags = struct size byt 4 align byt 4 {
    mode: b3
    ready: b1
    b28
}

type @Value = union size byt 8 align byt 8 {
    byte: i8
    wide: i64
}
```

`size` 可使用 `bit N` 或 `byt N`，`align` 使用 `byt N`。具名成员写作
`name: Type`，只写 `Type` 表示匿名成员；匿名 `bN` 可明确表示布局中的间隙。
Clover 不自动插入 padding：struct 成员按照文本顺序从 bit 0 向高位连续排列，
union 的所有成员都从 bit 0 开始。struct 的成员尺寸总和、union 的最大成员尺寸
必须与显式 `size` 相同，因此前端必须把 ABI padding 转换为匿名成员。
`align` 只规定该类型对象的起始地址对齐，不改变任何成员位置。

struct 的末尾具名数组成员可以使用 `[]`，前面须有其他具名成员；它的偏移仍由前面的显式成员序列决定，不增加固定元素存储。此时 `size` 表示对象固定部分的存储尺寸，可以大于末尾数组的起始偏移，以保留源布局的尾部空间；Clover 不据此调整成员偏移或插入 padding。

广义 Clover 允许继续增加领域类型。Hard IR 使用同一个 `bN` 表示二态硬件位向量；
以后支持四态逻辑时，应使用独立类型表示未知值和高阻值。Exec IR 可引入客户地址、
客户寄存器或执行上下文相关类型，但不得把客户地址无条件等同于宿主 `ptr`。

### IR 类别与操作归属

共享操作只表达与领域无关的计算，例如常量、算术、位运算、比较、选择和宽度转换。领域相关操作按照语义归入对应 IR：

| 类别 | 操作示例 |
| :--- | :--- |
| 共享计算 | `const`、`add`、`sub`、`and`、`icmp`、`zext`、`trunc` |
| Soft IR | `func`、`global`、`local`、`load`、`store`、`call`、`ret` |
| Hard IR | `module`、`port`、`connect`、`instance`、`register`、`clock` |
| Exec IR | `readreg`、`writereg`、`readcsr`、`setpc`、`exception`、`exit` |

后续实现可以采用类别前缀或操作注册表避免一个不可扩展的全局操作码枚举；文本格式是否省略前缀由语法上下文和歧义情况决定，但内存模型、时序模型和客户机状态等不同语义必须在内存表示中保持可区分。

## Pass 与 passed IR

Pass 是 Clover 各类 IR 共享的分析和变换机制。Pass 不仅包括性能优化，也包括验证、规范化、修改、插桩、lowering 和目标合法化：

```text
IR → Pass pipeline → passed IR
```

因此 `passed soft IR`、`passed hard IR` 和 `passed exec IR` 表示对应 IR 经过指定 Pass 管线后的状态，而不是三种新的语法。passed IR 仍使用与输入 IR 相同的统一表示形式，但可以满足更严格的不变量，供后续 backend、解释器或 JIT 使用。

典型管线包括：

```text
Soft IR → verify → canonicalize → optimize → passed soft IR
Hard IR → verify-connectivity → infer-width → lower-process → passed hard IR
Exec IR → verify-state → form-blocks → optimize → passed exec IR
```

不同后端可以声明自己要求的 passed 状态。AOT 后端消费 passed soft IR；HDL 后端、综合器或硬件仿真器消费 passed hard IR；WEL 解释器和 JIT 消费 passed exec IR。

## Soft IR、Hard IR 与 Exec IR

### Soft IR

Soft IR 描述软件程序的函数、模块级对象、SSA 数据流、控制流、普通地址和函数调用，是源语言前端与目标后端之间的软件中间表示。本文档后续已有的函数、global、local、load/store、算术、控制流和 call/ret 语法属于 Soft IR 设计。

### Hard IR

Hard IR 描述数字硬件结构和行为。模块端口可采用与 global 相近但语义独立的声明风格：

```clover
module @adder {
	port @left b4 input
	port @right b4 input
	port @result b4 output

^entry:
	%0 = read b4 @left
	%1 = read b4 @right
	%2 = add b4 %0, %1
	assign @result, %2
}
```

Port 是模块连接点，不是具有软件链接地址的 global，通常不携带软件式的存储对齐和初始化值。`read` 取得端口当前值，`assign` 表示连续驱动；`@name` 表示具有稳定身份的端口，`%name` 表示操作产生的 SSA 临时值。当前实现的 `bN` 支持 1 至 64 位二态位向量。Hard IR 后续还需要定义模块实例、信号连接、组合运算、寄存器、时钟、复位及仿真事件；可综合 RTL 和完整事件仿真应作为不同的 lowering 阶段，不在初始 Hard IR 中混为一种语义。

Hard IR 位向量的位编号与 Soft IR 对象在内存中的字节序是不同的语义。`{endian}` 规定多字节内存值的字节序，默认 little endian；它不决定硬件位向量的索引方向、packed 字段位置或端口连接顺序。`bN` 的规范位编号为 bit 0 至 bit N-1，其中 bit 0 是最低有效位。导入具有显式索引范围的 HDL 向量时，前端必须保留源语言索引到该规范位编号的映射，不能仅凭 `{endian}` 反转位序。

Clover `struct` 类型定义的成员按文本顺序从 bit 0 向高位排列。这是 Clover 通用结构布局的规则，不覆盖 HDL 声明本身的布局语义。SystemVerilog packed struct 按声明顺序分配位：首个成员位于高位，后续成员依次向低位排列；packed array 的显式左、右界也必须保留，右界对应最低有效位。因而 `[N:0]` 与 `[0:N]` 的索引到位编号映射不同，不能仅保留位宽而丢失范围方向。HDL 前端应通过显式字段偏移/位映射属性，或等价的切片与拼接操作表达该布局；不得把源布局静默改成 Clover `struct` 的布局。这里的高低位布局不代表目标内存字节序，也不应称作内存大端/小端。

### Exec IR

Exec IR 是 WEL 等执行工具使用的机器语义表示。客户 ISA 前端将可执行文件中的指令译码并提升为 Exec IR；通用算术继续复用共享操作，客户机状态通过显式操作访问：

```clover
%left = exec.readreg i32 6
%right = exec.readreg i32 7
%result = add i32 %left, %right
exec.writereg i32 5, %result
```

Exec IR 还需要表达 PC、CSR、地址空间、异常、中断和翻译块退出。客户内存访问不能过早降低为普通 Soft IR `load/store`，否则会丢失地址转换、访问权限、对齐异常、MMIO 和自修改代码等语义。passed exec IR 可以由参考解释器执行，也可以由 WEL JIT 降低为宿主机器码直接执行。

## 工具链使用与命令选项

工具链当前由 `mgc`、`clover-opt` 和 `clover-riscv` 组成：`mgc` 将软件或硬件描述源代码转换为 AST 或 Clover IR，`clover-opt` 对 Clover IR 执行 Pass，`clover-riscv` 将 Clover Soft IR 转换为 RISC-V 汇编。

`mgc` 的命令格式：

```text
mgc [options] input...
```

| 选项 | 含义 |
| :--- | :--- |
| `--emit-ir` | 输出 Clover IR |
| `--emit-ast` | 输出前端 AST |
| `--relocation-model=MODEL` | 在 Clover IR 中记录 `static`、`pic` 或 `pie` 模式 |
| `--lango=c` | 选择生成 Soft IR 的 C 前端 |
| `--lango=cpp` | 选择生成 Soft IR 的 C++ 前端；`.cpp` 文件可自动选择 |
| `--lango=verilog` | 选择生成 Hard IR 的 (System)Verilog 前端；兼容入口为 `systemverilog`、`sv` |
| `--std=c99`、`--std=c11` | 选择 C 前端语言标准；默认使用当前已支持的最新标准 C11 |
| `--std=c++17` | 选择 C++ 前端语言模式，默认 C++17；支持范围见下节 |
| `--std=verilog-subset`、`--std=systemverilog-subset` | 选择 Verilog 或 SystemVerilog 可综合子集 |
| `-march=ARCH` | 选择目标架构：`x86`、`riscv`、`arm32` 或 `arm64` |
| `-mbits=32/64` | 选择目标机器位宽；会影响前端的目标宏和 C/C++ 指针宽度 |
| `-minst=ISA` | 指定目标指令集；具体取值由目标架构解释，例如 RISC-V 的 `im`、`imfd` |
| `-mabi=ABI` | 指定目标 ABI；RISC-V 支持 `ilp32{,f,d}`、`lp64{,f,d}`，C/C++ 前端据此选择兼容的数据模型 |
| `-Ipath`、`-I path` | 增加头文件搜索目录，可重复指定 |
| `-Fname[=value]` | 将一个选项传递给当前选中的语言前端 |
| `-Fdata-model=ilp32/lp64/llp64` | 选择 C/C++ 前端使用的数据模型，并检查与显式 `-mbits`、`-mabi` 的冲突 |
| `-g` | 在 Clover IR 中保留对应的源文件、行号和源代码注释 |
| `-o file` | 将结果写入指定文件 |
| `-h`、`--help` | 显示帮助信息 |
| `--` | 结束命令选项解析 |

前端选择顺序为：`--lango`、输入文件后缀、默认 C 前端；`.c` 选择 C 前端，`.cpp` 选择 C++ 前端，`.v/.sv` 选择统一的 `verilog` 前端，单次自动推断不能混用不同前端的文件。未指定 `--std` 时，`.v` 使用 Verilog 子集，`.sv` 或 `systemverilog`/`sv` 兼容入口使用 SystemVerilog 子集；同次输入含 `.v` 和 `.sv` 时整体使用 SystemVerilog 子集。源文件默认输出 AST，命令行源码默认输出 Clover IR；C++ 当前使用 `--emit-ir`。`-F` 选项由当前前端解释并严格验证。C 前端的头文件搜索、数据模型、预定义宏及 C99/C11 子集见 [C 前端用户手册](clover-c.zh.md)；C++ 用法见下节；硬件前端模式及限制见 [(System)Verilog 前端说明](../hwdesc-zh/hwdesc.zh.md)。`mgc` 将已指定的目标配置写入 Clover IR；`clover-riscv` 优先采用 IR 中的配置，并对显式命令行配置进行冲突校验。旧 IR 未记录目标字段时，后端沿用默认目标或命令行指定值。`--relocation-model` 只适用于生成 Soft IR 的前端。

`clover-riscv` 的命令格式：

```text
clover-riscv input.ir [options]
```

| 选项 | 含义 |
| :--- | :--- |
| `-mbits=32` | 选择 RV32 目标；当前代码生成支持 `i1/i8/i16/i32` 与 `ptr` 标量 |
| `-mbits=64` | 选择 64 位 RISC-V 目标 |
| `-minst=i` | 使用基础整数指令集 |
| `-minst=im` | 启用基础整数及乘除法指令集 |
| `-minst=imf` | 启用单精度硬浮点指令 |
| `-minst=imfd` | 启用单精度和双精度硬浮点指令 |
| `-mabi=lp64` | 浮点参数和返回值按照整数调用约定传递 |
| `-mabi=lp64f` | `f32` 参数和返回值使用浮点寄存器，`f64` 使用整数调用约定 |
| `-mabi=lp64d` | `f32`、`f64` 参数和返回值使用浮点寄存器 |
| `-mabi=ilp32` | RV32 整数调用约定；浮点值不在当前 RV32 代码生成子集中 |
| `-g` | IR 含源位置时输出当前汇编格式对应的源文件与行号信息 |
| `--asm=gcc` | 输出 GCC 工具链接受的 GNU 汇编语法 |
| `--asm=aasm` | 输出 Unisym `aasm` 接受的汇编语法 |
| `-o file` | 将汇编写入指定文件 |
| `-h`、`--help` | 显示帮助信息及已支持的目标信息 |

当前默认后端目标为 `-mbits=64 -minst=im -mabi=lp64 --asm=gcc`。RV32 当前限定为
整数标量和指针的基本代码生成；`i64`、浮点及按值聚合参数/返回尚不支持，后端会在
输出汇编前拒绝这些函数类型或操作。
`mgc` 默认记录 `static` relocation model；指定 PIC/PIE 时该设置随 Clover IR
传给后端。RISC-V 后端在 PIC/PIE 下会按符号定义、链接属性、visibility 和 binding
选择 PC-relative 或 GOT 地址形式；静态模式保留原有地址生成行为。汇编输出同时保留
外部定义的 ELF visibility 与 weak binding。

`globaladdr` 与 `funcaddr` 使用相同的地址选择规则：

| 符号情况 | Static | PIC | PIE |
| --- | --- | --- | --- |
| internal 定义 | PC-relative | PC-relative | PC-relative |
| external 强定义、default visibility | PC-relative | GOT | PC-relative |
| external 强定义、hidden/protected visibility | PC-relative | PC-relative | PC-relative |
| external 声明 | PC-relative | GOT | GOT |
| weak 定义或声明 | PC-relative | GOT | GOT |

可写 global 中的符号指针初始化在三种模式下都会输出地址数据 relocation；PIC 共享对象
和 PIE 下由后续链接器处理相应 relocation。当前 PIC/PIE 模式拒绝只读 global 中的符号
指针初始化，包括聚合初始化片段；Static 模式支持只读和可写 global 的这类初始化。
这是当前后端的限制。

直接函数调用根据 relocation model 和符号属性选择调用 relocation。下表中“定义”指当前
模块内有定义，“声明”指当前模块只有外部声明；“强定义”指 external linkage 且 strong
binding 的模块内定义，weak 项优先适用。CALL 和 CALL_PLT 表示 relocation 语义，不要求
汇编输出文本完全相同：

| 符号情况 | Static | PIC | PIE |
| --- | --- | --- | --- |
| internal 定义 | CALL | CALL | CALL |
| external 强定义、default visibility | CALL | CALL_PLT | CALL |
| external 强定义、hidden/protected visibility | CALL | CALL | CALL |
| external 声明 | CALL | CALL_PLT | CALL_PLT |
| weak 定义或声明 | CALL | CALL_PLT | CALL_PLT |
| 运行库 helper | CALL | CALL_PLT | CALL_PLT |

间接调用通过函数指针执行 `jalr`，不经过 PLT。外部声明在汇编模块开头输出；运行库
helper 在调用处按外部函数声明输出。运行库 helper 在 Static 下使用 CALL，在 PIC/PIE
下使用 CALL_PLT；GCC 汇编输出用 `call` 宏表达 PLT 调用，aasm 输出使用 `CALL_PLT`。
`lp64f` 要求 F 扩展，`lp64d` 要求 F、D 扩展。生成的汇编交给 GCC 或汇编器时，
应向后续工具传递相同的 `-mabi`。`--asm=aasm` 会输出 `[ARCH]`、`[BITS]`、
`[INST]`、`[ABI]` 目标指令，以及 aasm 的 section、符号、数据、地址和指令语法；
可使用 `aasm -march=riscv -f elf64` 生成目标文件。启用 `-g` 时，GNU 格式使用
`.file/.loc`，aasm 格式使用源行指令。汇编格式选项与目标位数、指令集和 ABI
选项相互独立。

## C++ 前端使用

```text
mgc --lango=cpp --emit-ir source.cpp -o source.ir
```

C++ 前端先按源码顺序完成整个翻译单元的语法与语义分析，保存类型明确的表达式、语句、符号及布局，再统一生成 Clover IR。普通名称仍遵循声明可见性规则，不会因后续存在声明而提前可用。

| 类别 | 当前支持 |
| :--- | :--- |
| 预处理 | `#include`、`#define`（对象式/函数式宏）、`#undef`、`#if/#ifdef/#ifndef/#elif/#else/#endif`；`defined X`、`defined(X)`、嵌套条件、反斜杠续行，以及宏的 `#`、`##` 和重扫描；Magice 扩展允许在 `#if/#elif` 中使用 `sizeof(内建标量类型或指针类型)`（含 `bool`），尺寸取自目标数据模型，不支持 typedef、记录、数组和表达式操作数 |
| 语言模式 | `--std=c++17`（默认）；其他标准选项报错；具体语法支持范围见本表 |
| 头文件查询 | `#if/#elif` 支持 `__has_include("file")`、`__has_include(<file>)` 及宏生成的文件名，搜索顺序与 `#include` 相同；只返回可用性，不处理文件内容；支持 `defined(__has_include)` |
| 预定义宏 | `_INC_CPP` 为所选 C++ 标准年份，C++17 为 `2017`；另有 `_DEV_MGC=1`、`__FILE__`、`__LINE__`；与 C 共用目标类型宏 `__INT8/16/32/64_TYPE__`、`__UINT8/16/32/64_TYPE__`、`__SIZE_TYPE__`、`__PTRDIFF_TYPE__`、`__INTPTR_TYPE__`、`__UINTPTR_TYPE__`、`__INTMAX_TYPE__`、`__UINTMAX_TYPE__`，按目标数据模型映射为内建整数类型；目标宏 `__BITS__`、`__ARCH__`、`__ARCH_ENUM__`、`__ARCH_CODE__` 按已有目标配置生成；暂不定义 `__cplusplus`、`__STDC__`、`__STDC_VERSION__` |
| 基础类型 | `void`、`bool`、`char`、`short`、`int`、`long`、`long long`、`float`、`double`、`long double`；整数接受合法的 `signed/unsigned` 组合；`char`、`signed char` 和 `unsigned char` 是不同类型；目标字节须为 8 位 |
| 数据模型 | `-Fdata-model=ilp32/lp64/llp64`；`char/short/int/long long` 为 8/16/32/64 位，`long` 与指针分别为 ILP32 的 32/32、LP64 的 64/64、LLP64 的 32/64 位；未指定时按目标配置选择 |
| 布尔类型 | `true/false`、标量到 `bool` 的转换；对象占 1 字节，Clover 对象存储使用 `i8`，布尔运算值使用 `i1` |
| 浮点类型 | `float/double/long double` 对应 `f32/f64/f128`，尺寸和对齐读取目标布局；当前要求分别为 binary32/binary64/binary128；支持对象、指针、定长数组及记录成员；浮点条件和转 `bool` 使用与零不等的比较，保留负零及 NaN 比较语义 |
| 函数 | 整数、浮点或指针参数与返回值、`void` 返回值、声明与定义、递归、直接及函数指针调用；命名空间作用域自由函数支持基础的按参数类型重载选择；空参数列表或 `(void)` 表示零参数；数组及函数形参调整为指针，参数最外层 `const` 不影响函数类型和名称修饰；窄整数在 Clover 函数边界显式扩展到 `i32`，浮点参数保持 `f32/f64/f128`；直接及间接可变参数调用均执行整数提升及 `float` 到 `double` 的提升 |
| 默认实参 | 普通函数、成员函数及构造函数支持 `Type name = expression`；名称在声明处绑定，每次省略实参的调用重新求值。同一作用域的重声明可补充默认值，重复指定或默认参数之后缺少默认值时报错；块内声明与外层默认值隔离。重载按显式实参选择后补齐默认值，函数指针调用不继承默认值；函数类型、名称修饰及 ABI 不变。类内默认表达式可引用后声明的成员及完整类尺寸，支持已有 `constexpr` 求值；不支持函数模板默认实参，引用默认值沿用现有左值绑定限制 |
| 函数模板 | 支持自由函数的 `class/typename` 类型形参、多个类型形参、从实参推导类型、`T` 与 `T*` 形参、已选中特化的缓存及 Itanium 弱符号；模板体在首次实例化时进行语义分析；支持显式整数/枚举非类型实参及其后的类型推导；暂不支持从依赖数组长度推导非类型实参、显式特化及模板重载偏序 |
| 返回类型推导 | 支持函数定义使用 `auto` 返回类型，按所有 `return expression;` 的去左值类型推导结果；要求至少一个非空返回值，所有返回路径类型一致；支持普通函数和函数模板的实例化，推导完成后再生成 Clover 函数签名；暂不支持 `auto` 局部变量、`decltype(auto)`、`auto&`/`auto&&` 返回类型和不同类型间的公共类型推导 |
| 记录返回与常量表 | 平凡 struct/class/union 可按值返回，支持明确返回类型及 `auto` 推导、普通/成员/模板函数和函数指针调用；复用 Clover `byval` 返回，运行期 ABI 由后端处理。`constexpr` 返回保留完整成员、数组元素、位域及 union 有效成员，指针保留原指向并检查悬空；结果可用于局部及全局聚合初始化。命名空间作用域的普通 `auto name = expression` 可推导对象类型，初始化仍须能编译期求值；`constexpr auto` 对象隐含 const。支持返回对象的临时存储及作为 const 引用实参，临时对象寿命延长和用户定义复制/移动尚不支持 |
| 参数包 | 自由函数模板支持末尾类型参数包 `class... Types` 和末尾函数参数包 `Types... values`，支持空包、显式类型实参、逐项类型推导及 `sizeof...(Types)` / `sizeof...(values)`；实例化后按各元素类型传参，链接名称保留包边界。暂不支持表达式展开、折叠表达式、非类型参数包，以及类模板和别名模板的参数包 |
| 推导指引 | 支持命名空间作用域的模板推导指引 `template<class T, class... Args> Array(T, Args...) -> Array<T, 1 + sizeof...(Args)>;`；局部和命名空间对象可由花括号初始化器省略模板实参，复用函数模板推导及原有聚合初始化检查；推导不执行初始化器，不生成函数符号。多个指引同时匹配时报歧义；构造函数自动生成的指引、复制推导候选及指引偏序暂不支持 |
| 类模板 | 支持命名空间作用域的类型形参及整数/枚举非类型形参、按需实例化、模板字段、类内类型别名、成员函数及嵌套类模板实参；支持基于类型形参的偏特化、指针/限定类型模式匹配和最特化项选择；实例类型按实参缓存并输出独立 Clover `type` 定义，成员函数链接名称包含模板实参；非类型实参按声明类型检查常量表达式及转换范围，并参与实例身份和 Itanium 名称修饰；支持直接值形参及固定整数值的偏特化、非类型别名模板实参；暂不支持指针/引用非类型形参、依赖运算式偏特化、模板默认实参、参数包和显式特化 |
| 对象 | 局部和命名空间作用域对象、逗号连续声明；支持以正整数常量表达式为维度的定长一维/多维数组及记录成员数组；全局指针可用此前声明对象的地址初始化 |
| `extern` | 支持普通对象和函数声明，可位于 `extern "C"` / `extern "C++"` 块内；无初始化器的 `extern` 对象输出为 Clover `declare global/constant`，有初始化器则是定义；同类型声明与后续定义合并，检查重复定义、类型及显式语言链接冲突；外层长度未知的数组可由后续声明补全；块内 `extern` 对象不分配局部存储、不向所在命名空间泄露可见名称，禁止初始化器；普通重声明继承此前实体的语言链接，嵌套语言链接块退出后恢复外层设置 |
| 命名空间 | 具名、嵌套、重复打开；支持 C++17 简写 `namespace dev::detail { ... }`，可与逐层嵌套形式混用；非限定名称向外层查找；支持 `dev::name` 和 `::dev::name`；命名空间及块作用域支持 `using namespace dev;`，包含传递导入、循环关系去重、名称歧义检查及函数/函数模板候选合并；暂不支持命名空间别名和 `using dev::name;` |
| 类型别名 | `typedef`、`using Name = Type;` 共用类型身份和作用域，支持基础类型、`void`、指针、定长数组、具名 record、函数类型及函数指针；`using` 还支持对象左值引用及引用别名的折叠；支持别名链、命名空间限定名称、块作用域遮蔽和同类型重声明；`typedef` 支持逗号连续声明；`const` 修饰别名代表的完整类型，函数类型及引用别名上的额外 `const` 忽略；支持定长数组左值引用；支持普通类内 `typedef/using`、`Class::Type` 和别名限定链，遵守类访问权限；命名空间作用域支持类型及整数/枚举非类型形参别名模板及具体实例化后的 `typename T::type` 查找；暂不支持类内别名模板、依赖类型参与模板声明签名及函数引用 |
| 枚举 | 命名空间及块作用域的 `enum`、`enum class/struct`、整数底层类型、整数常量表达式枚举值及自动递增；支持 `Enum::Item`、类型别名、遮蔽、对象、参数与返回值，名称修饰保留枚举身份；scoped enum 默认以 `int` 存储，只允许同类型比较和赋值，转整数须显式转换；普通枚举可提升为整数，未指定底层类型时按值域选择；支持 scoped enum 及指定底层类型的普通枚举前向声明；暂不支持类内枚举声明及 `bool` 底层类型 |
| 声明符与回调 | 括号声明符、数组指针、函数指针数组及成员、函数指针参数和返回值；函数名可转换为函数指针，支持 `&function`、`callback(...)`、`(*callback)(...)` 及成员回调；可变参数函数指针支持声明、传递及调用，允许零个固定参数或零个额外实参；内置 `para_list` 及 `para_ento/next/endo` 复用 C 前端的游标布局和 Clover `va.start/arg/end`，仅在可变参数函数中读取不宽于目标字长的整数或指针；窄整数和 `bool` 应按默认提升后的 `int` 读取。游标作为参数按地址传递，辅助函数与调用者共享游标进度；其扩展类型使用独立的名称修饰，不与宿主编译器的 `va_list` 混用。暂不支持浮点或聚合实参读取、游标复制及常量求值 |
| 记录类型 | 支持命名空间及类内的 `struct/class/union` 定义、前向声明、嵌套限定类型名和类外补全定义；类型按所属类隔离，访问遵守 public/protected/private；无名称定义支持 typedef、对象、逗号声明、指针、数组及现有成员功能，每次定义保留独立身份；首个直接指代无名称类型且无 cv 限定的 typedef 名用于链接名称，不建立同名标签；匿名 union 成员支持直接名称访问，匿名 struct 成员作为 Magice 扩展；保留嵌套布局、限定符、位域和 union 有效成员，参与初始化、平凡复制及常量求值；匿名 class 成员和块内记录定义尚不支持 |
| 成员 | 数据成员支持逗号连续声明、`.`、`->` 读写及连续访问；支持非虚成员函数的类内声明、同命名空间内类外定义、`this`、隐式字段访问及 `object.method()`/`pointer->method()`；支持尾部 `const`、const/非 const 重载及参数重载，常量对象只能调用 const 或静态成员，const 函数内的 `this` 指向常量对象，名称修饰遵循 Itanium；支持 `public/protected/private` 标签与类内同类访问，类外只能访问 `public`；`class` 默认私有，`struct/union` 默认公开；暂不支持尾部 `volatile` 和引用限定符 |
| 运算符重载 | 支持非静态成员 `[]`、一元 `+ - * ! ~`、二元 `+ - * / % & \| ^ << >> == != < <= > >=`，包括类内声明、定义及类外定义、const/非 const 与参数类型重载、显式 `object.operator+(argument)` 等调用、类模板和 `constexpr` 求值；允许标量、指针及引用结果，引用保留左值。运算符按各自一元/二元规则检查参数数量，禁止默认实参及省略号；使用普通 Clover 调用和 Itanium 运算符编码。非成员重载、记录按值参数、转换函数及其他运算符重载暂不支持 |
| 位域 | 支持整数、`bool`、枚举位域、常量表达式宽度、匿名位域及匿名零宽度分隔；宽度超过底层类型时，多出的位仅占布局空间。复用 C 前端的整数提升与按字节提取、掩码写回，支持普通及 packed 布局、聚合初始化、平凡复制和常量求值；Clover 布局使用 `bN`。禁止取地址和 `sizeof` 位域，暂不支持位域引用绑定及产生位域左值的 `?:` |
| 类内类型别名 | 支持类型别名用于字段、参数、返回值、构造函数和成员函数体；类外成员定义可访问本类私有别名，函数体中的局部声明可遮蔽类内别名；别名不占对象尺寸，同一类内重复或与成员冲突的名称报错；类内不允许 `using namespace` |
| 布局 | struct/class 顺序布局、union 重叠布局；默认按成员类型对齐；空记录尺寸与对齐为 1 字节；Magice 扩展 `packed` 紧排成员，`alignb(bytes)` 指定记录、成员或对象对齐，接受 1 至 16 的二次幂常量，不得降低现有对齐 |
| `sizeof` | 支持 `sizeof(Type)` 与 `sizeof expression`，结果使用目标 `size_t` 对应无符号整数类型；数组保留完整尺寸，引用取被引用类型尺寸；操作数仅做语法和类型检查，不执行副作用；拒绝 void、函数及不完整对象类型 |
| `volatile` | 支持基础类型与每层指针的限定、别名、模板推导、引用绑定和 Itanium `V` 编码；对象读写生成 Clover `load/store volatile`，常量求值拒绝易变访问；不表示原子访问或内存屏障，易变聚合复制暂不支持 |
| 初始化 | 无初始化器的全局对象清零，普通局部对象不自动初始化；自动局部及全局聚合支持显式花括号的嵌套记录、定长数组和成员数组；struct/class 按成员顺序初始化，union 只初始化首成员，空列表与省略子对象递归清零；全局聚合元素须为常量表达式，可含静态对象地址；列表执行窄化转换检查，元素过多报错；同类型平凡记录支持 `T b = a`、`T b(a)`、`T b{a}` 和 `T b = {a}`，包括嵌套记录、数组成员及 union，复制得到独立对象，指针成员保留原指向 |
| 静态指针初始化 | 普通全局、块内 `static` 标量和全局聚合中的指针初始化使用表达式分析，支持显式整数转指针、函数及对象地址和对象地址加数；数值指针按目标指针位宽存储，复用 C 前端的数值转换规则，不访问宿主地址。编译期折叠整数转指针不代表满足 `constexpr` 要求；`constexpr` 继续拒绝重解释转换，动态初始化仍不支持 |
| 删除函数 | 普通函数、成员函数、现有构造函数和函数模板支持 `= delete;`；删除定义须是首次声明，可省略形参名称。删除函数保留为重载候选，最终选中时才报错，取地址或在未求值表达式中使用也报错；不输出对应 IR 函数。C++17 下，仅有删除构造函数且符合聚合条件的记录仍可用花括号初始化成员；普通构造调用仍检查删除状态。暂不支持 `= default`，复制/移动特殊成员沿用现有限制 |
| 构造函数 | 支持无继承、无虚函数记录的构造函数声明、重载、类内定义及同命名空间内类外定义；支持默认构造、直接初始化和非显式转换构造，形参沿用标量、对象指针及左值引用；成员初始化列表按成员声明顺序执行，支持成员数组、嵌套记录和 union 的单个成员初始化；`constexpr` 构造可用于常量求值 |
| 整数字面量与转换 | 十进制、八进制、十六进制和二进制整数及 `U/L/LL` 后缀；普通单字符字面量类型为 `char`；整数提升、通常整数算术转换、截断和符号/零扩展；除法和比较按转换后类型选择有无符号语义 |
| 命名类型转换 | `static_cast<T>(expr)` 支持数值、枚举、`void`、空指针、保留限定符的对象指针/`void*` 转换、同类型左值引用及按目标函数指针选择重载；`const_cast` 只改变相似对象指针或左值引用的 `const/volatile`；`reinterpret_cast` 支持指针与足够宽的整数互转、对象指针互转、函数指针互转及对象左值引用重解释，不能去除限定符，不能用于核心常量表达式；`dynamic_cast` 支持同一完整记录类型的指针和左值引用及增加限定符。右值引用、临时对象引用绑定、用户定义转换、继承和 RTTI 转换尚不支持。转换复用现有 Clover 指令，引用结果保留左值 |
| 引用 | 支持对象左值引用 `T&`、`const T&` 的局部绑定、参数和返回值；普通函数、成员函数及函数指针调用的引用返回结果保留左值，可赋值、取地址、继续绑定引用或访问成员；支持同类型左值分支的 `?:`，只执行所选分支 |
| 常量求值 | 支持整数、`bool`、三种浮点、对象指针、记录和定长数组的 `constexpr` 对象，以及块内左值引用；必须常量初始化，对象隐含 `const`。`constexpr` 函数隐含 `inline`，支持普通函数、函数模板及成员函数的标量、对象指针和左值引用参数与引用返回，包括局部修改、分支、循环及递归，也允许正常运行期调用；同一函数各次声明须一致带上 `constexpr` |
| 浮点字面量与转换 | 十进制、科学计数法、十六进制浮点；无后缀为 `double`，`f/F` 为 `float`，`l/L` 为 `long double`；支持整数与浮点、三种浮点精度之间的隐式转换，以及通常算术转换；复合赋值计算后转换回左侧类型 |
| 表达式与语句 | 括号、一元 `+/-/!/~`、前置及后置 `++/--`、取地址 `&`、解引用 `*`、定长数组对象下标 `[]`、指针相等比较及空指针判断、四则运算、整数 `%`、位运算 `&/^/\|`、移位 `<< / >>`、短路逻辑 `&&/\|\|`、逗号表达式、其他比较、`=` 及算术/位运算/移位复合赋值、复合语句、空语句、`return`、`if/else` |
| 循环 | `while`、`do-while`、普通 `for`，支持嵌套、单语句及空循环体；`for` 支持声明初始化和省略子句；`break/continue` 作用于最近的循环，`for` 的 `continue` 先执行步进；暂不支持条件声明和范围 `for` |
| 指针与限定符 | 多级对象指针、函数指针、各层 `const/volatile`；完整对象指针支持 `p+n`、`n+p`、`p-n` 和相容指针相减，步长包含完整数组或记录尺寸；指针关系比较使用无符号地址语义；隐式对象指针到 `void*` 转换保留所指对象限定，不允许隐式反向转换或函数指针到 `void*` 的转换；多级指针转换检查中间层限定符；值为零的整数字面量可作空指针常量 |
| 符号 | 默认函数及命名空间对象按 Itanium 规则生成链接名称，全局 `main` 保留原名；支持 `extern "C"` 和 `extern "C++"` 单条声明及花括号块，C 链接函数/对象使用源名称，C++ 链接沿用 Itanium 规则；同一实体的链接方式冲突及重复外部符号名报错 |

内置前置 `++/--` 和赋值表达式保留左值，后置 `++/--` 返回旧值；C++17 下禁止自增、自减 `bool`。赋值及复合赋值先执行右侧，再执行左侧求址，左侧只求值一次；移位先执行左侧，两边分别整数提升，结果取提升后的左侧类型。整数取余和右移按运算类型区分有无符号，复合赋值最终转换回对象类型。`&&/||` 从左到右短路求值，结果为 `bool` 非左值；操作数支持整数、浮点和指针，`&&` 优先于 `||`，被跳过的右侧仍接受语法和类型检查。运算符重载范围见上表。

常量求值支持整数四则、位运算、比较、转换及短路逻辑，以及目标 `f32/f64/f128` 的四则、比较、正负号及数值转换。浮点运算使用整数位模式计算，按各目标精度最近偶数舍入，保留负零与次正规数；除零、非有限值、浮点溢出及越界浮点转整数报错，不模拟严格浮点环境。函数内支持局部标量及聚合对象初始化和修改、`if/else`、`while/do-while/for`、`break/continue`、嵌套作用域及递归调用。循环体内局部对象每次进入建立新身份；`for` 的 `continue` 先执行步进，`do-while` 的 `continue` 转向条件。指针和引用按完整对象、成员/数组元素身份及字节偏移求值，可跨调用访问求值期间创建的对象，记录可通过 `T&`/`const T&` 参数传递；检查空指针、越界、只读对象和离开作用域或返回函数后的悬空访问。最终指针常量仅保留空值或静态对象的符号与加数，不能保留自动对象地址；运行期有效的重解释转换不因此成为常量表达式。

拒绝求值之外的运行期对象读取或修改、非 `constexpr` 调用、定义前的函数求值、有符号溢出和非法移位。命名空间 `constexpr` 对象使用内部链接，块静态 `constexpr` 标量也可初始化；C++17 `constexpr` 函数内禁止静态局部声明及未初始化局部对象。数组长度接受当前支持的整数常量表达式及 `constexpr` 调用，适用于对象、成员、类型别名、数组指针及数组形参，检查正值和目标位宽，运行期长度报错。自动局部和命名空间作用域的 `constexpr` 聚合支持显式花括号初始化、嵌套成员及数组元素常量读取，也可用于数组长度。平凡记录复制按子对象保存常量值、初始化状态及联合体有效成员；含 `const` 成员或私有成员的记录不会仅因这些成员而被禁止复制初始化。全局复制和构造初始化须能常量求值，不生成全局运行期初始化代码。每个联合体子对象独立跟踪有效成员；通过成员、指针或引用读取非有效成员报错，C++17 常量求值中不允许通过赋值切换有效成员；运行期不受此限制。返回引用保留原对象身份，常量求值检查返回后的悬空访问；普通成员调用不获得构造期间的初始化权限。命名空间引用、临时对象生命周期延长、间接常量调用、`if constexpr` 和 `constexpr` 数据成员尚不支持。设有执行步数及嵌套深度上限。

循环条件在每次检查时重新求值，允许包含短路逻辑和副作用；`do-while` 至少执行一次循环体，尾部须有分号。`for` 初始化仅执行一次，其声明在条件、步进和循环体内可见，循环结束后失效；循环体最外层不能重声明初始化项中的名称，更深的嵌套块可以遮蔽。逗号表达式从左到右执行，结果保留最右侧的类型和值类别；函数实参和声明中的分隔逗号不受影响。

类型别名不分配存储、不改变链接名称，右侧类型须在定义处可见。`using namespace` 只影响其后的名称查找，不复制符号或改变其归属；块内指令离开作用域后失效，命名空间内指令在重新打开该命名空间时仍有效，目标命名空间后续追加的声明从各自声明处起可见。限定查找优先直接声明；非限定查找按作用域及最近共同外围命名空间合并导入名称。本地声明可遮蔽导入名称，不同对象重名报歧义，函数名称先合并候选再选择重载。模板按定义处有效指令及其自身块内指令查找，不继承调用者块内的导入。C++17 模式不允许 `using` 作 `for` 初始化项。

记录对象保留类型名称并输出为 Clover `type`；布局中的间隙以匿名 `bN` 表示。定长数组支持局部/全局对象、记录成员、正整数常量表达式维度和多维 `[]` 访问，支持数组到指针转换及对象指针下标；形参允许最外层省略数组长度。聚合初始化要求所有直接数据成员公开，具名嵌套聚合显式写花括号；匿名记录成员可省略对应括号。暂不支持一般花括号省略、指定初始化、由初始化器推导数组长度、块静态聚合初始化。列表禁止浮点转整数；整数缩窄、有无符号转换及整数转浮点仅在常量表达式满足目标范围或精确表示要求时放行，浮点缩窄允许目标范围内的常量舍入；普通赋值和显式转换不受列表窄化规则影响。指针支持对象、记录及函数指针、指针参数和返回值、`&`、`*`、`->`、指针相等比较，以及全局对象/函数地址初始化；完整对象指针支持按元素尺寸执行 `++/--/+=/-=`，支持普通指针加减、相容指针相减及关系比较；常量求值中的指针相减和顺序比较要求属于同一数组对象。支持局部左值引用、引用别名及 `T&`/`const T&` 参数和返回值，引用参数与返回值在 Clover IR 中按指针传递；支持 C 风格 `(T)expr` 的整数、浮点、指针、`void` 转换及整数与指针互转；不支持对 `void*` 解引用。支持命名空间作用域 `static`/`inline` 函数、块作用域静态标量对象、类静态成员函数声明与定义、类内成员函数定义（隐式 inline）及 `Class::function()` 调用；类内函数体及构造函数初始化列表在记录布局完成后分析，可以引用后声明的成员。类静态数据成员、C++17 inline 变量、类内函数重载、尾随 cv/ref 限定、析构函数、虚函数、继承及成员函数地址/指针仍不支持。构造函数暂不支持 `explicit`、可变参数、`= default`、委托构造、用户自定义复制/移动构造及构造临时对象表达式。记录整体赋值、按值参数、块内记录类型定义暂不支持。`packed` 不改变嵌套记录内部布局；对齐不足的成员不得直接绑定普通引用，也不能作为成员函数或构造函数的接收对象。记录对象已验证 RISC-V RV64 代码生成；现有 RV32 后端会拒绝聚合对象。C++ 前端复用 C 前端的预处理实现，直接消费保留位置的预处理 token；活动分支中的 `#include` 及 `#if sizeof(...)` 扩展明确报错，非活动分支中的 `#include` 跳过。标准库头文件暂不支持；宏展开结果仍须符合当前 C++ 语法子集。

浮点执行使用 RV64；`-minst` 决定可用指令，`-mabi` 决定参数和返回值传递方式，二者不能混为一谈。`long double` 使用目标 binary128，不使用宿主 `long double`；RV64 后端通过运行库 helper 执行 binary128 运算，参数及返回值按整数 ABI 传递，当前 RV32 后端不支持。字面量解析复用 C 前端实现：`float/double` 目前经过宿主 `double`，不保证任意长输入的精确舍入；`long double` 直接解析为 binary128 位模式。编译期整数到浮点及不同浮点精度之间的转换按位计算，使用最近偶数舍入，浮点转整数向零截断并检查范围。严格浮点环境留待后续扩展。

## 当前 Soft IR 语言设计

Clover Soft IR 是语言前端与目标后端之间的中间表示。前端负责把源语言语法树转换为 Soft IR；后端负责将 Soft IR 转换为相应目标的代码。本节描述 Soft IR 的语法与语义；前文中的 Hard IR 和 Exec IR 设计不改变本节内容。

IR 采用强类型、SSA、三地址形式：

```clover
%result = add i32 %left, %right
```

每个 `%` 值只能定义一次。源语言中可反复赋值的局部变量使用 `local`、`load` 和
`store` 表示，不在第一版引入 `phi`。

### 基本语法

| 形式 | 含义 | 示例 |
| :--- | :--- | :--- |
| `%name` | SSA 值 | `%sum` |
| `@name` | 函数 | `@main` |
| `^name` | 基本块 | `^entry` |
| `; text` | 行注释 | `; comment` |

启用前端调试信息时，模块使用 `source` 建立源文件编号，并在函数内用
`file`、`line` 两个伪指令选择后续 IR 指令的源位置：

```clover
source 1 "main.c"

func @main() -> i32 {
^entry:
    file 1
    line 3
    %0 = const i32 0
    ret i32 %0
}
```

`file` 和 `line` 的操作数均为 32 位无符号编号，不产生 SSA 值，也不会
直接生成机器指令。后端仅在启用 `-g` 时把它们转换为目标汇编的调试指令。

模块可在开头用一条逗号分隔的 `target` 指令记录已知的目标字段：

```clover
target arch riscv, bits 64, inst im, abi lp64, ptrbits 64
```

字段均可省略且不可重复；`arch` 是架构名，`bits` 是机器位宽，`inst` 是架构相关的
指令集选择，`abi` 是调用约定/ABI，`ptrbits` 是 `ptr` 的宽度。`bits` 当前接受
16、32 或 64，`ptrbits` 接受 32 或 64。旧格式 `target ptrbits N` 仍可读取，打印时
会规范化为新格式。后端必须核验自己支持目标及其位宽、指令集和 ABI，不可静默采用
冲突配置。`target relocation static|pic|pie` 仍独立记录 relocation model。

`target relocation static|pic|pie` 未写时按 `static` 处理。Global 和 Function 声明可在类型后附加 `visibility`
与 `binding` 属性，例如：

```clover
declare global @shared_value i32 visibility hidden binding weak
declare func @shared_function() -> i32 visibility protected binding weak
```

visibility 接受 `default`、`hidden`、`protected`，binding 接受 `strong`、`weak`；
默认分别为 `default` 和 `strong`，默认属性可省略。`internal` 表示 Clover 模块内
链接，不等同于 ELF `hidden` visibility。目标后端据此选择符号引用形式，并将支持的
visibility 与 binding 属性映射到目标对象格式。

第一版支持以下类型：

```text
void  i1  i8  i16  i32  i64  f32  f64  f128  ptr
```

整数类型本身不区分有符号和无符号；由 `sdiv`、`udiv` 和 `icmp` 的谓词
决定如何解释整数。`f32`、`f64`、`f128` 分别表示 IEEE 754 binary32、
binary64、binary128。
`ptr` 的实际位宽由 `target ptrbits` 约束，并由目标后端实现。

函数定义格式：

```clover
func @add(i32 %0, i32 %1) -> i32 {
^entry:
    %2 = add i32 %0, %1
    ret i32 %2
}
```

模块内部函数在 `func` 前使用 `internal`：

```clover
internal func @helper(i32 %0) -> i32 {
^entry:
    ret i32 %0
}
```

外部函数只声明签名：

```clover
declare func @putchar(i32) -> i32
```

函数声明只保留参数类型，不写参数 SSA 名，也没有基本块；后端可用它校验调用
签名，但不会为声明输出函数体。

### 指令

#### 值与内存

```clover
%value = const i32 42
%floating = fconst f32 1069547520
%long_double = fconst f128 0, 4611545280939032576
%copy = mov i32 %value

%address = local i32
%array = local i32, 12
%stack_marker = stacksave
%dynamic_array = local i32, %count align 4
%matrix = local i32[10][20]
%point = local @Point align 4
%buffer = local i8, 24 align 8
stackrestore %stack_marker
global @counter i32 = 0
declare global @external_values i32[] align 4
internal global @private_counter i32 = 0
global @points @Point[4] align 4 = 0
global @handler ptr align 8 = @handle
global @third ptr align 8 = @values + 8
internal constant @.L.clover.string.0 i8[4] = "abc"
global @packet i8, 16 align 8 = data {0: i8 1, 8: ptr @values + 4}
declare global @external_counter i32
%global_address = globaladdr @counter
%function_address = funcaddr @handle
%loaded = load i32, %address align 4
store i32 %value, %address align 4
memcopy %destination, %source, 12 align 4, 4
%next = ptradd i32 %address, %index
```

- `const`：产生整数常量。
- `fconst`：使用十进制整数写出的精确 IEEE 位模式产生浮点常量；`f128` 依次写
  低 64 位和高 64 位。
- `local`：创建函数局部存储，结果类型为 `ptr`；对象类型可以是标量、`bN`、
  命名 struct/union 或数组。旧式可选元素数量仍可表示连续数组存储；类型后缀可
  精确保留多维数组。元素数量也可以是整数 SSA 值，此时存储尺寸在运行期确定。
  可选的 `align` 指定以字节计的存储对齐，且必须是二的幂。动态 `local` 的结果
  在恢复其分配前取得的栈位置后失效。
- `stacksave`：取得当前动态局部存储位置，结果类型为 `ptr`。
- `stackrestore`：恢复此前由 `stacksave` 取得的位置，并释放其后创建的动态局部
  存储；同一位置之后的多个动态对象可以由一次恢复共同释放。
- `global`：定义具有静态存储期的模块级对象；可选的 `align` 指定对象对齐。
  `data` 初始化器由“字节偏移、标量类型、常量值”片段组成，未覆盖的对象区域补零；
  片段保留标量类型，由后端按照目标字节序输出，不要求前端提前编码原始字节。
  标量 `ptr` 对象及 `data` 中的 `ptr` 片段可使用 `@symbol`、`@symbol + N` 或
  `@symbol - N` 初始化，由目标文件或链接阶段完成地址重定位。`N` 是十进制字节
  加数，而不是元素下标；非零加数当前只用于全局对象符号，函数符号只接受零加数。
- `constant`：定义模块内部的只读聚合数据；初始化列表的元素数量必须与声明数量一致。
- `i8[N]` 的字节数组可用双引号字符串初始化。字符串转义按字节解码；数据不足 `N`
  字节时末尾补零，超出时拒绝。支持 `\0`、`\n`、`\r`、`\t`、`\"`、`\\` 和
  `\xHH`。字符串本身不隐式附加零，因此 `i8[4] = "abc"` 与 `i8[4] = "abc\0"`
  的字节结果相同；数字列表仍可表示任意字节序列。
- `declare global` / `declare constant`：声明由其他模块提供存储的模块级对象，不分配
  存储且不携带初始化值；`globaladdr` 可以引用这种声明，最终由链接器解析符号。
- `internal`：可用于 `global`、`constant` 或 `func`，表示符号只在当前 Clover
  模块中可见；它与对象是否只读相互独立。
- `globaladdr`：取得模块级对象的地址，结果类型为 `ptr`。
- `funcaddr`：取得模块级函数的地址，结果类型为 `ptr`。
- `mov`：复制一个 SSA 值，不读写内存。
- `load`：从 `ptr` 地址读取值；可选的 `align` 表示地址至少具有多少字节对齐；`load volatile i32, %address align 4` 标记不可省略的易变读取。
- `store`：向 `ptr` 地址写入值，不产生结果；同样可以携带可选的 `align`；`store volatile i32 %value, %address align 4` 标记不可省略的易变写入。
- `memcopy`：在两个 `ptr` 对象之间复制固定字节数；允许源和目标地址完全相同，
  但不保证部分重叠时的复制结果。两个 `align` 值依次表示目标和源地址的最低
  已知字节对齐。
- `ptradd`：将整数索引乘以给定对象类型的完整存储大小，再加到 `ptr` 地址；
  对象类型可以是标量、命名 struct/union 或数组，结果类型为 `ptr`。

`global`、`local`、`load` 和 `store` 的 `align N` 均以字节为单位，且 `N` 必须是正的
二次幂。内存访问未写 `align` 时按照访问类型的自然对齐处理；显式写出的值表示
前端能够保证的最低地址对齐。后端若不能直接完成低于自然对齐的访问，必须拆分
访问或明确拒绝，不能静默假设地址已自然对齐。当前 RISC-V 后端会把未对齐的
`i16`、`i32`、`i64` 访问拆成按小端顺序组合或分解的字节访问。
`f32`、`f64`、`f128` 的未对齐访问也会通过整数位模式拆分为字节访问。

`volatile` 只用于 `load/store`，变换须保留实际执行路径上的易变访问及其先后关系；它不保证原子性，不隐含内存屏障。低对齐访问仍可拆成多个机器访问，不能用于要求单次完整字宽访问的 MMIO。

`mov` 不统一表示 `load` 和 `store`。三者虽然都可能降低为机器的移动指令，
但在 IR 中具有不同语义：`mov` 没有副作用，`load` 读取内存，`store` 修改
内存。分开后，优化器不需要根据操作数形式猜测指令是否访问内存。

#### 整数运算

```text
add  sub  mul
sdiv udiv
srem urem
and  or   xor
shl  lshr ashr
```

统一格式为：

```clover
%result = add i32 %left, %right
```

`sdiv`、`srem` 和 `ashr` 按有符号整数处理；`udiv`、`urem` 和 `lshr`
按无符号整数处理。
`shl`、`ashr`、`lshr` 的结果类型和左操作数类型一致，右操作数可以是另一种
整数类型，以保留 C 等前端分别对两个操作数执行整数提升后的结果。

#### 浮点运算与比较

```clover
%sum = fadd f32 %left, %right
%negative = fneg f64 %value
%quotient = fdiv f64 %value, %divisor
%extended = fmul f128 %left, %right
%condition = fcmp lt f64 %left, %right
```

浮点四则运算使用 `fadd`、`fsub`、`fmul`、`fdiv`。`fneg` 接受一个同类型的 `f32/f64/f128` 操作数并翻转符号位，不执行浮点减法，保留正负零和 NaN 的其余位模式。`fcmp` 的结果为 `i1`，
支持 `eq`、`ne`、`lt`、`le`、`gt`、`ge`；谓词遵循 C 对 NaN 的比较结果。

#### 比较

```clover
%condition = icmp slt i32 %left, %right
```

`icmp` 的结果类型总是 `i1`。比较谓词包括：

```text
eq ne
slt sle sgt sge
ult ule ugt uge
```

#### 整数转换

```clover
%small = trunc i64 %value to i32
%wide1 = zext i8 %value to i32
%wide2 = sext i8 %value to i32
```

- `trunc`：截断高位。
- `zext`：零扩展。
- `sext`：符号扩展。

#### 整数与指针转换

```clover
%address = inttoptr i64 %integer to ptr
%integer = ptrtoint ptr %address to i64
```

- `inttoptr`：把整数位模式转换为目标地址；前端应先把整数调整到目标指针位宽。
- `ptrtoint`：把地址位模式转换为指定宽度的整数，目标较窄时保留低位。

这两条指令明确表达地址空间与整数域之间的转换，不能使用 `mov` 代替。

#### 浮点转换

```clover
%single = fptrunc f64 %wide to f32
%wide = fpext f32 %single to f64
%long_double = fpext f64 %wide to f128
%floating1 = sitofp i32 %signed to f64
%floating2 = uitofp i32 %unsigned to f64
%signed = fptosi f64 %floating to i32
%unsigned = fptoui f64 %floating to i32
```

`fptosi`、`fptoui` 转换为整数时向零舍入。浮点常量和转换在 IR 中不记录
软浮点或硬浮点策略，该选择由目标后端完成。

#### 控制流

```clover
jmp ^target
br i1 %condition, ^true, ^false
ret void
ret i32 %value
```

每个基本块必须以 `jmp`、`br` 或 `ret` 结束，不允许隐式跳转到下一个
基本块。

#### 函数调用

```clover
%result = call i32 @add(i32 %0, i32 %1)
%indirect = call i32 %callee(i32 %0, i32 %1)
%variadic = call i32 %callee(i32 %0, ..., i32 %1)
call void @abort()
```

直接调用使用 `@函数名`，间接调用使用 `ptr` SSA 值。调用的参数和返回类型必须
与源语言函数类型一致；具体的参数寄存器、返回值寄存器和栈布局由目标后端按照 ABI 处理。

可变参数函数在固定参数末尾写 `...`；调用实参列表也用 `...` 分隔固定部分和可变部分，标记本身不计为实参。没有额外实参时仍保留末尾的 `...`，零固定参数调用则以 `...` 开头。边界按显式 IR 实参计数，包括前端已展开的固定参数，不包含后端插入的隐藏返回地址。直接调用的边界须与函数声明一致；旧 IR 的命名调用仍可从声明推断边界，无标记的间接调用按非可变参数调用处理。默认参数提升由源语言前端完成，后端依据边界选择 ABI 传递规则。

通用聚合按值参数使用 `byval @类型 %地址`，调用
实参使用相同标记；其中 `%地址` 指向独立对象副本。聚合返回类型在函数签名中写作
`-> byval @类型`，`call byval @类型` 的 SSA 结果是调用方保存返回对象的地址，
`ret byval @类型 %地址` 返回该对象。该表示保留完整类型，不把成员拆成目标相关的标量参数。
RISC-V 后端按 ABI 将不超过两个 XLEN 字的聚合拆为整数块传递，
更大的聚合按地址传递；调用方提供的独立副本保证按值语义。递归硬浮点聚合分类尚未完成。

聚合不作为普通 SSA 标量值；按值参数和返回通过对象地址表示。当前暂不支持指针差值、
`phi` 和原子操作。RISC-V
后端支持 F/D 硬浮点运算，并通过 libgcc helper 降低 binary128 运算；可按
`lp64`、`lp64f`、`lp64d` 处理标量浮点参数和返回值。超出可用参数寄存器而
需要栈传参的标量参数由后端 ABI 决定具体布局；多字参数可按 ABI 在寄存器与栈间拆分。

变参访问使用 `va.start ptr %列表`、`%值 = va.arg i32 %列表` 和 `va.end ptr %列表`；
`va.arg.u` 表示无符号整数读取。列表对象的表示由目标 ABI 决定。当前 RISC-V 后端支持
整数和指针的单字变参读取，并在函数入口保存剩余整数参数寄存器；更宽类型及其他目标的
变参列表布局尚未实现。
