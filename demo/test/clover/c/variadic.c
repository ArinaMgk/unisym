// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Variadic Argument Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

#include <stdarg.h>

int sum_values(int count, ...) {
	para_list values;
	para_ento(values, count);
	int sum = 0;
	while (count--) sum += para_next(values, int);
	para_endo(values);
	return sum;
}

typedef int (*SumFunction)(int, ...);
SumFunction sum_callback = sum_values;

struct VariadicResult {
	long total;
	long spare[2];
};

struct VariadicResult collect_values(int count, ...) {
	struct VariadicResult result = {0};
	para_list values;
	para_ento(values, count);
	while (count--) result.total += para_next(values, int);
	para_endo(values);
	return result;
}

int main(void) {
	SumFunction indirect = sum_values;
	SumFunction callbacks[2] = {sum_values, &sum_values};
	struct VariadicResult (*collect)(int, ...) = collect_values;
	struct VariadicResult result = collect(9, 1, 2, 3, 4, 5, 6, 7, 8, 9);
	if (sum_values(9, 1, 2, 3, 4, 5, 6, 7, 8, 9) != 45) return 1;
	if (indirect(0) != 0) return 2;
	if ((*indirect)(3, (char)1, (short)2, 3) != 6) return 3;
	if (sum_callback(9, 1, 2, 3, 4, 5, 6, 7, 8, 9) != 45) return 4;
	if (callbacks[1](4, 1, 2, 3, 4) != 10) return 5;
	if (result.total != 45 || result.spare[1] != 0) return 6;
	return 0;
}
