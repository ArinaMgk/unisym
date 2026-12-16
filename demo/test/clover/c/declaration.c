// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Declaration Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

typedef unsigned long Size;
typedef int Row[3];
typedef int (*RowPointer)[3];
typedef int (*Unary)(int);
typedef void (*VariadicCallback)(void*, ...);

int add(int, int);
int* identity(int*);
int row_sum(int (*row)[3]);
int increment(int);
int apply(int function(int), int);
int apply_pointer(int value, int (*function)(int));
int apply_pair(int (*first)(int), int value, int (*second)(int));
void accept_real_callback(unsigned long size, double(*callback)(double));
int (*select_unary(void))(int);
int (*select_row(void))[3];
int register_parameter(int, int*, int*);
int qualified_parameter(int*, const int*);

Unary default_unary = increment;

extern int external_values[];
extern int external_matrix[][3];
extern int external_unknown[];
extern int external_unknown_matrix[][3];
int* external_second = &external_values[1];

int external_array_score(void) {
	return external_values[1] + external_matrix[1][2] + *external_second;
}

int add(int left, int right) {
	return left + right;
}

int* identity(int* value) {
	return value;
}

int row_sum(int (*row)[3]) {
	return row[0][0] + row[0][1] + row[0][2];
}

int increment(int value) {
	return value + 1;
}

int apply(int function(int), int value) {
	return (*function)(value);
}

int apply_pointer(int value, int (*function)(int)) {
	return function(value);
}

int apply_pair(int (*first)(int), int value, int (*second)(int)) {
	return second(first(value));
}

int (*select_unary(void))(int) {
	return increment;
}

int register_parameter(register int value, int register *pointer, register int values[]) {
	value++;
	*pointer += value;
	return value + values[1];
}

static int register_score(void) {
	register int value = 2, other = 3;
	register Size length = sizeof(value);
	int target = 1;
	int values[2] = {5, 7};
	register int* pointer = &target;
	register Unary callback = increment;
	register struct {
		struct {int value;} nested;
		int* pointer;
		int array[2];
	} object = {{3}, &target, {1, 2}};
	register enum {RegisterFirst = 4} selected = RegisterFirst;
	register int array[3] = {1, 2};
	if (register_parameter(value, pointer, values) != 10 || target != 4 ||
		callback(other) != 4 || length != sizeof(int) || sizeof(array) != 3 * sizeof(int))
		return 1;
	*object.pointer += object.nested.value;
	object.nested.value += 1;
	if (target != 7 || object.nested.value != 4 || sizeof(object.array) != 2 * sizeof(int) ||
		selected != 4 || *(&*pointer) != 7 || sizeof(&object.pointer[0]) != sizeof(int*))
		return 2;
	for (register int index = 0; index < 3; index++) value += index;
	{
		int value = 8;
		int* address = &value;
		if (*address != 8) return 3;
	}
	return value == 5 ? 0 : 4;
}

int qualified_parameter(int* const pointer, const int* const source) {
	*pointer += *source;
	return *pointer;
}

static int pointer_qualifier_score(void) {
	char text[] = "abc";
	const char* const original = text;
	char* const mutable = text;
	const char* first = text, *const second = text + 1;
	char* const const repeated = text;
	char* const* inner_const = &mutable;
	char* moving = text;
	char** const outer_const = &moving;
	int values[3] = {2, 4, 6};
	int (*const row)[3] = &values;
	int* const pointers[2] = {values, values + 1};
	int (*const callback)(int) = increment;
	typedef int* IntPointer;
	typedef int* const ConstIntPointer;
	typedef int* const* PointerToConstPointer;
	ConstIntPointer fixed = values;
	PointerToConstPointer nested = &fixed;
	const IntPointer alias = values + 1;
	*mutable = 'x';
	first++;
	if (original[0] != 'x' || *first != 'b' || *second != 'b' ||
		*repeated != 'x' || **inner_const != 'x' || **outer_const != 'x')
		return 1;
	if ((*row)[2] != 6 || *pointers[1] != 4 || callback(3) != 4 ||
		*fixed != 2 || **nested != 2 || *alias != 4) return 2;
	if (sizeof(char* const*) != sizeof(inner_const) ||
		sizeof(int** const) != sizeof(nested) ||
		*(char* const)mutable != 'x') return 3;
	return qualified_parameter(values, values + 1) == 6 ? 0 : 4;
}

int main(void) {
	if (pointer_qualifier_score()) return 220 + pointer_qualifier_score();
	if (apply_pointer(3, increment) != 4 ||
		apply_pair(increment, 3, increment) != 5) return 206;
	if (register_score()) return 210 + register_score();
	if (external_array_score() != 23) return 200;
	Row row = { 1, 2, 3 };
	RowPointer pointer = &row;
	int (*callbacks[2])(int), (*fallback)(int) = default_unary;
	callbacks[0] = fallback;
	Size layout_size = sizeof(Row) + sizeof(RowPointer);
	typedef int Scalar;
	Scalar value = 4;
	int local_score;
	int local_increment(int);
	local_score = local_increment(4);
	{
		typedef char Scalar;
		Scalar byte_value = 5;
		value += sizeof(byte_value);
		extern int local_increment(int);
		local_score += local_increment(1);
	}
	return layout_size + row_sum(pointer) + *identity(&value) + (*pointer)[1] +
		apply(callbacks[0], 7) + select_unary()(8) + local_score;
}

int local_increment(int value) {
	return value + 1;
}

int external_values[2] = {3, 7};
int external_matrix[2][3] = {{1, 2, 3}, {4, 5, 9}};
