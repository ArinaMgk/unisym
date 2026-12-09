// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Enumeration Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

enum Color {
	ColorRed,
	ColorGreen = 4,
	ColorBlue
};

typedef enum {FirstValue = 2, SecondValue} ValueKind;
enum {ThirdValue = 7} anonymous_value;

enum State {
	StateNegative = -1,
	StateZero = !3,
	StateAllBits = ~0,
	StateLetter = 'A',
};

enum Offset {
	OffsetFirst = ColorBlue,
	OffsetSecond
};

enum Sequence {
	SequenceBase = 3,
	SequenceAlias = SequenceBase,
	SequenceNext
};

enum Forward;

enum Forward* forward_pointer;

enum Forward {
	ForwardValue = 6
};

enum Combined {
	CombinedBase = 2,
	CombinedExpression = ((CombinedBase + 3) * 4) << 1,
	CombinedValue = CombinedExpression == 40 && !0 ? 7 : 0
} combined_value = CombinedValue;

enum Wide {
	WideValue = 2147483648U
};

enum Huge {
	HugeValue = 4294967296L
};

struct EnumMembers {
	char prefix;
	enum Color color;
	enum Huge huge;
	enum Color values[SecondValue];
};

packed struct PackedEnumMembers {
	char prefix;
	enum Huge huge;
};

union EnumUnion {
	char byte;
	enum Huge huge;
};

struct NestedEnumMembers {
	char prefix;
	struct EnumMembers members;
};

struct InlineEnumMember {
	enum { InlineZero, InlineExpression = (2 + 3) * 4 } value;
};

enum RecordSize {
	EnumMembersSize = sizeof(struct EnumMembers),
	NestedEnumMembersSize = sizeof(struct NestedEnumMembers)
};

int EnumMemberLayout(void) {
	struct EnumMembers value = {1, ColorGreen, HugeValue, {ColorRed, ColorBlue}};
	packed struct PackedEnumLocal {char prefix; enum Huge value;} packed_value = {2, HugeValue};
	union EnumUnion number = {.huge = HugeValue};
	struct InlineEnumMember inline_value = {20};
	if (sizeof(value) != 32 || sizeof(struct NestedEnumMembers) != 40 ||
		sizeof(struct PackedEnumMembers) != 9 || sizeof(packed_value) != 9 ||
		sizeof(number) != 8 || EnumMembersSize != 32 || NestedEnumMembersSize != 40 ||
		(__UINTPTR_TYPE__)&value.color - (__UINTPTR_TYPE__)&value != 4 ||
		(__UINTPTR_TYPE__)&value.huge - (__UINTPTR_TYPE__)&value != 8 ||
		(__UINTPTR_TYPE__)&value.values - (__UINTPTR_TYPE__)&value != 16)
		return 1;
	if (value.huge != HugeValue || value.values[1] != ColorBlue ||
		value.values[2] != 0 || packed_value.value != HugeValue || number.huge != HugeValue ||
		inline_value.value != 20 || sizeof(inline_value) != 4)
		return 2;
	if (((struct EnumMembers){.huge = HugeValue}).huge != HugeValue ||
		((enum Color){ColorGreen}) != ColorGreen)
		return 3;
	return 0;
}

enum Huge huge_value = HugeValue;

enum Color selected_color = ColorBlue;

enum Color PassColor(enum Color color) {
	return color;
}

enum Huge PassHuge(enum Huge value) {
	return value;
}

int BlockEnumScore() {
	enum Scope {
		ScopeValue = 3
	} outer_value = ScopeValue;
	int score = outer_value;
	{
		enum Scope {
			ScopeValue = 8,
			ScopeNext = ScopeValue + 1
		} inner_value = ScopeNext;
		score += ScopeValue + inner_value;
	}
	return score + ScopeValue;
}

int main() {
	if (EnumMemberLayout()) return 201 + EnumMemberLayout();
	ValueKind anonymous_kind = SecondValue;
	if (anonymous_kind != 3 || ThirdValue != 7 || anonymous_value != 0 ||
		sizeof(ValueKind) != sizeof(int)) return 200;
	enum Color local_color = ColorGreen;
	enum Offset offset = OffsetSecond;
	return selected_color + local_color + PassColor(ColorRed) + offset +
		sizeof(enum Color) + ((enum Color)4 == ColorGreen) +
		(StateNegative == -1) + (StateZero == 0) + (StateAllBits == -1) +
		(StateLetter == 65) + (SequenceAlias == 3) + (SequenceNext == 4) +
		ForwardValue + combined_value + (sizeof(enum Wide) == 4) +
		(sizeof(enum Huge) == 8) + (WideValue > 0) +
		(PassHuge(huge_value) == HugeValue) + BlockEnumScore();
}
