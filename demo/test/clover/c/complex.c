// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Complex Types and Expressions Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

#include <complex.h>

#ifdef CLOVER_COMPLEX_ABI_GCC
#define complex_float gcc_complex_float
#define complex_double gcc_complex_double
#define complex_wide gcc_complex_wide
#define complex_pressure gcc_complex_pressure
#define complex_split gcc_complex_split
#define complex_stack gcc_complex_stack
#define complex_apply gcc_complex_apply
#endif

typedef double complex Complex;
typedef Complex (*ComplexFunction)(Complex);

float complex complex_float(float complex value) {
	value += 1.0f;
	return value + I;
}

Complex complex_double(Complex value) {
	value += 1.0;
	return value + I;
}

long double complex complex_wide(long double complex value) {
	int length = 3;
	int storage[length];
	storage[0] = 1;
	return value + storage[0] + I;
}

Complex complex_pressure(double a, double b, double c, double d,
	double e, double f, double g, Complex value, double tail) {
	return value + a + b + c + d + e + f + g + tail;
}

Complex complex_split(int a, int b, int c, int d, int e, int f, int g,
	double h, double i, double j, double k, double l, double m, double n,
	Complex value, double tail) {
	return value + a + b + c + d + e + f + g + h + i + j + k + l + m + n + tail;
}

Complex complex_stack(int a, int b, int c, int d, int e, int f, int g, int h,
	double i, double j, double k, double l, double m, double n, double o, double p,
	Complex value, int tail) {
	return value + a + b + c + d + e + f + g + h + i + j + k + l + m + n + o + p + tail;
}

Complex complex_apply(ComplexFunction function, Complex value) {
	return function(value);
}

#ifdef _DEV_MGC

#if sizeof(float _Complex) != 2 * sizeof(float) || sizeof(double _Complex) != 2 * sizeof(double)
#error incorrect complex object size
#endif

struct ComplexObject {
	char tag;
	Complex value;
	float complex samples[2];
};

static Complex initial = 3.0 + 4.0 * I;
static Complex real_initial = 7;
static Complex constants[3] = { 2.0 * I, -I, 5.0 };
static struct ComplexObject object = { .value = 6.0 - I, .samples = { I } };
static long double complex wide_initial = __builtin_complex(1.5L, -2.0L);
static long double complex wide_integer = 18446744073709551615ULL;
static double real_component = creal(3.0 + I);
static int imaginary_component = (int)cimag(4.0 * I);

static int layout(void) {
	if (sizeof(float complex) != 2 * sizeof(float) ||
		sizeof(Complex) != 2 * sizeof(double) ||
		sizeof(long double complex) != 2 * sizeof(long double)) return 1;
	if (sizeof(Complex[3]) != 6 * sizeof(double) ||
		(char*)&object.value - (char*)&object != sizeof(double)) return 2;
	Complex* pointer = &initial;
	double* parts = (double*)pointer;
	if (parts[0] != 3.0 || parts[1] != 4.0 || real_initial != 7.0) return 3;
	if (creal(object.value) != 6.0 || cimag(object.value) != -1.0 ||
		cimagf(object.samples[0]) != 1.0f || object.samples[1] != 0 ||
		creall(wide_initial) != 1.5L || cimagl(wide_initial) != -2.0L) return 4;
	if (creall(wide_integer) != (long double)18446744073709551615ULL ||
		cimagl(wide_integer) != 0.0L) return 6;
	if (creal(constants[0]) != 0 || cimag(constants[0]) != 2 ||
		cimag(constants[1]) != -1 || constants[2] != 5 ||
		real_component != 3.0 || imaginary_component != 4) return 5;
	return 0;
}

static int expressions(void) {
	Complex value = initial;
	Complex other = 1.0 - 2.0 * I;
	Complex sum = value + other;
	Complex difference = value - other;
	if (creal(sum) != 4 || cimag(sum) != 2 || creal(difference) != 2 ||
		cimag(difference) != 6) return 1;
	value += other;
	value -= 1.0;
	value *= 2.0;
	value /= 2.0;
	if (creal(value) != 3 || cimag(value) != 2) return 2;
	Complex negative = -value;
	if (creal(negative) != -3 || cimag(negative) != -2) return 3;
	Complex mixed = 8.0 - value;
	if (creal(mixed) != 5 || cimag(mixed) != -2) return 4;
	if (value == other || value != 3.0 + 2.0 * I || 2.0 == 2.0 + I) return 5;
	if (!I || !(value && I) || (0.0 + 0.0 * I) || !(0.0 || I)) return 6;
	int executions = 0;
	Complex selected = executions++ ? other : value;
	if (selected != value || executions != 1) return 7;
	selected = 1 ? 9.0 : other;
	if (creal(selected) != 9 || cimag(selected) != 0) return 8;
	double real = value;
	int integer = (int)value;
	_Bool truth = I;
	if (real != 3 || integer != 3 || !truth || (_Bool)(0.0 * I)) return 9;
	real += other;
	if (real != 4) return 10;
	double zero = 0.0;
	double nan = zero / zero;
	Complex unordered = __builtin_complex(0.0, nan);
	if (!unordered || unordered == unordered || !(unordered != unordered)) return 11;
	const double complex qualified = 1.0 + I;
	if (+qualified != qualified) return 12;
	return 0;
}

static void change_complex(Complex* pointer) {
	*pointer += I;
}

