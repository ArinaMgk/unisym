; Link-time TLS provider used by the ELF32 relocation regression.

[ARCH riscv]
[BITS 32]

SECTION .tdata
GLOBAL external_tls:data
external_tls:
	DD 7

SECTION .text
GLOBAL __tls_get_addr:function
__tls_get_addr:
	RET
