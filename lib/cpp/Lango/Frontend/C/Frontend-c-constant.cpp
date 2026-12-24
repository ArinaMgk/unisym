// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Numeric Constant Evaluation
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0
/*
	Copyright 2026 ArinaMgk

	Licensed under the Apache License, Version 2.0 (the "License");
	you may not use this file except in compliance with the License.
	You may obtain a copy of the License at

	http://www.apache.org/licenses/LICENSE-2.0
	http://unisym.org/license.html

	Unless required by applicable law or agreed to in writing, software
	distributed under the License is distributed on an "AS IS" BASIS,
	WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
	See the License for the specific language governing permissions and
	limitations under the License.
*/

#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-internal.hpp"
#include "../../../../../inc/cpp/integer"

namespace uni::lango::frontend_c_detail {

FrontendCType SizeType(const FrontendCTargetInfo& target) {
	FrontendCType type;
	type.is_signed = false;
	type.integer_rank = target.long_bits == target.pointer_bits ?
		FrontendCIntegerRank::Long : FrontendCIntegerRank::LongLong;
	return type;
}

FrontendCType PointerIntegerType(const FrontendCTargetInfo& target, bool is_signed) {
	FrontendCType type;
	type.is_signed = is_signed;
	type.integer_rank = target.int_bits == target.pointer_bits ? FrontendCIntegerRank::Int :
		target.long_bits == target.pointer_bits ? FrontendCIntegerRank::Long : FrontendCIntegerRank::LongLong;
	return type;
}

unsigned IntegerTypeBits(const FrontendCType& type,
	const FrontendCTargetInfo& target) {
	switch (type.integer_rank) {
	case FrontendCIntegerRank::Bool: return 1;
	case FrontendCIntegerRank::Char: return target.char_bits;
	case FrontendCIntegerRank::Short: return target.short_bits;
	case FrontendCIntegerRank::Int: return target.int_bits;
	case FrontendCIntegerRank::Long: return target.long_bits;
	case FrontendCIntegerRank::LongLong: return target.long_long_bits;
	}
	return 0;
}

FrontendCType PromoteIntegerType(FrontendCType type,
	const FrontendCTargetInfo& target) {
	if (!type.IsInteger()) return type;
	type.base_qualifiers = {};
	type.enum_id = 0;
	type.is_incomplete = false;
	// C99 6.3.1.1: promotion uses the range of the bit-field, not its allocation type.
	if (type.bit_field_width && type.bit_field_width <= target.int_bits) {
		type.is_signed = type.is_signed || type.bit_field_width < target.int_bits;
		type.integer_rank = FrontendCIntegerRank::Int;
	}
	type.bit_field_width = 0;
	if (type.integer_rank < FrontendCIntegerRank::Int) {
		bool fits_int = type.is_signed || IntegerTypeBits(type, target) < target.int_bits;
		type.integer_rank = FrontendCIntegerRank::Int;
		type.is_signed = fits_int;
	}
	return type;
}

FrontendCType CommonIntegerType(FrontendCType left, FrontendCType right,
	const FrontendCTargetInfo& target) {
	left = PromoteIntegerType(left, target);
	right = PromoteIntegerType(right, target);
	if (left.is_signed == right.is_signed)
		return left.integer_rank >= right.integer_rank ? left : right;
	FrontendCType signed_type = left.is_signed ? left : right;
	FrontendCType unsigned_type = left.is_signed ? right : left;
	if (unsigned_type.integer_rank >= signed_type.integer_rank) return unsigned_type;
	if (IntegerTypeBits(signed_type, target) > IntegerTypeBits(unsigned_type, target))
		return signed_type;
	signed_type.is_signed = false;
	return signed_type;
}

FrontendCType CommonArithmeticType(FrontendCType left, FrontendCType right,
	const FrontendCTargetInfo& target) {
	if (left.IsInteger() && right.IsInteger()) return CommonIntegerType(left, right, target);
	FrontendCType result;
	if (left.scalar_kind == FrontendCScalarKind::LongDouble ||
		right.scalar_kind == FrontendCScalarKind::LongDouble)
		result.scalar_kind = FrontendCScalarKind::LongDouble;
	else if (left.scalar_kind == FrontendCScalarKind::Double ||
		right.scalar_kind == FrontendCScalarKind::Double)
		result.scalar_kind = FrontendCScalarKind::Double;
	else result.scalar_kind = FrontendCScalarKind::Float;
	result.is_complex = left.IsComplex() || right.IsComplex();
	return result;
}

namespace {
	uint64 Mask(unsigned width) {
		return width == 64 ? UINT64_MAX : (uint64(1) << width) - 1;
	}

