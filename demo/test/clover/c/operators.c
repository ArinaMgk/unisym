// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Operator Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

static int select_value(int condition, int left, int right) {
	return condition ? left : right;
}

static int select_expression(int condition, int left, int right) {
	if (condition) return left ? right + left : left;
	else return right ? left + right : right;
}

static char* select_element(char* text, long index, unsigned long length) {
	return (index < 0) ? text + length + index : text + index;
}

static int return_comma(int condition, int left, int right) {
	return left++, condition ? left : right;
}

static int compare_pointer_qualifiers(int* left, const int* right) {
	return left == right;
}

static int compare_object_void_pointer(const void* left, const int* right) {
	return left == right;
}

static int return_prefix(int condition, int value) {
	if (condition == 1) return (int)(unsigned char)(value + 256);
	else if (condition == 2) return -value;
	while (condition == 3) return ~value;
	if (condition == 4) return !value;
	return (int)(value);
}

static int* return_null_pointer(int condition) {
	if (condition) return 0;
	return 2 - 2;
}

static const char* return_object_pointer(const char* value) {
	return value;
}

static const char* return_void_pointer(void) {
	return (void*)0;
}

static int pointer_is_null(const char* value) {
	return value == 0;
}

static int conditional_null_pointer(void) {
	int value = 7;
	int* pointer = &value;
	int condition = 1;
	int touched = 0;
	enum { zero = 0 };
	int* selected = condition ? pointer : 0;
	if (selected != pointer || (condition ? 0 : pointer) != 0) return 0;
	if ((!condition ? pointer : 2 - 2) != 0 ||
		(!condition ? zero : pointer) != pointer) return 0;
	if ((condition ? (condition ? pointer : 0) : zero) != pointer)
		return 0;
	const int* qualified = condition ? pointer : 0U;
	if (qualified != pointer || (condition ? (int*)0 : pointer) != 0)
		return 0;
	if (sizeof(condition ? pointer : 0) != sizeof(pointer) ||
		sizeof(condition ? 0 : pointer) != sizeof(pointer)) return 0;
	selected = condition ? pointer : (touched++, pointer);
	if (selected != pointer || touched != 0) return 0;
	selected = !condition ? (touched++, pointer) : 0;
	return selected == 0 && touched == 0;
}

