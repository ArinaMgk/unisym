// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Constant Evaluation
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

#include "../../../../../inc/cpp/Lango/Frontend/Cpp/Frontend-cpp-internal.hpp"

namespace uni::lango::frontend_cpp_internal {

// Interpret checked C++ nodes before Clover lowering; never execute host object addresses.
class ConstantEvaluator {
	enum class Flow {
		Next, // Continue the current statement sequence.
		Return, // Leave the current function call.
		Break, // Exit the nearest loop.
		Continue // Continue the nearest loop at its iteration or condition.
	};

	struct Cell {
		uint64 bits = 0;
		uint64 high_bits = 0;
		unsigned width = 0; // Zero denotes an unavailable value.
		bool address = false;
		bool read_only = false; // Object storage retains const even through a cast alias.
		clover::Type type = clover::Type::Void;
		stduint object = 0; // One-based identity in the evaluation arena; zero is null.
		stdsint offset = 0;
	};

	struct StoredValue {
		stdsint offset = 0;
		Cell value;
	};

	struct Object {
		uni::String symbol;
		ConstantValue constant;
		stduint bytes = 0;
		bool alive = true;
		bool read_only = false;
		bool outside = false; // Its lifetime began before the current constant evaluation.
		bool readable = true; // Runtime static objects may be addressed but not read.
		uni::Vector<StoredValue> values;
	};

	struct Frame {
		uni::Vector<Cell> values;
		Cell result;
		Flow flow = Flow::Next;
	};

	Parser& parser;
	ConstantFailure& failure;
	stduint steps = 0;
	uni::Vector<Object> objects;

	struct ObjectScope {
		uni::Vector<Object>& objects;
		stduint begin;
		bool expires;
		ObjectScope(uni::Vector<Object>& arena, bool active) :
			objects(arena), begin(arena.Count()), expires(active) {}
		~ObjectScope() {
			if (expires) for (stduint index = begin; index < objects.Count(); index++)
				if (!objects[index].symbol.getByteCount()) objects[index].alive = false;
		}
	};

	static unsigned Width(clover::Type type) {
		switch (type) {
		case clover::Type::I1: return 1;
		case clover::Type::I8: return 8;
		case clover::Type::I16: return 16;
		case clover::Type::I32: return 32;
		case clover::Type::I64: return 64;
		case clover::Type::F32: return 32;
		case clover::Type::F64: return 64;
		case clover::Type::F128: return 128;
		default: return 0;
		}
	}

	static uint64 Mask(unsigned width) {
		return width >= 64 ? ~(uint64)0 : (uint64(1) << width) - 1;
	}

	static bool Floating(clover::Type type) {
		return type == clover::Type::F32 || type == clover::Type::F64 || type == clover::Type::F128;
	}

	static FrontendCType NumericType(const Cell& cell, bool is_unsigned = false) {
		FrontendCType type;
		if (Floating(cell.type)) type.scalar_kind = cell.type == clover::Type::F32 ?
			FrontendCScalarKind::Float : cell.type == clover::Type::F64 ?
			FrontendCScalarKind::Double : FrontendCScalarKind::LongDouble;
		else {
			type.integer_rank = cell.width == 1 ? FrontendCIntegerRank::Bool :
				cell.width == 8 ? FrontendCIntegerRank::Char : cell.width == 16 ?
				FrontendCIntegerRank::Short : cell.width == 32 ? FrontendCIntegerRank::Int :
				FrontendCIntegerRank::LongLong;
			type.is_signed = !is_unsigned;
		}
		return type;
	}

	// Fixed integer limbs cover the exact product of two binary128 significands.
	struct Wide {
		uint64 words[4] = {};
		bool Bit(unsigned index) const { return index < 256 && (words[index / 64] >> (index % 64) & 1); }
		void Set(unsigned index) { if (index < 256) words[index / 64] |= uint64(1) << (index % 64); }
		int Top() const { for (int bit = 255; bit >= 0; --bit) if (Bit(bit)) return bit; return -1; }
		int Compare(const Wide& other) const {
			for (int i = 3; i >= 0; --i)
				if (words[i] != other.words[i]) return words[i] < other.words[i] ? -1 : 1;
			return 0;
		}
		void ShiftLeft(unsigned count) {
			Wide result;
			for (unsigned bit = 0; count < 256 && bit < 256 - count; bit++)
				if (Bit(bit)) result.Set(bit + count);
			*this = result;
		}
		void ShiftRight(unsigned count, bool sticky = false) {
			Wide result;
			bool lost = false;
			for (unsigned bit = 0; bit < 256; bit++) if (Bit(bit)) {
				if (bit < count) lost = true;
				else result.Set(bit - count);
			}
			if (sticky && lost) result.Set(0);
			*this = result;
		}
		void Add(const Wide& other) {
			uint64 carry = 0;
			for (unsigned i = 0; i < 4; i++) {
				uint64 sum = words[i] + other.words[i], overflow = sum < words[i];
				words[i] = sum + carry;
				carry = overflow || words[i] < sum;
			}
		}
		void Subtract(const Wide& other) {
			uint64 borrow = 0;
			for (unsigned i = 0; i < 4; i++) {
				uint64 difference = words[i] - other.words[i], overflow = words[i] < other.words[i];
				words[i] = difference - borrow;
				borrow = overflow || difference < borrow;
			}
		}
	};

	struct DecodedFloat {
		Wide significand;
		int power = 0;
		bool negative = false;
	};

