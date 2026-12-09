// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Record Layout Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

struct Header {
	char tag;
	int length;
	char flags;
};

struct WideValue {
	char prefix;
	short code;
	long payload;
};

struct ScalarOrder {
	long long wide;
	char byte;
	short half;
	int word;
};

struct Packet {
	struct Header headers[2];
	int samples[3];
};

union Number {
	int word;
	char bytes[4];
};

union Container {
	struct Header header;
	long long wide;
};

packed struct PackedValue {
	char prefix;
	short half;
	int word;
	long long wide;
};

packed union PackedUnion {
	char bytes[3];
	short half;
};

padded struct PaddedValue {
	char prefix;
	int value;
};

alignb(16) packed struct ByteAlignedPacked {
	char prefix;
	int value;
};

aligne(4) padded struct ExponentAlignedPadded {
	char prefix;
	int value;
};

struct Link;

struct Link {
	int value;
	struct Link* next;
};

struct ComplexMembers {
	int (*callback)(int);
	int (*row)[3];
	int *items[2];
	int (*callbacks[2])(int);
	int (*first)(int), (*second)(int);
};

extern struct FlagBits {
	unsigned char carry : 1, mode : (2 + 1);
	unsigned char : 4;
	unsigned char : 8;
	_Bool ready : 1;
} external_flags;

struct BitBarrier {
	unsigned int low : 3;
	unsigned int : 0;
	unsigned int high : 5;
	signed int sign : 3;
};

struct MixedBits {
	char prefix;
	unsigned int mode : 3;
	char tail;
};

struct ByteBits {
	unsigned char low : 7, high : 3;
};

packed struct PackedBits {
	unsigned char low : 7, high : 3;
	char tail;
};

union UnionBits {
	unsigned short half : 7;
	unsigned int word : 3;
};

alignb(8) struct AlignedBits {
	unsigned int value : 3;
};

struct Flexible {
	int x, y[];
};

struct FlexibleWide {
	long long prefix;
	char marker, bytes[];
};

packed struct FlexiblePacked {
	char prefix;
	short values[];
};

alignb(16) struct FlexibleAligned {
	int count;
	int values[];
};

struct FlexibleMatrix {
	int rows;
	int cells[][3];
};

union FlexibleContainer {
	struct Flexible value;
	long long alignment;
};

void* malloc(__SIZE_TYPE__);
void free(void*);
static struct Flexible flexible_header = {7};

int flexible_score(void) {
	struct Flexible local = {3};
	struct Flexible* first = (struct Flexible*)malloc(sizeof(*first) + 3 * sizeof(first->y[0]));
	struct Flexible* second = (struct Flexible*)malloc(sizeof(*second) + 3 * sizeof(second->y[0]));
	struct FlexibleWide* wide = (struct FlexibleWide*)malloc(sizeof(*wide) + 4);
	struct FlexiblePacked* packed_value = (struct FlexiblePacked*)malloc(sizeof(*packed_value) + 2 * sizeof(short));
	struct FlexibleAligned* aligned_value = (struct FlexibleAligned*)malloc(sizeof(*aligned_value) + 2 * sizeof(int));
	struct FlexibleMatrix* matrix = (struct FlexibleMatrix*)malloc(sizeof(*matrix) + 2 * sizeof(matrix->cells[0]));
	if (!first || !second || !wide || !packed_value || !aligned_value || !matrix) return 1;
	first->x = 3;
	first->y[0] = 11;
	first->y[1] = 13;
	first->y[2] = 17;
	second->y[0] = 19;
	*second = *first;
	wide->bytes[1] = 23;
	packed_value->values[1] = 257;
	aligned_value->values[1] = 29;
	matrix->rows = 2;
	matrix->cells[1][2] = 31;
	int result = 0;
	if (sizeof(struct Flexible) != sizeof(int) || local.x != 3 || flexible_header.x != 7 ||
		first->y[1] != 13 || *(first->y + 2) != 17 || second->x != 3 || second->y[0] != 19)
		result = 2;
	if ((__SIZE_TYPE__)wide->bytes - (__SIZE_TYPE__)wide != sizeof(long long) + sizeof(char) ||
		sizeof(*wide) < sizeof(long long) + sizeof(char) || wide->bytes[1] != 23 ||
		packed_value->values[1] != 257 || sizeof(*packed_value) != 1 ||
		sizeof(*aligned_value) != 16 || aligned_value->values[1] != 29 ||
		(__SIZE_TYPE__)aligned_value->values - (__SIZE_TYPE__)aligned_value != sizeof(int) ||
		sizeof(matrix->cells[0]) != 3 * sizeof(int) || matrix->cells[1][2] != 31)
		result = 3;
	free((void*)first);
	free((void*)second);
	free((void*)wide);
	free((void*)packed_value);
	free((void*)aligned_value);
	free((void*)matrix);
	return result;
}

int increment(int value) {
	return value + 1;
}

typedef struct {int value;} AnonymousValue, *AnonymousPointer;
typedef union {int word; char bytes[4];} AnonymousNumber;
struct {int value;} anonymous_global = {1};
struct AnonymousOuter {struct {int value;} inner;};

struct C11AnonymousMembers {
	int prefix;
	struct {
		int value;
		union {
			int number;
			char bytes[4];
		};
	};
	int suffix;
};

static struct C11AnonymousMembers anonymous_members_global = {
	.value = 5,
	.number = 7,
	.suffix = 11
};

