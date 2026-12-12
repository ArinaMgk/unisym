# AASM 开发概览

## 代码职责

- `aasm-prep.cpp` 实现 Preprocessor。
- `aasm.cpp` 负责程序入口、目标初始化、运行模式分派和输入输出生命周期。
- `aasm-assembler.cpp` 实现 Assembler，负责架构无关的多遍调度、directive 处理和
  pass 收敛。
- `aasm-statement.cpp` 负责标签、`EQU`、`TIMES`、数据定义、保留空间和 `INCBIN`
  等架构无关汇编语句。
- `aasm-label.cpp` 和 `aasm-eval.cpp` 负责符号与表达式。
- `inc/cpp/Lango/Archend.hpp` 定义 Archend 的标准契约。
- `lib/cpp/Lango/Archend/Archend-x86.cpp` 是当前 x86 Archend 适配层，管理
  架构指令解析、编码与前向引用。
- `inc/cpp/Lango/Archend/x86` 和 `lib/cpp/Lango/Archend/x86` 分别保存 x86 内部头、
  解析器、编码器、生成输入和生成结果。
- `asm/todata` 和 `asm/data` 保存预处理宏等 AASM 通用生成输入与结果。
- `inc/cpp/Format/Code.hpp` 定义 Codeend 的标准契约和只读格式信息。
- `aasm-format.cpp` 负责 Codeend 注册、选择和现有格式函数表的适配。
- `lib/cpp/Format/Code` 保存现有 Codeend 格式实现，继续使用各格式原有文件名。

## 架构命名

AASM 使用 Preprocessor、Assembler、Archend 和 Codeend 描述内部职责。Archend表示架构相关的汇编解析和编码；Codeend 表示 BIN、ELF、COFF 等代码格式输出层。Magice 的 Frontend 和 Backend 保持原有含义，其中 Backend 输出汇编文本，再由GCC AS 或 AASM 处理。

## 日志


+8=2026111319 RISC-V 指令集选择已改为统一的目标扩展描述，支持多字母扩展及组合指令依赖。已增加Zifencei、带 predecessor/successor 的 `FENCE`，并补充 RV32/RV64 常用 C 压缩整数和浮点访存指令。

+8=2026111615 Archend 编码与解码注册已拆分；x86 寄存器、DREX、ModRM、SIB 和有效地址解码已移入 `Decoder-operand-x86.cpp`。

+8=2026112318 ARM32 已增加 `CORE cortex-m7` 与 `INST T32` 目标选择，并支持 T32 的基础 16 位数据处理、访存、短分支和寄存器跳转 Binary 编码。

+8=2026112321 AASM 命令行已支持 `-mcore`、`-minst` 和 `-mbits` 设置初始目标配置；`-ha` 会列出 ARM32 的 `CORE cortex-m7`。当输出格式不支持架构默认位宽且未指定 `-mbits` 时，按格式支持的位宽初始化目标。

+8=2026120219 RISC-V ELF32/ELF64 已增加 GD、IE、LE TLS 序列及对应 relocation，并补充 TLS 符号类型和回归覆盖。

+8=2026121122 AASM 目标架构改为延迟至首次输出时确定；未指定目标时默认从 x86、16 位配置开始，源文件可在输出前选择目标架构。