	bool Decode(const Cell& value, DecodedFloat& result, stduint token) {
		unsigned fraction = value.type == clover::Type::F128 ? 112 : value.width == 32 ? 23 : 52;
		unsigned top_fraction = fraction == 112 ? 48 : fraction;
		unsigned exponent_bits = fraction == 112 ? 15 : fraction == 23 ? 8 : 11;
		int bias = (1 << (exponent_bits - 1)) - 1;
		uint64 top = fraction == 112 ? value.high_bits : value.bits;
		unsigned exponent = (unsigned)(top >> top_fraction & Mask(exponent_bits));
		if (exponent == Mask(exponent_bits))
			return Fail("non-finite floating value in constant expression", token);
		result.negative = (top >> (top_fraction + exponent_bits)) != 0;
		result.significand.words[0] = fraction == 112 ? value.bits : top & Mask(fraction);
		if (fraction == 112) result.significand.words[1] = top & Mask(48);
		if (exponent) result.significand.Set(fraction);
		result.power = (exponent ? (int)exponent - bias : 1 - bias) - (int)fraction;
		int highest = result.significand.Top();
		if (highest >= 0 && highest < (int)fraction) {
			result.significand.ShiftLeft(fraction - highest);
			result.power -= (int)fraction - highest;
		}
		return true;
	}

	bool Encode(DecodedFloat number, Cell& result, stduint token) {
		unsigned fraction = result.type == clover::Type::F128 ? 112 : result.width == 32 ? 23 : 52;
		unsigned exponent_bits = fraction == 112 ? 15 : fraction == 23 ? 8 : 11;
		int bias = (1 << (exponent_bits - 1)) - 1, exponent = 0;
		int highest = number.significand.Top();
		if (highest >= 0) {
			int quantum = number.power + highest - (int)fraction;
			if (quantum < 1 - bias - (int)fraction) quantum = 1 - bias - (int)fraction;
			int shift = quantum - number.power;
			if (shift > 0) {
				bool half = number.significand.Bit((unsigned)shift - 1), lower = false;
				for (unsigned bit = 0; bit < 256 && bit + 1 < (unsigned)shift; bit++)
					if (number.significand.Bit(bit)) { lower = true; break; }
				number.significand.ShiftRight((unsigned)shift);
				if (half && (lower || number.significand.Bit(0))) {
					Wide one; one.Set(0); number.significand.Add(one);
				}
			}
			else number.significand.ShiftLeft((unsigned)-shift);
			if (number.significand.Top() > (int)fraction) {
				number.significand.ShiftRight(1);
				quantum++;
			}
			if (number.significand.Top() == (int)fraction) exponent = quantum + (int)fraction + bias;
			if (exponent >= (1 << exponent_bits) - 1)
				return Fail("floating overflow in constant expression", token);
		}
		uint64 sign = number.negative ? uint64(1) << (fraction == 112 ? 63 : fraction + exponent_bits) : 0;
		if (fraction == 112) {
			result.bits = number.significand.words[0];
			result.high_bits = (number.significand.words[1] & Mask(48)) | (uint64(exponent) << 48) | sign;
		}
		else result.bits = (number.significand.words[0] & Mask(fraction)) | (uint64(exponent) << fraction) | sign;
		return true;
	}

	bool FloatOperation(const AnalyzedNode& node, Cell left, Cell right, Cell& result) {
		if (!left.width || left.address || !Floating(left.type) ||
			(node.kind != SyntaxKind::FNeg && (!right.width || right.address || right.type != left.type)))
			return Fail("floating constant operation requires constant operands", node.source_token);
		DecodedFloat a, b;
		if (!Decode(left, a, node.source_token)) return false;
		if (node.kind != SyntaxKind::FNeg && !Decode(right, b, node.source_token)) return false;
		result.type = node.result.type;
		result.width = Width(result.type);
		if (node.kind == SyntaxKind::FCmp) {
			int comparison = left.high_bits == right.high_bits ?
				(left.bits == right.bits ? 0 : left.bits < right.bits ? -1 : 1) :
				left.high_bits < right.high_bits ? -1 : 1;
			if (a.significand.Top() < 0 && b.significand.Top() < 0) comparison = 0;
			else if (a.negative != b.negative) comparison = a.negative ? -1 : 1;
			else if (a.negative) comparison = -comparison;
			switch (node.float_predicate) {
			case clover::FCmpPredicate::EQ: result.bits = comparison == 0; break;
			case clover::FCmpPredicate::NE: result.bits = comparison != 0; break;
			case clover::FCmpPredicate::LT: result.bits = comparison < 0; break;
			case clover::FCmpPredicate::LE: result.bits = comparison <= 0; break;
			case clover::FCmpPredicate::GT: result.bits = comparison > 0; break;
			case clover::FCmpPredicate::GE: result.bits = comparison >= 0; break;
			}
			return true;
		}
		if (node.kind == SyntaxKind::FNeg) { a.negative = !a.negative; return Encode(a, result, node.source_token); }
		if (node.kind == SyntaxKind::FSub) b.negative = !b.negative;
		if (node.kind == SyntaxKind::FAdd || node.kind == SyntaxKind::FSub) {
			if (a.power < b.power) { DecodedFloat temporary = a; a = b; b = temporary; }
			a.significand.ShiftLeft(3);
			b.significand.ShiftLeft(3);
			b.significand.ShiftRight((unsigned)(a.power - b.power), true);
			a.power -= 3;
			if (a.negative == b.negative) a.significand.Add(b.significand);
			else if (a.significand.Compare(b.significand) >= 0) {
				a.significand.Subtract(b.significand);
				if (a.significand.Top() < 0) a.negative = false;
			}
			else { b.significand.Subtract(a.significand); a.significand = b.significand; a.negative = b.negative; }
		}
		else if (node.kind == SyntaxKind::FMul) {
			Wide product;
			for (unsigned bit = 0; bit < 113; bit++) if (b.significand.Bit(bit)) {
				Wide partial = a.significand; partial.ShiftLeft(bit); product.Add(partial);
			}
			a.significand = product;
			a.power += b.power;
			a.negative = a.negative != b.negative;
		}
		else {
			if (b.significand.Top() < 0) return Fail("division by zero in constant expression", node.source_token);
			unsigned precision = left.type == clover::Type::F128 ? 113 : left.width == 32 ? 24 : 53;
			Wide numerator = a.significand, quotient;
			numerator.ShiftLeft(precision + 3);
			for (int bit = numerator.Top() - b.significand.Top(); bit >= 0; --bit) {
				Wide divisor = b.significand; divisor.ShiftLeft((unsigned)bit);
				if (numerator.Compare(divisor) >= 0) { numerator.Subtract(divisor); quotient.Set(bit); }
			}
			if (numerator.Top() >= 0) quotient.Set(0);
			a.significand = quotient;
			a.power -= b.power + (int)precision + 3;
			a.negative = a.negative != b.negative;
		}
		return Encode(a, result, node.source_token);
	}

