#define CPP_CHECK_HEADER "../../../../../inc/c/system/alice.h"
#if !defined(__has_include) || !__has_include(CPP_CHECK_HEADER)
missing_header_query_support
#elif __has_include(<clover-missing-header.h>) || __has_include("clover-missing-header.h")
unexpected_header_query_result
#elif !__has_include("develop.cpp")
missing_source_relative_header_query
#endif
#undef CPP_CHECK_HEADER

#include "../../../../../inc/cpp/unisym"
#include "../../../../../inc/cpp/ISO_IEC_STD/array"
#include "../../../../../inc/c/ISO_IEC_STD/stdarg.h"

#define CPP_CHECK_VALUE 1
#undef CPP_CHECK_VALUE
#ifdef CPP_CHECK_VALUE
unexpected_macro_after_undef
#elif !defined(_INC_CPP) || _INC_CPP != 2017 || defined(__cplusplus) || defined(__STDC_VERSION__)
unexpected_predefined_macros
#else
#ifndef CPP_CHECK_VALUE
#define CPP_CHECK_VALUE 6
#endif
#endif
#if 0
#include "inactive-cpp-include.h"
ignored C++ syntax
#elif true && !false && defined CPP_CHECK_VALUE
#define CPP_CHECK_ADD(left, right) ((left) + \
	(right))
#else
unexpected_conditional_branch
#endif

#define CPP_CHECK_TYPE unsigned long long
#if !defined(_INC_CPP) || sizeof(const volatile int) != 4 || sizeof(bool) != 1
unexpected_preprocessor_type_size
#elif sizeof(CPP_CHECK_TYPE) != 8 || sizeof(void* const*) != sizeof(int*)
unexpected_preprocessor_pointer_size
#elif sizeof(float) != 4 || sizeof(double) != 8 || sizeof(long double) != 16
unexpected_preprocessor_floating_size
#else
#if (sizeof(long) != 4 && sizeof(long) != 8) || sizeof(char) != 1 || sizeof(short) != 2
unexpected_preprocessor_integer_size
#endif
#endif
#undef CPP_CHECK_TYPE

#if sizeof(__INT8_TYPE__) != 1 || sizeof(__UINT8_TYPE__) != 1 || sizeof(__INT16_TYPE__) != 2 || sizeof(__UINT16_TYPE__) != 2
unexpected_predefined_small_integer_types
#elif sizeof(__INT32_TYPE__) != 4 || sizeof(__UINT32_TYPE__) != 4 || sizeof(__INT64_TYPE__) != 8 || sizeof(__UINT64_TYPE__) != 8
unexpected_predefined_large_integer_types
#elif sizeof(__SIZE_TYPE__) != sizeof(void*) || sizeof(__PTRDIFF_TYPE__) != sizeof(void*) || sizeof(__INTPTR_TYPE__) != sizeof(void*) || sizeof(__UINTPTR_TYPE__) != sizeof(void*)
unexpected_predefined_pointer_types
#elif sizeof(__INTMAX_TYPE__) != sizeof(long long) || sizeof(__UINTMAX_TYPE__) != sizeof(unsigned long long)
unexpected_predefined_maximum_integer_types
#endif

typedef int CppInteger, *CppIntegerPointer;
typedef CppInteger CppInteger;
typedef const CppInteger CppFixed;
typedef CppInteger CppRow[3];
typedef CppRow* CppRowPointer;
typedef void CppNothing;
typedef int CppUnary(int);
typedef CppUnary* CppCallback;
typedef int (*CppVariadic)(int, ...);
typedef void* pureptr_t;
typedef void(*_tofree_ft)(pureptr_t);
typedef int(*_tocomp_ft)(pureptr_t, pureptr_t);
typedef void(*_tocall_ft)(void*, ...);
typedef void(symbol_t)(void);
typedef void(*Handler_t)(void);

int add(int, int);

int add(int a, int b) {
	a += b * 2;
	return a;
}

int select_overload(int value) {
	return value + 10;
}

int select_overload(double value) {
	return value + 20;
}

template<class T>
T template_add(T left, T right) {
	return left + right;
}

template<class T>
int template_pointer_value(T* pointer) {
	return *pointer;
}

template<class T, class U>
T template_first(T left, U right) {
	return left;
}

template<class T>
T template_increment(T value) {
	for (int remaining = 1; remaining > 0; --remaining) ++value;
	return value;
}

template<class T>
T template_nested(T value) {
	return template_increment(value) + template_increment(value);
}

template<class T>
T template_select(T value) {
	return value + 10;
}

template<class T>
struct TemplateBox {
	using value_type = T;
	T value;
	T get() { return value; }
};

template<class T>
struct TemplatePointerBox {
	int kind;
	T value;
};

template<class T>
struct TemplatePointerBox<T*> {
	int kind;
	T* value;
	T get() { return *value; }
};

template<class T>
struct TemplateCvChoice {
	int selected;
};

template<class T>
struct TemplateCvChoice<T*> {
	short selected;
};

template<class T>
struct TemplateCvChoice<const T*> {
	long selected;
};

int template_select(double value) {
	return value + 20;
}

extern "C" int linkage_c_add(int);
extern "C" {
	int linkage_c_add(int value) {
		return value + 1;
	}
	int linkage_c_object = 7;
}
extern "C++" int linkage_cpp_explicit(int value) {
	return value;
}

extern "C" {
	extern int extern_c_value;
	extern const int extern_c_constant;
	extern int extern_c_values[];
	extern "C++" { extern int extern_cpp_value; }
	extern int extern_c_after_nested;
}
extern int extern_c_value;
int extern_c_value = 4;
const int extern_c_constant = 5;
extern "C" {
	int extern_c_values[2] = {6, 7};
	int extern_c_after_nested = 8;
}
extern "C++" { int extern_cpp_value = 9; }
extern "C" int extern_single_value;
extern "C" int extern_single_value = 10;

namespace extern_checks {
	extern int unknown_array[];
	struct Opaque;
	extern Opaque opaque;
	extern int value;
	int ReadBeforeDefinition() { return value; }
	int value = 11;
	extern int value;
	static int internal = 12;
	extern int internal;
	int ReadBlockObject() {
		extern int block_value;
		extern int block_value;
		return block_value;
	}
	int block_value = 13;
	int Shadow() {
		int block_value = 3;
		{ extern int block_value; block_value++; }
		return block_value;
	}
	struct Incomplete;
	extern Incomplete object;
	struct Incomplete { int value; };
	Incomplete object{14};
}

namespace using_checks {
	namespace left {
		using Integer = int;
		using Row = Integer[3];
		using Callback = int (*)(int);
		using Reference = Integer&;
		struct Item { Integer value; };
		using Record = Item;
		Integer shared = 5;
		int select_overload(int value) { return value + 1; }
		template<class T> T template_increment(T value) { return value + 1; }
		namespace nested { int entry = 6; }
	}
	namespace right {
		using Integer = int;
		int select_overload(double value) { return value + 2; }
	}
	namespace relay { using namespace left; }
	namespace cyclic { using namespace relay; }
	namespace relay { using namespace cyclic; }
	namespace repeated { using namespace left; }
	namespace combined { using namespace left; using namespace right; }
	using namespace repeated;
	using Alias = left::Integer;
	using Alias = int;
	namespace definition {
		using namespace left;
		template<class T> T template_first(T value) {
			using Local = T;
			Local result = value;
			return result + shared;
		}
	}
	Alias* address = &shared;
	namespace left { Integer later = 7; }
}

namespace dev {
	typedef ::CppInteger Integer;
	typedef Integer* IntegerPointer;
	typedef IntegerPointer PointerChain;
	typedef struct AliasNode AliasNode;
	struct AliasNode {
		Integer value;
		AliasNode* next;
		CppRow samples;
	};
	typedef AliasNode RecordAlias;
	typedef RecordAlias RecordAlias;
	Integer alias_global = 6;
	IntegerPointer alias_address = &alias_global;
	int AliasValue(int);
	Integer AliasValue(Integer value) {
		return value;
	}
	CppRowPointer AliasRows(CppRowPointer value) {
		return value;
	}
	CppNothing AliasNoop(CppNothing) {
		return;
	}
	CppUnary CallbackIncrement;
	int CallbackIncrement(int value) {
		return value + 1;
	}
	CppCallback callback_global = CallbackIncrement;
	CppCallback callback_address = &CallbackIncrement;
	CppCallback callback_slots[2];
	struct CallbackTable {
		int (*invoke)(int);
		CppCallback slots[2];
		int (*row)[3];
	};
	int ApplyCallback(int (*callback)(int), int value) {
		return callback(value);
	}
	int ApplyCallbacks(CppCallback first, CppCallback second, int value) {
		return first(second(value));
	}
	int ApplyFunction(int callback(int), int value) {
		return (*callback)(value);
	}
	int (*SelectCallback(int value))(int) {
		return CallbackIncrement;
	}
	double CallbackFloating(float value, double scale) {
		return value * scale;
	}
	signed char CallbackByte(signed char value) {
		return value;
	}
	int CallbackRows(int rows[][3], int values[]) {
		return rows[1][2] + values[0];
	}
	int CallbackVariadic(int first, ...) {
		return first;
	}
	CppVariadic variadic_global = CallbackVariadic;
	int CallbackVariadicFloating(double first, ...) {
		return first;
	}
	int CallbackVariadicOnly(...) {
		return 7;
	}
	int SumVariadic(int count, ...) {
		va_list values;
		va_start(values, count);
		int total = 0;
		while (count--) total += va_arg(values, int);
		va_end(values);
		return total;
	}
	int ReadVariadicCursor(para_list values, int marker, ...) {
		return para_next(values, int);
	}
	int ForwardVariadic(int marker, ...) {
		para_list values;
		para_ento(values, marker);
		int first = ReadVariadicCursor(values, 0);
		int second = para_next(values, int);
		para_endo(values);
		return first + second;
	}
	unsigned long VariadicPointer(int marker, ...) {
		para_list values;
		para_ento(values, marker);
		int* object = para_next(values, int*);
		unsigned long number = para_next(values, unsigned long);
		para_endo(values);
		return *object + number;
	}
	float global_single = 1.25f;
	double global_double = 3;
	float rounded_single = 16777217;
	double global_negative_zero = -0.0;
	long double global_extended = 0x1.0000000000000000000000000001p0L;
	long double global_extended_integer = 18446744073709551615ULL;
	long double global_extended_negative_zero = -0.0L;
	double narrowed_extended = 0x1.00000000000008p0L;
	float narrowed_extended_single = 0x1.0000010000000000000000000001p0L;
	int narrowed_extended_integer = -12.75L;
	bool extended_truth = 0x1p-16494L;
	bool extended_zero = -0.0L;
	struct FloatingPoint {
		float x;
		double y;
		long double z;
	};
	float SingleValue(float value) {
		return value;
	}
	long double MixedValue(float left, double right, unsigned long long integer, long double extended) {
		return left + right + integer + extended;
	}
	unsigned long long wide_integer = 18446744073709551615ULL;
	unsigned char byte_integer = 255;
	signed char negative_byte = -128;
	bool global_flag = 2;
	const int readonly_integer = 7;
	const void* readonly_address = &readonly_integer;
	struct Integers {
		bool flag;
		char character;
		short small;
		unsigned int number;
		long large;
		unsigned long long largest;
	};
	unsigned char UnsignedByte(unsigned char value) {
		return value;
	}
	short SignedShort(short value) {
		return value;
	}
	bool BooleanValue(bool value) {
		return value;
	}
	long long WideSigned(long long value) {
		return value;
	}
	void* OpaqueAddress(int* value) {
		return value;
	}
	struct Point;
	struct Point {
		int x, y;
	};
	Point initialized_origin{true ? 3 : 5, 4};
	struct Aggregate {
		Point point;
		int values[2][2];
		int* pointer;
		int tail;
	};
	Aggregate initialized_aggregate{{1, 2}, {{3, 4}, {5, 6}}};
	class Box {
		int hidden;
	protected:
		int guarded;
	public:
		int width, height;
		int add(int amount);
		int set_hidden(int value);
		int reveal();
	};
	int Box::add(int amount) {
		width += amount;
		return this->width;
	}
	int Box::set_hidden(int value) {
		hidden = value;
		return this->hidden;
	}
	int Box::reveal() {
		return hidden;
	}
	union Number {
		int value, other;
	};
	union PointPayload {
		Point point;
		double other;
	};
	union ArrayPayload {
		int values[2];
		double other;
	};
	union EmptyPayload {};
	union PointerPayload {
		int* pointer;
		double other;
	};
	union FloatingPayload {
		long double value;
		int other;
	};
	struct Payloads {
		Number number;
		PointPayload point;
		ArrayPayload array;
		int tail;
	};
	Number initialized_number{17};
	Number zero_number{};
	Payloads initialized_payloads{{13}, {{14, 15}}, {{16, 17}}};
	Payloads zero_payloads{};
	EmptyPayload empty_payload{};
	PointerPayload initialized_pointer{&alias_global};
	FloatingPayload initialized_floating{1.25L};
	struct ListScalars {
		unsigned char byte;
		signed char negative;
		bool truth;
		float single;
		double precise;
		long double extended;
	};
	ListScalars initialized_scalars{255, -128, 1, 0.1, 9007199254740992ULL, 18446744073709551615ULL};
	struct Empty {};
	struct Frame {
		Empty tag;
		Point point;
		int total;
	};
	struct Node {
		int value;
		Node* next;
	};
	struct Samples {
		int values[3];
	};
	Point origin;
	Number number;
	Box box;
	Frame frame;
	Node global_node;
	Node* global_node_ptr = &global_node;
	int global_values[3];
	Samples global_samples;
	Node* global_nodes[2];
	int devi;
	Node* Identity(Node* node) {
		return node;
	}
	void ClearPointer(void** pointer) {
		*pointer = 0;
		return;
	}
	int devf() {
		int tmp = 0;
		devi = 0;
		return tmp;
	}
}

