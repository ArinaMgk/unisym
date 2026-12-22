# UNISYM

> [!NOTE]
> Unifying Library for Embedded and Cross-HostOS, Cross-IDE&Lango, Cross-Platform. E.g. STM32, MSP432, CW32, x86 and RISCV, etc. -- Doshou Haruno
>
> Implemented with C++, we make interfaces of C#(Native) and Rust for embedded platforms. If these is a need, it is easy to make an interface for ASM and C instantly.

![icon](./.picture/unisym.20240306.png) **[Universal Symbol System](http://unisym.org)**,
also known as ゆにッシンボル, or as 統象庫,
a lossless abstract system of programming and engineering,
including not only implementation, library, tool-kits, chroming engine and demonstrations.

![LasRelease](https://img.shields.io/badge/release-U2025ULTIMATE-aliceblue.svg)
![Supervisor](https://img.shields.io/badge/supervisor-azusa-violet.svg)
![Generation](https://img.shields.io/badge/generation-3:Public-pink.svg)
![DynamicVer](https://img.shields.io/badge/libversion-0.1-green.svg)

> [!IMPORTANT]
> The repository is open-sourced under of *Apache License 2.0*. If you copy the code and used for the public or commercial, please stipulate your <u>copying from *UNISYM* led by *ArinaMgk*</u>. 

**Hsyster** `HERSYS` (Alice.wiki Family)


Maintaining
- Hierarchical Data System: `HERNOT` and public `HEREPC`
    - Herepic
        - Style Color: <font color="#FF619D">Herpink</font> <!-- (R255, G97, B157, #double-0.618)  -->
        - TeX&PDF, HTML, Markdown
- `HERPRO` and static `HERDAT`
    - opensrc **UNISYM** (this Abstract Centre, Apache), up-to chip-level `arch-objfmt-env`
		- `Embedded` HAL for Cortex Series MCU/MPU
		- `Compiler`
			- Magice ([`mgc`](magice.org)) : Compiler for Marking/Software/HardwareDescription Language
			- AASM(`aasm`) assembler and `dasm`. Support x86/64, riscv, arm32 and aarch64
			- doscon.io/COTLAB(`cot`)
		- (Linker)
		- Kits
	- Wel (Xmulator) and Dinah (Processor and Controller Chip)
	- Mecocoa (General Hosted Environment), up-to board-level `board-arch-mode`
	- Websec (Webnet Server&Client and Secure) 
	- Witch(Graphics Rendering System) and Nova (Game)
		- `Graphic User Interface/Engine`: Memory, Mecocoa, (WinNT ...)
			- Controllers
		- `Graphic Specification`: (*TODO*) like OpenGL, DirectX, Vulkan. etc.
		- `Graphic Processing Engine` [JPEG](./inc/cpp/Device/Graphic/GPE-JPEG.hpp)... HardwareImageCodec
		- `Graphic Processing Unit`: [DMA2D](./inc/cpp/Device/GPU)...
		- `Screen Driver`

Suspended
- UNISYM.`IBM.BIOS` **Kasha** IBMx86 Legacy-BIOS ROM Firmware and Macros (UNDONE)

<font color="magenta">⚠︎ Before 2026-April, All the code are by hands, so these big changes and mistakes in codes may be forgiven.</font>

For example, there are harmonious identifications for linkage-identifiers and calling-parameters:

```C++
ConPrint("Hello") # Some script-interpret

ConPrint("Hello");/* CPL */

Con::Print("Hello");// C++ Static 
Con.Print("Hello");// C++ Dynamic / Global

ConPrint Hello_String; Assembly Macro

...
```

| Component        | For                                                     | As                                                         |
| ------------------ | ------------------------------------------------------------ | ------------------ |
| ASM `asm/` | sources(asm) <=> object | assembler and dis-assembler |
| DEM `demo/` | / | demonstrations and utilities |
| DOC `doc/` | / | documents, aka `HEREPC` |
| INC `inc/` | / | including files |
| LIB `lib/` | / | implementation source code |
| MGK `magic/` | sources => sources + list + depend + target | compiler, analyzer, translator, linker, synthesizer and modifier |
| WEL `wel/` |  | Si(T2-VM)/E(Soft)-mulator |

- Constructor (Wizard) now combined into Rosemana.

**Environment Variable**

Would better to set these environment variables, if using or building UNISYM:

- `uincpath`, points to INC, a must for developer

Below are disappearing:

- `ulibpath`, points to LIB, optional
- `ubinpath`, points to BIN, a must for user
- `uobjpath`, points to OBJ, temporary folder
- `msvcpath`, points to Microsoft Visual C++ SDK
- `hostarget`, like `_OPT_RISCV64`, define when no target is specified

Where is msvcpath:

```cmd
C:\Program Files\Microsoft Visual Studio\2022\Enterprise>which cl.exe
C:/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Tools/MSVC/14.44.35207/bin/HostX64/x64/cl.exe
```

Then we use `="C:/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Tools/MSVC/14.44.35207"`

> Visual Studio 2026 maybe: "`C:/Program Files/Microsoft Visual Studio/18/Enterprise/VC/Tools/MSVC/14.52.37025`"

**Covenants**

- Binary Processor
- Little Endian

**Optimization**

`-O2 -Wextra` for normal targets
- `-Os` for lite system, like `STM32F1`

**Consideration** these if going to modify or using the code:

- Catalog and Manual
- Dependence
- Attribute (especially Allocation)
- Assert, strict-check and erroproc
- Aflag
- Inline and side-effect

To reduce the size of basic header, you can remove some support like STM32Fx.

---

<!-- Contributors -->

[🍨 Buy us a coffee for UNISYM project](https://www.buymeacoffee.com/arinamgk) 

- ![Contributor ArinaMgk (Phina)](./.picture/phina.head.bmp) <del> ***Phina Ren***</del>, ***Azusa***(Ren's successor)

    - **Boudoir.**: http://phina.net, http://alice.wiki
    - **Nickname**: Azusa
    - **GitHubId**: `ArinaMgk` 
    - **EAddress**: arinachan@foxmail.com 

- ![Contributor Doshou Haruno](./.picture/haruno.head.jpg) ***Doshou Haruno*** 

    - **Homepage**: http://doscon.io and dosconio series
    - **Nickname**: Ayano
    - **GitHubId**: `dosconio` 
    - **EAddress**: dosconyo@gmail.com 
    - **Forkrepo**: [Dosconio-derived USYM](http://github.com/dosconio/unisym) 

- 皆さん～