	static uint64 Magnitude(const Cell& value) {
		return value.bits & (uint64(1) << (value.width - 1)) ?
			(uint64(0) - value.bits) & Mask(value.width) : value.bits;
	}

	static bool SignedLess(const Cell& left, const Cell& right) {
		uint64 sign = uint64(1) << (left.width - 1);
		return (left.bits ^ sign) < (right.bits ^ sign);
	}

	bool Fail(const char* message, stduint token, bool internal = false) {
		if (!failure.message) {
			failure.message = message;
			failure.source_token = token;
			failure.internal = internal;
		}
		return false;
	}

	bool Address(const AnalyzedNode& node, Cell& result) {
		result.address = true;
		result.type = clover::Type::Ptr;
		result.width = parser.target.pointer_bits;
		if (node.kind == SyntaxKind::GlobalAddr) {
			for (stduint index = 0; index < objects.Count(); index++)
				if (!StrCompare(objects[index].symbol.reference(), node.name.reference())) {
					result.object = index + 1;
					return true;
				}
		}
		Object object;
		object.bytes = parser.TypeSizeBits(node.source_type) / parser.target.byte_bits;
		object.read_only = node.source_type.IsConst();
		if (!object.bytes) return Fail("object has no supported constant layout", node.source_token);
		if (node.kind == SyntaxKind::GlobalAddr) {
			object.symbol = node.name;
			object.readable = false;
			ConstantValue constant;
			for (const ObjectSymbol& symbol : parser.objects)
				if (!StrCompare(symbol.linkage_name.reference(), node.name.reference())) {
					constant = symbol.constant; break;
				}
			for (const StaticLocalObject& symbol : parser.static_locals)
				if (!StrCompare(symbol.name.reference(), node.name.reference())) {
					constant = symbol.constant; break;
				}
			object.constant = constant;
			if (constant.available && !node.source_type.IsPointer()) {
				StoredValue stored;
				stored.value.type = parser.ValueType(node.source_type);
				stored.value.width = Width(stored.value.type);
				stored.value.bits = constant.bits;
				stored.value.high_bits = constant.high_bits;
				object.readable = true;
				if (!object.values.Append(stored)) return Fail("not enough memory for static constant", node.source_token, true);
			}
		}
		if (!objects.Append(object)) return Fail("not enough memory for constant object", node.source_token, true);
		result.object = objects.Count();
		return true;
	}

	bool CheckAddress(const Cell& address, stduint bytes, stduint token, bool one_past = false) {
		if (!address.width || !address.address) return Fail("expression does not designate a constant object", token);
		if (!address.object) return Fail("null pointer access in constant expression", token);
		if (address.object > objects.Count() || !objects[address.object - 1].alive)
			return Fail("object lifetime has ended in constant expression", token);
		const Object& object = objects[address.object - 1];
		if (address.offset < 0 || (uint64)address.offset > object.bytes ||
			bytes > object.bytes - (stduint)address.offset || (!one_past && !bytes && (uint64)address.offset == object.bytes))
			return Fail("out-of-bounds pointer access in constant expression", token);
		return true;
	}