	unsigned NumericBits(const FrontendCType& type, const FrontendCTargetInfo& target) {
		return type.IsPointer() ? target.pointer_bits :
			type.IsInteger() ? IntegerTypeBits(type, target) : 0;
	}

	int64 MinimumSignedValue(unsigned width) {
		return width == 64 ? (int64)INT64_MIN : -(int64)(uint64(1) << (width - 1));
	}

	bool IsOperation(const uni::Nnode* node, const char* name) {
		return node && node->addr && !StrCompare(node->addr, name);
	}

	bool IsTrue(const NumericConstant& value) {
		if (value.type.scalar_kind == FrontendCScalarKind::LongDouble && value.type.IsFloating())
			return value.bits || (value.high_bits & Mask(63));
		if (value.type.IsFloating()) return (value.bits &
			Mask(value.type.scalar_kind == FrontendCScalarKind::Float ? 31 : 63)) != 0;
		return value.bits != 0;
	}

	uint64 RoundBinarySignificand(uint64 bits, int shift) {
		if (shift <= 0) return bits << -shift;
		if (shift > 64) return 0;
		uint64 half = uint64(1) << (shift - 1);
		uint64 result = shift == 64 ? 0 : bits >> shift;
		uint64 remainder = bits & (shift == 64 ? UINT64_MAX : Mask((unsigned)shift));
		return result + (remainder > half || (remainder == half && (result & 1)));
	}

	// Encode an exact integer significand times a power of two, rounded to nearest, ties to even.
	uint64 EncodeBinaryFloat(uint64 significand, int power, bool negative, bool single) {
		unsigned fraction_bits = single ? 23 : 52;
		int bias = single ? 127 : 1023;
		uint64 sign = negative ? uint64(1) << (single ? 31 : 63) : 0;
		if (!significand) return sign;
		unsigned highest = 0;
		for (uint64 remaining = significand; remaining >>= 1;) highest++;
		int exponent = (int)highest + power;
		if (exponent < 1 - bias) {
			uint64 subnormal = RoundBinarySignificand(significand, 1 - bias - (int)fraction_bits - power);
			return sign | subnormal;
		}
		uint64 rounded = RoundBinarySignificand(significand, (int)highest - (int)fraction_bits);
		if (rounded == (uint64(1) << (fraction_bits + 1))) {
			rounded >>= 1;
			exponent++;
		}
		if (exponent > bias) return sign | (Mask(single ? 8 : 11) << fraction_bits);
		return sign | ((uint64)(exponent + bias) << fraction_bits) | (rounded & Mask(fraction_bits));
	}

