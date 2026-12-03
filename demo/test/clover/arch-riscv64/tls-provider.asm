; Link-time TLS provider used by the ELF64 relocation regression.

[ARCH riscv]
[BITS 64]

SECTION .tdata
GLOBAL external_tls:data
external_tls:
	DD 7

SECTION .text
GLOBAL __tls_get_addr:function
__tls_get_addr:
	RET