namespace other {
	struct Point {
		int value;
	};
}

namespace dev {
	typedef Integer ReopenedInteger;
	namespace detail {
		int CheckFunctionPointers() {
			CppCallback callback = CallbackIncrement;
			CppCallback const fixed = &CallbackIncrement;
			CppCallback* pointer = &callback;
			int (*callbacks[2])(int);
			int matrix[2][3], values[2];
			int (*rows)[3] = matrix;
			CallbackTable table;
			CallbackTable* table_pointer = &table;
			_tocall_ft variadic = 0;
			callbacks[0] = callback;
			callbacks[1] = &CallbackIncrement;
			callback_slots[1] = callbacks[1];
			table.invoke = *pointer;
			table.slots[0] = callback_global;
			table.row = &matrix[1];
			rows[1][2] = 6;
			values[0] = 3;
			if (callback(1) != 2) return 141;
			if ((*fixed)(2) != 3) return 142;
			if ((**pointer)(3) != 4) return 143;
			if (ApplyCallback(callback, 4) != 5) return 144;
			if (ApplyCallbacks(callback, fixed, 4) != 6) return 145;
			if (ApplyFunction(CallbackIncrement, 5) != 6) return 146;
			if (SelectCallback(0)(6) != 7) return 147;
			if (callbacks[0](7) != 8) return 148;
			if (callback_slots[1](8) != 9) return 149;
			if (table.invoke(9) != 10) return 150;
			if (table_pointer->slots[0](10) != 11) return 151;
			if (callback_address(11) != 12) return 152;
			if ((*table.row)[2] != 6) return 153;
			if (CallbackRows(matrix, values) != 9) return 154;
			double (*floating)(float, double) = CallbackFloating;
			signed char (*byte)(signed char) = CallbackByte;
			if (floating(1.5f, 2.0) != 3.0) return 155;
			if (byte(-12) != -12) return 156;
			if (callback != &CallbackIncrement) return 157;
			bool present = CallbackIncrement;
			if (present != true) return 158;
			if (CallbackVariadic(6, 1.25f, 'A', true, callback) != 6) return 159;
			CppVariadic variadic_callback = CallbackVariadic;
			CppVariadic variadic_callbacks[2];
			variadic_callbacks[1] = variadic_callback;
			int (*floating_variadic)(double, ...) = CallbackVariadicFloating;
			int (*only_variadic)(...) = CallbackVariadicOnly;
			if (variadic_callback(6) != 6) return 164;
			if ((*variadic_callback)(6, 1.25f, 'A', true, callback, 2.5L) != 6) return 165;
			if (variadic_global(6, 1, 2, 3, 4, 5, 6, 7, 8, 9) != 6) return 166;
			if (variadic_callbacks[1](6, 1.25) != 6) return 167;
			if (floating_variadic(3.5, 1.25f, 2.5L) != 3) return 168;
			if (only_variadic() != 7) return 169;
			if (only_variadic(1, 1.25f, callback) != 7) return 170;
			if (CallbackVariadicOnly() != 7) return 171;
			if (SumVariadic(9, 1, 2, 3, 4, 5, 6, 7, 8, 9) != 45 || SumVariadic(0) != 0) return 186;
			if (SumVariadic(3, (char)1, (short)2, true) != 4 || ForwardVariadic(0, 7, 9) != 16) return 186;
			int pointed = 3;
			if (VariadicPointer(0, &pointed, 0x80000000UL) != 0x80000003UL) return 186;
			int (*variadic_sum)(int, ...) = SumVariadic;
			if (variadic_sum(3, 4, 5, 6) != 15 || sizeof(para_list) != 3 * sizeof(void*)) return 186;
			if (variadic != 0) return 161;
			long double (*extended)(float, double, unsigned long long, long double) = MixedValue;
			Node* (*identity)(Node*) = Identity;
			Node node;
			node.value = 6;
			if (extended(1.0f, 2.0, 3ULL, 4.0L) != 10.0L) return 162;
			if (identity(&node)->value != 6) return 163;
			{
				CppUnary BlockCallback;
				if (BlockCallback(2) != 4) return 160;
			}
			return 0;
		}
		int CheckTypeAliases() {
			typedef ::CppInteger LocalInteger, *LocalPointer;
			typedef const CppFixed RepeatedConst;
			LocalInteger number = 3;
			LocalPointer pointer = &number;
			const PointerChain fixed_pointer = pointer;
			PointerChain const trailing_pointer = pointer;
			RepeatedConst fixed = 5;
			CppRow rows, matrix[2];
			typedef CppIntegerPointer PointerArray[2];
			PointerArray pointers;
			CppRowPointer row_pointer = &rows;
			RecordAlias node;
			RecordAlias* record_pointer = &node;
			ReopenedInteger reopened = 7;
			*fixed_pointer = 4;
			rows[2] = fixed + reopened;
			matrix[1][2] = *trailing_pointer;
			pointers[1] = pointer;
			record_pointer->value = AliasValue(*pointers[1]);
			node.samples[1] = (*AliasRows(row_pointer))[2];
			if (node.value != 4) return 71;
			if (node.samples[1] != 12) return 72;
			if (matrix[1][2] != 4) return 73;
			if (*alias_address != 6) return 74;
			{
				typedef double LocalInteger;
				LocalInteger fraction = .5;
				if (fraction != .5) return 75;
			}
			{
				int LocalInteger = 8;
				LocalInteger += 1;
				if (LocalInteger != 9) return 76;
			}
			{
				int LocalInteger = 10;
				{
					typedef double LocalInteger;
					LocalInteger fraction = 1.5;
					if (fraction != 1.5) return 77;
				}
				if (LocalInteger != 10) return 78;
			}
			LocalInteger restored = 11;
			AliasNoop();
			if (restored != 11) return 79;
			{
				using Number = unsigned short;
				using Number = unsigned short;
				typedef Number Legacy;
				using Readonly = const Number;
				Number value = 7;
				Legacy other = value;
				Readonly readonly = 3;
				using Ref = Number&;
				using RefAgain = Ref&;
				const RefAgain alias = value;
				++alias;
				if (value != 8 || other != 7 || readonly != 3) return 80;
				{ using Number = double; Number number = .5; if (number != .5) return 81; }
				{ int Number = 3; if (Number != 3) return 82; }
				Number restored = 9;
				if (restored != 9) return 83;
			}
			{
				using namespace ::using_checks::relay;
				using namespace ::using_checks::repeated;
				Integer value = shared;
				Reference alias = value;
				++alias;
				Row row;
				using RowPointer = Row*;
				RowPointer pointer = &row;
				(*pointer)[1] = value;
				Record record;
				record.value = (*pointer)[1];
				Callback callback = using_checks::left::select_overload;
				if (record.value != 6 || callback(value) != 7) return 84;
				if (later != 7 || using_checks::address != &shared) return 84;
				if (nested::entry != 6 || using_checks::relay::template_increment(value) != 7) return 85;
				using namespace ::using_checks::right;
				Integer identical_alias = 3;
				if (identical_alias != 3) return 86;
				if (using_checks::combined::select_overload(2) != 3 ||
					using_checks::combined::select_overload(2.0) != 4) return 87;
				if (using_checks::definition::template_first(2) != 7) return 88;
				int shared = 9;
				if (shared != 9 || using_checks::left::shared != 5) return 89;
			}
			using_checks::Item qualified_record;
			qualified_record.value = using_checks::nested::entry;
			if (qualified_record.value != 6) return 90;
			int shared = 12;
			if (shared != 12) return 91;
			return 0;
		}
		int CheckFloatingTypes() {
			float single = .5f, values[2];
			double number = 0x1.8p+1;
			const float fixed = 2e0f;
			float* pointer = &single;
			const float* readonly = &fixed;
			FloatingPoint point;
			unsigned char byte = 255;
			double from_byte = byte;
			signed char small = -12.75;
			unsigned short half = 65535.0;
			bool fractional = .25;
			unsigned long long widest = 18446744073709551615ULL;
			double from_widest = widest;
			float rounded = 16777216.0f + 1.0f;
			float negative_zero = -0.0f;
			double positive_zero = -global_negative_zero;
			double zero = 0.0;
			double nan = zero / zero;
			bool nan_truth = nan;
			long double extended = global_extended, extended_values[2];
			long double* extended_pointer = &extended;
			const long double extended_fixed = 0x1p-112L;
			unsigned long long extended_integer = global_extended_integer;
			long double from_integer = widest;
			double from_extended = extended;
			float single_from_extended = extended;
			long double extended_from_double = number;
			long double extended_from_single = single;
			int integer_from_extended = -12.75L;
			long double extended_zero_value = 0.0L;
			long double extended_nan = extended_zero_value / extended_zero_value;
			bool extended_nan_truth = extended_nan;
			float single_step = 1.5f;
			float single_previous = single_step++;
			if (single_previous != 1.5f) return 157;
			if (single_step != 2.5f) return 158;
			float& single_alias = --single_step;
			single_alias *= 2;
			if (single_step != 3.0f) return 159;
			double double_step = 2.5;
			if (++double_step != 3.5) return 160;
			if (double_step-- != 3.5) return 161;
			if (double_step != 2.5) return 162;
			long double extended_step = 1.25L;
			if (extended_step++ != 1.25L) return 163;
			if (--extended_step != 1.25L) return 164;
			if (!nan) return 165;
			if (!negative_zero != true) return 166;
			if (!extended_nan) return 167;
			if ((negative_zero || 0.0f) != false) return 168;
			if ((nan && .25f) != true) return 169;
			if ((extended_zero_value || extended_nan) != true) return 170;
			if ((nan || zero) != true) return 171;
			*pointer += *readonly;
			single *= 2.0;
			single -= 1;
			single /= 2;
			values[0] = single;
			values[1] = SingleValue(global_single);
			point.x = values[0];
			point.y = MixedValue(values[1], global_double, 2ULL, 0.0L);
			extended_values[0] = *extended_pointer - 1.0L;
			extended_values[1] = extended_values[0] * 2;
			point.z = extended_values[1] / 2.0;
			*extended_pointer += extended_fixed;
			*extended_pointer -= extended_fixed;
			*extended_pointer *= 2.0f;
			*extended_pointer /= 2;
			if (point.z != extended_fixed) return 139;
			if (extended != global_extended) return 140;
			if (from_integer != global_extended_integer) return 141;
			if (extended_integer != widest) return 142;
			if (from_extended != 1.0) return 143;
			if (single_from_extended != 1.0f) return 144;
			if (extended_from_double != 3.0L) return 145;
			if (extended_from_single != .5L) return 146;
			if (integer_from_extended != -12) return 147;
			if (narrowed_extended != 1.0) return 148;
			if (narrowed_extended_single != 0x1.000002p0f) return 149;
			if (narrowed_extended_integer != -12) return 150;
			if (extended_truth != true) return 151;
			if (extended_zero != false) return 152;
			if (global_extended_negative_zero) return 153;
			if (1.0L / global_extended_negative_zero >= 0.0L) return 154;
			if (extended_nan == extended_nan) return 155;
			if (extended_nan_truth != true) return 156;
			if (point.x != 2.0f) return 121;
			if (point.y != 6.25) return 122;
			if (number != 3.0) return 123;
			if (from_byte != 255.0) return 124;
			if (small != -12) return 125;
			if (half != 65535) return 126;
			if (fractional != true) return 127;
			if (from_widest != 0x1p64) return 128;
			if (rounded != 16777216.0f) return 129;
			if (rounded_single != rounded) return 130;
			if (1.0f / negative_zero >= 0.0f) return 131;
			if (1.0 / global_negative_zero >= 0.0) return 132;
			if (1.0 / positive_zero < 0.0) return 133;
			if (nan == nan) return 134;
			if (nan < 0.0) return 135;
			if (nan_truth != true) return 136;
			if (negative_zero) return 137;
			if (nan != nan) return 0;
			return 138;
		}
		int CheckIntegerTypes() {
			char character = '\a';
			signed char signed_byte = -128;
			unsigned char byte = 255;
			short small = -32768;
			unsigned short half = 65535;
			signed integer = -3;
			unsigned number = 4294967295U;
			long large = -4L;
			unsigned long natural = 5UL;
			long long wide = -9223372036854775807LL - 1;
			unsigned long long widest = 18446744073709551615ULL;
			const int fixed = 6;
			int const* readonly = &fixed;
			int* const address = &integer;
			void* opaque = OpaqueAddress(address);
			const void* const_opaque = readonly;
			bool flag = opaque;
			bool flags[2];
			bool* flag_pointer = &flag;
			Integers members;
			members.flag = true;
			members.character = character;
			members.small = small;
			members.number = number;
			members.large = large;
			members.largest = widest;
			flags[0] = false;
			flags[1] = 8;
			if (UnsignedByte(byte) + 1 != 256) return 41;
			if (SignedShort(small) != -32768) return 42;
			if (signed_byte + 1 != -127) return 43;
			if (half + 1 != 65536) return 44;
			if (half / 2 != 32767) return 45;
			if (number / 3 != 1431655765U) return 46;
			if (-1 < 1U) return 47;
			if (widest / 3 != 6148914691236517205ULL) return 48;
			if (WideSigned(wide) != -9223372036854775807LL - 1) return 49;
			if (large + natural != 1UL) return 50;
			if (BooleanValue(2) != true) return 51;
			if (BooleanValue(false) != false) return 52;
			if (*flag_pointer != true) return 53;
			if (flags[0] != false) return 54;
			if (flags[1] != true) return 55;
			if (opaque != &integer) return 56;
			if (const_opaque != readonly) return 57;
			if (readonly_address != &readonly_integer) return 58;
			if (wide_integer != widest) return 59;
			if (byte_integer != byte) return 60;
			if (negative_byte != signed_byte) return 61;
			if (global_flag != true) return 62;
			if (members.flag != true) return 63;
			if (members.character != 7) return 64;
			if (members.small != -32768) return 65;
			if (members.number != number) return 66;
			if (members.large != large) return 67;
			if (members.largest != widest) return 68;
			byte += 2;
			if (byte != 1) return 69;
			if ('A' + 1 != 66) return 70;
			int counter = 3;
			if (counter++ != 3) return 71;
			if (counter != 4) return 72;
			int& prefix = ++counter;
			if (&prefix != &counter) return 73;
			(++counter) = 8;
			(--counter) += 2;
			if (counter-- != 9) return 74;
			if (counter != 8) return 75;
			int& counter_alias = counter;
			if (++counter_alias != 9) return 76;
			byte = 255;
			if (byte++ != 255) return 77;
			if (byte != 0) return 78;
			unsigned char& byte_alias = --byte;
			if (byte_alias != 255) return 79;
			byte %= 10;
			byte <<= 1;
			byte ^= 3;
			if (byte != 9) return 80;
			if (-7 % 3 != -1) return 81;
			if (-1 % 2U != 1U) return 82;
			if (widest % 7ULL != 1ULL) return 83;
			if (~true != -2) return 84;
			if (~0U != number) return 85;
			if ((1 | 2 ^ 3 & 1) != 3) return 86;
			if ((1 << 2 + 1) != 8) return 87;
			if ((8 >> 1 + 1) != 2) return 88;
			if ((1 & 3 == 1) != 0) return 89;
			if (3 < 1 << 2 != true) return 90;
			int bits = 27;
			bits %= 5;
			bits <<= 3;
			bits |= 3;
			bits &= 23;
			bits ^= 7;
			bits >>= 2ULL;
			if (bits != 5) return 91;
			int negative = -16;
			negative >>= 2;
			if (negative != -4) return 92;
			unsigned high_bit = 2147483648U;
			high_bit >>= 31;
			if (high_bit != 1U) return 93;
			counter = 1;
			if ((counter << counter++) != 2) return 94;
			if (counter != 2) return 95;
			counter = 1;
			counter += counter++;
			if (counter != 3) return 96;
			counter = counter++;
			if (counter != 3) return 97;
			if (!0 + !5 != 1) return 98;
			if (!!address != true) return 99;
			return 0;
		}
		int CheckRecords() {
			Point point{3, 4}, second = {};
			Aggregate nested{{7, 8}, {{9, 10}, {11}}, 0, 12};
			int matrix[2][3] = {{1, 2, 3}, {4, 5}};
			Payloads payloads{{3}, {{4, 5}}, {{6, 7}}, 8};
			Payloads zeros{};
			Number empty_number{};
			EmptyPayload empty{};
			PointerPayload pointer{};
			FloatingPayload floating{0.5f};
			const int exact = 255;
			unsigned char bytes[2]{exact, 0};
			ListScalars scalars{255, -128, 1, 0.1, 9007199254740992ULL, 18446744073709551615ULL};
			int order = 0;
			int ordered[3]{++order, ++order, ++order};
			class Box local_box;
			union Number local_number;
			Frame local_frame;
			other::Point distinct;
			if (origin.x != 0) return 101;
			if (origin.y != 0) return 102;
			if (initialized_origin.x != 3 || initialized_origin.y != 4) return 112;
			if (second.x != 0 || second.y != 0) return 113;
			if (initialized_aggregate.point.x != 1 || initialized_aggregate.point.y != 2 ||
				initialized_aggregate.values[0][1] != 4 ||
				initialized_aggregate.values[1][1] != 6 ||
				initialized_aggregate.pointer != 0 || initialized_aggregate.tail != 0) return 115;
			if (nested.point.x != 7 || nested.point.y != 8 || nested.values[1][0] != 11 ||
				nested.values[1][1] != 0 || nested.tail != 12) return 116;
			if (matrix[0][2] != 3 || matrix[1][0] != 4 || matrix[1][1] != 5 ||
				matrix[1][2] != 0) return 117;
			if (initialized_number.value != 17 || zero_number.value != 0 ||
				initialized_payloads.point.point.y != 15 || initialized_payloads.array.values[1] != 17 ||
				initialized_payloads.tail != 0 || zero_payloads.array.values[1] != 0) return 118;
			if (payloads.number.value != 3 || payloads.point.point.x != 4 ||
				payloads.array.values[1] != 7 || payloads.tail != 8 || empty_number.value != 0 ||
				zeros.point.point.y != 0 || zeros.array.values[1] != 0) return 119;
			if (initialized_scalars.byte != 255 || initialized_scalars.negative != -128 ||
				!initialized_scalars.truth || initialized_scalars.single != 0.1f ||
				scalars.precise != 9007199254740992.0 ||
				scalars.extended != 18446744073709551615.0L || bytes[0] != 255) return 120;
			if (order != 3 || ordered[0] != 1 || ordered[1] != 2 || ordered[2] != 3) return 121;
			if (initialized_pointer.pointer != &alias_global || pointer.pointer != 0 ||
				initialized_floating.value != 1.25L || floating.value != 0.5L) return 122;
			int untouched = 0;
			int selected = true ? point.x + point.y : ++untouched;
			if (selected != 7 || untouched != 0) return 114;
			if (number.value != 0) return 103;
			if (box.width != 0) return 104;
			if (frame.point.y != 0) return 105;
			point.x = 3;
			(point).y = 4;
			second.x = point.x + point.y;
			local_box.width = second.x;
			local_box.height = 2;
			if (local_box.add(2) != 9) return 108;
			local_box.width = second.x;
			Box* box_pointer = &local_box;
			if (box_pointer->add(1) != 8) return 111;
			local_box.width = second.x;
			if (local_box.set_hidden(11) != 11) return 109;
			if (local_box.reveal() != 11) return 110;
			local_number.other = local_box.width * local_box.height;
			local_frame.point.x = local_number.other;
			local_frame.point.y = 2;
			local_frame.total = local_frame.point.x + local_frame.point.y;
			origin.x = local_frame.total;
			origin.y += point.y;
			distinct.value = ::dev::origin.x + origin.y;
			if (distinct.value != 20) return 106;
			if (point.x != 3) return 107;
			return 0;
		}
		int CheckPointers() {
			Node first, second;
			Node* current = &first;
			Node** reference = &current;
			const Node* readonly = &second;
			void* opaque = 0;
			first.value = 6;
			second.value = 8;
			current = &second;
			if ((*reference)->value != 8) return 201;
			if (Identity(current)->value != 8) return 202;
			current->next = &first;
			if (current->next->value != 6) return 203;
			if ((*current).value != 8) return 204;
			if (readonly->value != 8) return 205;
			if (global_node_ptr->value != 0) return 206;
			ClearPointer(&opaque);
			if (opaque != 0) return 207;
			Node nodes[2];
			Node* iterator = &nodes[0];
			Node* previous = iterator++;
			if (previous != &nodes[0]) return 208;
			if (iterator != &nodes[1]) return 209;
			if (--iterator != previous) return 210;
			(iterator += 1U) -= 1U;
			if (iterator != previous) return 211;
			const Node* readonly_iterator = previous;
			++readonly_iterator;
			if (readonly_iterator != &nodes[1]) return 212;
			int matrix[2][3];
			int (*row)[3] = &matrix[0];
			if (++row != &matrix[1]) return 213;
			row -= 1U;
			if (row != &matrix[0]) return 214;
			if (!iterator) return 215;
			if (!opaque != true) return 216;
			Node* absent = 0;
			if (absent && absent->value) return 217;
			if (!absent || absent->value) {} else return 218;
			if (!(absent || iterator)) return 219;
			return 0;
		}
		int CheckArrays() {
			int values[4], other_values[2];
			int matrix[2][3];
			Node first, second;
			Node* nodes[2];
			values[0] = 5;
			values[3] = values[0] + 2;
			other_values[1] = values[0] + 1;
			matrix[1][2] = values[3] + 1;
			global_values[2] = matrix[1][2];
			global_samples.values[1] = global_values[2] + 1;
			first.value = 10;
			second.value = 20;
			nodes[0] = &first;
			nodes[1] = &second;
			global_nodes[1] = nodes[1];
			if (values[3] != 7) return 301;
			if (other_values[1] != 6) return 302;
			if (matrix[1][2] != 8) return 303;
			if (global_values[0] != 0) return 304;
			if (global_samples.values[0] != 0) return 305;
			if (global_nodes[0] != 0) return 306;
			if (global_samples.values[1] != 9) return 307;
			if (nodes[0]->value + global_nodes[1]->value != 30) return 308;
			int index = 0;
			values[0] = 10;
			values[1] = 20;
			values[2] = 30;
			values[index++] = index + 5;
			if (values[0] != 5) return 309;
			if (index != 1) return 310;
			values[index++] += index++;
			if (values[2] != 31) return 311;
			if (index != 3) return 312;
			index = 0;
			values[index++] = ++index;
			if (values[1] != 1) return 313;
			if (index != 2) return 314;
			index = 0;
			(values[index++] += index++) += index++;
			if (values[2] != 32) return 315;
			if (index != 3) return 316;
			index = 0;
			values[index++] = ++index && true;
			if (values[1] != 1) return 317;
			if (index != 2) return 318;
			return 0;
		}
	}
}