	bool Read(const AnalyzedNode& node, const Cell& address, Cell& result) {
		if (!address.width && node.constant.available && node.result.type == clover::Type::Ptr) {
			result.type = clover::Type::Ptr;
			result.width = parser.target.pointer_bits;
			result.address = true;
			if (!node.constant.symbol.getByteCount()) return true;
			AnalyzedNode referent;
			referent.kind = SyntaxKind::GlobalAddr;
			referent.source_token = node.source_token;
			referent.name = node.constant.symbol;
			for (const ObjectSymbol& symbol : parser.objects)
				if (!StrCompare(symbol.linkage_name.reference(), referent.name.reference())) referent.source_type = symbol.type;
			for (const StaticLocalObject& symbol : parser.static_locals)
				if (!StrCompare(symbol.name.reference(), referent.name.reference())) referent.source_type = symbol.type;
			if (!Address(referent, result)) return false;
			result.offset = node.constant.addend;
			return true;
		}
		if (!address.width && node.constant.available && node.result.type != clover::Type::Ptr) {
			result.type = node.result.type;
			result.width = Width(result.type);
			result.bits = node.constant.bits & Mask(result.width);
			result.high_bits = node.constant.high_bits;
			return true;
		}
		stduint bytes = (Width(node.result.type) + 7) / 8;
		if (node.result.type == clover::Type::Ptr) bytes = parser.target.pointer_bits / 8;
		if (!CheckAddress(address, bytes, node.source_token)) return false;
		Object& object = objects[address.object - 1];
		if (!object.readable) {
			ConstantValue constant = object.constant.available ? object.constant : node.constant;
			if (!constant.available) return Fail("read of a non-constant or uninitialized object in constant expression", node.source_token);
			// Static pointer values are reconstructed from their symbolic initializer below.
			if (node.result.type == clover::Type::Ptr) {
				result.type = clover::Type::Ptr;
				result.width = parser.target.pointer_bits;
				result.address = true;
				result.offset = constant.addend;
				if (constant.symbol.getByteCount()) {
					AnalyzedNode referent;
					referent.kind = SyntaxKind::GlobalAddr;
					referent.name = constant.symbol;
					referent.source_token = node.source_token;
					bool found = false;
					for (const ObjectSymbol& symbol : parser.objects)
						if (!StrCompare(symbol.linkage_name.reference(), referent.name.reference())) {
							referent.source_type = symbol.type; found = true; break;
						}
					for (const StaticLocalObject& symbol : parser.static_locals)
						if (!StrCompare(symbol.name.reference(), referent.name.reference())) {
							referent.source_type = symbol.type; found = true; break;
						}
					if (!found || !Address(referent, result)) return false;
					result.offset = constant.addend;
				}
				return true;
			}
			return Fail("read of a non-constant object in constant expression", node.source_token);
		}
		for (const StoredValue& stored : object.values)
			if (stored.offset == address.offset) {
				if (stored.value.type != node.result.type &&
					!(stored.value.type == clover::Type::I1 && node.result.type == clover::Type::I8))
					return Fail("incompatible object access in constant expression", node.source_token);
				result = stored.value;
				result.type = node.result.type;
				result.width = node.result.type == clover::Type::Ptr ? parser.target.pointer_bits : Width(node.result.type);
				return true;
			}
		return Fail("read of a non-constant or uninitialized object in constant expression", node.source_token);
	}

	bool Write(const AnalyzedNode& node, const Cell& address, Cell value) {
		stduint bytes = value.address ? parser.target.pointer_bits / 8 : (value.width + 7) / 8;
		if (!CheckAddress(address, bytes, node.source_token)) return false;
		Object& object = objects[address.object - 1];
		if (object.outside || object.symbol.getByteCount()) return Fail("modification of an outside object in constant expression", node.source_token);
		if (!value.width) return Fail("object requires a constant value", node.source_token);
		if (object.read_only && !node.is_initialization)
			return Fail("modification of a const object in constant expression", node.source_token);
		for (StoredValue& stored : object.values) if (stored.offset == address.offset) {
			if (stored.value.read_only && !node.is_initialization)
				return Fail("modification of a const subobject in constant expression", node.source_token);
			bool read_only = stored.value.read_only;
			stored.value = value;
			stored.value.read_only = read_only;
			return true;
		}
		StoredValue stored;
		stored.offset = address.offset;
		stored.value = value;
		stored.value.read_only = node.source_type.IsConst();
		return object.values.Append(stored) ? true : Fail("not enough memory for object value", node.source_token, true);
	}

	bool Allocate(Frame& frame, unsigned count, stduint token) {
		Cell empty;
		for (unsigned index = 0; index < count; index++)
			if (!frame.values.Append(empty))
				return Fail("not enough memory during constant evaluation", token, true);
		return true;
	}

	Cell Operand(const Frame& frame, ExpressionReference reference) const {
		return reference.type != clover::Type::Void && reference.id < frame.values.Count() ?
			frame.values.begin()[reference.id] : Cell();
	}

