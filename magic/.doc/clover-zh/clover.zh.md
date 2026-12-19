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
| `--std=verilog-subset`、`--std=systemverilog-subset` | 选择 Verilog 或 SystemVerilog 可综合子集 |
| `-march=ARCH` | 选择目标架构：`x86`、`riscv`、`arm32` 或 `arm64` |
| `-mbits=32/64` | 选择目标机器位宽；会影响前端的目标宏和 C 指针宽度 |
| `-minst=ISA` | 指定目标指令集；具体取值由目标架构解释，例如 RISC-V 的 `im`、`imfd` |
| `-mabi=ABI` | 指定目标 ABI；RISC-V 支持 `ilp32{,f,d}`、`lp64{,f,d}`，C 前端据此选择兼容的数据模型 |
| `-Ipath`、`-I path` | 增加头文件搜索目录，可重复指定 |
| `-Fname[=value]` | 将一个选项传递给当前选中的语言前端 |
| `-Fdata-model=ilp32/lp64/llp64` | 选择 C 前端使用的数据模型 |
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

| 类别 | 当前支持 |
| :--- | :--- |
| 基础类型 | `int` 为 32 位、对齐 4 字节；目标字节须为 8 位；比较表达式产生布尔值 |
| 函数 | `int` 返回值、`int` 参数、声明与定义、递归和普通调用；空参数列表或 `(void)` |
| 对象 | 局部和命名空间作用域对象、逗号连续声明；支持正十进制字面量维度的定长一维/多维数组及记录成员数组；局部指针初始化接受指针或 `0`，全局初始化接受十进制整数、负值、`0` 或此前声明对象的地址 |
| 命名空间 | 具名、嵌套、重复打开；非限定名称向外层查找；支持 `dev::name` 和 `::dev::name` |
| 记录类型 | 命名空间作用域 `struct/class/union` 的具名定义与前向声明；成员接受 `int`、指针或已完整定义的记录类型；支持指针成员及自引用结构；支持 `Point` 和 `dev::Point` 类型名 |
| 成员 | 逗号连续声明、`.`、`->` 读写、连续成员访问；`public/protected/private` 标签，外部访问仅允许 `public`；`class` 默认私有，`struct/union` 默认公开 |
| 布局 | struct/class 顺序布局、union 重叠布局；按成员类型对齐；空记录尺寸与对齐为 1 字节 |
| 初始化 | 无初始化器的全局对象清零，普通局部对象不自动初始化；记录初始化列表暂不支持 |
| 表达式与语句 | 十进制整数、括号、一元 `+/-`、取地址 `&`、解引用 `*`、定长数组对象下标 `[]`、指针相等比较及空指针判断、四则运算、其他比较、`=`、`+=`、`-=`、`*=`、`/=`、复合语句、空语句、`return`、`if/else` |
| 符号 | 函数及命名空间对象按 Itanium 规则生成链接名称，全局 `main` 保留原名 |

记录对象保留类型名称并输出为 Clover `type`；布局中的间隙以匿名 `bN` 表示。定长数组支持局部/全局对象、记录成员、正十进制字面量维度和多维 `[]` 访问；数组初始化、数组到指针转换、数组参数退化及通过普通指针进行下标访问暂不支持。指针支持对象与记录指针、指针参数和返回值、`&`、`*`、`->`、指针相等比较，以及全局对象地址初始化；不支持指针算术、函数指针、整数与指针的显式转换，也不支持对 `void*` 解引用。记录对象已验证 RISC-V RV64 代码生成；现有 RV32 后端会拒绝聚合对象。记录整体赋值、按值参数与返回值、初始化列表、成员函数、`static` 成员、继承、块内及类内类型定义暂不支持。C++ 前端当前复用 C 的词法扫描器进行分词及注释处理，尚未接入 C 预处理器；预处理指令和标准库头文件不在当前子集中。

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
- `load`：从 `ptr` 地址读取值；可选的 `align` 表示地址至少具有多少字节对齐。
- `store`：向 `ptr` 地址写入值，不产生结果；同样可以携带可选的 `align`。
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
%quotient = fdiv f64 %value, %divisor
%extended = fmul f128 %left, %right
%condition = fcmp lt f64 %left, %right
```

浮点四则运算使用 `fadd`、`fsub`、`fmul`、`fdiv`。`fcmp` 的结果为 `i1`，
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
call void @abort()
```

直接调用使用 `@函数名`，间接调用使用 `ptr` SSA 值。调用的参数和返回类型必须
与源语言函数类型一致；具体的参数寄存器、返回值寄存器和栈布局由目标后端按照 ABI 处理。

可变参数函数在固定参数末尾写 `...`。通用聚合按值参数使用 `byval @类型 %地址`，调用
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