namespace dev {
	namespace detail {
		int BlockCallback(int value) {
			return value * 2;
		}
	}
}

int static_local_counter() {
	static int value = 4;
	value = value + 1;
	return value;
}

int static_local_zero() {
	static int value;
	value = value + 1;
	return value;
}

int static_local_shadow(int outer) {
	if (outer) {
		static int value = 10;
		value = value + 1;
		return value;
	}
	{
		static int value = 20;
		value = value + 1;
		return value;
	}
}

inline int cpp_inline_add(int value) {
	return value + 1;
}

static inline int cpp_static_inline_add(int value) {
	return value + 2;
}

class StaticMethods {
public:
	static int Add(int value) {
		return value + 4;
	}
	int InlineValue() {
		return 2;
	}
};

class StaticDeclared {
public:
	static int Add(int value);
};

int StaticDeclared::Add(int value) {
	return value + 1;
}

int reference_increment(int& value) {
	value = value + 1;
	return value;
}

int reference_read(const int& value) {
	return value;
}

int CheckCStyleCasts() {
	int value = 3;
	int* pointer = (int*)&value;
	long address = (long)pointer;
	int* roundtrip = (int*)address;
	*roundtrip = (int)(double)5.75;
	(void)pointer;
	return value;
}

// class devc {
// public:
// 	static int devci;
// }