	bool Binary(const AnalyzedNode& node, Cell left, Cell right, Cell& result) {
		if (node.kind == SyntaxKind::ICmp && left.width && right.width && left.address && right.address) {
			if (node.predicate != clover::ICmpPredicate::EQ && node.predicate != clover::ICmpPredicate::NE)
				return Fail("unsupported pointer comparison in constant expression", node.source_token);
			if ((left.object && !CheckAddress(left, 0, node.source_token, true)) ||
				(right.object && !CheckAddress(right, 0, node.source_token, true))) return false;
			result.type = clover::Type::I1;
			result.width = 1;
			result.bits = left.object == right.object && left.offset == right.offset;
			if (node.predicate == clover::ICmpPredicate::NE) result.bits = !result.bits;
			return true;
		}
		if (!left.width || !right.width || left.address || right.address)
			return Fail("constant expression requires a constant integer operand", node.source_token);
		unsigned width = left.width;
		uint64 mask = Mask(width), sign = uint64(1) << (width - 1);
		bool is_signed = !node.source_type.is_unsigned && node.source_type.kind != TypeKind::Bool;
		uint64 bits = 0;
		switch (node.kind) {
		case SyntaxKind::Add:
			bits = (left.bits + right.bits) & mask;
			if (is_signed && (~(left.bits ^ right.bits) & (left.bits ^ bits) & sign))
				return Fail("signed overflow in constant expression", node.source_token);
			break;
		case SyntaxKind::Sub:
			bits = (left.bits - right.bits) & mask;
			if (is_signed && ((left.bits ^ right.bits) & (left.bits ^ bits) & sign))
				return Fail("signed overflow in constant expression", node.source_token);
			break;
		case SyntaxKind::Mul:
			if (is_signed) {
				bool negative = ((left.bits ^ right.bits) & sign) != 0;
				uint64 a = Magnitude(left), b = Magnitude(right);
				uint64 limit = negative ? sign : sign - 1;
				if (b && a > limit / b)
					return Fail("signed overflow in constant expression", node.source_token);
			}
			bits = left.bits * right.bits;
			break;
		case SyntaxKind::SDiv: case SyntaxKind::SRem:
		case SyntaxKind::UDiv: case SyntaxKind::URem: {
			if (!right.bits) return Fail("division by zero in constant expression", node.source_token);
			bool signed_op = node.kind == SyntaxKind::SDiv || node.kind == SyntaxKind::SRem;
			bool remainder = node.kind == SyntaxKind::SRem || node.kind == SyntaxKind::URem;
			if (signed_op && left.bits == sign && right.bits == mask)
				return Fail("signed overflow in constant expression", node.source_token);
			uint64 a = signed_op ? Magnitude(left) : left.bits;
			uint64 b = signed_op ? Magnitude(right) : right.bits;
			bits = remainder ? a % b : a / b;
			if (signed_op && ((remainder ? left.bits : left.bits ^ right.bits) & sign))
				bits = uint64(0) - bits;
			break;
		}
		case SyntaxKind::And: bits = left.bits & right.bits; break;
		case SyntaxKind::Xor: bits = left.bits ^ right.bits; break;
		case SyntaxKind::Or: bits = left.bits | right.bits; break;
		case SyntaxKind::Shl:
		case SyntaxKind::AShr:
		case SyntaxKind::LShr:
			if (right.bits >= width)
				return Fail("invalid shift count in constant expression", node.source_token);
			if (node.kind == SyntaxKind::Shl) {
				// C++17 [expr.shift]: a nonnegative signed value may reach the unsigned range.
				if (is_signed && ((left.bits & sign) || left.bits > (mask >> right.bits)))
					return Fail("invalid signed left shift in constant expression", node.source_token);
				bits = left.bits << right.bits;
			}
			else {
				bits = left.bits >> right.bits;
				if (node.kind == SyntaxKind::AShr && right.bits && (left.bits & sign))
					bits |= mask ^ (mask >> right.bits);
			}
			break;
		case SyntaxKind::ICmp:
			switch (node.predicate) {
			case clover::ICmpPredicate::EQ: bits = left.bits == right.bits; break;
			case clover::ICmpPredicate::NE: bits = left.bits != right.bits; break;
			case clover::ICmpPredicate::SLT: bits = SignedLess(left, right); break;
			case clover::ICmpPredicate::SLE: bits = !SignedLess(right, left); break;
			case clover::ICmpPredicate::SGT: bits = SignedLess(right, left); break;
			case clover::ICmpPredicate::SGE: bits = !SignedLess(left, right); break;
			case clover::ICmpPredicate::ULT: bits = left.bits < right.bits; break;
			case clover::ICmpPredicate::ULE: bits = left.bits <= right.bits; break;
			case clover::ICmpPredicate::UGT: bits = left.bits > right.bits; break;
			case clover::ICmpPredicate::UGE: bits = left.bits >= right.bits; break;
			}
			break;
		default: return Fail("operation is not supported in integer constant evaluation", node.source_token);
		}
		result.width = Width(node.result.type);
		result.type = node.result.type;
		result.bits = bits & Mask(result.width);
		return true;
	}

	bool Call(const AnalyzedNode& node, Frame& caller, Cell& result, unsigned depth) {
		if (depth >= 128) return Fail("constant evaluation call depth exceeded", node.source_token);
		if (node.has_callee_value)
			return Fail("indirect calls are not supported in constant evaluation", node.source_token);
		stduint selected = parser.symbols.Count();
		for (stduint index = 0; index < parser.symbols.Count(); index++)
			if (!StrCompare(parser.symbols[index].linkage_name.reference(), node.callee.reference())) {
				selected = index;
				break;
			}
		if (selected == parser.symbols.Count() || !parser.symbols[selected].is_constexpr)
			return Fail("call to non-constexpr function in constant expression", node.source_token);
		const AnalyzedFunction* source = nullptr;
		for (const AnalyzedFunction& candidate : parser.analyzed_functions)
			if (candidate.symbol_index == selected) { source = &candidate; break; }
		if (!source)
			return Fail("constexpr function is used before its definition", node.source_token);
		const FunctionSymbol& symbol = parser.symbols[selected];
		if (symbol.owner_record_id && !symbol.is_static_member)
			return Fail("object member calls are not supported in constant evaluation", node.source_token);
		const FunctionType* signature = parser.FunctionSignature(symbol.type);
		if (!signature || signature->is_variadic)
			return Fail("variadic calls are not supported in constant evaluation", node.source_token);
		for (const Type& type : signature->parameter_types)
			if (!type.IsArithmetic() && !type.IsPointer() && !type.IsReference())
				return Fail("unsupported constant parameter type", node.source_token);
		ObjectScope call_scope(objects, true);
		Frame frame;
		if (!Allocate(frame, source->value_count, node.source_token)) return false;
		if (source->parameters.Count() != node.call_arguments.Count())
			return Fail("invalid constant call argument count", node.source_token, true);
		for (stduint index = 0; index < source->parameters.Count(); index++) {
			Cell argument = Operand(caller, node.call_arguments.begin()[index].value);
			if (!argument.width) return Fail("constexpr call requires constant arguments", node.source_token);
			if (signature->parameter_types.begin()[index].IsReference() &&
				!CheckAddress(argument, 1, node.source_token)) return false;
			frame.values[source->parameters.begin()[index].value.id] = argument;
		}
		if (!Block(*source, 0, frame, depth + 1)) return false;
		Type return_type;
		symbol.type.RemoveFunction(return_type);
		if (frame.flow != Flow::Return && !return_type.IsVoid())
			return Fail("constexpr call reaches the end without returning", node.source_token);
		result = frame.result;
		return true;
	}

