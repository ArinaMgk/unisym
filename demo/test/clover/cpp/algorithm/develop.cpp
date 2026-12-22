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
			class Box local_box;
			union Number local_number;
			Frame local_frame;
			other::Point distinct;
			if (origin.x != 0) return 101;
			if (origin.y != 0) return 102;
			if (initialized_origin.x != 3 || initialized_origin.y != 4) return 112;
			if (second.x != 0 || second.y != 0) return 113;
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
		return 0;
	}
}

int main() {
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