namespace constexpr_checks {
	constexpr int Next(int value);
	constexpr int Next(int value) { return value + 1; }
	constexpr int Square(int value) { return value * value; }
	template<class T> constexpr T Sum(T left, T right) { return left + right; }
	int Runtime(int value) { return value; }
	constexpr int seed = Next(5), total = Sum(seed, Square(3));
	constexpr unsigned wrapped = ~0U + 2U;
	constexpr bool ready = total == 15 && (true || Runtime(0));
	constexpr int sign_bit = 1 << 31;
	constexpr long long widened = (long long)(signed char)255;
	constexpr int Factorial(int value) {
		if (value < 2) return 1;
		return value * Factorial(value - 1);
	}
	template<class T> constexpr T Fibonacci(T value) {
		if (value < 2) return value;
		return Fibonacci(value - 1) + Fibonacci(value - 2);
	}
	constexpr int GreatestDivisor(int left, int right) {
		while (right) {
			int remainder = left % right;
			left = right;
			right = remainder;
		}
		return left;
	}
	constexpr int Loops(int limit) {
		int total = 0, i = 0;
		while (i < limit) {
			++i;
			if (i == 2) continue;
			if (i == 6) break;
			const int contribution = i;
			total += contribution;
			{
				int total = i + 1;
				total += 2;
			}
		}
		for (int outer = 0; outer < 3; ++outer) {
			for (int inner = 0; inner < 4; ++inner) {
				if (inner == 1) continue;
				if (inner == 3) break;
				total += outer + inner;
			}
		}
		int ticks = 0;
		do {
			++ticks;
			if (ticks == 1) continue;
			total += ticks;
		} while (ticks < 3);
		for (int step = 0; ; ++step) {
			if (step == 2) break;
			total += step;
		}
		return total;
	}
	constexpr int EarlyReturn(int selected) {
		for (int i = 0; i < 9; ++i) {
			while (true) {
				if (i == selected) return i * 2;
				break;
			}
		}
		return -1;
	}
	constexpr int factorial = Factorial(5), fibonacci = Fibonacci(7);
	constexpr int loop_result = Loops(9), divisor = GreatestDivisor(48, 18);
	typedef int Row[Square(2)];
	using RowAlias = int[2 * 2];
	int global_grid[Next(2)][Factorial(3)];
	struct Grid { int values[Next(2)][2 + 2]; };
	struct ConstantRecord {
		dev::Point point;
		int values[2][2];
		dev::PointPayload payload;
		const int* pointer;
		long double wide;
	};
	constexpr ConstantRecord record{{1, 2}, {{3, 4}, {5, 6}}, {{7, 8}}, &seed, 1.25L};
	constexpr ConstantRecord zero_record{};
	constexpr dev::Number choices[2]{{11}, {12}};
	constexpr const int* chosen_member = &record.payload.point.y;
	constexpr int member_sum = record.point.x + record.values[1][0] + *chosen_member;
	constexpr int member_values[2]{record.point.x, record.point.y};
	int member_bound[record.point.y];
	struct ConstantLink {
		const ConstantLink* next;
	};
	constexpr ConstantLink self_link{&self_link};
	constexpr bool linked = self_link.next == &self_link;
	struct Sequential {
		int first, second;
	};
	constexpr Sequential sequential{3, sequential.first + 1};
	constexpr int ReadRecord(const ConstantRecord& value) {
		return value.point.x + value.values[1][1] + value.payload.point.y + *value.pointer;
	}
	constexpr void ChangePoint(dev::Point& value, int amount) {
		value.x += amount;
	}
	constexpr int RecordFunction(int input) {
		ConstantRecord value{{input, 2}, {{3, 4}, {5, 6}}, {{7, 8}}, &seed, 0.5L};
		ChangePoint(value.point, 2);
		value.values[1][1]++;
		value.payload.point.y += input;
		return ReadRecord(value);
	}
	constexpr int record_result = ReadRecord(record), changed_record = RecordFunction(3);
	int BoundParameters(int values[Next(2)][4]) { return values[1][2]; }
	constexpr double FloatingSum(double value) {
		float current = (float)value;
		for (int i = 0; i < 3; ++i) current += 0.5f;
		return current / 2.0;
	}
	constexpr double floating_sum = FloatingSum(2.0);
	constexpr double rounded_subnormal = 0x3p-1074 * 0.5;
	constexpr long double wide_fraction = (1.0L + 0x1p-112L) - 1.0L;
	constexpr long double wide_third = 1.0L / 3.0L;
	constexpr const double* floating_address = &floating_sum;
	constexpr int* selected_cell = &global_grid[2][5];
	constexpr void IncrementReference(int& value) { ++value; }
	constexpr int FollowPointers(int value) {
		int object = value;
		int* pointer = &object;
		int& reference = object;
		for (int i = 0; i < 2; ++i) IncrementReference(reference);
		pointer++;
		--pointer;
		*pointer *= 2;
		return object;
	}
	constexpr int pointer_result = FollowPointers(3);
	constexpr int conditional_result = true ? 7 : false ? 8 : 9;

	struct Arithmetic {
		static constexpr int Twice(int value) { return value * 2; }
	};

	int Check() {
		constexpr int local = Square(3) + seed;
		const int ordinary = 2 + 2;
		constexpr int combined = ordinary + local;
		static constexpr short cached = (short)Arithmetic::Twice(8);
		const int* address = &local;
		int runtime = Runtime(3);
		if (Next(runtime) != 4 || Square(runtime) != 9) return 1;
		if (Sum(runtime, 4) != 7 || combined != 19 || *address != 15) return 2;
		if (!ready || wrapped != 1U || cached != 16) return 3;
		if (sign_bit != (-2147483647 - 1) || widened != -1LL) return 4;
		{
			constexpr int seed = 2;
			constexpr int shadow = Sum(seed, 3);
			if (shadow != 5 || constexpr_checks::seed != 6) return 5;
		}
		constexpr int early = EarlyReturn(3);
		if (factorial != 120 || fibonacci != 13 || divisor != 6) return 6;
		if (loop_result != 31 || Loops(runtime + 6) != loop_result || early != 6) return 7;
		if (Factorial(runtime) != 6 || Fibonacci(runtime) != 2) return 8;
		int cells[Next(3)][2 + 2];
		cells[3][2] = 7;
		cells[1][2] = 11;
		int (*rows)[Square(2)] = cells;
		Grid grid;
		grid.values[2][3] = 8;
		Row row;
		RowAlias alias;
		row[3] = 9;
		alias[3] = 12;
		global_grid[2][5] = 10;
		if (rows[3][2] != 7 || grid.values[2][3] != 8 || row[3] != 9) return 9;
		if (global_grid[2][5] != 10 || BoundParameters(cells) != 11 || alias[3] != 12) return 10;
		const int count = Next(2);
		int from_const[count];
		from_const[2] = 13;
		if (from_const[2] != 13) return 11;
		constexpr const int& global_reference = seed;
		constexpr double local_floating = *floating_address + global_reference;
		static constexpr long double local_wide = wide_third * 3.0L;
		constexpr int indirect_local = *(&local);
		constexpr int* local_address = selected_cell;
		if (floating_sum != 1.75 || FloatingSum(runtime) != 2.25) return 12;
		if (rounded_subnormal != 0x2p-1074) return 12;
		if (wide_fraction != 0x1p-112L || local_wide != 1.0L) return 13;
		if (local_floating != 7.75 || pointer_result != 10 || FollowPointers(runtime) != 10) return 14;
		if (indirect_local != 15 || local_address != &global_grid[2][5] || *local_address != 10) return 15;
		if (conditional_result != 7 || (false ? 1 : true ? 2 : 3) != 2) return 16;
		constexpr ConstantRecord local_record{{2, 3}, {{4, 5}, {6, 7}}, {{8, 9}}, chosen_member, 0.5L};
		constexpr ConstantRecord local_zero{};
		const dev::Point& local_reference = local_record.point;
		const int& local_element = local_record.values[1][1];
		const dev::Point& global_reference_record = record.point;
		const int& global_reference_element = record.values[1][1];
		const dev::Point& reference_chain = global_reference_record;
		constexpr int from_reference = reference_chain.y + global_reference_element;
		constexpr int local_result = ReadRecord(local_record);
		constexpr Sequential local_sequence{4, local_sequence.first + 1};
		constexpr dev::Number local_choices[2]{{13}, {14}};
		int local_bound[local_record.point.y];
		local_bound[2] = 9;
		member_bound[1] = 10;
		if (member_sum != 14 || record_result != 21 || changed_record != 29) return 17;
		if (RecordFunction(runtime) != changed_record || ReadRecord(record) != record_result) return 17;
		if (local_result != 26 || from_reference != 8 || local_record.wide != 0.5L) return 18;
		if (local_reference.y + local_element != 10) return 18;
		if (zero_record.point.y || zero_record.values[1][1] || zero_record.payload.point.x) return 18;
		if (zero_record.pointer || zero_record.wide != 0.0L || local_zero.pointer) return 19;
		if (local_zero.payload.point.y || local_zero.values[1][0] || record.wide != 1.25L) return 19;
		if (choices[0].value != 11 || choices[1].value != 12 || local_choices[1].value != 14) return 20;
		if (member_values[1] != 2 || !linked || self_link.next != &self_link) return 20;
		if (sequential.second != 4 || local_sequence.second != 5 || local_bound[2] != 9 || member_bound[1] != 10) return 21;
		return 0;
	}
}

namespace record_initialization_checks {
	struct Link {
		int value;
		const int* pointer;
	};
	constexpr Link original{7, &original.value};
	constexpr Link copied = original;
	constexpr dev::Point point{3, 4};
	constexpr dev::Point point_copy{point};
	constexpr constexpr_checks::ConstantRecord aggregate_copy = constexpr_checks::record;
	struct Fixed {
		const int value;
		dev::Point point;
		int cells[2];
	};
	constexpr Fixed fixed{5, {6, 7}, {8, 9}};
	constexpr Fixed fixed_copy = {fixed};
	constexpr int CopyFunction(int input) {
		Fixed first{input, {2, 3}, {4, 5}};
		Fixed second = first;
		second.point.x++;
		second.cells[1] += 2;
		return second.value + second.point.x + second.cells[1] + first.point.x;
	}
	constexpr int copy_result = CopyFunction(3);
	class Counter {
	public:
		Counter() : value(4) {}
		Counter(int initial) : value(initial) { value++; }
		int read() { return value; }
	private:
		int value;
	};
	struct Pair {
		constexpr Pair() : first(1), second(2) {}
		constexpr Pair(int left, int right) : second(right), first(left) { first++; }
		int first, second;
	};
	struct Composite {
		const int value;
		int cells[2];
		Pair pair;
		constexpr Composite(int input) : pair(input, input + 1), cells{input + 2, input + 3}, value(input) {}
	};
	struct Defaults {
		Pair pairs[2];
		constexpr Defaults() : pairs{} {}
	};
	union Choice {
		int first, second;
		constexpr Choice(int value) : second(value) {}
	};
	constexpr Pair pair(3, 4);
	constexpr Composite composite{5};
	constexpr Composite composite_copy = composite;
	constexpr Defaults defaults{};
	constexpr Choice choice{9};
	constexpr Choice choice_copy = choice;
	constexpr int chosen = choice_copy.second;
	struct Outside {
		int value;
		Outside(int input);
	};
	Outside::Outside(int input) : value(input) {}
	struct Ordered {
		int first, second;
		Ordered(int& index) : second(++index), first(++index) {}
	};
	int Check() {
		dev::Point first{1, 2};
		dev::Point second = first;
		dev::Point third{second};
		dev::Point fourth(third);
		second.x = 8;
		int count = 0;
		dev::Point once = (++count, first);
		if (first.x != 1 || third.x != 1 || fourth.y != 2 || count != 1 || once.y != 2) return 1;
		if (point_copy.y != 4 || fixed_copy.cells[1] != 9 || aggregate_copy.values[1][1] != 6) return 2;
		if (copied.pointer != &original.value || copied.pointer == &copied.value || *copied.pointer != 7) return 3;
		if (copy_result != 15 || CopyFunction(4) != 16) return 4;
		Counter counter(3), implicit = 6;
		Counter private_copy = counter;
		Counter default_counter;
		if (counter.read() != 4 || private_copy.read() != 4 || default_counter.read() != 4 || implicit.read() != 7) return 5;
		Pair runtime_pair{4, 5};
		Pair pair_copy = runtime_pair;
		Composite runtime_composite(6);
		Composite local_copy{runtime_composite};
		Pair default_pairs[2];
		if (pair.first != 4 || runtime_pair.first != 5 || pair_copy.second != 5) return 6;
		if (composite_copy.value != 5 || composite_copy.pair.first != 6 || composite_copy.cells[1] != 8) return 7;
		if (local_copy.value != 6 || local_copy.pair.second != 7 || local_copy.cells[0] != 8) return 7;
		if (defaults.pairs[1].second != 2 || default_pairs[1].first != 1 || chosen != 9) return 8;
		dev::Number number{3};
		number.other = 11;
		dev::Number number_copy = number;
		if (number_copy.other != 11) return 9;
		Outside outside(12);
		int index = 0;
		Ordered ordered(index);
		if (outside.value != 12 || ordered.first != 1 || ordered.second != 2 || index != 2) return 10;
		int sequence = 1;
		Pair sequenced{sequence, sequence++};
		if (sequenced.first != 2 || sequenced.second != 1 || sequence != 2) return 11;
		return 0;
	}
}

namespace reference_return_checks {
	constexpr int& Identity(int& value) { return value; }
	constexpr const int& Read(const int& value) { return value; }
	constexpr int& Select(bool condition, int& left, int& right) {
		return condition ? left : right;
	}
	template<class T> constexpr T& Keep(T& value) { return value; }
	template<class T> constexpr const T& View(const T& value) { return value; }
	using IntReference = int&;
	IntReference Alias(IntReference value) { return value; }
	int*& Pointer(int*& value) { return value; }
	char& Character(char& value) { return value; }
	bool& Boolean(bool& value) { return value; }
	double& Floating(double& value) { return value; }
	struct Box {
		int value;
		constexpr int& Value() { return value; }
		constexpr Box& Self() { return *this; }
		constexpr int& Other(Box& object) { return object.Value(); }
		int& Outside();
	};
	int& Box::Outside() { return value; }
	constexpr Box& Record(Box& object) { return object; }
	constexpr int Calculate() {
		int first = 2, second = 3;
		Identity(first) = 4;
		++Keep(first);
		Select(false, first, second) += Read(first);
		Box box{7};
		Record(box).Self().Value()++;
		Box copied = Record(box);
		box.Other(copied) += 2;
		return first + second + View(box.value) + copied.value;
	}
	constexpr int calculated = Calculate();
	constexpr int constant = 11;
	constexpr int constant_read = View(constant);
	int Check() {
		constexpr const int& constant_alias = View(constant);
		int first = 1, second = 2;
		int& alias = Identity(first);
		int& (*function)(int&) = Identity;
		function(first) = 4;
		Alias(alias)++;
		if (&Identity(first) != &first || alias != 5) return 1;
		int effects = 0;
		Select(true, (++effects, first), second) += 2;
		if (first != 7 || second != 2 || effects != 1) return 2;
		int* pointer = &first;
		Pointer(pointer) = &second;
		if (*pointer != 2 || &Pointer(pointer) != &pointer) return 3;
		char character = 3;
		bool boolean = false;
		double floating = 1.5;
		Character(character)++;
		Boolean(boolean) = true;
		Floating(floating) += 2.0;
		if (character != 4 || !boolean || floating != 3.5) return 4;
		Box box{6};
		Box copy = Record(box);
		Record(box).Value()++;
		if (box.value != 7 || copy.value != 6 || &box.Self() != &box || &box.Outside() != &box.value) return 5;
		if (calculated != 31 || Calculate() != 31 || constant_alias != 11 || constant_read != 11) return 6;
		return 0;
	}
}

