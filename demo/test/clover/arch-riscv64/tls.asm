; RISC-V ELF64 TLS relocation coverage.

[ARCH riscv]
[BITS 64]

EXTERN external_tls:tls
EXTERN __tls_get_addr

SECTION .tdata
GLOBAL local_tls:data
local_tls:
	DD 1
local_only_tls:
	DD 2

SECTION .tbss
GLOBAL zero_tls:data
zero_tls:
	RESD 1

SECTION .text
GLOBAL tls_global_dynamic:function
tls_global_dynamic:
	LA.TLS.GD a0, external_tls
	CALL_PLT __tls_get_addr
	RET

GLOBAL tls_initial_exec:function
tls_initial_exec:
	LA.TLS.IE a0, external_tls
	RET

GLOBAL tls_local_exec:function
tls_local_exec:
	LA.TLS.LE a0, local_tls
	RET