	bool Block(const AnalyzedFunction& source, stduint index, Frame& frame, unsigned depth) {
		if (depth >= 256) return Fail("constant evaluation nesting limit exceeded", 0);
		if (index >= source.blocks.Count()) return Fail("invalid constant evaluation block", 0, true);
		ObjectScope scope(objects, source.blocks.begin()[index].object_scope);
		for (const AnalyzedNode& node : source.blocks.begin()[index].nodes) {
			if (frame.flow != Flow::Next) break;
			if (++steps > 100000)
				return Fail("constant evaluation step limit exceeded", node.source_token);
			if (node.forbidden_constant_cast)
				return Fail("reinterpretation cast is not permitted in constant expression", node.source_token);
			Cell result, left, right;
			if (node.operands.Count()) left = Operand(frame, node.operands.begin()[0]);
			if (node.operands.Count() > 1) right = Operand(frame, node.operands.begin()[1]);
			switch (node.kind) {
			case SyntaxKind::ReferenceBind:
				if (!CheckAddress(left, parser.TypeSizeBits(node.source_type) / 8, node.source_token)) return false;
				continue;
			case SyntaxKind::Block:
				if (!Block(source, node.then_block, frame, depth + 1)) return false;
				continue;
			case SyntaxKind::If:
				if (!left.width || left.address)
					return Fail("constant condition requires a constant integer", node.source_token);
				if (!Block(source, left.bits ? node.then_block : node.else_block, frame, depth + 1)) return false;
				continue;
			case SyntaxKind::While:
			case SyntaxKind::DoWhile:
			case SyntaxKind::For: {
				ObjectScope loop_scope(objects, node.kind == SyntaxKind::For);
				if (node.kind == SyntaxKind::For &&
					!Block(source, node.init_block, frame, depth + 1)) return false;
				bool first = true;
				for (;;) {
					// Empty loop bodies must still consume the evaluator's execution budget.
					if (++steps > 100000)
						return Fail("constant evaluation step limit exceeded", node.source_token);
					if (node.kind != SyntaxKind::DoWhile || !first) {
						if (!Block(source, node.condition_block, frame, depth + 1)) return false;
						Cell condition = Operand(frame, node.operands.begin()[0]);
						if (!condition.width || condition.address)
							return Fail("constant loop condition requires a constant integer", node.source_token);
						if (!condition.bits) break;
					}
					first = false;
					if (!Block(source, node.body_block, frame, depth + 1)) return false;
					if (frame.flow == Flow::Return) break;
					if (frame.flow == Flow::Break) {
						frame.flow = Flow::Next;
						break;
					}
					// C++17 [stmt.cont]: for executes its iteration before the next condition.
					frame.flow = Flow::Next;
					if (node.kind == SyntaxKind::For &&
						!Block(source, node.step_block, frame, depth + 1)) return false;
				}
				continue;
			}
			case SyntaxKind::Break:
				frame.flow = Flow::Break;
				continue;
			case SyntaxKind::Continue:
				frame.flow = Flow::Continue;
				continue;
			case SyntaxKind::Ret:
				if (node.operands.Count() && !left.width)
					return Fail("constant return requires a constant value", node.source_token);
				frame.result = left;
				frame.flow = Flow::Return;
				continue;
			case SyntaxKind::FConst:
			case SyntaxKind::Const:
				result.width = Width(node.result.type);
				if (!result.width) return Fail("non-integer constant is not supported here", node.source_token);
				result.bits = (uint64)node.immediate & Mask(result.width);
				result.high_bits = (uint64)node.immediate_high;
				result.type = node.result.type;
				if (Floating(result.type)) { DecodedFloat decoded; if (!Decode(result, decoded, node.source_token)) return false; }
				break;
			case SyntaxKind::Local:
			case SyntaxKind::GlobalAddr:
				if (!Address(node, result)) return false;
				break;
			case SyntaxKind::Load:
				if (!left.width && !node.constant.available)
					return Fail("read of a non-constant or uninitialized object in constant expression", node.source_token);
				if (!Read(node, left, result)) return false;
				break;
			case SyntaxKind::Store:
				if (!right.width)
					return Fail("modification of an outside object in constant expression", node.source_token);
				if (!Write(node, right, left)) return false;
				continue;
			case SyntaxKind::PtrAdd: {
				if (!right.width || right.address || !CheckAddress(left, 0, node.source_token, true)) return false;
				stduint stride = node.has_object_type ? parser.TypeSizeBits(node.source_type) / 8 : 1;
				bool negative = (right.bits & (uint64(1) << (right.width - 1))) != 0;
				uint64 magnitude = negative ? Magnitude(right) : right.bits;
				if (!stride || magnitude > uint64(INT64_MAX) / stride)
					return Fail("pointer offset overflow in constant expression", node.source_token);
				uint64 distance = magnitude * stride;
				if ((negative && distance > (uint64)left.offset) ||
					(!negative && distance > objects[left.object - 1].bytes - (uint64)left.offset))
					return Fail("out-of-bounds pointer offset in constant expression", node.source_token);
				result = left;
				result.offset += negative ? -(stdsint)distance : (stdsint)distance;
				break;
			}
			case SyntaxKind::IntToPtr:
				if (!left.width || left.address || left.bits)
					return Fail("integer-to-pointer cast is not a constant expression", node.source_token);
				result.address = true;
				result.width = parser.target.pointer_bits;
				result.type = clover::Type::Ptr;
				break;
			case SyntaxKind::FAdd: case SyntaxKind::FSub: case SyntaxKind::FMul:
			case SyntaxKind::FDiv: case SyntaxKind::FNeg: case SyntaxKind::FCmp:
				if (!FloatOperation(node, left, right, result)) return false;
				break;
			case SyntaxKind::SIToFP: case SyntaxKind::UIToFP:
			case SyntaxKind::FPToSI: case SyntaxKind::FPToUI:
			case SyntaxKind::FPExt: case SyntaxKind::FPTrunc: {
				if (!left.width || left.address) return Fail("conversion requires a constant numeric value", node.source_token);
				frontend_c_detail::NumericConstant number;
				number.bits = left.bits;
				number.high_bits = left.high_bits;
				number.type = NumericType(left, node.kind == SyntaxKind::UIToFP);
				if (!frontend_c_detail::ConvertNumericConstant(number, node.source_type.CArithmeticType(), parser.data_layout))
					return Fail("out-of-range numeric conversion in constant expression", node.source_token);
				result.type = node.result.type;
				result.width = Width(result.type);
				result.bits = number.bits;
				result.high_bits = number.high_bits;
				if (Floating(result.type)) { DecodedFloat decoded; if (!Decode(result, decoded, node.source_token)) return false; }
				break;
			}
			case SyntaxKind::Trunc: case SyntaxKind::ZExt: case SyntaxKind::SExt:
				if (!left.width || left.address)
					return Fail("constant conversion requires a constant integer", node.source_token);
				result.width = Width(node.result.type);
				result.type = node.result.type;
				result.bits = left.bits;
				if (node.kind == SyntaxKind::SExt && (left.bits & (uint64(1) << (left.width - 1))))
					result.bits |= ~Mask(left.width);
				result.bits &= Mask(result.width);
				break;
			case SyntaxKind::Call:
				if (!Call(node, frame, result, depth + 1)) return false;
				break;
			default:
				if (!Width(node.result.type) || !node.has_result || node.operands.Count() != 2)
					return Fail("operation is not supported in integer constant evaluation", node.source_token);
				if (!Binary(node, left, right, result)) return false;
				break;
			}
			if (node.has_result) {
				if (node.result.id >= frame.values.Count())
					return Fail("invalid constant evaluation result", node.source_token, true);
				frame.values[node.result.id] = result;
			}
		}
		return true;
	}

public:
	ConstantEvaluator(Parser& owner, ConstantFailure& diagnostic) : parser(owner), failure(diagnostic) {}