namespace layout_qualifier_checks {
	packed struct Packet { char tag; int length; short tail; double measure; };
	alignb(8) packed struct AlignedPacket { char tag; int length; };
	struct Envelope { char prefix; Packet packet; int suffix; };
	packed struct Samples { char tag; int values[2]; };
	alignb(16) int global_bytes = sizeof(Packet);
	volatile int observed = 2;

	int Select(int* pointer) { return 1; }
	int Select(volatile int* pointer) { return 2; }
	template<class T> int Read(T volatile* pointer) { return *pointer; }
	template<class T> constexpr unsigned long ObjectSize(T& object) { return sizeof(object); }

	constexpr int PointerConstant() {
		int values[2][3] = {{1,2,3},{4,5,6}};
		return (values + 2 - values) + (&values[1][3] - &values[1][0]) +
			(values < values + 2) + (values + 1 <= values + 2);
	}
	constexpr int pointer_constant = PointerConstant();
	constexpr unsigned long packet_size = sizeof(Packet);

	int Check() {
		int value = 1;
		if (sizeof(value++) != 4 || value != 1 || sizeof(int[2][3]) != 24) return 1;
		if (packet_size != 15 || sizeof(AlignedPacket) != 8 || sizeof(Envelope) != 20 || global_bytes != 15) return 2;
		alignb(16) Packet packets[2] = {{1,3,4,2.5},{2,5,6,3.5}};
		if (sizeof(packets) != 30 || ObjectSize(packets) != 30 || packets[1].length != 5) return 3;
		packets[0].length += 4;
		if (packets[0].length != 7 || packets[1].measure != 3.5) return 4;
		Samples samples{1,{3,4}};
		samples.values[1]++;
		if (sizeof(samples) != 9 || samples.values[1] != 5) return 5;
		int matrix[2][3] = {{1,2,3},{4,5,6}};
		int (*row)[3] = 1 + matrix;
		if (row - matrix != 1 || row[-1][2] != 3 || *(2 + matrix[1]) != 6) return 6;
		if (!(matrix < row && row <= matrix + 2 && row > matrix && row >= matrix + 1)) return 7;
		if (pointer_constant != 7 || PointerConstant() != 7) return 8;
		volatile int local = 3;
		int* volatile pointer = &value;
		volatile int* pointee = &local;
		local;
		(void)local;
		local += 2;
		++local;
		if (*pointer != 1 || Read(pointee) != 6 || Select(pointee) != 2 || Select(&value) != 1) return 9;
		if (sizeof(local++) != 4 || local != 6 || sizeof(pointer) != sizeof(void*)) return 10;
		volatile Packet packet{1,2,3,4.5};
		packet.length++;
		if (packet.length != 3 || packet.measure != 4.5) return 11;
		observed++;
		alignb(16) static int static_bytes = sizeof(Packet);
		if (observed != 3 || static_bytes != 15) return 12;
		return 0;
	}
}

namespace class_alias_checks {
	int Increment(int value) { return value + 1; }
	struct Traits {
		using Integer = int;
		typedef Integer Row[3], *Pointer;
		using Callback = Integer (*)(Integer);
		using Self = Traits;
		Integer value;
		Row samples;
		Callback callback;
		Self* next;
		Integer Read(Integer offset) { Integer copy = value; return callback(copy + offset); }
		static Integer Width() { return sizeof(Row); }
		int Later() { LaterType result = 4; return result; }
		using LaterType = int;
	};
	struct Relay { using Source = Traits; };
	using Record = Relay::Source;
	typedef Record::Integer Integer;
	Integer global = sizeof(Record::Row);
	struct Empty { using Type = long; typedef void Nothing; };
	union Number { using Integer = int; Integer value; double other; };
	class Secret {
		using Integer = int;
		Integer value;
	public:
		using Public = Integer;
		Secret(Integer initial) : value(initial) {}
		Integer Add(Integer offset);
		int Shadow() { using Integer = long; Integer local = 1; return sizeof(local); }
	};
	Secret::Integer Secret::Add(Integer offset) { Integer copy = value; return copy + offset; }
	template<class T> Traits::Integer Convert(T value) { Traits::Integer result = value; return result; }

	int Check() {
		Record record{2,{3,4,5},&Increment,0};
		Relay::Source::Pointer pointer = &record.value;
		const Record::Pointer fixed = pointer;
		if (record.Read(2) != 5 || Record::Width() != 12 || record.Later() != 4) return 1;
		if (global != 12 || sizeof(Empty) != 1 || record.samples[2] != 5 || *fixed != 2) return 2;
		{
			using Integer = short;
			Integer local = 3;
			if (sizeof(local) != 2) return 3;
		}
		Secret secret{4};
		Secret::Public value = secret.Add(3);
		Number number{8};
		if (value != 7 || secret.Shadow() != sizeof(long) || number.value != 8 || Convert(6.0) != 6) return 4;
		return 0;
	}
}

namespace enum_checks {
	enum class Mode;
	enum class Mode { Read, Write = Read + 3, Both = Write + 1 };
	enum struct Byte : unsigned char { Zero, Maximum = 255 };
	enum class Wide : unsigned long long { High = 0x8000000000000000ULL };
	enum Plain { Negative = -2, Next, Positive = 5, Successor = Positive + 1 };
	enum Large { LargeValue = 0x100000000ULL };
	using Alias = Mode;
	constexpr Mode selected = Mode::Both;
	Byte global = Byte::Maximum;
	struct State { Mode mode; Byte byte; };
	State state{Mode::Write, Byte::Maximum};
	constexpr Mode Echo(Mode value) { return value; }
	constexpr Byte EchoByte(Byte value) { return value; }
	int Select(Mode value) { return value == Mode::Both ? 4 : 0; }
	int Select(int value) { return value; }
}

namespace nested_record_checks {
	struct Outer {
		typedef int Integer;
		struct Node;
		struct Node { Integer value; Node* next; constexpr int Read() { return value + 1; } };
		class Box { public: int value; };
		union Choice { int integer; unsigned raw; };
		Node node;
		Box box;
		Choice choice;
		struct { int value; unsigned bits : 3; } unnamed;
		int Read() { return value + node.Read(); }
		int value;
	};
	Outer object{{3, 0}, {4}, {5}, {6, 3}, 7};
	constexpr Outer constant{{8, 0}, {9}, {10}, {11, 5}, 12};
	constexpr int selected = constant.node.value + constant.unnamed.bits;
	struct Other { struct Node { double value; }; Node node; };
	Other other{{2.5}};
	int Read(Outer::Node* node) { return node->value; }
	int Read(Other::Node* node) { return (int)node->value; }
	struct Packet {
		int tag;
		union { int integer; unsigned raw; };
		int tail;
		int Read() { return tag + integer + tail; }
	};
	Packet packet{1, {2}, 3};
	constexpr Packet constant_packet{4, {5}, 6};
	constexpr Packet copied_packet = constant_packet;
	constexpr int packet_value = copied_packet.integer + copied_packet.tail;
	struct Deep {
		union { struct { int x, y; }; unsigned long long raw; };
		int tail;
	};
	Deep deep{{{7, 8}}, 9};
	constexpr Deep constant_deep{{{10, 11}}, 12};
	constexpr Deep copied_deep = constant_deep;
	packed struct Wire { char tag; union { int value; unsigned raw; }; };
	Wire wire{1, {1234}};
	struct Built {
		struct Node { int value; constexpr Node(int x) : value(x) {} };
		Node node;
		constexpr Built(int x) : node{x} {}
	};
	constexpr Built built{13};
	struct Constructed {
		union { struct { int x, y; }; unsigned long long raw; };
		int tail;
		constexpr Constructed(int v) : y(v + 1), tail(v + 2), x(v) {}
	};
	constexpr Constructed constructed{14};
	Packet flat_packet{15, 16, 17};
	template<class T> struct Container {
		struct Item { T value; T Read() { return value; } };
		Item item;
	};
	Container<int> container{{18}};
	Container<double> floating_container{{19.0}};
}

namespace unnamed_record_checks {
	typedef struct {
		unsigned ret, ebx, esi, edi, ebp, esp;
	} Retpoint;
	Retpoint point{1, 2, 3, 4, 5, 6};
	int Read(Retpoint* pointer) { return pointer->ret + pointer->esp; }
	typedef struct { int value; } *Pointer, Value, Same;
	Value value{7};
	Same same{8};
	Pointer pointer = &value;
	typedef const struct { int value; } Qualified;
	Qualified qualified{9};
	typedef union { int integer; unsigned raw; } Choice;
	Choice choice{10};
	typedef class { public: int value; } ClassValue;
	ClassValue class_value{11};
	struct { int value; unsigned : 0; unsigned field : 3; } object{12, 5}, second{13, 6}, *object_pointer = &object;
	struct { int value; } array[2]{{14}, {15}};
	class {
		int hidden;
	public:
		int value;
		int Read() { return value + hidden; }
	} instance;
	union { int integer; unsigned raw; } number{16};
	struct { int value; } distinct_one{17};
	struct { double value; } distinct_two{18.0};
	typedef struct {
		int value;
		int Read() { return Next(); }
		int Next() { return value + 1; }
	} Methods;
	Methods methods{19};
	struct {} empty_struct;
	class {} empty_class;
	union {} empty_union;
}

namespace deletion_checks {
	int Select(int value) { return value + 1; }
	int Select(double) = delete;
	int Select(double);
	void Unused() = delete;
	extern "C" void CFunction() = delete;
	template<class T> inline static bool Odd(T value) { return value & 1; }
	bool Odd(double) = delete;
	template<class T> int Restricted(T) = delete;
	int Restricted(int value) { return value + 2; }
	struct Object {
		int value;
		Object() = delete;
		Object(int initial) : value(initial) {}
		void Disabled() = delete;
		static void StaticDisabled() = delete;
		int Read() { return value; }
	};
	template<class T> struct Box {
		Box() = delete;
		constexpr Box(int initial) : value(initial) {}
		int value;
		void Disabled() = delete;
	};
	Box<int> box{8};
	struct Aggregate { Aggregate() = delete; int value; };
	Aggregate aggregate{9};
}

namespace static_pointer_checks {
	static void* const none = (void*)~(__SIZE_TYPE__)0;
	void* sign_extended = (void*)(signed char)-1;
	void* widened_unsigned = (void*)(unsigned char)255;
	void* truncated = (void*)0x100000001ULL;
	void* zero = (void*)(1 - 1);
	int values[3]{4, 6, 8};
	int* element = &values[1] + 1;
	struct Addresses { void* invalid; int* element; int (*callback)(int, int); };
	Addresses aggregate{(void*)~(__SIZE_TYPE__)0, &values[1], &add};
	void* array[2]{(void*)1, (void*)0x1234};
	union Address { void* pointer; __UINTPTR_TYPE__ bits; };
	Address alternative{(void*)255};
	constexpr int (*constant_callback)(int, int) = &add;
}

namespace bitfield_checks {
	constexpr int width = 3;
	struct Fields {
		unsigned char carry : 1, mode : width > 2 ? width : 2;
		unsigned char : 2;
		signed char delta : 2;
		unsigned : 0;
		unsigned value : 12, guard : 4;
	};
	Fields global{1, 5, -1, 1234, 7};
	constexpr Fields constant{1, 3, -2, 15, 9};
	constexpr Fields copy = constant;
	packed struct Packet { unsigned char prefix : 7; unsigned long long value : 64; bool ready : 1; };
	enum class Mode : unsigned char { Idle, Busy = 3 };
	struct State { unsigned : 3; Mode mode : 2; bool ready : 1; };
	union Choice { unsigned : 1; unsigned value : 5; unsigned char raw; };
	constexpr Choice choice{23};
	struct Counter {
		unsigned : 2;
		unsigned value : 3;
		constexpr Counter(unsigned initial) : value(initial) {}
		constexpr unsigned Next() { return ++value; }
	};
	constexpr Counter counter{11};
}

namespace default_argument_checks {
	int value = 3;
	int calls = 0;
	int Next() { return ++calls; }
	int Read(int number = value) { return number; }
	int Sequence(int number = Next()) { return number; }
	int Combined(int left, int right = 4);
	int Combined(int left = 2, int right);
	int Combined(int left, int right) { return left + right; }
	int Choice(int number = (value ? Next() : 20) + (false && Next())) { return number; }
	int& Reference(int& number = value) { return number; }
	int Invoke(int (*callback)() = Next) { return callback(); }
	int Template(int number = template_add(2, 3)) { return number; }
	double Floating(float number = 0.25f, long double scale = 2.0L) { return number * scale; }
	int Size(int number = sizeof(number)) { return number; }
	void Error(const char* message = 0) {}
	constexpr int Constant(int number = 7) { return number; }
	constexpr int constant = Constant();
	struct Item {
		int number;
		constexpr Item(int initial = 8) : number(initial) {}
		int Read(int amount = sizeof(number)) { return number + amount; }
		int Complete(int amount = Later()) { return amount; }
		int Width(int amount = sizeof(Item)) { return amount; }
		static int Later() { return 11; }
	};
	constexpr Item item{};
	int Check() {
		int value = 99;
		if (Read() != 3 || Read(value) != 99 || Combined() != 6 || constant != 7) return 185;
		if (Template() != 5 || Floating() != 0.5 || Size() != 4) return 185;
		if (Sequence() != 1 || Sequence() != 2 || Sequence(30) != 30 || calls != 2) return 185;
		if (Choice() != 3 || calls != 3 || Invoke() != 4) return 185;
		::default_argument_checks::value = 0;
		if (Choice() != 20 || calls != 4) return 185;
		Reference() = 9;
		if (Read() != 9 || item.number != 8) return 185;
		Item local;
		Item braced{};
		if (local.number != 8 || braced.Read() != 12 || local.Complete() != 11 || local.Width() != 4) return 185;
		{
			int Read(int number = 21);
			if (Read() != 21 || ::default_argument_checks::Read() != 9) return 185;
			{
				int Read(int number = 22);
				if (Read() != 22) return 185;
			}
			if (Read() != 21) return 185;
		}
		if (Read() != 9) return 185;
		Error();
		return 0;
	}
}