int scope_score(void) {
	struct Scope {int value;};
	struct Scope outer = {3};
	{
		struct Scope;
		struct Scope* hidden;
	}
	{
		struct Scope {char value;};
		struct Scope inner = {2};
		if (sizeof(inner) != 1 || inner.value != 2) return 1;
	}
	{
		union Scope {char value;};
		union Scope inner = {2};
		if (sizeof(inner) != 1 || inner.value != 2) return 2;
	}
	{
		enum Scope {Item};
		if (sizeof(enum Scope) != sizeof(int) || Item != 0) return 3;
	}
	{
		struct Local {int value;} object = {6};
		if (object.value != 6) return 4;
	}
	AnonymousValue value = {5};
	AnonymousPointer pointer = &value;
	AnonymousNumber number = {7};
	struct {int direct;} direct_object = {1};
	struct AnonymousOuter nested = {{2}};
	if (sizeof(outer) != sizeof(int) || outer.value != 3 ||
		pointer->value != 5 || number.word != 7 || anonymous_global.value != 1 ||
		direct_object.direct != 1 || nested.inner.value != 2 ||
		sizeof(AnonymousValue) != sizeof(int) || sizeof(AnonymousNumber) != sizeof(int))
		return 5;
	return 0;
}

int anonymous_member_score(void) {
	struct C11AnonymousMembers value = {.number = 13, 17};
	struct C11AnonymousMembers* pointer = &value;
	int* promoted_address = &value.value;
	value.prefix = 2;
	*promoted_address = 3;
	pointer->number += 4;
	if (sizeof(value) != 16 || value.prefix != 2 || value.value != 3 ||
		pointer->number != 17 || value.suffix != 17 ||
		anonymous_members_global.value != 5 ||
		anonymous_members_global.number != 7 ||
		anonymous_members_global.suffix != 11)
		return 1;
	return 0;
}

int main() {
	if (flexible_score()) return 200 + flexible_score();
	if (scope_score()) return 210 + scope_score();
	if (anonymous_member_score()) return 220 + anonymous_member_score();
	struct Header header;
	struct WideValue wide_value;
	struct ScalarOrder scalar_order;
	struct Header* header_pointer = &header;
	struct WideValue* wide_pointer = &wide_value;
	struct Packet packets[2];
	struct Packet* packet_pointer = packets;
	struct Header matrix[2][2];
	union Number number;
	union Number numbers[2];
	union Number* number_pointer = &number;
	union Container container;
	struct PackedValue packed_values[2];
	union PackedUnion packed_union;
	struct PaddedValue padded_value;
	struct ByteAlignedPacked byte_aligned[2];
	struct ExponentAlignedPadded exponent_aligned;
	struct Link first_link;
	struct Link second_link;
	int row[3] = {2, 3, 4};
	int left = 5;
	int right = 7;
	struct ComplexMembers complex;
	struct MixedBits mixed_bits;
	struct PackedBits packed_bits;
	int* packed_word_pointer = &packed_values[1].word;
	if (sizeof(struct FlagBits) != 3 || sizeof(external_flags) != 3 ||
		sizeof(struct BitBarrier) != 8 || sizeof(struct MixedBits) != 4 ||
		sizeof(struct ByteBits) != 2 || sizeof(struct PackedBits) != 3 ||
		sizeof(union UnionBits) != 4 || sizeof(struct AlignedBits) != 8)
		return 100;
	mixed_bits.tail = 17;
	packed_bits.tail = 19;
	if (*((char*)&mixed_bits + 2) != 17 ||
		*((char*)&packed_bits + 2) != 19)
		return 101;
	header.tag = 1;
	header_pointer->length = 20;
	header.flags = 2;
	wide_pointer->payload = 8;
	scalar_order.word = 13;
	packets[1].headers[1].length = 6;
	packet_pointer->samples[2] = 4;
	matrix[1][1].tag = 5;
	number_pointer->word = 7;
	numbers[1].word = 9;
	container.header.length = 6;
	packed_values[1].half = -2;
	packed_values[1].word = 305419896;
	packed_values[1].wide = 1234567;
	packed_union.half = 257;
	padded_value.value = 13;
	byte_aligned[1].value = 17;
	exponent_aligned.value = 19;
	second_link.value = 11;
	first_link.next = &second_link;
	complex.callback = increment;
	complex.row = &row;
	complex.items[0] = &left;
	complex.items[1] = &right;
	complex.callbacks[0] = increment;
	complex.callbacks[1] = increment;
	complex.first = increment;
	complex.second = increment;
	return header.tag + *&header.length + header.flags +
		wide_pointer->payload + scalar_order.word +
		packets[1].headers[1].length + packet_pointer->samples[2] +
		matrix[1][1].tag + sizeof(header.tag) + sizeof(header.length) +
		sizeof(struct Header[3]) + sizeof(packets) + number.word +
		numbers[1].word + container.header.length + sizeof(number) +
		sizeof(union Number[3]) + sizeof(container) +
		sizeof(packed_values[0]) + (packed_values[1].half == -2) +
		(*packed_word_pointer == 305419896) +
		(packed_values[1].wide == 1234567) + sizeof(packed_union) +
		(packed_union.half == 257) + (sizeof(padded_value) == 8) +
		(sizeof(byte_aligned[0]) == 16) + (byte_aligned[1].value == 17) +
		(sizeof(exponent_aligned) == 16) + (exponent_aligned.value == 19) +
		(first_link.next->value == 11) + ((*complex.callback)(3) == 4) +
		((*complex.row)[1] == 3) + (*complex.items[0] == 5) +
		(*complex.items[1] == 7) + ((*complex.callbacks[1])(4) == 5) +
		((*complex.first)(5) == 6) + ((*complex.second)(6) == 7) - 7;
}