	bool NumericToFloating(NumericConstant& value, const FrontendCType& destination,
		const FrontendCTargetInfo& target) {
		bool wide = destination.scalar_kind == FrontendCScalarKind::LongDouble;
		bool source_wide = value.type.IsFloating() &&
			value.type.scalar_kind == FrontendCScalarKind::LongDouble;
		if (wide && source_wide) { value.type = destination; return true; }
		if (wide || source_wide) {
			if (!wide && destination.scalar_kind != FrontendCScalarKind::Float &&
				destination.scalar_kind != FrontendCScalarKind::Double) return false;
			uint64 words[2] = { 0, 0 };
			int power = 0;
			bool negative = false, special = false, nan = false;
			if (value.type.IsInteger()) {
				unsigned width = IntegerTypeBits(value.type, target);
				if (!width || width > 64) return false;
				words[0] = value.bits & Mask(width);
				negative = value.type.is_signed && (words[0] & (uint64(1) << (width - 1)));
				if (negative) words[0] = (uint64(0) - words[0]) & Mask(width);
			}
			else if (value.type.IsFloating()) {
				bool source_single = value.type.scalar_kind == FrontendCScalarKind::Float;
				if (!source_wide && !source_single &&
					value.type.scalar_kind != FrontendCScalarKind::Double) return false;
				unsigned fraction = source_wide ? 112 : source_single ? 23 : 52;
				unsigned exponent_bits = source_wide ? 15 : source_single ? 8 : 11;
				int bias = source_wide ? 16383 : source_single ? 127 : 1023;
				uint64 top = source_wide ? value.high_bits : value.bits;
				unsigned top_fraction = source_wide ? 48 : fraction;
				unsigned exponent = (unsigned)((top >> top_fraction) & Mask(exponent_bits));
				negative = (top >> (top_fraction + exponent_bits)) != 0;
				words[0] = source_wide ? value.bits : value.bits & Mask(fraction);
				words[1] = source_wide ? value.high_bits & Mask(48) : 0;
				special = exponent == Mask(exponent_bits);
				nan = special && (words[0] || words[1]);
				power = (int)(exponent ? exponent : 1) - bias - (int)fraction;
				if (exponent && !special) words[fraction / 64] |= uint64(1) << (fraction % 64);
				if (special) {
					// Preserve the most significant payload bits and never narrow a NaN to infinity.
					unsigned target_fraction = wide ? 112 : destination.scalar_kind == FrontendCScalarKind::Float ? 23 : 52;
					uint64 payload[2] = { 0, 0 };
					for (unsigned index = 0; index < fraction; index++) {
						int bit = (int)index + (int)target_fraction - (int)fraction;
						if (bit >= 0 && (words[index / 64] & (uint64(1) << (index % 64))))
							payload[(unsigned)bit / 64] |= uint64(1) << ((unsigned)bit % 64);
					}
					if (nan && !payload[0] && !payload[1])
						payload[(target_fraction - 1) / 64] |= uint64(1) << ((target_fraction - 1) % 64);
					value.bits = wide ? payload[0] : payload[0] |
						(Mask(target_fraction == 23 ? 8 : 11) << target_fraction) |
						(negative ? uint64(1) << (target_fraction == 23 ? 31 : 63) : 0);
					value.high_bits = wide ? payload[1] | (uint64(0x7FFF) << 48) |
						(negative ? uint64(1) << 63 : 0) : 0;
					value.type = destination;
					return true;
				}
			}
			else return false;
			int highest = -1;
			for (unsigned index = 0; index < 113; index++)
				if (words[index / 64] & (uint64(1) << (index % 64))) highest = (int)index;
			if (wide) {
				// Every supported integer, binary32 and binary64 value extends exactly to binary128.
				uint64 encoded[2] = { 0, 0 };
				for (int index = 0; index <= highest; index++)
					if (words[index / 64] & (uint64(1) << (index % 64))) {
						unsigned bit = (unsigned)(index + 112 - highest);
						encoded[bit / 64] |= uint64(1) << (bit % 64);
					}
				value.bits = encoded[0];
				value.high_bits = (encoded[1] & Mask(48)) |
					(highest < 0 ? 0 : (uint64)(highest + power + 16383) << 48) |
					(negative ? uint64(1) << 63 : 0);
			}
			else {
				bool single = destination.scalar_kind == FrontendCScalarKind::Float;
				unsigned fraction = single ? 23 : 52;
				int bias = single ? 127 : 1023;
				int exponent = highest + power;
				int unit = (exponent < 1 - bias ? 1 - bias : exponent) - (int)fraction;
				uint64 rounded = 0;
				bool guard = false, sticky = false;
				for (int index = 0; index <= highest; index++) {
					if (!(words[index / 64] & (uint64(1) << (index % 64)))) continue;
					int bit = index + power - unit;
					if (bit >= 0) rounded |= uint64(1) << bit;
					else if (bit == -1) guard = true;
					else sticky = true;
				}
				if (guard && (sticky || (rounded & 1))) rounded++;
				if (rounded == (uint64(1) << (fraction + 1))) { rounded >>= 1; exponent++; }
				uint64 sign = negative ? uint64(1) << (single ? 31 : 63) : 0;
				value.bits = highest < 0 ? sign : exponent > bias ?
					sign | (Mask(single ? 8 : 11) << fraction) :
					sign | (exponent < 1 - bias ? rounded :
						((uint64)(exponent + bias) << fraction) | (rounded & Mask(fraction)));
				value.high_bits = 0;
			}
			value.type = destination;
			return true;
		}
		bool single = destination.scalar_kind == FrontendCScalarKind::Float;
		if (!single && destination.scalar_kind != FrontendCScalarKind::Double) return false;
		uint64 significand;
		int power = 0;
		bool negative;
		if (value.type.IsInteger()) {
			unsigned width = IntegerTypeBits(value.type, target);
			if (!width || width > 64) return false;
			significand = value.bits & Mask(width);
			negative = value.type.is_signed && (significand & (uint64(1) << (width - 1)));
			if (negative) significand = (uint64(0) - significand) & Mask(width);
		}
		else if (value.type.IsFloating()) {
			bool source_single = value.type.scalar_kind == FrontendCScalarKind::Float;
			if (!source_single && value.type.scalar_kind != FrontendCScalarKind::Double) return false;
			unsigned source_fraction = source_single ? 23 : 52;
			unsigned target_fraction = single ? 23 : 52;
			uint64 exponent_mask = Mask(source_single ? 8 : 11);
			uint64 exponent = (value.bits >> source_fraction) & exponent_mask;
			significand = value.bits & Mask(source_fraction);
			negative = (value.bits & (uint64(1) << (source_single ? 31 : 63))) != 0;
			if (exponent == exponent_mask) {
				uint64 payload = source_fraction > target_fraction ?
					significand >> (source_fraction - target_fraction) :
					significand << (target_fraction - source_fraction);
				if (significand && !payload) payload = uint64(1) << (target_fraction - 1);
				value.bits = (negative ? uint64(1) << (single ? 31 : 63) : 0) |
					(Mask(single ? 8 : 11) << target_fraction) | payload;
				value.type = destination;
				return true;
			}
			power = (int)(exponent ? exponent : 1) - (source_single ? 127 : 1023) - (int)source_fraction;
			if (exponent) significand |= uint64(1) << source_fraction;
		}
		else return false;
		value.bits = EncodeBinaryFloat(significand, power, negative, single);
		value.high_bits = 0;
		value.type = destination;
		return true;
	}