	bool Evaluate(const AnalyzedFunction& source, stduint block,
		ExpressionReference value, ConstantValue& result) {
		Frame frame;
		if (!Allocate(frame, source.value_count, 0)) return false;
		// A local constexpr object can be read through &/* without allowing its address to escape.
		for (const Local& local : parser.locals) {
			if (local.function_index || local.address.type != clover::Type::Ptr ||
				local.address.id >= frame.values.Count() || frame.values[local.address.id].width) continue;
			bool is_static = false;
			Cell address;
			for (const AnalyzedBlock& candidate : source.blocks)
				for (const AnalyzedNode& node : candidate.nodes)
					if (node.has_result && node.result.id == local.address.id && node.kind == SyntaxKind::GlobalAddr) {
						if (!Address(node, address)) return false;
						is_static = true;
					}
			if (!is_static) {
				Object object;
				object.outside = true;
				object.bytes = parser.TypeSizeBits(local.type) / 8;
				object.read_only = local.type.IsConst();
				if (local.constant.available) {
					AnalyzedNode load;
					load.constant = local.constant;
					load.result.type = parser.ValueType(local.type);
					StoredValue stored;
					if (!Read(load, Cell(), stored.value) || !object.values.Append(stored))
						return Fail("cannot restore a local constant", 0, true);
				}
				if (!objects.Append(object)) return Fail("not enough memory for outside object", 0, true);
				address.object = objects.Count();
				address.width = parser.target.pointer_bits;
				address.address = true;
				address.type = clover::Type::Ptr;
			}
			frame.values[local.address.id] = address;
		}
		if (!Block(source, block, frame, 0)) return false;
		Cell cell = Operand(frame, value);
		if (!cell.width) return Fail("initializer is not a supported constant expression", 0);
		if (cell.address && cell.object) {
			if (!CheckAddress(cell, 0, 0, true)) return false;
			if (!objects[cell.object - 1].symbol.getByteCount())
				return Fail("address of an automatic object cannot escape constant evaluation", 0);
			result.symbol = objects[cell.object - 1].symbol;
			result.addend = cell.offset;
		}
		result.available = true;
		result.bits = cell.bits;
		result.high_bits = cell.high_bits;
		return true;
	}
};

bool Parser::EvaluateConstantValue(const AnalyzedFunction& source, stduint block,
	ExpressionReference value, ConstantValue& result, ConstantFailure& failure) {
	ConstantEvaluator evaluator(*this, failure);
	return evaluator.Evaluate(source, block, value, result);
}

bool Parser::ApplyConstexprObject(Type& type, const DeclarationSpecifiers& specifiers) {
	if (!specifiers.is_constexpr) return true;
	if (!type.IsArithmetic() && !type.IsPointer())
		return Error("constexpr objects currently require a scalar or scalar-reference type", DiagnosticStage::Semantic);
	// C++17 [dcl.constexpr]: constexpr applies const to the object, not its pointed-to type.
	type.AddConst();
	return true;
}

bool Parser::ParseConstantInitializer(const Type& type, Value& value,
	ConstantValue& constant, bool required, bool array_bound) {
	if (!function.blocks.Count()) {
		AnalyzedBlock root;
		if (!function.blocks.Append(root)) return Error("not enough memory while starting constant initializer");
		current_block = 0;
	}
	stduint parent = current_block, begin = function.blocks.Count();
	unsigned saved_next = next_value, saved_count = function.value_count;
	AnalyzedBlock expression;
	if (!function.blocks.Append(expression)) return Error("not enough memory while analyzing constant initializer");
	current_block = begin;
	bool parsed = array_bound ? ParseLogicalOr(value) : ParseAssignment(value);
	if (parsed && array_bound && !value.type.IsInteger())
		parsed = Error("array bound must have integer type", DiagnosticStage::Semantic);
	if (parsed) parsed = array_bound ? ToRValue(value) : ConvertForAssignment(value, type);
	current_block = parent;
	if (!parsed) return false;
	function.value_count = next_value;
	ConstantFailure failure;
	bool evaluated = EvaluateConstantValue(function, begin, value.value, constant, failure);
	function.value_count = saved_count;
	if (!evaluated && (required || failure.internal)) {
		position = failure.source_token;
		return Error(failure.message ? failure.message : "initializer is not a constant expression",
			DiagnosticStage::Semantic);
	}
	if (array_bound) {
		unsigned width = frontend_c_detail::IntegerTypeBits(value.type.CArithmeticType(), data_layout);
		if (!constant.bits || (!value.type.is_unsigned && value.type.kind != TypeKind::Bool &&
			(constant.bits & (uint64(1) << (width - 1)))))
			return Error("array bound must be greater than zero", DiagnosticStage::Semantic);
		if (constant.bits > stduint(-1) || (target.pointer_bits < 64 &&
			constant.bits >= (uint64(1) << target.pointer_bits)))
			return Error("array bound is too large for the target", DiagnosticStage::Semantic);
	}
	if (required) {
		function.blocks.Remove(begin, function.blocks.Count() - begin);
		next_value = saved_next;
		if (array_bound) return true;
		if (!type.IsPointer() && !type.IsReference())
			return EmitConstant((stdsint)constant.bits, value, type, (stdsint)constant.high_bits);
		Type address_type = ABIType(type);
		AnalyzedNode address;
		address.source_token = position;
		address.kind = constant.symbol.getByteCount() ? SyntaxKind::GlobalAddr : SyntaxKind::IntToPtr;
		address.type = clover::Type::Ptr;
		address.source_type = address_type;
		address.has_result = true;
		address.name = constant.symbol;
		if (!constant.symbol.getByteCount()) {
			Value zero;
			if (!EmitConstant(0, zero) || !address.operands.Append(zero.value)) return false;
		}
		else {
			for (const ObjectSymbol& object : objects)
				if (!StrCompare(object.linkage_name.reference(), constant.symbol.reference())) address.source_type = object.type;
			for (const StaticLocalObject& object : static_locals)
				if (!StrCompare(object.name.reference(), constant.symbol.reference())) address.source_type = object.type;
		}
		address.result = NewValue(clover::Type::Ptr);
		if (!CurrentBlock().nodes.Append(address)) return Error("not enough memory for constant address");
		value = Value();
		value.type = address_type;
		value.value = address.result;
		value.valid = true;
		if (constant.addend) {
			Type offset_type;
			offset_type.integer_rank = target.pointer_bits == 64 ? IntegerRank::LongLong : IntegerRank::Int;
			Value offset;
			if (!EmitConstant(constant.addend, offset, offset_type)) return false;
			AnalyzedNode addition;
			addition.kind = SyntaxKind::PtrAdd;
			addition.source_token = position;
			addition.type = clover::Type::I8;
			addition.has_result = true;
			addition.result = NewValue(clover::Type::Ptr);
			if (!addition.operands.Append(value.value) || !addition.operands.Append(offset.value) ||
				!CurrentBlock().nodes.Append(addition)) return Error("not enough memory for constant address offset");
			value.value = addition.result;
		}
		return true;
	}
	AnalyzedNode evaluation;
	evaluation.kind = SyntaxKind::Block;
	evaluation.source_token = position;
	evaluation.then_block = begin;
	return CurrentBlock().nodes.Append(evaluation) ? true :
		Error("not enough memory while recording constant initializer", DiagnosticStage::Semantic);
}

}
