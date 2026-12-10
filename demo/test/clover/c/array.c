// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Array Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

int global_vector[] = {2, 3, 4};
char global_text[] = "AZ";
unsigned char global_bytes[4] = {"B"};
int constant_bound[2*3];
int precedence_bound[2+2*2];
struct ConstantBound {int values[2*3];};

int sum_vector(int values[], int count) {
	int index;
	int total = 0;

	for (index = 0; index < count; index++) total += values[index];
	return total;
}

int sum_row(int values[][4], int row) {
	return values[row][0] + values[row][1] +
		values[row][2] + values[row][3];
}

int last(int values[3]) {
	return values[2];
}

static int check_subscript_expressions(void) {
	typedef unsigned char Byte;
	int values[3] = {4, 5, 6};
	int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
	int index = 1;
	int* pointer = &index;
	if (values[(int)index] != 5 || values[(Byte)(index + 256)] != 5 ||
		values[(index)] != 5 || values[last(values) - 4] != 6)
		return 0;
	if (values[(Byte)*pointer++] != 5 || pointer != &index + 1)
		return 0;
	if (values[--index] != 4 || index != 0 ||
		values[++index] != 5 || index != 1) return 0;
	if (matrix[(int)index][(Byte)(index + 1)] != 6 ||
		values[(index = 0, index + 2)] != 6 || index != 0 ||
		sizeof(values[(Byte)index]) != sizeof(int)) return 0;
	return 1;
}

static int check_pointer_difference(void) {
	struct Element { int first, second, third; } records[3];
	int values[4];
	int matrix[3][4];
	int* pointer = values;
	const int* end = values + 4;
	char text[4];
	if (end - pointer != 4 || pointer - end != -4 || pointer - pointer != 0 ||
		end - pointer++ != 4 || pointer != values + 1 ||
		&records[2] - records != 2 || records - &records[2] != -2 ||
		&matrix[2] - matrix != 2 || &text[3] - text != 3) return 0;
	if (sizeof(end - pointer) != sizeof(__PTRDIFF_TYPE__) ||
		sizeof(matrix - matrix) != sizeof(__PTRDIFF_TYPE__) ||
		sizeof(pointer++ - pointer) != sizeof(__PTRDIFF_TYPE__) ||
		pointer != values + 1) return 0;
	return 1;
}

int main() {
	if (!check_subscript_expressions()) return 202;
	if (!check_pointer_difference()) return 203;
	int local_bound[2*3];
	if (sizeof(local_bound) != 6 * sizeof(int) ||
		sizeof(int[2*3]) != 6 * sizeof(int) ||
		sizeof(constant_bound) != 6 * sizeof(int) ||
		sizeof(precedence_bound) != 6 * sizeof(int) ||
		sizeof(struct ConstantBound) != 6 * sizeof(int)) return 200;
	if ("\x41"[0] + "\101"[0] + '\u0041' != 195 ||
		("\u4E2D"[0] & 255) != 228) return 201;
	int vector[3] = {1, 2, 3};
	int matrix[2][4] = {1, 2, 3, 4, 5, 6, 7, 8};
	int inferred[] = {4, 5, 6};
	int partial[][3] = {{7}, {8, 9}};
	char local_text[5] = "Hi";
	char escaped_text[] = "\101\x42\n";
	const char exact_text[2] = "OK";
	unsigned char bytes[] = "A";
	static char static_text[] = "S";

	return sum_vector(vector, 3) + sum_row(matrix, 1) +
		matrix[0][2] + last(vector) + global_vector[2] +
		(global_text[1] == 'Z') + (global_bytes[0] == 'B') +
		inferred[2] + (partial[0][1] == 0) + partial[1][1] +
		(local_text[2] == 0) + (exact_text[1] == 'K') +
		(escaped_text[0] == 'A') + (escaped_text[1] == 'B') +
		(escaped_text[2] == '\n') +
		(bytes[1] == 0) + (static_text[0] == 'S') + sizeof(global_text);
}