	// Decode target floating-point bits directly, avoiding undefined host float-to-int casts.
	bool FloatingToInteger(NumericConstant& value, const FrontendCType& destination,
		const FrontendCTargetInfo& target) {
		if (!destination.IsInteger()) return false;
		bool single = value.type.scalar_kind == FrontendCScalarKind::Float;
		bool wide = value.type.scalar_kind == FrontendCScalarKind::LongDouble;
		if (!single && !wide && value.type.scalar_kind != FrontendCScalarKind::Double) return false;
		unsigned fraction_bits = wide ? 112 : single ? 23 : 52;
		unsigned top_fraction = wide ? 48 : fraction_bits;
		unsigned exponent_bits = wide ? 15 : single ? 8 : 11;
		uint64 exponent_mask = Mask(exponent_bits);
		uint64 top = wide ? value.high_bits : value.bits;
		uint64 fraction = top & Mask(top_fraction);
		unsigned exponent = (unsigned)((top >> top_fraction) & exponent_mask);
		bool negative = (top >> (top_fraction + exponent_bits)) != 0;
		if (destination.integer_rank == FrontendCIntegerRank::Bool) {
			value.bits = exponent || fraction || (wide && value.bits);
			value.high_bits = 0;
			value.type = destination;
			return true;
		}
		if (exponent == exponent_mask) return false;
		int power = (int)exponent - (wide ? 16383 : single ? 127 : 1023);
		if (power >= 64) return false;
		uint64 magnitude = 0;
		if (power >= 0) {
			if (wide) {
				uint64 words[2] = { value.bits, fraction | (uint64(1) << 48) };
				for (int bit = 0; bit <= power; bit++) {
					unsigned source_bit = (unsigned)(bit + 112 - power);
					if (words[source_bit / 64] & (uint64(1) << (source_bit % 64)))
						magnitude |= uint64(1) << bit;
				}
			}
			else {
				uint64 significand = (uint64(1) << fraction_bits) | fraction;
				magnitude = power >= (int)fraction_bits ? significand << (power - fraction_bits) :
					significand >> (fraction_bits - power);
			}
		}
		unsigned width = IntegerTypeBits(destination, target);
		if (!width || width > 64) return false;
		uint64 maximum = destination.is_signed ?
			(uint64(1) << (width - 1)) - (negative ? 0 : 1) : Mask(width);
		if (magnitude > maximum || (!destination.is_signed && negative && magnitude)) return false;
		value.bits = (negative ? uint64(0) - magnitude : magnitude) & Mask(width);
		value.high_bits = 0;
		value.type = destination;
		return true;
	}
}

int64 SignedConstantValue(const NumericConstant& value,
	const FrontendCTargetInfo& target) {
	unsigned width = NumericBits(value.type, target);
	uint64 bits = value.bits;
	if (width && width < 64 && value.type.IsInteger() && value.type.is_signed &&
		(bits & (uint64(1) << (width - 1)))) bits |= ~Mask(width);
	return (int64)bits;
}

bool ConvertNumericConstant(NumericConstant& value,
	const FrontendCType& destination, const FrontendCTargetInfo& target) {
	if (destination.IsFloating()) return NumericToFloating(value, destination, target);
	if (value.type.IsFloating()) return FloatingToInteger(value, destination, target);
	unsigned source_width = NumericBits(value.type, target);
	unsigned width = NumericBits(destination, target);
	if (!source_width || source_width > 64 || !width || width > 64) return false;
	if (destination.IsInteger() && destination.integer_rank == FrontendCIntegerRank::Bool)
		value.bits = value.bits != 0;
	else {
		if (value.type.IsInteger() && value.type.is_signed)
			value.bits = (uint64)SignedConstantValue(value, target);
		value.bits &= Mask(width);
	}
	value.type = destination;
	return true;
}

namespace {
	class NumericEvaluator {
		const FrontendCTargetInfo& target;
		const FrontendCTypeInfo& types;
		ConstantFailure* failure;
		bool allow_pointers;

