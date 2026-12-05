; Expected: valid DWARF compilation unit, file/line tables, ranges, and CFI.

bits 64

%ifdef DEBUG_INVALID_CFI
	[DEBUG cfi_endproc]
%endif

global aasm_arch_x86_64_debug

section .text
aasm_arch_x86_64_debug:
	[DEBUG cfi_startproc]
	[DEBUG cfi_def_cfa_offset 16]
	times 300 db 0x90
	[DEBUG cfi_def_cfa_offset 32]
	ret
	[DEBUG cfi_endproc]

section .text.extra exec
%line 1+1 debug-extra.a
	nop

section .data
debug_value:
	dw 1
