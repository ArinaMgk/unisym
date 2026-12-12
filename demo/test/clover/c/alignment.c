// ASCII C11 TAB4 LF
// Docutitle: Clover C Frontend Object Alignment Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

_Alignas(16) int global_aligned, global_aligned_peer;
_Alignas(double) int global_type_aligned;
alignb(8) int global_byte_aligned;
alignb(sizeof(double)) int global_sizeof_aligned;
aligne(4) int global_exponent_aligned;
extern _Alignas(16) int merged_alignment;
_Alignas(16) int merged_alignment;

int block_extern_alignment(void) {
	extern alignb(16) int block_external;
	return (unsigned long)&block_external % 16;
}

int block_external;

int main(void) {
	_Alignas(16) int local_aligned, local_aligned_peer;
	_Alignas(double) int local_type_aligned;
	alignb(8) int local_byte_aligned;
	aligne(4) int local_exponent_aligned;
	static alignb(16) int local_static_aligned;
	return (unsigned long)&global_aligned % 16 +
		(unsigned long)&global_aligned_peer % 16 +
		(unsigned long)&global_type_aligned % 8 +
		(unsigned long)&global_byte_aligned % 8 +
		(unsigned long)&global_sizeof_aligned % 8 +
		(unsigned long)&global_exponent_aligned % 16 +
		(unsigned long)&merged_alignment % 16 +
		(unsigned long)&local_aligned % 16 +
		(unsigned long)&local_aligned_peer % 16 +
		(unsigned long)&local_type_aligned % 8 +
		(unsigned long)&local_byte_aligned % 8 +
		(unsigned long)&local_exponent_aligned % 16 +
		(unsigned long)&local_static_aligned % 16 +
		block_extern_alignment();
}