		bool Error(const char* message, const uni::Nnode* node) {
			if (failure && !failure->message) {
				failure->message = message;
				failure->node = node;
			}
			return false;
		}

		bool SignedResult(int64 result, const FrontendCType& type,
			const uni::Nnode* node, NumericConstant& value) {
			unsigned width = IntegerTypeBits(type, target);
			if (width < 64) {
				int64 maximum = (int64)(Mask(width) >> 1);
				if (result < -maximum - 1 || result > maximum)
					return Error("signed overflow in constant expression", node);
			}
			value.type = type;
			value.bits = (uint64)result & Mask(width);
			return true;
		}

		bool Sizeof(const uni::Nnode* operand, NumericConstant& value) {
			FrontendCType type;
			if (!ParseTypeName(operand, type, target, types)) {
				const FrontendCType* known = types.Find(operand);
				if (!known) return false;
				type = *known;
			}
			stduint bits = types.SizeBits(type, target);
			if (!bits || bits % target.char_bits) return false;
			value.bits = bits / target.char_bits;
			value.type.is_signed = false;
			value.type.integer_rank = target.data_model == CDataModel::LP64 ?
				FrontendCIntegerRank::Long : target.data_model == CDataModel::LLP64 ?
				FrontendCIntegerRank::LongLong : FrontendCIntegerRank::Int;
			return true;
		}

	public:
		NumericEvaluator(const FrontendCTargetInfo& target_info,
			const FrontendCTypeInfo& semantic_types, ConstantFailure* detail,
			bool pointers) : target(target_info), types(semantic_types),
			failure(detail), allow_pointers(pointers) {}