namespace value_template_checks {
	template<class T, unsigned long N> struct Array {
		T elements[N ? N : 1];
		constexpr unsigned long Size() { return N; }
		T& At(unsigned long index) { return elements[index]; }
	};
	template<class T, unsigned long N> using Buffer = Array<T, N>;
	template<class T, int N> struct Choice { int selected; };
	template<class T, int N> struct Choice<T*, N> { long selected; };
	template<class T> struct Choice<T, 0> { char selected; };
	template<int N> struct Number { constexpr int Get() { return N; } };
	template<bool B> struct Flag { constexpr bool Get() { return B; } };
	enum class Mode { First = 1, Second = 2 };
	template<Mode M> struct Tag { constexpr Mode Get() { return M; } };
	template<class T, T N> struct Typed { constexpr T Get() { return N; } };
	template<int N> constexpr int Value() { return N; }
	template<int N, class T> constexpr T Add(T value) { return value + N; }
	template<class T> struct Nested { Array<int, 2> values; T element; };
	template<int N> int Select(int value) { return N + 1; }
	template<unsigned long N> int Select(double value) { return N + 2; }
	template<class T> struct Wrap { T value; };
	constexpr int Bound() { return 3; }
}

namespace pack_template_checks {
	template<class... Types> constexpr unsigned long Count(Types... values) {
		return sizeof...(Types) + sizeof...(values);
	}
	template<class... Types> constexpr unsigned long TypeCount() { return sizeof...(Types); }
	template<class T, class... Types> constexpr unsigned long Offset(T value, Types... values) {
		return value + sizeof...(values);
	}
	template<class T, unsigned long N> struct Triple {
		T first, second, third;
		constexpr unsigned long Size() { return N; }
	};
	template<class T, class... Args> Triple(T, Args...) -> Triple<T, 1 + sizeof...(Args)>;
	constexpr unsigned long count = Count(1, 2.0, true);
	constexpr Triple integers{1, 2, 3};
}

namespace auto_return_checks {
	constexpr auto Add(int left, int right) { return left + right; }
	auto Select(bool condition) {
		if (condition) return 7;
		return 9;
	}
	template<class T> constexpr auto Double(T value) { return value + value; }
}

namespace const_member_checks {
	struct Counter {
		int value;
		constexpr int Read() const { return value; }
		constexpr int Relay() const { return this->Read(); }
		int& Get() { return value; }
		const int& Get() const { return value; }
		int Select() { return 1; }
		int Select() const { return 2; }
		int Add(int amount) const;
		static int Size() { return sizeof(Counter); }
	};
	int Counter::Add(int amount) const { return value + amount; }
	template<class T> struct Box {
		T value;
		constexpr T Read() const { return value; }
	};
	constexpr Counter fixed{11};
	constexpr int folded = fixed.Relay();
	constexpr Box<int> boxed{13};
	constexpr int template_folded = boxed.Read();
}

namespace subscript_checks {
	struct Buffer {
		int values[3];
		constexpr int& operator[](int index) { return values[index]; }
		constexpr const int& operator[](int index) const { return values[index]; }
		constexpr int Read(int index) const { return operator[](index); }
	};
	struct External {
		int values[2];
		int& operator[](int index);
		const int& operator[](int index) const;
	};
	int& External::operator[](int index) { return values[index]; }
	const int& External::operator[](int index) const { return values[index]; }
	struct Matrix {
		Buffer rows[2];
		constexpr Buffer& operator[](int index) { return rows[index]; }
		constexpr const Buffer& operator[](int index) const { return rows[index]; }
	};
	constexpr Buffer fixed{{3, 5, 7}};
	constexpr int folded = fixed.Read(1);
	constexpr int Modify() {
		Buffer buffer{{1, 2, 3}};
		buffer[1] += 4;
		return buffer[1];
	}
	constexpr int modified = Modify();
	constexpr uni::Array<int, 3> standard_array{{11, 13, 17}};
	constexpr int template_folded = standard_array[2];
}

namespace member_operator_checks {
	struct Number {
		int value;
		int operator+() { return value + 1; }
		constexpr int operator+() const { return value; }
		constexpr int operator-() const;
		constexpr int& operator*() { return value; }
		constexpr const int& operator*() const { return value; }
		constexpr bool operator!() const { return !value; }
		constexpr int operator~() const { return ~value; }
		constexpr int operator+(int other) const { return value + other; }
		double operator+(double other) const { return value + other; }
		constexpr int operator+(const Number& other) const { return value + other.value; }
		constexpr int operator-(int other) const { return value - other; }
		constexpr int operator*(int other) const { return value * other; }
		constexpr int operator/(int other) const { return value / other; }
		constexpr int operator%(int other) const { return value % other; }
		constexpr int operator&(int other) const { return value & other; }
		constexpr int operator|(int other) const { return value | other; }
		constexpr int operator^(int other) const { return value ^ other; }
		constexpr int operator<<(int other) const { return value << other; }
		constexpr int operator>>(int other) const { return value >> other; }
		constexpr bool operator==(const Number& other) const { return value == other.value; }
		constexpr bool operator!=(const Number& other) const { return value != other.value; }
		constexpr bool operator<(const Number& other) const { return value < other.value; }
		constexpr bool operator<=(const Number& other) const { return value <= other.value; }
		constexpr bool operator>(const Number& other) const { return value > other.value; }
		constexpr bool operator>=(const Number& other) const { return value >= other.value; }
		constexpr int Relay(int other) const { return operator+(other); }
	};
	constexpr int Number::operator-() const { return -value; }
	template<class T> struct Box {
		T value;
		constexpr T operator+(T other) const { return value + other; }
		constexpr const T& operator*() const { return value; }
	};
	struct CompareResult {
		int operator==(int other) const { return other + 7; }
		int operator!() const { return 9; }
	};
	struct Link {
		Number number;
		Number& operator*() { return number; }
		const Number& operator*() const { return number; }
	};
	constexpr Number fixed{12};
	constexpr Number smaller{5};
	constexpr int arithmetic = (fixed + 5) + (fixed - 5) + (fixed * 5) + (fixed / 5) + (fixed % 5);
	constexpr int bitwise = (fixed & 5) + (fixed | 5) + (fixed ^ 5) + (fixed << 1) + (fixed >> 1);
	constexpr int unary = +fixed - (-fixed) + (~fixed) + *fixed;
	constexpr bool comparisons = !(fixed == smaller) && fixed != smaller && smaller < fixed &&
		smaller <= fixed && fixed > smaller && fixed >= smaller;
	constexpr Box<int> boxed{7};
	constexpr int template_value = boxed + *boxed;
	constexpr int Modify() {
		Number number{3};
		*number = 7;
		return number + 2;
	}
	constexpr int modified = Modify();
}

namespace record_return_checks {
	struct Small { int value; unsigned flags : 3; };
	struct Large { int values[5]; Small child; };
	struct Mixed { double real; int number; };
	union Choice { int number; double real; };
	constexpr int anchor = 31;
	struct Pointer { const int* address; int value; };
	constexpr Small Make(int value) {
		if (value > 0) { Small result{value, 3}; return result; }
		Small result{0, 1};
		return result;
	}
	constexpr Small Relay(int value) { return Make(value); }
	constexpr Large MakeLarge(int value) {
		Large result{{1, 2, 3, 4, 5}, {value, 5}};
		result.values[2] += value;
		return result;
	}
	constexpr Mixed MakeMixed(int value) { Mixed result{2.5, value}; return result; }
	constexpr Choice MakeChoice(int value) { Choice result{value}; return result; }
	constexpr Pointer MakePointer() { Pointer result{&anchor, 7}; return result; }
	constexpr auto MakeArray() {
		uni::Array<unsigned char, 256> result{};
		for (int index = 0; index < 256; ++index) {
			char c = static_cast<char>(index);
			result[index] = c >= 'A' && c <= 'Z' ? c + 32 : c;
		}
		return result;
	}
	template<class T> constexpr auto MakeBox(T value) {
		member_operator_checks::Box<T> box{value};
		return box;
	}
	constexpr auto small = Relay(11);
	constexpr Large large = MakeLarge(7);
	constexpr auto copied = large.child;
	constexpr Choice choice = MakeChoice(17);
	constexpr auto pointer = MakePointer();
	constexpr auto table = MakeArray();
	constexpr auto boxed = MakeBox(23);
	constexpr int Read(const Small& value) { return value.value; }
	constexpr int temporary_read = Read(Make(29));
	constexpr int Modify() {
		Large first = MakeLarge(7);
		Large second = first;
		second.values[2] = 99;
		return first.values[2] + second.child.value;
	}
	constexpr int modified = Modify();
}

namespace named_cast_checks {
	enum class Code : unsigned { Ready = 7 };
	struct Record { int value; };
	template<class T> struct Box { T value; };
	constexpr int number = static_cast<int>(7.75);
	constexpr long double wide = static_cast<long double>(number);
	constexpr unsigned code = static_cast<unsigned>(Code::Ready);
	constexpr Code recovered = static_cast<Code>(7);
	constexpr int* null_value = static_cast<int*>(0);
	constexpr Box<Box<int>> nested{{11}};
	constexpr int nested_value = static_cast<const Box<Box<int>>&>(nested).value.value;
	constexpr int Modify() {
		int value = 3;
		const int& fixed = value;
		const_cast<int&>(fixed) = 9;
		return value;
	}
	constexpr int modified = Modify();
	constexpr Record fixed{13};
	constexpr int identity = dynamic_cast<const Record&>(fixed).value;
	constexpr const int* preserved = const_cast<const int*>(&fixed.value);
	constexpr int guarded = true ? 17 : *reinterpret_cast<int*>(0);
	int Select(int value) { return value + 1; }
	double Select(double value) { return value + 2; }
}

namespace nested_namespace_checks {
	int seed = 5;
	namespace branch { int seed = 7; }
}
namespace nested_namespace_checks::branch::leaf {
	using Integer = int;
	struct Item { Integer value; };
	Integer value = 7;
	int Read() { return value + seed; }
}
namespace nested_namespace_checks {
	namespace branch { namespace leaf { int extra = 3; } }
	int outside = 11;
	namespace sibling::leaf { int Read() { return seed; } }
}
namespace nested_namespace_checks::branch::leaf {
	int Read(int amount) { return Read() + amount + extra; }
}