static int objects(void) {
	Complex values[3] = { I, 2.0 + I };
	Complex* pointer = values;
	change_complex(&values[2]);
	if (values[2] != I) return 7;
	values[2] = 0;
	int index = 0;
	pointer[index++] += initial;
	if (index != 1 || creal(values[0]) != 3 || cimag(values[0]) != 5 || values[2] != 0) return 1;
	struct ComplexObject local = { .value = I, .samples[1] = 2.0f * I };
	local.value = values[0];
	if (local.value != values[0] || local.samples[0] != 0 || cimagf(local.samples[1]) != 2) return 2;
	Complex compound = (Complex){ 2.0 + I };
	if (compound != values[1]) return 3;
	static Complex block_static = { 2.0 - 3.0 * I };
	if (creal(block_static) != 2 || cimag(block_static) != -3) return 4;
	float complex narrow = initial;
	long double complex wide = narrow;
	wide += __builtin_complex(1.0L, 2.0L);
	wide /= 2.0L;
	if (creall(wide) != 2.0L || cimagl(wide) != 3.0L ||
		(double complex)wide != 2.0 + 3.0 * I) return 5;
	int rows = 2;
	Complex matrix[rows][2];
	matrix[1][1] = initial;
	if (sizeof(matrix) != rows * 2 * sizeof(Complex) || matrix[1][1] != initial) return 6;
	return 0;
}

static int calls(void) {
	Complex value = 2.0 + 3.0 * I;
	if (complex_float(value) != 3.0f + 4.0f * I || complex_double(value) != 3.0 + 4.0 * I)
		return 1;
	if (complex_double(complex_double(value)) != 4.0 + 5.0 * I || value != 2.0 + 3.0 * I)
		return 2;
	if (complex_wide(value) != 3.0L + 4.0L * I) return 3;
	if (complex_pressure(1, 2, 3, 4, 5, 6, 7, value, 8) != 38.0 + 3.0 * I) return 4;
	if (complex_split(1, 2, 3, 4, 5, 6, 7, 1, 2, 3, 4, 5, 6, 7, value, 8) != 66.0 + 3.0 * I)
		return 5;
	if (complex_stack(1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8, value, 9) != 83.0 + 3.0 * I)
		return 6;
	if (complex_apply(complex_double, value) != 3.0 + 4.0 * I || complex_double(4) != 5.0 + I)
		return 7;
	return 0;
}

#ifdef CLOVER_COMPLEX_ABI_MGC
extern float complex gcc_complex_float(float complex);
extern Complex gcc_complex_double(Complex);
extern long double complex gcc_complex_wide(long double complex);
extern Complex gcc_complex_pressure(double, double, double, double, double, double, double, Complex, double);
extern Complex gcc_complex_split(int, int, int, int, int, int, int,
	double, double, double, double, double, double, double, Complex, double);
extern Complex gcc_complex_stack(int, int, int, int, int, int, int, int,
	double, double, double, double, double, double, double, double, Complex, int);
extern Complex gcc_complex_apply(ComplexFunction, Complex);

int complex_peer_check(void) {
	Complex value = 2.0 + 3.0 * I;
	if (gcc_complex_float(value) != 3.0f + 4.0f * I || gcc_complex_double(value) != 3.0 + 4.0 * I)
		return 1;
	if (gcc_complex_wide(value) != 3.0L + 4.0L * I) return 2;
	if (gcc_complex_pressure(1, 2, 3, 4, 5, 6, 7, value, 8) != 38.0 + 3.0 * I) return 3;
	if (gcc_complex_split(1, 2, 3, 4, 5, 6, 7, 1, 2, 3, 4, 5, 6, 7, value, 8) != 66.0 + 3.0 * I)
		return 4;
	if (gcc_complex_stack(1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8, value, 9) != 83.0 + 3.0 * I)
		return 5;
	if (gcc_complex_apply(complex_double, value) != 3.0 + 4.0 * I) return 6;
	return 0;
}
#endif

int main(void) {
	int result = layout();
	if (result) return 10 + result;
	result = expressions();
	if (result) return 30 + result;
	result = objects();
	if (result) return 50 + result;
	result = calls();
	if (result) return 70 + result;
	return 0;
}

#else

#undef complex_float
#undef complex_double
#undef complex_wide
#undef complex_pressure
#undef complex_split
#undef complex_stack
#undef complex_apply

extern float complex complex_float(float complex);
extern Complex complex_double(Complex);
extern long double complex complex_wide(long double complex);
extern Complex complex_pressure(double, double, double, double, double, double, double, Complex, double);
extern Complex complex_split(int, int, int, int, int, int, int,
	double, double, double, double, double, double, double, Complex, double);
extern Complex complex_stack(int, int, int, int, int, int, int, int,
	double, double, double, double, double, double, double, double, Complex, int);
extern Complex complex_apply(ComplexFunction, Complex);
extern int complex_peer_check(void);
extern int complex_local_check(void);

int main(void) {
	int result = complex_local_check();
	if (result) return result;
	Complex value = 2.0 + 3.0 * I;
	if (complex_float(value) != 3.0f + 4.0f * I || complex_double(value) != 3.0 + 4.0 * I)
		return 101;
	if (complex_wide(value) != 3.0L + 4.0L * I) return 102;
	if (complex_pressure(1, 2, 3, 4, 5, 6, 7, value, 8) != 38.0 + 3.0 * I) return 103;
	if (complex_split(1, 2, 3, 4, 5, 6, 7, 1, 2, 3, 4, 5, 6, 7, value, 8) != 66.0 + 3.0 * I)
		return 104;
	if (complex_stack(1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8, value, 9) != 83.0 + 3.0 * I)
		return 105;
	if (complex_apply(gcc_complex_double, value) != 3.0 + 4.0 * I) return 106;
	result = complex_peer_check();
	return result ? 110 + result : 0;
}

#endif