int main() {
	if (!conditional_null_pointer()) return 206;
	if (return_prefix(1, 5) != 5 || return_prefix(2, 5) != -5 ||
		return_prefix(3, 5) != -6 || return_prefix(4, 0) != 1 ||
		return_prefix(0, 7) != 7) return 201;
	if (return_null_pointer(1) != 0 || return_null_pointer(0) != 0)
		return 202;
	if (return_object_pointer("x")[0] != 'x' || return_void_pointer() != 0)
		return 203;
	int* null_pointer = 2 - 2;
	void* void_pointer = 0;
	const char* const_pointer = "x";
	if (null_pointer != 0 || !pointer_is_null(0)) return 204;
	null_pointer = void_pointer;
	if (null_pointer != 0 || const_pointer[0] != 'x') return 205;
	char text[] = "abc";
	if (select_value(1, 3, 7) != 3 || select_value(0, 3, 7) != 7 ||
		select_expression(1, 3, 7) != 10 || select_expression(0, 3, 7) != 10 ||
		*select_element(text, -1, 3) != 'c' || *select_element(text, 1, 3) != 'b' ||
		return_comma(1, 3, 7) != 4 || return_comma(0, 3, 7) != 7)
		return 200;
	int score = 0;
	int value;
	int left;
	int right;
	unsigned int unsigned_value;
	char byte;
	int values[3] = {2, 4, 6};
	int* pointer = values;
	int* next_pointer;
	const int* const_next_pointer;
	int comma_values[2] = {(1, 2), 3};

	score = score + (20 - 13 + 12 == 19);
	score = score + (1 - 8 / (2 * 2) + 3 * 6 == 17);
	score = score + (-7 % 3 == -1);
	score = score + (- -12 * +4 == 48);
	score = score + (-5 == -2 - 3);
	score = score + (2 * 3 != 2 + 3);
	score = score + (2 < 3);
	score = score + (3 <= 3);
	score = score + (-2 > -3);
	score = score + (-3 >= -3);

	unsigned_value = 0;
	unsigned_value = unsigned_value - 1;
	score = score + (unsigned_value > 1);
	score = score + (unsigned_value / 16777216 == 255);
	score = score + ((12 & 10) == 8);
	score = score + ((12 ^ 10) == 6);
	score = score + ((12 | 10) == 14);
	score = score + ((3 << 4) == 48);
	score = score + ((-8 >> 2) == -2);
	score = score + ((unsigned_value >> 28) == 15);
	score = score + (!0 == 1);
	score = score + (!7 == 0);
	score = score + (~~5 == 5);
	score = score + (~0 == -1);
	score = score + ((1, 2, 3) == 3);
	score = score + ((value = 1, value + 2) == 3);
	score = score + (comma_values[0] == 2 && comma_values[1] == 3);
	score = score + ('\n' == 10) + ('\x41' == 65) + ('\101' == 65);

	value = 10;
	value += 5;
	score = score + (value == 15);
	value -= 3;
	score = score + (value == 12);
	value *= 4;
	score = score + (value == 48);
	value /= 6;
	score = score + (value == 8);
	value %= 3;
	score = score + (value == 2);
	value <<= 3;
	score = score + (value == 16);
	value >>= 2;
	score = score + (value == 4);
	value &= 6;
	score = score + (value == 4);
	value ^= 3;
	score = score + (value == 7);
	value |= 8;
	score = score + (value == 15);
	byte = 120;
	byte += 10;
	score = score + (byte == -126);

	value = 3;
	score = score + (value++ == 3);
	score = score + (value == 4);
	score = score + (++value == 5);
	score = score + (value-- == 5);
	score = score + (value == 4);
	score = score + (--value == 3);

	(*pointer++) += 3;
	score = score + (values[0] == 5);
	score = score + (*pointer == 4);
	next_pointer = values + 1;
	const_next_pointer = next_pointer;
	pointer += 1;
	score = score + (*pointer == 6);
	pointer -= 1;
	score = score + (*pointer == 4);
	score = score + (!pointer == 0);
	score = score + (&values[0] < next_pointer);
	score = score + (next_pointer > &values[0]);
	score = score + (&values[0] <= next_pointer);
	score = score + (next_pointer >= &values[0]);
	score = score + (&values[0] != next_pointer);
	score = score + (next_pointer == const_next_pointer);
	score = score + compare_pointer_qualifiers(next_pointer,
		const_next_pointer);
	score = score + compare_object_void_pointer((const void*)next_pointer,
		next_pointer);
	score = score + (pointer != 0);
	score = score + ((int*)0 == (1 - 1));
	score = score + ((value *= 4) == 12);
	left = 1;
	right = 3;
	left += right *= 2;
	score = score + (left == 7) + (right == 6) - 1;

	value = 0;
	score = score + ((0 && (value = 1)) == 0);
	score = score + (value == 0);
	score = score + ((1 || (value = 2)) == 1);
	score = score + (value == 0);
	score = score + ((1 && (value = 3)) == 1);
	score = score + (value == 3);
	score = score + ((0 || (value = 4)) == 1);
	score = score + (value == 4);
	score = score + ((1 && 2 && 3) == 1);
	score = score + ((0 || 0 || 5) == 1);

	score = score + ((1 ? 7 : 9) == 7);
	score = score + ((0 ? 7 : 9) == 9);
	value = 1 ? 5 : 6;
	score = score + (value == 5);
	value = 0;
	left = 1 ? (value = 7) : (value = 8);
	score = score + (left == 7);
	score = score + (value == 7);
	score = score + ((1 ? 0 ? 2 : 3 : 4) == 3);
	score = score + ((0 ? 2 : 1 ? 4 : 5) == 4);
	score = score + ((1 ? (value = 1, value + 2) : 0) == 3);
	pointer = 1 ? &values[0] : &values[1];
	score = score + (*pointer == 5);

	value = 257;
	score = score + ((char)value == 1);
	score = score + ((unsigned char)-1 == 255);
	score = score + ((short)65537 == 1);
	score = score + ((int)(char)value == 1);
	score = score + ((int)-(char)value == -1);
	(void)(value = 9);
	score = score + (value == 9);
	pointer = (int*)(char*)values;
	score = score + (*pointer == 5);
	pointer = (int*)(unsigned long long)values;
	score = score + (*pointer == 5);
	pointer = (int*)0;
	score = score + ((unsigned long long)pointer == 0);
	score = score + ((long long)(int*)-1 == -1);

	return score + (1, 2);
}