int main() {
	{
		using namespace nested_namespace_checks::branch::leaf;
		Item item{Read(2)};
		if (Read() != 14 || item.value != 19 || extra != 3 ||
			nested_namespace_checks::outside != 11 ||
			::nested_namespace_checks::sibling::leaf::Read() != 5) return 194;
	}
	if (record_return_checks::small.value != 11 || record_return_checks::small.flags != 3 ||
		record_return_checks::large.values[2] != 10 || record_return_checks::copied.value != 7 ||
		record_return_checks::choice.number != 17 || *record_return_checks::pointer.address != 31 ||
		record_return_checks::modified != 17 || record_return_checks::boxed.value != 23 ||
		record_return_checks::temporary_read != 29) return 193;
	for (int index = 0; index < 256; ++index) {
		unsigned char expected = index >= 'A' && index <= 'Z' ? index + 32 : index;
		if (record_return_checks::table[index] != expected) return 193;
	}
	int record_input = 19;
	record_return_checks::Large record_large = record_return_checks::MakeLarge(record_input);
	record_return_checks::Mixed record_mixed = record_return_checks::MakeMixed(record_input);
	record_return_checks::Small (*record_factory)(int) = record_return_checks::Make;
	record_return_checks::Small record_small = record_factory(record_input);
	if (record_large.values[2] != 22 || record_large.child.value != 19 ||
		record_mixed.real != 2.5 || record_mixed.number != 19 || record_small.value != 19 ||
		record_return_checks::Read(record_return_checks::Make(record_input)) != 19) return 193;
	if (named_cast_checks::number != 7 || named_cast_checks::wide != 7.0L ||
		named_cast_checks::code != 7 || named_cast_checks::null_value != 0 ||
		named_cast_checks::recovered != named_cast_checks::Code::Ready ||
		named_cast_checks::nested_value != 11 || named_cast_checks::modified != 9 ||
		named_cast_checks::identity != 13 || *named_cast_checks::preserved != 13 ||
		named_cast_checks::guarded != 17) return 192;
	int cast_value = 5;
	const volatile int* cast_fixed = &cast_value;
	*const_cast<int*>(cast_fixed) = 7;
	const_cast<int&>(*cast_fixed) += 2;
	int** cast_pointer = 0;
	const int* const* cast_qualified = static_cast<const int* const*>(cast_pointer);
	if (cast_qualified != 0 || static_cast<bool>(&cast_value) != true) return 192;
	void* cast_erased = &cast_value;
	if (*static_cast<int*>(cast_erased) != 9) return 192;
	__UINTPTR_TYPE__ cast_address = reinterpret_cast<__UINTPTR_TYPE__>(&cast_value);
	int* cast_restored = reinterpret_cast<int*>(cast_address);
	unsigned char* cast_bytes = reinterpret_cast<unsigned char*>(cast_restored);
	if (cast_restored != &cast_value || cast_bytes[0] != 9) return 192;
	reinterpret_cast<unsigned int&>(cast_value) = 11;
	if (cast_value != 11) return 192;
	int cast_calls = 0;
	if (static_cast<int>((++cast_calls, 7.5)) != 7 || cast_calls != 1) return 192;
	static_cast<void>(++cast_calls);
	if (cast_calls != 2) return 192;
	named_cast_checks::Record cast_record{19};
	const named_cast_checks::Record* cast_record_pointer = dynamic_cast<const named_cast_checks::Record*>(&cast_record);
	dynamic_cast<named_cast_checks::Record&>(cast_record).value = 23;
	if (cast_record_pointer->value != 23) return 192;
	int (*cast_callback)(int) = static_cast<int (*)(int)>(named_cast_checks::Select);
	long (*cast_other_callback)(long) = reinterpret_cast<long (*)(long)>(cast_callback);
	cast_callback = reinterpret_cast<int (*)(int)>(cast_other_callback);
	if (cast_callback(5) != 6) return 192;
	const int cast_array[2] = {3, 7};
	if (const_cast<int (&)[2]>(cast_array)[1] != 7) return 192;
	member_operator_checks::Number operator_number{12};
	member_operator_checks::Number operator_smaller{5};
	member_operator_checks::Number operator_equal{12};
	const member_operator_checks::Number& operator_fixed = operator_number;
	if (+operator_number != 13 || +operator_fixed != 12 || -operator_number != -12 ||
		*operator_fixed != 12 || !operator_fixed || ~operator_fixed != -13) return 191;
	if (operator_number + 5 != 17 || operator_number - 5 != 7 || operator_number * 5 != 60 ||
		operator_number / 5 != 2 || operator_number % 5 != 2 || operator_number + 0.5 != 12.5 ||
		operator_number + operator_smaller != 17 || operator_number.Relay(3) != 15) return 191;
	if ((operator_number & 5) != 4 || (operator_number | 5) != 13 || (operator_number ^ 5) != 9 ||
		(operator_number << 1) != 24 || (operator_number >> 1) != 6) return 191;
	if (!(operator_number == operator_equal) || operator_number != operator_equal ||
		!(operator_number > operator_smaller) || !(operator_number >= operator_equal) ||
		!(operator_smaller < operator_number) || !(operator_equal <= operator_number)) return 191;
	if (operator_number.operator+(3) != 15 || operator_number.operator-() != -12 ||
		operator_number.operator*(2) != 24 || operator_number.operator==(operator_equal) != true) return 191;
	int& operator_reference = *operator_number;
	operator_reference = 19;
	member_operator_checks::Link operator_link{{3}};
	(*operator_link).value = 23;
	member_operator_checks::CompareResult operator_result;
	if (*operator_fixed != 19 || &*operator_number != &operator_number.value ||
		(*operator_link).value != 23 || (operator_result == 2) != 9 || (!operator_result) != 9) return 191;
	if (member_operator_checks::arithmetic != 88 || member_operator_checks::bitwise != 56 ||
		member_operator_checks::unary != 23 || !member_operator_checks::comparisons ||
		member_operator_checks::template_value != 14 || member_operator_checks::modified != 9) return 191;
	int operator_shift_order = 0;
	int operator_shifted = (operator_shift_order = 1, operator_fixed) <<
		(operator_shift_order = operator_shift_order * 10 + 2, 1);
	if (operator_shift_order != 12 || operator_shifted != 38) return 191;
	subscript_checks::Buffer subscript_buffer{{1, 2, 3}};
	const subscript_checks::Buffer& subscript_const = subscript_buffer;
	subscript_buffer[1] = 9;
	subscript_buffer.operator[](2) = 11;
	int& subscript_reference = subscript_buffer[1];
	subscript_reference++;
	if (subscript_const[1] != 10 || subscript_const.operator[](2) != 11 ||
		&subscript_buffer[1] != &subscript_buffer.values[1] ||
		subscript_checks::folded != 5 || subscript_checks::modified != 6 ||
		subscript_checks::template_folded != 17) return 190;
	subscript_checks::External subscript_external{{3, 4}};
	const subscript_checks::External* subscript_pointer = &subscript_external;
	subscript_external[0] += 2;
	if ((*subscript_pointer)[0] != 5 || subscript_pointer->operator[](1) != 4) return 190;
	subscript_checks::Matrix subscript_matrix{};
	const subscript_checks::Matrix& subscript_fixed_matrix = subscript_matrix;
	subscript_matrix[1][2] = 23;
	if (subscript_fixed_matrix[1][2] != 23) return 190;
	int subscript_index = 0;
	int subscript_receiver = 0;
	subscript_checks::Buffer* subscript_buffers = &subscript_buffer;
	subscript_buffers[subscript_receiver++][subscript_index++] = 29;
	if (subscript_receiver != 1 || subscript_index != 1 || subscript_buffer[0] != 29) return 190;
	int subscript_order = 0;
	(subscript_order = subscript_order * 10 + 1, subscript_buffer)
		[(subscript_order = subscript_order * 10 + 2, 1)] = (subscript_order = subscript_order * 10 + 3, 31);
	if (subscript_order != 312 || subscript_buffer[1] != 31) return 190;
	const_member_checks::Counter const_receiver{3};
	const const_member_checks::Counter& fixed_receiver = const_receiver;
	const const_member_checks::Counter* receiver_pointer = &const_receiver;
	const_receiver.Get() = 7;
	if (const_receiver.Select() != 1 || fixed_receiver.Select() != 2 || receiver_pointer->Get() != 7 ||
		fixed_receiver.Add(2) != 9 || const_receiver.Relay() != 7 || fixed_receiver.Size() != sizeof(const_receiver) ||
		const_member_checks::folded != 11 || const_member_checks::template_folded != 13) return 189;
	if (auto_return_checks::Add(2, 3) != 5 || auto_return_checks::Select(true) != 7 ||
		auto_return_checks::Select(false) != 9 || auto_return_checks::Double(4) != 8) return 188;
	if (pack_template_checks::Count() != 0 || pack_template_checks::Count(1, 2.0, true) != 6 ||
		pack_template_checks::Count<int, double>(1, 2) != 4 || pack_template_checks::count != 6 ||
		pack_template_checks::TypeCount() != 0 || pack_template_checks::TypeCount<int, char>() != 2 ||
		pack_template_checks::Offset(7, 1, 2.0) != 9) return 187;
	pack_template_checks::Triple triple{3, 5, 7};
	pack_template_checks::Triple<int, 3>* triple_type = &triple;
	if (triple_type->Size() != 3 || triple.first + triple.second + triple.third != 15 ||
		pack_template_checks::integers.third != 3) return 187;
	int deduction_calls = 0;
	pack_template_checks::Triple once{++deduction_calls, ++deduction_calls, ++deduction_calls};
	if (deduction_calls != 3 || once.first != 1 || once.second != 2 || once.third != 3) return 187;
	value_template_checks::Array<int, 3> value_array{};
	value_template_checks::Buffer<int, 1 + 2> value_alias{};
	value_template_checks::Array<int, 0> value_empty{};
	value_template_checks::Array<value_template_checks::Array<int, 2>, 3> value_nested{};
	value_template_checks::Choice<int*, 2> value_partial;
	value_template_checks::Choice<int, 0> value_fixed;
	value_template_checks::Number<-3> value_negative;
	value_template_checks::Flag<true> value_flag;
	value_template_checks::Tag<value_template_checks::Mode::Second> value_enum;
	value_template_checks::Typed<unsigned char, 7> value_typed;
	value_template_checks::Array<int, (8 >> 1)> value_shift{};
	value_template_checks::Array<int, (3 > 2 ? 2 : 1)> value_compare{};
	value_template_checks::Array<int, value_template_checks::Bound()> value_bound{};
	value_template_checks::Array<int, value_template_checks::Value<3>() + 2> value_expression{};
	value_template_checks::Nested<value_template_checks::Array<int, 3>> value_group{};
	value_template_checks::Wrap<value_template_checks::Buffer<int, 2>> value_wrapped{};
	value_array.At(2) = 11;
	value_template_checks::Array<int, 3U>* value_same = &value_alias;
	value_same->At(2) = value_array.At(2);
	value_nested.At(1).At(0) = 13;
	if (value_alias.At(2) != 11 || value_array.Size() != 3 || value_empty.Size() != 0 ||
		sizeof(value_empty) != sizeof(int) || value_nested.At(1).At(0) != 13) return 186;
	if (sizeof(value_partial.selected) != sizeof(long) || sizeof(value_fixed.selected) != 1 ||
		value_negative.Get() != -3 || !value_flag.Get() ||
		value_enum.Get() != value_template_checks::Mode::Second || value_typed.Get() != 7) return 186;
	if (value_shift.Size() != 4 || value_compare.Size() != 2 || value_bound.Size() != 3 ||
		value_template_checks::Value<-5>() != -5 || value_template_checks::Add<3>(4) != 7) return 186;
	if (value_expression.Size() != 5 || value_group.values.Size() != 2 ||
		value_group.element.Size() != 3 || value_template_checks::Add<2, int>(3.5) != 5) return 186;
	if (value_wrapped.value.Size() != 2 || value_template_checks::Select<3>(1) != 4 ||
		value_template_checks::Select<3>(1.0) != 5) return 186;
	if (default_argument_checks::Check() != 0) return 185;
	if (nested_record_checks::object.Read() != 11 || nested_record_checks::selected != 13 ||
		nested_record_checks::Read(&nested_record_checks::object.node) != 3 ||
		nested_record_checks::Read(&nested_record_checks::other.node) != 2) return 184;
	if (nested_record_checks::packet.Read() != 6 || nested_record_checks::packet_value != 11 ||
		nested_record_checks::copied_deep.x != 10 || nested_record_checks::copied_deep.y != 11) return 184;
	if (nested_record_checks::constructed.x != 14 || nested_record_checks::constructed.y != 15 ||
		nested_record_checks::constructed.tail != 16 || nested_record_checks::flat_packet.Read() != 48) return 184;
	if (nested_record_checks::container.item.Read() != 18 ||
		nested_record_checks::floating_container.item.Read() != 19.0) return 184;
	nested_record_checks::Packet nested_packet = nested_record_checks::packet;
	nested_packet.integer = 20;
	if (nested_packet.Read() != 24 || nested_record_checks::packet.integer != 2) return 184;
	nested_record_checks::Deep deep = nested_record_checks::deep;
	deep.y++;
	if (deep.x != 7 || deep.y != 9 || deep.tail != 9 || nested_record_checks::deep.y != 8) return 184;
	nested_record_checks::Wire* wire = &nested_record_checks::wire;
	wire->value += 1;
	if (sizeof(*wire) != 5 || wire->value != 1235 || nested_record_checks::built.node.value != 13) return 184;
	if (unnamed_record_checks::Read(&unnamed_record_checks::point) != 7 ||
		sizeof(unnamed_record_checks::Retpoint) != 24) return 183;
	unnamed_record_checks::Value unnamed_value{21};
	unnamed_record_checks::Same unnamed_copy = unnamed_value;
	unnamed_record_checks::Pointer unnamed_pointer = &unnamed_copy;
	if (unnamed_pointer->value != 21 || unnamed_record_checks::pointer->value != 7 ||
		unnamed_record_checks::same.value != 8 || unnamed_record_checks::qualified.value != 9) return 183;
	if (unnamed_record_checks::choice.integer != 10 || unnamed_record_checks::class_value.value != 11 ||
		unnamed_record_checks::object_pointer->field != 5 || unnamed_record_checks::second.value != 13) return 183;
	if (unnamed_record_checks::array[0].value != 14 || unnamed_record_checks::array[1].value != 15 ||
		unnamed_record_checks::number.integer != 16) return 183;
	unnamed_record_checks::instance.value = 22;
	if (unnamed_record_checks::instance.Read() != 22 || unnamed_record_checks::methods.Read() != 20 ||
		unnamed_record_checks::distinct_one.value != 17 || unnamed_record_checks::distinct_two.value != 18.0) return 183;
	if (sizeof(unnamed_record_checks::empty_struct) != 1 || sizeof(unnamed_record_checks::empty_class) != 1 ||
		sizeof(unnamed_record_checks::empty_union) != 1) return 183;
	if (deletion_checks::Select(4) != 5 || !deletion_checks::Odd(3) ||
		deletion_checks::Odd(4) || deletion_checks::Restricted(3) != 5) return 182;
	deletion_checks::Object deletion_object{7};
	if (deletion_object.Read() != 7 || deletion_checks::box.value != 8) return 182;
	deletion_checks::Aggregate deletion_aggregate{};
	if (deletion_aggregate.value != 0 || deletion_checks::aggregate.value != 9) return 182;
	if ((__UINTPTR_TYPE__)static_pointer_checks::none != ~(__SIZE_TYPE__)0 ||
		(__UINTPTR_TYPE__)static_pointer_checks::sign_extended != ~(__SIZE_TYPE__)0 ||
		(__UINTPTR_TYPE__)static_pointer_checks::widened_unsigned != 255) return 181;
	if ((__UINTPTR_TYPE__)static_pointer_checks::truncated != (__UINTPTR_TYPE__)0x100000001ULL ||
		static_pointer_checks::zero != 0 || *static_pointer_checks::element != 8) return 181;
	if (static_pointer_checks::aggregate.invalid != static_pointer_checks::none ||
		*static_pointer_checks::aggregate.element != 6 || static_pointer_checks::aggregate.callback(1, 3) != 7) return 181;
	if ((__UINTPTR_TYPE__)static_pointer_checks::array[0] != 1 ||
		(__UINTPTR_TYPE__)static_pointer_checks::array[1] != 0x1234 ||
		(__UINTPTR_TYPE__)static_pointer_checks::alternative.pointer != 255) return 181;
	static void* const static_none = (void*)~(__SIZE_TYPE__)0;
	static int* static_element = &static_pointer_checks::values[1];
	static int (*static_callback)(int, int) = &add;
	static __UINTPTR_TYPE__ static_bits = (__UINTPTR_TYPE__)(void*)0x1234;
	if (static_none != static_pointer_checks::none || *static_element != 6 ||
		static_callback(1, 3) != 7 || static_pointer_checks::constant_callback(1, 3) != 7 ||
		static_bits != 0x1234) return 181;
	_aflag_t flags{};
	flags.carry = 1;
	flags.io_privilege_level = 3;
	flags.identification = 1;
	if (sizeof(flags) != 4 || flags.carry != 1 || flags.parity != 0 ||
		flags.io_privilege_level != 3 || flags.identification != 1) return 180;
	if (bitfield_checks::global.mode != 5 || bitfield_checks::global.delta != -1 ||
		bitfield_checks::global.value != 1234 || bitfield_checks::global.guard != 7) return 180;
	constexpr int bitfield_constant = bitfield_checks::copy.delta + bitfield_checks::copy.guard;
	if (bitfield_constant != 7 || bitfield_checks::choice.value != 23 || bitfield_checks::counter.value != 3) return 180;
	bitfield_checks::Fields fields{1, 7, -1, 4095, 6};
	if (sizeof(fields) != 8 || fields.value - 4096 >= 0) return 180;
	if (fields.mode++ != 7 || fields.mode != 0) return 180;
	if (sizeof(fields.mode++) != sizeof(unsigned char) || fields.mode != 0) return 180;
	fields.mode |= 5;
	fields.delta = -2;
	if (++fields.delta != -1 || fields.mode != 5 || fields.carry != 1) return 180;
	fields.value += 2;
	bitfield_checks::Fields fields_copy = fields;
	if (fields.value != 1 || fields.guard != 6 || fields_copy.delta != -1 || fields_copy.mode != 5) return 180;
	if (template_add(fields_copy.mode, (unsigned char)8) != 13) return 180;
	if (select_overload(fields_copy.value) != 11) return 180;
	bitfield_checks::Packet packet{83, 0xFEDCBA9876543210ULL, true};
	if (sizeof(packet) != 9 || packet.value != 0xFEDCBA9876543210ULL || !packet.ready || packet.prefix != 83) return 180;
	packet.value ^= 0xFF;
	if (packet.value != 0xFEDCBA98765432EFULL || packet.prefix != 83 || !packet.ready) return 180;
	bitfield_checks::State state{bitfield_checks::Mode::Busy, true};
	if (state.mode != bitfield_checks::Mode::Busy || !state.ready) return 180;
	bitfield_checks::Counter counter{7};
	if (counter.Next() != 0 || counter.value != 0) return 180;
	if (extern_c_value != 4 || extern_c_constant != 5 || extern_c_values[1] != 7) return 179;
	if (extern_cpp_value != 9 || extern_c_after_nested != 8 || extern_single_value != 10) return 179;
	if (extern_checks::ReadBeforeDefinition() != 11 || extern_checks::internal != 12) return 179;
	if (extern_checks::ReadBlockObject() != 13 || extern_checks::Shadow() != 3) return 179;
	if (extern_checks::block_value != 14 || extern_checks::object.value != 14) return 179;
	uni::IOMethod method = uni::IOMethod::DMA;
	if ((int)method != 2 || sizeof(uni::IOMethod) != sizeof(int)) return 178;
	enum_checks::Alias mode = enum_checks::Echo(enum_checks::selected);
	if (enum_checks::Select(mode) != 4 || enum_checks::Select(6) != 6) return 178;
	if ((int)(true ? enum_checks::Mode::Read : enum_checks::Mode::Write) != 0) return 178;
	if (sizeof(enum_checks::Byte) != 1 || (int)enum_checks::global != 255) return 178;
	if ((int)enum_checks::EchoByte(enum_checks::Byte::Maximum) != 255) return 178;
	if (enum_checks::state.mode != enum_checks::Mode::Write || (int)enum_checks::state.byte != 255) return 178;
	if ((unsigned long long)enum_checks::Wide::High != 0x8000000000000000ULL) return 178;
	if (enum_checks::Next != -1 || enum_checks::Successor != 6 || sizeof(enum_checks::Large) != 8) return 178;
	constexpr enum_checks::Mode constant_mode = enum_checks::Echo(enum_checks::Mode::Both);
	if (constant_mode != enum_checks::Mode::Both) return 178;
	const int enum_seed = 6;
	enum class Local { First = 1 + enum_seed, Second };
	Local local_mode = Local::Second;
	{
		enum class Local : unsigned short { Other = 9 };
		if ((int)Local::Other != 9 || sizeof(Local) != 2) return 178;
		enum { LocalConstant = 11 };
		if (LocalConstant != 11) return 178;
	}
	if ((int)local_mode != 8 || sizeof(Local) != sizeof(int)) return 178;
	Letvar(alias_value, const int, 32);
	if (alias_value != 32) return 177;
	if (class_alias_checks::Check()) return 125;
	if (layout_qualifier_checks::Check()) return 126;
	if (reference_return_checks::Check()) return 127;
	if (record_initialization_checks::Check()) return 129;
	if (constexpr_checks::Check()) return 128;
	StaticMethods static_methods;
	if (cpp_inline_add(2) != 3) return 107;
	if (cpp_static_inline_add(2) != 4) return 107;
	if (StaticMethods::Add(3) != 7) return 108;
	if (static_methods.InlineValue() != 2) return 108;
	if (StaticDeclared::Add(4) != 5) return 109;
	int reference_value = 3;
	int& reference_alias = reference_value;
	reference_alias = 4;
	if (reference_value != 4) return 110;
	if (reference_increment(reference_alias) != 5) return 111;
	if (reference_read(reference_value) != 5) return 112;
	if (CheckCStyleCasts() != 5) return 113;
	{
		int score = 0, i = 0, j;
		while (i < 8) {
			++i;
			if (i == 2) continue;
			if (i == 6) break;
			score += i;
		}
		for (i = 0; i < 7; i++) {
			if (i == 1) continue;
			if (i == 5) break;
			score += i;
		}
		for (i = 0; i < 3; ++i) {
			j = 0;
			while (j < 5) {
				++j;
				if (j == 2) continue;
				if (j == 4) break;
				++score;
			}
		}
		i = 0;
		do {
			++i;
			if (i == 1) continue;
			++score;
		} while (i < 3);
		for (int k = 0; k < 4; ++k) {
			if (k == 1) continue;
			score += k;
		}
		int k = 7;
		for (int k = 0; k < 2; ++k) score += k;
		score += k;
		if (score != 43) return 130;
		int ticks = 0;
		for (i = 0, j = 3; i < j; ++i, --j) ++ticks;
		if (ticks != 2 || i != 2 || j != 1) return 131;
		for (;;) break;
		for (; false; ++ticks) ++ticks;
		while (false) ++ticks;
		do ++ticks; while (false);
		if (ticks != 3) return 132;
		i = 0;
		while (i++ < 3);
		if (i != 4) return 133;
		for (i = 0; i < 3; ++i) continue;
		if (i != 3) return 134;
		do ; while (false);
		i = 0;
		while (i < 3 && (true || ++ticks)) ++i;
		if (i != 3 || ticks != 3) return 135;
		for (i = 0; i < 2; ++i) {
			do {
				++ticks;
				break;
			} while (true);
			continue;
			++ticks;
		}
		if (ticks != 5) return 136;
		for (int n = 0; n < 2; ++n) {
			{ int n = 9; ticks += n; }
			ticks += template_increment(n);
		}
		if (ticks != 26) return 137;
		int selected = 1;
		int& selected_alias = (ticks++, selected);
		(ticks++, selected) = 8;
		if (selected_alias != 8 || ticks != 28) return 138;
		int comma_result = (selected = 2, selected = 3, selected);
		if (comma_result != 3) return 139;
		for (typedef int Index; false;) ;
		int scoped_total = 0;
		for (int n = 0; n < 3; n += template_increment(0)) {
			typedef int BodyType;
			BodyType amount = 2;
			scoped_total += amount;
		}
		if (scoped_total != 6) return 140;
	}
	{
		int calls = 0;
		bool result = false && reference_increment(calls);
		if (result != false) return 114;
		if (calls != 0) return 115;
		result = true || reference_increment(calls);
		if (result != true || calls != 0) return 116;
		result = true && reference_increment(calls);
		if (result != true || calls != 1) return 117;
		result = false || reference_increment(calls);
		if (result != true || calls != 2) return 118;
		result = true || true && reference_increment(calls);
		if (result != true || calls != 2) return 119;
		result = (false || reference_increment(calls)) &&
			(false || reference_increment(calls));
		if (result != true || calls != 4) return 120;
		result = true && (calls = 0);
		if (result != false || calls != 0) return 121;
		result = ++calls && ++calls && false && ++calls;
		if (result != false || calls != 2) return 122;
		calls = 0;
		result = calls++ || calls++ || calls++;
		if (result != true || calls != 2) return 123;
		if ((true && 2) + (false || 4) != 2) return 124;
		if (true && false || false != false) return 125;
		if (false || template_increment(0)) {} else return 126;
		if (template_add(true && true, false || true) != true) return 127;
	}
	if (static_local_counter() != 5) return 104;
	if (static_local_counter() != 6) return 104;
	if (static_local_zero() != 1) return 105;
	if (static_local_zero() != 2) return 105;
	if (static_local_shadow(1) != 11) return 106;
	if (static_local_shadow(0) != 21) return 106;
	if (static_local_shadow(1) != 12) return 106;
	if (CPP_CHECK_ADD(CPP_CHECK_VALUE, 3) != 9) return 90;
	if (select_overload(1) != 11) return 94;
	if (select_overload(1.0) != 21) return 95;
	char overload_character = 1;
	if (select_overload(overload_character) != 11) return 101;
	if (template_add(2, 3) != 5) return 96;
	if (template_add(1.5, 2.0) != 3.5) return 97;
	int template_value = 13;
	if (template_pointer_value(&template_value) != 13) return 98;
	if (template_first(6, 2.0) != 6) return 99;
	if (template_nested(4) != 10) return 100;
	if (template_select(2) != 12) return 102;
	if (template_select(2.0) != 22) return 103;
	TemplateBox<int> template_box;
	template_box.value = 13;
	if (template_box.get() != 13) return 171;
	TemplateBox<int>::value_type template_box_value = template_box.value;
	if (template_box_value != 13) return 172;
	int template_pointed = 23;
	TemplatePointerBox<int*> template_pointer_box;
	template_pointer_box.value = &template_pointed;
	if (*template_pointer_box.value != 23) return 173;
	if (template_pointer_box.get() != 23) return 176;
	TemplatePointerBox<int> template_plain_box;
	template_plain_box.value = 19;
	if (template_plain_box.value != 19) return 174;
	const int* template_const_pointer = &template_pointed;
	TemplateCvChoice<const int*> template_cv_choice;
	if (sizeof(template_cv_choice.selected) != sizeof(long)) return 175;
	if (linkage_c_add(4) != 5) return 91;
	if (linkage_c_object != 7) return 92;
	if (linkage_cpp_explicit(6) != 6) return 93;
	int callback_status = dev::detail::CheckFunctionPointers();
	if (callback_status != 0) return callback_status;
	int alias_status = dev::detail::CheckTypeAliases();
	if (alias_status != 0) return alias_status;
	int floating_status = dev::detail::CheckFloatingTypes();
	if (floating_status != 0) return floating_status;
	int integer_status = dev::detail::CheckIntegerTypes();
	if (integer_status != 0) return integer_status;
	int record_status = dev::detail::CheckRecords();
	if (record_status != 0) return record_status;
	int pointer_status = dev::detail::CheckPointers();
	if (pointer_status != 0) return pointer_status;
	int array_status = dev::detail::CheckArrays();
	if (array_status != 0) return array_status;
	int value = add(1, 3), offset = 2;
	value += offset;
	{
		int value = 4;
		value *= 2;
	}
	1 + 2;
	if (value > 8) {
		int matched = value == 9;
		if (value);
		if (matched != 0)
			if (value < 9)
				value = 0;
			else
				value = value <= 9;
	}
	else if (value >= 9)
		value = 0;
	else
		value = 0;
	value += 8;
	return value;
}

#undef CPP_CHECK_ADD
#undef CPP_CHECK_VALUE
