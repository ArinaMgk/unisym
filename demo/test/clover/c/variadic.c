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

int main(void) {
	return sum_values(9, 1, 2, 3, 4, 5, 6, 7, 8, 9) - 45;
}
