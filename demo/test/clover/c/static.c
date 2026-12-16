// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Static Storage and Linkage Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

static int file_value = 2;
static double file_scale = 1.5;
static int file_slots[2];
extern int external_value;
int external_value;
int external_value;
extern int external_value;
extern int initialized_value;
int initialized_value = 4;
int completed_array[];
int completed_array[2];
_WEAK int weak_function(void);
_WEAK int weak_data = 17;

int weak_function(void) {
	return 13;
}

static int add_file_value(int value) {
	return value + file_value;
}

static inline int add_inline(int left, int right) {
	return left + right;
}

inline static int sub_inline(int left, int right) {
	return left - right;
}

static inline int unused_inline(int value) {
	return value + 100;
}

static inline int address_only_inline(int value) {
	return value + 1;
}

static inline int unused_address_holder(void) {
	return (int)(unsigned long)&address_only_inline;
}

static inline int address_taken_inline(int value) {
	return value + 2;
}

static int factorial(int value) {
	if (value <= 1) return 1;
	return value * factorial(value - 1);
}

static int function_name_score(void) {
	const char* alias = __FUNCIDEN__;
	return sizeof(__func__) != sizeof("function_name_score") ||
		alias[0] != 'f' || __func__[8] != '_' ||
		__func__[sizeof(__func__) - 1] != 0;
}

int next_value() {
	static int value = 2;
	value++;
	return value;
}

int next_zero() {
	static int value;
	return ++value;
}

int next_slot() {
	file_slots[0]++;
	return file_slots[0];
}

int shadowed_static(int select_first) {
	if (select_first) {
		static int value = 10;
		return ++value;
	}
	{
		static int value = 20;
		return ++value;
	}
}

int static_array_value() {
	static int values[3] = {3, 4, 5};
	values[1]++;
	return values[0] + values[1] + values[2];
}

int block_external_value() {
	extern int late_external;
	extern int late_external;
	{
		extern int late_external;
		return late_external;
	}
}

int block_static_alias() {
	extern int file_value;
	return file_value;
}

int late_external = 6;

int main() {
	if (function_name_score()) return 220;
	if (weak_function() != 13 || weak_data != 17) return 221;
	if (add_inline(2, 3) + sub_inline(5, 2) != 8) return 200;
	int (*inline_callback)(int) = address_taken_inline;
	if (inline_callback(3) != 5) return 201;
	int first = next_value();
	int second = next_value();
	int zero_first = next_zero();
	int zero_second = next_zero();
	int slot_first = next_slot();
	int slot_second = next_slot();
	int shadow_first = shadowed_static(1);
	int shadow_second = shadowed_static(0);
	int shadow_first_again = shadowed_static(1);
	int shadow_second_again = shadowed_static(0);
	int array_first = static_array_value();
	int array_second = static_array_value();
	return add_file_value(3) + first * 10 + second +
		zero_first + zero_second + slot_first + slot_second +
		shadow_first + shadow_second + shadow_first_again +
		shadow_second_again + array_first + array_second +
		factorial(4) + (int)file_scale + initialized_value +
		block_external_value() + block_static_alias() +
		completed_array[1] + external_value;
}
