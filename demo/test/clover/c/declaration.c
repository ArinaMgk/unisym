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
int (*select_unary(void))(int);
int (*select_row(void))[3];
int register_parameter(int, int*, int*);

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

int main(void) {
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