		// evaluate=false still checks operand types, but suppresses arithmetic in discarded branches of &&, || and ?: (including division and overflow).
		bool Evaluate(const uni::Nnode* node, NumericConstant& value, bool evaluate = true) {
			value = NumericConstant();
			if (!node) return false;
			if (node->type == tok_number) {
				stdsint bits;
				if (ParseIntegerLiteral(node->addr, target, bits, value.type))
					value.bits = (uint64)bits & Mask(IntegerTypeBits(value.type, target));
				else {
					if (!ParseFloatingLiteral(node->addr, bits, value.type)) return false;
					value.bits = (uint64)bits;
				}
				return true;
			}
			if (node->type == ToToken(FrontendCToken::CharacterLiteral)) {
				stdsint bits;
				if (!ParseCharacterLiteral(node->addr, target, bits)) return false;
				value.bits = (uint64)bits & Mask(target.int_bits);
				return true;
			}
			if (node->type == tok_identy) {
				const FrontendCEnumerator* item = types.FindEnumerator(node->addr, node);
				if (!item) return false;
				value.bits = (uint64)item->value;
				value.type = item->type;
				return ConvertNumericConstant(value, value.type, target);
			}
			if (node->type != tok_func || !node->subf) return false;
			const uni::Nnode* left_node = node->subf;
			const uni::Nnode* right_node = left_node->next;
			if (!node->addr) return !right_node && Evaluate(left_node, value, evaluate);
			if (IsOperation(node, "OP@SIZEOF") || IsOperation(node, "sizeof"))
				return Sizeof(left_node, value);
			if (IsOperation(node, "OP@CAST")) {
				const FrontendCType* type = types.Find(node);
				if (right_node || !type || !(type->IsInteger() ||
					(allow_pointers && type->IsPointer()))) return false;
				if (!Evaluate(left_node, value, evaluate)) return false;
				bool floating = value.type.IsFloating();
				if (floating && !type->IsInteger()) return false;
				if (!evaluate && floating) { value.bits = 0; value.type = *type; return true; }
				if (ConvertNumericConstant(value, *type, target)) return true;
				return floating && type->IsInteger() ?
					Error("floating constant is out of range for integer type", node) : false;
			}
			NumericConstant left, right;
			if (!Evaluate(left_node, left, evaluate)) return false;
			if (!right_node) {
				if (IsOperation(node, "OP@LOGNOT")) {
					value.bits = !IsTrue(left);
					return true;
				}
				if (left.type.IsFloating() && (IsOperation(node, "OP@PREPOSI") ||
					IsOperation(node, "OP@PRENEGA"))) {
					value = left;
					if (IsOperation(node, "OP@PRENEGA")) value.bits ^= uint64(1) <<
						(value.type.scalar_kind == FrontendCScalarKind::Float ? 31 : 63);
					return true;
				}
				if (!left.type.IsInteger()) return false;
				if (!IsOperation(node, "OP@PREPOSI") && !IsOperation(node, "OP@PRENEGA") &&
					!IsOperation(node, "OP@BITNOT")) return false;
				value = left;
				if (!ConvertNumericConstant(value, PromoteIntegerType(left.type, target), target))
					return false;
				if (!evaluate) { value.bits = 0; return true; }
				unsigned width = IntegerTypeBits(value.type, target);
				if (IsOperation(node, "OP@PREPOSI")) return true;
				if (IsOperation(node, "OP@BITNOT")) {
					value.bits = ~value.bits & Mask(width);
					return true;
				}
				if (!IsOperation(node, "OP@PRENEGA")) return false;
				if (!value.type.is_signed) {
					value.bits = (uint64(0) - value.bits) & Mask(width);
					return true;
				}
				int64 result;
				if (uni::IntegerSub(int64(0), SignedConstantValue(value, target), &result))
					return Error("signed overflow in constant expression", node);
				return SignedResult(result, value.type, node, value);
			}
			bool logical_and = IsOperation(node, "OP@LOGAND");
			bool logical_or = IsOperation(node, "OP@LOGIOR");
			if (logical_and || logical_or) {
				if (right_node->next || !Evaluate(right_node, right,
					evaluate && (logical_and ? IsTrue(left) : !IsTrue(left)))) return false;
				value.bits = logical_and ? IsTrue(left) && IsTrue(right) : IsTrue(left) || IsTrue(right);
				return true;
			}
			if (IsOperation(node, "OP@TERNAR")) {
				const uni::Nnode* false_node = right_node->next;
				NumericConstant otherwise;
				if (!false_node || false_node->next ||
					!Evaluate(right_node, right, evaluate && IsTrue(left)) ||
					!Evaluate(false_node, otherwise, evaluate && !IsTrue(left)) ||
					!right.type.IsInteger() || !otherwise.type.IsInteger()) return false;
				value = IsTrue(left) ? right : otherwise;
				return ConvertNumericConstant(value,
					CommonIntegerType(right.type, otherwise.type, target), target);
			}
			if (right_node->next || !Evaluate(right_node, right, evaluate) ||
				!left.type.IsInteger() || !right.type.IsInteger()) return false;
			bool shift_left = IsOperation(node, "OP@BITSHL");
			bool shift_right = IsOperation(node, "OP@BITSHR");
			FrontendCType type = shift_left || shift_right ?
				PromoteIntegerType(left.type, target) : CommonIntegerType(left.type, right.type, target);
			if (!ConvertNumericConstant(left, type, target) || !ConvertNumericConstant(right,
				shift_left || shift_right ? PromoteIntegerType(right.type, target) : type, target))
				return false;
			value.type = type;
			unsigned width = IntegerTypeBits(type, target);
			bool comparison = IsOperation(node, "OP@JEQUAL") || IsOperation(node, "OP@JNOTEQ") ||
				IsOperation(node, "OP@JBELOW") || IsOperation(node, "OP@JBEEQU") ||
				IsOperation(node, "OP@JGREAT") || IsOperation(node, "OP@JGREQU");
			if (!comparison && !shift_left && !shift_right &&
				!IsOperation(node, "OP@BITAND") && !IsOperation(node, "OP@BITXOR") &&
				!IsOperation(node, "OP@BITWOR") && !IsOperation(node, "OP@ARIADD") &&
				!IsOperation(node, "OP@ARISUB") && !IsOperation(node, "OP@ARIMUL") &&
				!IsOperation(node, "OP@ARIDIV") && !IsOperation(node, "OP@ARIREM")) return false;
			if (comparison) value.type = FrontendCType();
			if (!evaluate) return true;
			int64 lhs = SignedConstantValue(left, target), rhs = SignedConstantValue(right, target);
			uint64 a = left.bits, b = right.bits;
			if (shift_left || shift_right) {
				if ((right.type.is_signed && rhs < 0) || b >= width)
					return Error("invalid shift count in constant expression", node);
				if (shift_right) {
					// Match the runtime backend's arithmetic shift for signed integers.
					value.bits = type.is_signed ? (uint64)(lhs >> b) & Mask(width) : a >> b;
					return true;
				}
				if (type.is_signed && (lhs < 0 || a > ((Mask(width) >> 1) >> b)))
					return Error("signed overflow in constant expression", node);
				value.bits = (a << b) & Mask(width);
				return true;
			}
			if (comparison) {
				bool less = type.is_signed ? lhs < rhs : a < b;
				bool equal = a == b;
				if (IsOperation(node, "OP@JEQUAL")) value.bits = equal;
				else if (IsOperation(node, "OP@JNOTEQ")) value.bits = !equal;
				else if (IsOperation(node, "OP@JBELOW")) value.bits = less;
				else if (IsOperation(node, "OP@JBEEQU")) value.bits = less || equal;
				else if (IsOperation(node, "OP@JGREAT")) value.bits = !less && !equal;
				else value.bits = !less;
				return true;
			}
			if (IsOperation(node, "OP@BITAND")) value.bits = a & b;
			else if (IsOperation(node, "OP@BITXOR")) value.bits = a ^ b;
			else if (IsOperation(node, "OP@BITWOR")) value.bits = a | b;
			else if (IsOperation(node, "OP@ARIDIV") || IsOperation(node, "OP@ARIREM")) {
				if (!b) return Error("division by zero in constant expression", node);
				if (type.is_signed && lhs == MinimumSignedValue(width) && rhs == -1)
					return Error("signed overflow in constant expression", node);
				bool remainder = IsOperation(node, "OP@ARIREM");
				value.bits = type.is_signed ? (uint64)(remainder ? lhs % rhs : lhs / rhs) :
					(remainder ? a % b : a / b);
			}
			else {
				int64 result = 0;
				bool overflow = false;
				if (IsOperation(node, "OP@ARIADD")) {
					if (type.is_signed) overflow = uni::IntegerAdd(lhs, rhs, &result);
					else value.bits = a + b;
				}
				else if (IsOperation(node, "OP@ARISUB")) {
					if (type.is_signed) overflow = uni::IntegerSub(lhs, rhs, &result);
					else value.bits = a - b;
				}
				else if (IsOperation(node, "OP@ARIMUL")) {
					if (type.is_signed) overflow = uni::IntegerMul(lhs, rhs, &result);
					else value.bits = a * b;
				}
				else return false;
				if (overflow) return Error("signed overflow in constant expression", node);
				if (type.is_signed) return SignedResult(result, type, node, value);
			}
			value.bits &= Mask(width);
			return true;
		}
	};
}

bool EvaluateNumericConstant(const uni::Nnode* node,
	const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
	NumericConstant& value, ConstantFailure* failure, bool allow_pointers) {
	if (failure) *failure = ConstantFailure();
	NumericEvaluator evaluator(target, type_info, failure, allow_pointers);
	return evaluator.Evaluate(node, value);
}

}
