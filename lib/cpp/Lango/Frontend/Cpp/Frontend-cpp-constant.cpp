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
		clover::Type type = clover::Type::Void;
		stduint object = 0; // One-based object identity; zero also covers null, absolute and function addresses.
		stduint function_index = 0; // One-based function symbol; never interpreted as a host address.
		stduint subobject = 0; // Identity in Object::layout, independent of overlapping byte offsets.
		stdsint offset = 0;
	};

	struct StoredValue {
		stduint subobject = 0;
		Cell value;
	};

	struct Object {
		uni::String symbol;
		stduint bytes = 0;
		bool alive = true;
		bool read_only = false;
		bool outside = false; // Its lifetime began before the current constant evaluation.
		bool readable = true; // Runtime static objects may be addressed but not read.
		bool temporary = false; // A returned record belongs to its caller's full-expression.
		ConstantAggregate layout;
		uni::Vector<StoredValue> values;
	};

	struct Frame {
		uni::Vector<Cell> values;
		Cell result;
		Cell return_object; // Caller-owned storage outlives the callee's automatic objects.
		Flow flow = Flow::Next;
	};

	Parser& parser;
	ConstantFailure& failure;
	stduint steps = 0;
	uni::Vector<Object> objects;
	uni::Vector<Cell> constructing; // Constructor receivers currently within their initialization lifetime.
	uni::String initializing_symbol;
	stduint evaluation_begin = 0;
	bool static_initializer = false; // Permit absolute pointer data without relaxing C++17 [expr.const].
	bool used_static_cast = false;

	struct ObjectScope {
		uni::Vector<Object>& objects;
		stduint begin;
		bool expires;
		bool temporary_only;
		ObjectScope(uni::Vector<Object>& arena, bool active, bool temporaries = false) :
			objects(arena), begin(arena.Count()), expires(active), temporary_only(temporaries) {}
		~ObjectScope() {
			if (expires) for (stduint index = begin; index < objects.Count(); index++)
				if (!objects[index].symbol.getByteCount() && (!temporary_only || objects[index].temporary))
					objects[index].alive = false;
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

	static bool SameObjectType(Type left, Type right) {
		if (left.IsReference()) left.RemoveReference(left);
		if (right.IsReference()) right.RemoveReference(right);
		left.RemoveTopLevelCV();
		right.RemoveTopLevelCV();
		return left.IsSame(right);
	}

	bool BuildLayout(Object& object, const Type& type, stduint parent, stduint index,
		stduint offset, stduint token, unsigned depth = 0) {
		if (depth >= 128 || ++steps > 100000)
			return Fail("constant object layout limit exceeded", token);
		ConstantSubobject subobject;
		subobject.type = type;
		subobject.parent = parent;
		subobject.index = index;
		subobject.offset = offset;
		stduint identity = object.layout.subobjects.Count();
		if (!object.layout.subobjects.Append(subobject))
			return Fail("not enough memory for constant subobject", token, true);
		if (type.IsArray()) {
			Type element;
			if (!type.RemoveArray(element)) return Fail("invalid constant array type", token, true);
			stduint count = type.layers.begin()[type.layers.Count() - 1].array_count;
			stduint stride = parser.TypeSizeBits(element) / parser.target.byte_bits;
			for (stduint item = 0; item < count; item++)
				if (!BuildLayout(object, element, identity, item, offset + item * stride, token, depth + 1)) return false;
		}
		else if (type.IsRecord()) {
			const RecordSymbol& record = parser.records.begin()[type.record_id - 1];
			for (stduint member = 0; member < record.members.Count(); member++) {
				const RecordMember& field = record.members.begin()[member];
				if (!field.name.getByteCount() && !field.is_anonymous_record) continue;
				Type child_type = field.type;
				if (field.is_bit_field) child_type.bit_field_width = (unsigned)minof(field.bit_width,
					frontend_c_detail::IntegerTypeBits(field.type.CArithmeticType(), parser.data_layout));
				if (type.IsConst()) child_type.AddConst();
				if (type.IsVolatile()) child_type.AddVolatile();
				stduint child = object.layout.subobjects.Count();
				if (!BuildLayout(object, child_type, identity, member,
					offset + field.offset_bits / parser.target.byte_bits, token, depth + 1)) return false;
				if (field.is_bit_field)
					object.layout.subobjects[child].bit_offset = (unsigned)(field.offset_bits % parser.target.byte_bits);
			}
		}
		return true;
	}

	bool PrepareObject(Object& object, const Type& type, const ConstantValue& constant, stduint token) {
		object.bytes = parser.TypeSizeBits(type) / parser.target.byte_bits;
		object.read_only = type.IsConst();
		if (!object.bytes) {
			if (!object.symbol.getByteCount()) return Fail("object has no supported constant layout", token);
			// An external incomplete object's address is valid without a known storage extent.
			ConstantSubobject root;
			root.type = type;
			return object.layout.subobjects.Append(root) ? true :
				Fail("not enough memory for incomplete constant object", token, true);
		}
		if (constant.aggregate_id) {
			if (constant.aggregate_id > parser.constant_aggregates.Count())
				return Fail("invalid constant aggregate identity", token, true);
			if (!BuildLayout(object, type, stduint(-1), 0, 0, token)) return false;
			const ConstantAggregate& original = parser.constant_aggregates.begin()[constant.aggregate_id - 1];
			if (original.subobjects.Count() != object.layout.subobjects.Count())
				return Fail("incompatible constant aggregate layout", token, true);
			// Copy values and union state; destination cv-qualification belongs to its own declaration.
			for (stduint index = 0; index < original.subobjects.Count(); index++) {
				const ConstantSubobject& source = original.subobjects.begin()[index];
				object.layout.subobjects[index].initialized = source.initialized;
				object.layout.subobjects[index].active_member = source.active_member;
				object.layout.subobjects[index].value = source.value;
			}
		}
		else {
			if (!BuildLayout(object, type, stduint(-1), 0, 0, token)) return false;
			if (constant.available) {
				object.layout.subobjects[0].value = constant;
				object.layout.subobjects[0].initialized = true;
			}
		}
		return true;
	}

	bool Address(const AnalyzedNode& node, Cell& result) {
		result.address = true;
		result.type = clover::Type::Ptr;
		result.width = parser.target.pointer_bits;
		result.subobject = node.constant.pointer_subobject;
		if (node.kind == SyntaxKind::GlobalAddr) {
			for (stduint index = 0; index < objects.Count(); index++)
				if (objects[index].symbol.getByteCount() &&
					!StrCompare(objects[index].symbol.reference(), node.name.reference())) {
					result.object = index + 1;
					return true;
				}
		}
		Object object;
		ConstantValue constant;
		if (node.kind == SyntaxKind::GlobalAddr) {
			object.symbol = node.name;
			object.outside = !initializing_symbol.getByteCount() ||
				StrCompare(initializing_symbol.reference(), node.name.reference());
			for (const ObjectSymbol& symbol : parser.objects)
				if (!StrCompare(symbol.linkage_name.reference(), node.name.reference())) {
					constant = symbol.constant; break;
				}
			for (const StaticLocalObject& symbol : parser.static_locals)
				if (!StrCompare(symbol.name.reference(), node.name.reference())) {
					constant = symbol.constant; break;
				}
			object.readable = constant.available || !object.outside;
		}
		if (!PrepareObject(object, node.source_type, constant, node.source_token)) return false;
		if (!objects.Append(object)) return Fail("not enough memory for constant object", node.source_token, true);
		result.object = objects.Count();
		return true;
	}

	bool CheckAddress(const Cell& address, stduint bytes, stduint token, bool one_past = false) {
		if (!address.width || !address.address) return Fail("expression does not designate a constant object", token);
		if (!address.object) return Fail(address.bits ? "absolute pointer access cannot be evaluated at compile time" :
			address.function_index ? "function pointer does not designate an object" :
			"null pointer access in constant expression", token);
		if (address.object > objects.Count() || !objects[address.object - 1].alive)
			return Fail("object lifetime has ended in constant expression", token);
		const Object& object = objects[address.object - 1];
		if (address.subobject >= object.layout.subobjects.Count())
			return Fail("invalid constant subobject identity", token, true);
		if (address.offset < 0 || (uint64)address.offset > object.bytes ||
			bytes > object.bytes - (stduint)address.offset || (!one_past && !bytes && (uint64)address.offset == object.bytes))
			return Fail("out-of-bounds pointer access in constant expression", token);
		return true;
	}

	stduint Child(const Object& object, stduint parent, stduint index) const {
		for (stduint id = parent + 1; id < object.layout.subobjects.Count(); id++) {
			const ConstantSubobject& candidate = object.layout.subobjects.begin()[id];
			if (candidate.parent == parent && candidate.index == index) return id;
		}
		return stduint(-1);
	}

	bool Resolve(Cell& address, const Type& type, stduint token) {
		if (!CheckAddress(address, 0, token, true)) return false;
		const Object& object = objects[address.object - 1];
		for (;;) {
			const ConstantSubobject& subobject = object.layout.subobjects.begin()[address.subobject];
			if (SameObjectType(subobject.type, type)) break;
			if (!subobject.type.IsArray()) return Fail("incompatible object access in constant expression", token);
			stduint child = Child(object, address.subobject, 0);
			if (child == stduint(-1)) return Fail("invalid constant array layout", token, true);
			address.subobject = child;
		}
		if (address.offset != (stdsint)object.layout.subobjects.begin()[address.subobject].offset)
			return Fail("out-of-bounds subobject access in constant expression", token);
		return true;
	}

	bool CheckActive(const Cell& address, stduint token, bool writing = false) {
		// C++17 [expr.const]/2.8 and /2.10: overlapping addresses do not make inactive members readable or assignable.
		const Object& object = objects[address.object - 1];
		for (stduint child = address.subobject; object.layout.subobjects.begin()[child].parent != stduint(-1);) {
			const ConstantSubobject& current = object.layout.subobjects.begin()[child];
			const ConstantSubobject& parent = object.layout.subobjects.begin()[current.parent];
			if (parent.type.IsRecord() &&
				parser.records.begin()[parent.type.record_id - 1].kind == RecordKind::Union &&
				parent.active_member != current.index)
				return Fail(writing ? "changing the active union member is not permitted in a C++17 constant expression" :
					"read of an inactive union member in constant expression", token);
			child = current.parent;
		}
		return true;
	}

	bool MemberAddress(const AnalyzedNode& node, Cell base, Cell& result) {
		if (!Resolve(base, node.source_type, node.source_token)) return false;
		const Object& object = objects[base.object - 1];
		stduint child = Child(object, base.subobject, node.member_index);
		if (child == stduint(-1)) return Fail("invalid constant record member", node.source_token, true);
		result = base;
		result.subobject = child;
		result.offset = (stdsint)object.layout.subobjects.begin()[child].offset;
		return true;
	}

	bool PointerOffset(const AnalyzedNode& node, Cell left, Cell right, Cell& result) {
		if (!right.width || right.address || !CheckAddress(left, 0, node.source_token, true))
			return Fail("pointer offset requires a constant integer", node.source_token);
		stduint stride = node.has_object_type ? parser.TypeSizeBits(node.source_type) / 8 : 1;
		bool negative = (right.bits & (uint64(1) << (right.width - 1))) != 0;
		uint64 magnitude = negative ? Magnitude(right) : right.bits;
		if (!stride || magnitude > uint64(INT64_MAX) / stride)
			return Fail("pointer offset overflow in constant expression", node.source_token);
		uint64 distance = magnitude * stride;
		const Object& object = objects[left.object - 1];
		if ((negative && distance > (uint64)left.offset) ||
			(!negative && distance > object.bytes - (uint64)left.offset))
			return Fail("out-of-bounds pointer offset in constant expression", node.source_token);
		result = left;
		result.offset += negative ? -(stdsint)distance : (stdsint)distance;
		if (!node.has_object_type) return true;
		stduint sequence = left.subobject;
		const ConstantSubobject& designated = object.layout.subobjects.begin()[sequence];
		if (!designated.type.IsArray() || SameObjectType(designated.type, node.source_type)) {
			if (designated.parent == stduint(-1) ||
				!object.layout.subobjects.begin()[designated.parent].type.IsArray()) {
				if (result.offset < (stdsint)designated.offset ||
					(uint64)result.offset > designated.offset + stride)
					return Fail("out-of-bounds subobject pointer offset in constant expression", node.source_token);
				return true;
			}
			sequence = designated.parent;
		}
		const ConstantSubobject& array = object.layout.subobjects.begin()[sequence];
		stduint size = parser.TypeSizeBits(array.type) / 8;
		if (result.offset < (stdsint)array.offset || (uint64)result.offset > array.offset + size ||
			((stduint)result.offset - array.offset) % stride)
			return Fail("out-of-bounds array pointer offset in constant expression", node.source_token);
		stduint index = ((stduint)result.offset - array.offset) / stride;
		stduint count = array.type.layers.begin()[array.type.layers.Count() - 1].array_count;
		stduint child = Child(object, sequence, index == count ? count - 1 : index);
		if (child == stduint(-1)) return Fail("invalid constant array element", node.source_token, true);
		result.subobject = child;
		return true;
	}

	bool RestoreConstant(const ConstantValue& constant, clover::Type type, Cell& result, stduint token) {
		if (constant.requires_static_folding && !static_initializer)
			return Fail("initializer uses a cast that is not a core constant expression", token);
		used_static_cast = used_static_cast || constant.requires_static_folding;
		result.type = type;
		result.width = type == clover::Type::Ptr ? parser.target.pointer_bits : Width(type);
		if (type != clover::Type::Ptr) {
			result.bits = constant.bits & Mask(result.width);
			result.high_bits = constant.high_bits;
			return true;
		}
		result.address = true;
		result.bits = constant.bits & Mask(result.width);
		if (constant.symbol.getByteCount()) {
			for (stduint index = 0; index < parser.symbols.Count(); index++)
				if (!StrCompare(parser.symbols[index].linkage_name.reference(), constant.symbol.reference())) {
					result.function_index = index + 1;
					return true;
				}
			AnalyzedNode referent;
			referent.kind = SyntaxKind::GlobalAddr;
			referent.name = constant.symbol;
			referent.source_token = token;
			bool found = false;
			for (const ObjectSymbol& symbol : parser.objects)
				if (!StrCompare(symbol.linkage_name.reference(), referent.name.reference())) {
					referent.source_type = symbol.type; found = true; break;
				}
			for (const StaticLocalObject& symbol : parser.static_locals)
				if (!StrCompare(symbol.name.reference(), referent.name.reference())) {
					referent.source_type = symbol.type; found = true; break;
				}
			if (!found) return Fail("unknown constant address target", token);
			if (!Address(referent, result)) return false;
		}
		result.offset = constant.addend;
		result.subobject = constant.pointer_subobject;
		return true;
	}

	bool Read(const AnalyzedNode& node, Cell address, Cell& result) {
		if (!address.width && node.constant.available && !node.constant.aggregate_id)
			return RestoreConstant(node.constant, node.result.type, result, node.source_token);
		stduint bytes = node.result.type == clover::Type::Ptr ? parser.target.pointer_bits / 8 :
			(Width(node.result.type) + 7) / 8;
		if (node.source_type.bit_field_width)
			bytes = (node.bit_offset + node.source_type.bit_field_width + 7) / 8;
		if (!Resolve(address, node.source_type, node.source_token) ||
			!CheckAddress(address, bytes, node.source_token) ||
			!CheckActive(address, node.source_token)) return false;
		const Object& object = objects[address.object - 1];
		const ConstantSubobject& subobject = object.layout.subobjects.begin()[address.subobject];
		if (subobject.type.IsVolatile())
			return Fail("volatile read is not permitted in a constant expression", node.source_token);
		if (!object.readable || !subobject.initialized)
			return Fail("read of a non-constant or uninitialized object in constant expression", node.source_token);
		for (const StoredValue& stored : object.values)
			if (stored.subobject == address.subobject) {
				result = stored.value;
				result.type = node.result.type;
				result.width = node.result.type == clover::Type::Ptr ? parser.target.pointer_bits : Width(node.result.type);
				return true;
			}
		ConstantValue constant = subobject.value;
		if (!constant.available) return Fail("read of an uninitialized subobject in constant expression", node.source_token);
		return RestoreConstant(constant, node.result.type, result, node.source_token);
	}

	bool Write(const AnalyzedNode& node, Cell address, Cell value) {
		stduint bytes = value.address ? parser.target.pointer_bits / 8 : (value.width + 7) / 8;
		if (node.source_type.bit_field_width)
			bytes = (node.bit_offset + node.source_type.bit_field_width + 7) / 8;
		if (!Resolve(address, node.source_type, node.source_token) ||
			!CheckAddress(address, bytes, node.source_token) ||
			!CheckActive(address, node.source_token, true)) return false;
		Object& object = objects[address.object - 1];
		if (object.outside) return Fail("modification of an outside object in constant expression", node.source_token);
		if (!value.width) return Fail("object requires a constant value", node.source_token);
		ConstantSubobject& subobject = object.layout.subobjects[address.subobject];
		if (subobject.type.bit_field_width) {
			unsigned width = subobject.type.bit_field_width;
			value.bits &= Mask(width);
			if (!subobject.type.is_unsigned && subobject.type.kind != TypeKind::Bool &&
				(value.bits & (uint64(1) << (width - 1))))
				value.bits |= Mask(value.width) ^ Mask(width);
		}
		if ((object.read_only || subobject.type.IsConst()) && !node.is_initialization && !ConstructingAllows(address))
			return Fail("modification of a const subobject in constant expression", node.source_token);
		subobject.initialized = true;
		for (StoredValue& stored : object.values) if (stored.subobject == address.subobject) {
			stored.value = value;
			return true;
		}
		StoredValue stored;
		stored.subobject = address.subobject;
		stored.value = value;
		return object.values.Append(stored) ? true : Fail("not enough memory for object value", node.source_token, true);
	}

	bool ConstructingAllows(const Cell& address) const {
		for (stduint index = constructing.Count(); index; index--) {
			const Cell& receiver = constructing.begin()[index - 1];
			if (receiver.object != address.object) continue;
			const Object& object = objects.begin()[address.object - 1];
			for (stduint child = address.subobject;;) {
				if (child == receiver.subobject) return true;
				const ConstantSubobject& current = object.layout.subobjects.begin()[child];
				if (current.parent == stduint(-1)) break;
				const ConstantSubobject& parent = object.layout.subobjects.begin()[current.parent];
				if (parent.type.IsRecord() && parser.records.begin()[parent.type.record_id - 1].members.begin()[current.index].type.IsConst())
					break;
				child = current.parent;
			}
		}
		return false;
	}

	bool BeginAggregate(const AnalyzedNode& node, Cell address) {
		if (!Resolve(address, node.source_type, node.source_token) ||
			!CheckActive(address, node.source_token, true)) return false;
		Object& object = objects[address.object - 1];
		if (object.outside) return Fail("initialization of an outside aggregate in constant expression", node.source_token);
		ConstantSubobject& subobject = object.layout.subobjects[address.subobject];
		subobject.initialized = true;
		if (subobject.type.IsRecord() &&
			parser.records.begin()[subobject.type.record_id - 1].kind == RecordKind::Union) {
			// C++17 [dcl.init.aggr]: even an empty first member needs an explicit active-member identity.
			const RecordSymbol& record = parser.records.begin()[subobject.type.record_id - 1];
			subobject.active_member = node.member_index < record.members.Count() ? node.member_index : stduint(-1);
		}
		return true;
	}

	bool CopySubobject(const AnalyzedNode& node, Cell destination, Cell source, unsigned depth = 0) {
		if (depth >= 128 || ++steps > 100000) return Fail("constant record copy limit exceeded", node.source_token);
		if (!CheckAddress(source, 0, node.source_token, true) || !CheckActive(source, node.source_token) ||
			!CheckAddress(destination, 0, node.source_token, true) ||
			!CheckActive(destination, node.source_token, true)) return false;
		ConstantSubobject original = objects[source.object - 1].layout.subobjects[source.subobject];
		if (!objects[source.object - 1].readable || !original.initialized)
			return Fail("record copy reads a non-constant or uninitialized object", node.source_token);
		if (objects[destination.object - 1].outside)
			return Fail("record copy modifies an outside object", node.source_token);
		if (!original.type.IsRecord() && !original.type.IsArray()) {
			AnalyzedNode load = node;
			load.source_type = original.type;
			load.bit_offset = original.bit_offset;
			load.result.type = original.type.kind == TypeKind::Bool && original.type.IsInteger() ?
				clover::Type::I8 : parser.ValueType(original.type);
			Cell value;
			if (!Read(load, source, value)) return false;
			load.source_type = objects[destination.object - 1].layout.subobjects[destination.subobject].type;
			return Write(load, destination, value);
		}
		ConstantSubobject& target = objects[destination.object - 1].layout.subobjects[destination.subobject];
		target.initialized = true;
		target.active_member = original.active_member;
		bool is_union = original.type.IsRecord() &&
			parser.records.begin()[original.type.record_id - 1].kind == RecordKind::Union;
		stduint count = original.type.IsArray() ?
			original.type.layers.begin()[original.type.layers.Count() - 1].array_count :
			parser.records.begin()[original.type.record_id - 1].members.Count();
		for (stduint index = 0; index < count; index++) {
			if (original.type.IsRecord() &&
				!parser.records.begin()[original.type.record_id - 1].members.begin()[index].name.getByteCount() &&
				!parser.records.begin()[original.type.record_id - 1].members.begin()[index].is_anonymous_record) continue;
			if (is_union && original.active_member != index) continue;
			Cell from = source, to = destination;
			from.subobject = Child(objects[source.object - 1], source.subobject, index);
			to.subobject = Child(objects[destination.object - 1], destination.subobject, index);
			if (from.subobject == stduint(-1) || to.subobject == stduint(-1))
				return Fail("invalid record copy layout", node.source_token, true);
			from.offset = objects[source.object - 1].layout.subobjects[from.subobject].offset;
			to.offset = objects[destination.object - 1].layout.subobjects[to.subobject].offset;
			if (!CopySubobject(node, to, from, depth + 1)) return false;
		}
		return true;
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

	stduint PointerSequence(const Cell& pointer, const Type& element) const {
		const Object& object = objects.begin()[pointer.object - 1];
		const ConstantSubobject& subobject = object.layout.subobjects.begin()[pointer.subobject];
		if (subobject.type.IsArray() && !SameObjectType(subobject.type, element)) return pointer.subobject;
		if (subobject.parent != stduint(-1) &&
			object.layout.subobjects.begin()[subobject.parent].type.IsArray()) return subobject.parent;
		return pointer.subobject;
	}

	bool Binary(const AnalyzedNode& node, Cell left, Cell right, Cell& result) {
		if (node.kind == SyntaxKind::PtrDiff) {
			if (!CheckAddress(left, 0, node.source_token, true) || !CheckAddress(right, 0, node.source_token, true)) return false;
			if (left.object != right.object || PointerSequence(left, node.source_type) != PointerSequence(right, node.source_type))
				return Fail("pointer subtraction requires the same array object in constant expression", node.source_token);
			stdsint distance = left.offset - right.offset;
			stduint stride = parser.TypeSizeBits(node.source_type) / parser.target.byte_bits;
			result.width = Width(node.result.type);
			result.type = node.result.type;
			if (!stride || distance % (stdsint)stride)
				return Fail("invalid element distance in constant expression", node.source_token);
			stdsint count = distance / (stdsint)stride;
			if (result.width < 64 && (count < -(stdsint(1) << (result.width - 1)) ||
				count > (stdsint(1) << (result.width - 1)) - 1)) return Fail("pointer difference is not representable", node.source_token);
			result.bits = (uint64)count & Mask(result.width);
			return true;
		}
		if (node.kind == SyntaxKind::ICmp && left.width && right.width && left.address && right.address) {
			if ((left.object && !CheckAddress(left, 0, node.source_token, true)) ||
				(right.object && !CheckAddress(right, 0, node.source_token, true))) return false;
			result.type = clover::Type::I1;
			result.width = 1;
			if (node.predicate != clover::ICmpPredicate::EQ && node.predicate != clover::ICmpPredicate::NE) {
				Type element;
				if (!left.object || left.object != right.object || !node.source_type.RemovePointer(element) ||
					PointerSequence(left, element) != PointerSequence(right, element))
					return Fail("pointer ordering requires the same array object in constant expression", node.source_token);
				switch (node.predicate) {
				case clover::ICmpPredicate::ULT: result.bits = left.offset < right.offset; break;
				case clover::ICmpPredicate::ULE: result.bits = left.offset <= right.offset; break;
				case clover::ICmpPredicate::UGT: result.bits = left.offset > right.offset; break;
				case clover::ICmpPredicate::UGE: result.bits = left.offset >= right.offset; break;
				default: return Fail("invalid constant pointer comparison", node.source_token, true);
				}
				return true;
			}
			result.bits = left.object == right.object && left.function_index == right.function_index &&
				left.offset == right.offset && left.bits == right.bits;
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
		struct EvaluationScope {
			bool& mode;
			bool previous;
			EvaluationScope(bool& value) : mode(value), previous(value) { mode = false; }
			~EvaluationScope() { mode = previous; }
		} evaluation_scope(static_initializer);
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
		const FunctionType* signature = parser.FunctionSignature(symbol.type);
		if (!signature || signature->is_variadic)
			return Fail("variadic calls are not supported in constant evaluation", node.source_token);
		for (const Type& type : signature->parameter_types)
			if (!type.IsArithmetic() && !type.IsInteger() && !type.IsPointer() && !type.IsReference())
				return Fail("unsupported constant parameter type", node.source_token);
		Type return_type;
		symbol.type.RemoveFunction(return_type);
		Cell return_object;
		if (return_type.IsRecord()) {
			Object object;
			object.temporary = true;
			ConstantValue empty;
			if (!PrepareObject(object, return_type, empty, node.source_token)) return false;
			if (!objects.Append(object)) return Fail("not enough memory for constant return object", node.source_token, true);
			return_object.address = true;
			return_object.type = clover::Type::Ptr;
			return_object.width = parser.target.pointer_bits;
			return_object.object = objects.Count();
		}
		ObjectScope call_scope(objects, true);
		struct ConstructionScope {
			uni::Vector<Cell>& receivers;
			stduint begin;
			ConstructionScope(uni::Vector<Cell>& values) : receivers(values), begin(values.Count()) {}
			~ConstructionScope() { if (receivers.Count() > begin) receivers.Remove(begin, receivers.Count() - begin); }
		} construction_scope(constructing);
		Frame frame;
		frame.return_object = return_object;
		if (!Allocate(frame, source->value_count, node.source_token)) return false;
		if (source->parameters.Count() != node.call_arguments.Count())
			return Fail("invalid constant call argument count", node.source_token, true);
		for (stduint index = 0; index < source->parameters.Count(); index++) {
			Cell argument = Operand(caller, node.call_arguments.begin()[index].value);
			if (!argument.width) return Fail("constexpr call requires constant arguments", node.source_token);
			stduint implicit = symbol.owner_record_id && !symbol.is_static_member ? 1 : 0;
			if (implicit && !index) {
				if (!CheckAddress(argument, 1, node.source_token)) return false;
				if (symbol.function_kind == FunctionKind::Constructor && !constructing.Append(argument))
					return Fail("not enough memory for constructor lifetime", node.source_token, true);
			}
			else if (signature->parameter_types.begin()[index - implicit].IsReference() &&
				!CheckAddress(argument, 1, node.source_token)) return false;
			frame.values[source->parameters.begin()[index].value.id] = argument;
		}
		if (!Block(*source, 0, frame, depth + 1)) return false;
		if (frame.flow != Flow::Return && !return_type.IsVoid())
			return Fail("constexpr call reaches the end without returning", node.source_token);
		result = frame.result;
		if (return_type.IsReference()) {
			Type referred;
			if (!return_type.RemoveReference(referred) || !Resolve(result, referred, node.source_token) ||
				!CheckAddress(result, 0, node.source_token)) return false;
		}
		return true;
	}

	bool Block(const AnalyzedFunction& source, stduint index, Frame& frame, unsigned depth) {
		if (depth >= 256) return Fail("constant evaluation nesting limit exceeded", 0);
		if (index >= source.blocks.Count()) return Fail("invalid constant evaluation block", 0, true);
		ObjectScope scope(objects, source.blocks.begin()[index].object_scope);
		ObjectScope temporaries(objects, source.blocks.begin()[index].temporary_scope, true);
		for (const AnalyzedNode& node : source.blocks.begin()[index].nodes) {
			if (frame.flow != Flow::Next) break;
			if (++steps > 100000)
				return Fail("constant evaluation step limit exceeded", node.source_token);
			if (node.forbidden_constant_cast && !(static_initializer && node.kind == SyntaxKind::IntToPtr))
				return Fail("reinterpretation cast is not permitted in constant expression", node.source_token);
			Cell result, left, right;
			if (node.operands.Count()) left = Operand(frame, node.operands.begin()[0]);
			if (node.operands.Count() > 1) right = Operand(frame, node.operands.begin()[1]);
			switch (node.kind) {
			case SyntaxKind::ReferenceBind:
				if (!CheckAddress(left, parser.TypeSizeBits(node.source_type) / 8, node.source_token)) return false;
				result = left;
				break;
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
				if (node.source_type.IsRecord()) {
					if (!Resolve(left, node.source_type, node.source_token) ||
						!Resolve(frame.return_object, node.source_type, node.source_token)) return false;
					AnalyzedNode copy = node;
					copy.is_initialization = true;
					if (!CopySubobject(copy, frame.return_object, left)) return false;
					frame.result = frame.return_object;
				}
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
			case SyntaxKind::FunctionAddr:
				result.address = true;
				result.width = parser.target.pointer_bits;
				result.type = clover::Type::Ptr;
				for (stduint symbol = 0; symbol < parser.symbols.Count(); symbol++)
					if (!StrCompare(parser.symbols[symbol].linkage_name.reference(), node.name.reference())) {
						result.function_index = symbol + 1;
						break;
					}
				if (!result.function_index) return Fail("unknown function address", node.source_token, true);
				break;
			case SyntaxKind::Load:
				if (node.is_volatile) return Fail("volatile read is not permitted in a constant expression", node.source_token);
				if (!left.width && !node.constant.available)
					return Fail("read of a non-constant or uninitialized object in constant expression", node.source_token);
				if (!Read(node, left, result)) return false;
				break;
			case SyntaxKind::Store:
				if (node.is_volatile) return Fail("volatile write is not permitted in a constant expression", node.source_token);
				if (!right.width)
					return Fail("modification of an outside object in constant expression", node.source_token);
				if (!Write(node, right, left)) return false;
				continue;
			case SyntaxKind::MemberAddr:
				if (!MemberAddress(node, left, result)) return false;
				break;
			case SyntaxKind::AggregateInit:
				if (!BeginAggregate(node, left)) return false;
				continue;
			case SyntaxKind::ObjectInit: {
				if (!Resolve(left, node.source_type, node.source_token) ||
					!CheckActive(left, node.source_token, true)) return false;
				Object& object = objects[left.object - 1];
				if (object.outside) return Fail("construction of an outside object", node.source_token);
				object.layout.subobjects[left.subobject].initialized = true;
				continue;
			}
			case SyntaxKind::RecordCopy:
				if (!Resolve(left, node.source_type, node.source_token) ||
					!Resolve(right, node.source_type, node.source_token) ||
					!CopySubobject(node, left, right)) return false;
				continue;
			case SyntaxKind::PtrAdd:
				if (!PointerOffset(node, left, right, result)) return false;
				break;
			case SyntaxKind::IntToPtr: {
				if (!left.width || left.address || (!static_initializer && left.bits))
					return Fail("integer-to-pointer cast is not a constant expression", node.source_token);
				frontend_c_detail::NumericConstant numeric;
				numeric.bits = left.bits;
				numeric.type = NumericType(left, true);
				FrontendCType pointer_integer = frontend_c_detail::PointerIntegerType(parser.data_layout, false);
				if (!frontend_c_detail::ConvertNumericConstant(numeric, pointer_integer, parser.data_layout))
					return Fail("unsupported target pointer representation", node.source_token);
				used_static_cast = used_static_cast || node.forbidden_constant_cast;
				result.address = true;
				result.width = parser.target.pointer_bits;
				result.type = clover::Type::Ptr;
				result.bits = numeric.bits;
				break;
			}
			case SyntaxKind::PtrToInt: {
				if (!static_initializer || !left.width || !left.address || left.object || left.function_index)
					return Fail("pointer-to-integer cast is not a constant expression", node.source_token);
				frontend_c_detail::NumericConstant numeric;
				numeric.bits = left.bits;
				numeric.type = frontend_c_detail::PointerIntegerType(parser.data_layout, false);
				if (!frontend_c_detail::ConvertNumericConstant(numeric, node.source_type.CArithmeticType(), parser.data_layout))
					return Fail("unsupported pointer-to-integer constant conversion", node.source_token);
				used_static_cast = true;
				result.width = Width(node.result.type);
				result.type = node.result.type;
				result.bits = numeric.bits;
				break;
			}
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
			case SyntaxKind::VaStart:
			case SyntaxKind::VaArg:
			case SyntaxKind::VaEnd:
				return Fail("variadic cursor operations are not permitted in a constant expression", node.source_token);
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
	ConstantEvaluator(Parser& owner, ConstantFailure& diagnostic, bool static_data = false) :
		parser(owner), failure(diagnostic), static_initializer(static_data) {}

	bool SaveCell(const Cell& cell, ConstantValue& result, stduint token) {
		if (!cell.width) return Fail("initializer is not a supported constant expression", token);
		if (cell.address && cell.function_index)
			result.symbol = parser.symbols[cell.function_index - 1].linkage_name;
		if (cell.address && cell.object) {
			if (!CheckAddress(cell, 0, token, true)) return false;
			if (!objects[cell.object - 1].symbol.getByteCount())
				return Fail("address of an automatic object cannot escape constant evaluation", token);
			result.symbol = objects[cell.object - 1].symbol;
			result.addend = cell.offset;
			result.pointer_subobject = cell.subobject;
		}
		result.available = true;
		result.requires_static_folding = used_static_cast;
		result.bits = cell.bits;
		result.high_bits = cell.high_bits;
		return true;
	}

	const AnalyzedNode* Definition(const AnalyzedFunction& source, ExpressionReference reference,
		stduint& owner) const {
		for (owner = 0; owner < source.blocks.Count(); owner++)
			for (const AnalyzedNode& node : source.blocks.begin()[owner].nodes)
				if (node.has_result && node.result.id == reference.id) return &node;
		return nullptr;
	}

	bool RestoreAddress(const AnalyzedFunction& source, Frame& frame, ExpressionReference reference,
		unsigned depth = 0) {
		if (reference.id >= frame.values.Count()) return Fail("invalid constant address value", 0, true);
		if (frame.values[reference.id].width) return true;
		if (depth >= 256) return Fail("constant address nesting limit exceeded", 0);
		stduint owner;
		const AnalyzedNode* node = Definition(source, reference, owner);
		if (!node || owner >= evaluation_begin) return true;
		Cell result;
		if (node->kind == SyntaxKind::Local) {
			for (const Local& local : parser.locals) {
				if (local.function_index || local.address.id != reference.id) continue;
				Object object;
				object.outside = true;
				if (!PrepareObject(object, local.type, local.constant, node->source_token)) return false;
				if (!objects.Append(object)) return Fail("not enough memory for outside object", node->source_token, true);
				result.object = objects.Count();
				result.width = parser.target.pointer_bits;
				result.address = true;
				result.type = clover::Type::Ptr;
				break;
			}
		}
		else if (node->kind == SyntaxKind::GlobalAddr) {
			if (!Address(*node, result)) return false;
		}
		else if (node->kind == SyntaxKind::ReferenceBind && node->constant.available) {
			if (!RestoreConstant(node->constant, clover::Type::Ptr, result, node->source_token)) return false;
		}
		else if (node->kind == SyntaxKind::Const) {
			result.width = Width(node->result.type);
			result.type = node->result.type;
			result.bits = (uint64)node->immediate & Mask(result.width);
		}
		else if (node->kind == SyntaxKind::MemberAddr || node->kind == SyntaxKind::PtrAdd) {
			for (const ExpressionReference& operand : node->operands)
				if (!RestoreAddress(source, frame, operand, depth + 1)) return false;
			Cell left = Operand(frame, node->operands.begin()[0]);
			if (!left.width) return true;
			if (node->kind == SyntaxKind::MemberAddr) {
				if (!MemberAddress(*node, left, result)) return false;
			}
			else {
				Cell right = Operand(frame, node->operands.begin()[1]);
				if (!right.width) return true;
				if (!PointerOffset(*node, left, right, result)) return false;
			}
		}
		frame.values[reference.id] = result;
		return true;
	}

	bool Evaluate(const AnalyzedFunction& source, stduint block,
		ExpressionReference value, ConstantValue& result, const Type* aggregate_type,
		const uni::String& symbol, bool initialize_aggregate) {
		initializing_symbol = symbol;
		evaluation_begin = block;
		Frame frame;
		if (!Allocate(frame, source.value_count, 0)) return false;
		// Restore only referenced outside declarations; unrelated large arrays need no evaluation layout.
		for (stduint index = block; index < source.blocks.Count(); index++)
			for (const AnalyzedNode& node : source.blocks.begin()[index].nodes) {
				for (const ExpressionReference& operand : node.operands)
					if (!RestoreAddress(source, frame, operand)) return false;
				for (const AnalyzedCallArgument& argument : node.call_arguments)
					if (!RestoreAddress(source, frame, argument.value)) return false;
			}
		if (!RestoreAddress(source, frame, value)) return false;
		if (aggregate_type && initialize_aggregate) {
			Cell address = Operand(frame, value);
			if (address.width) {
				if (!CheckAddress(address, 0, 0, true)) return false;
				objects[address.object - 1].outside = false;
				objects[address.object - 1].readable = true;
			}
		}
		if (!Block(source, block, frame, 0)) return false;
		Cell cell = Operand(frame, value);
		if (!aggregate_type) return SaveCell(cell, result, 0);
		if (!Resolve(cell, *aggregate_type, 0)) return false;
		const Object& object = objects[cell.object - 1];
		if (!object.readable || !CheckActive(cell, 0))
			return Fail("aggregate value is not a constant expression", 0);
		ConstantAggregate aggregate;
		// A record-valued expression may designate a member of a larger complete object.
		for (stduint index = cell.subobject; index < object.layout.subobjects.Count(); index++) {
			const ConstantSubobject& original = object.layout.subobjects.begin()[index];
			if (index != cell.subobject && original.parent < cell.subobject) break;
			ConstantSubobject child = original;
			child.parent = index == cell.subobject ? stduint(-1) : original.parent - cell.subobject;
			child.index = index == cell.subobject ? 0 : original.index;
			child.offset -= (stduint)cell.offset;
			if (!aggregate.subobjects.Append(child)) return Fail("not enough memory for aggregate result", 0, true);
		}
		for (stduint index = 0; index < aggregate.subobjects.Count(); index++) {
			bool active = true;
			for (stduint child = index; aggregate.subobjects.begin()[child].parent != stduint(-1);) {
				const ConstantSubobject& current = aggregate.subobjects.begin()[child];
				const ConstantSubobject& parent = aggregate.subobjects.begin()[current.parent];
				if (parent.type.IsRecord() && parser.records.begin()[parent.type.record_id - 1].kind == RecordKind::Union &&
					parent.active_member != current.index) { active = false; break; }
				child = current.parent;
			}
			if (!active) continue;
			ConstantSubobject& subobject = aggregate.subobjects[index];
			if (!subobject.initialized) return Fail("uninitialized subobject in constexpr aggregate", 0);
			if (subobject.type.IsArray() || subobject.type.IsRecord()) continue;
			for (const StoredValue& stored : object.values)
				if (stored.subobject == index + cell.subobject && !SaveCell(stored.value, subobject.value, 0)) return false;
			if (!subobject.value.available) return Fail("uninitialized member in constexpr aggregate", 0);
		}
		if (!parser.constant_aggregates.Append(aggregate))
			return Fail("not enough memory for constant aggregate value", 0, true);
		result.aggregate_id = parser.constant_aggregates.Count();
		result.available = true;
		result.requires_static_folding = used_static_cast;
		return true;
	}
};

bool Parser::EvaluateConstantValue(const AnalyzedFunction& source, stduint block,
	ExpressionReference value, ConstantValue& result, ConstantFailure& failure,
	const Type* aggregate_type, const uni::String& symbol, bool static_initializer, bool initialize_aggregate) {
	ConstantEvaluator evaluator(*this, failure, static_initializer);
	return evaluator.Evaluate(source, block, value, result, aggregate_type, symbol, initialize_aggregate);
}

bool Parser::CheckConstantObjectType(const Type& type, unsigned depth) {
	if (depth >= 128) return Error("constexpr object type nesting limit exceeded", DiagnosticStage::Semantic);
	if (type.IsReference() || type.IsArithmetic() || type.IsInteger() || type.IsPointer()) return true;
	if (type.IsArray()) {
		Type element;
		return CheckObjectType(type) && type.RemoveArray(element) && CheckConstantObjectType(element, depth + 1);
	}
	if (type.IsRecord()) {
		if (!CheckObjectType(type)) return false;
		for (const RecordMember& member : records.begin()[type.record_id - 1].members)
			if (!CheckConstantObjectType(member.type, depth + 1)) return false;
		return true;
	}
	return Error("constexpr object requires a supported literal type", DiagnosticStage::Semantic);
}

bool Parser::ApplyConstexprObject(Type& type, const DeclarationSpecifiers& specifiers) {
	if (!specifiers.is_constexpr) return true;
	if (!CheckConstantObjectType(type)) return false;
	// C++17 [dcl.constexpr]: constexpr applies const to the object, not its pointed-to type.
	type.AddConst();
	return true;
}

bool Parser::CheckListInitialization(Value& source, const Type& destination,
	const ConstantValue& constant) {
	// P1957R2 (defect report): pointer-to-bool is also narrowing in C++17 mode.
	if (source.type.IsPointer() && destination.kind == TypeKind::Bool && destination.IsInteger())
		return Error("narrowing conversion in list initializer", DiagnosticStage::Semantic);
	if (!source.type.IsArithmetic() || !destination.IsArithmetic()) return true;
	// C++17 [dcl.init.list]/7: test the source value before assignment conversions erase its range.
	bool narrowing = false;
	if (source.type.IsFloating() && destination.IsInteger()) narrowing = true;
	else if (source.type.IsInteger() && destination.IsInteger()) {
		unsigned from_bits = source.type.kind == TypeKind::Bool ? 1 :
			frontend_c_detail::IntegerTypeBits(source.type.CArithmeticType(), data_layout);
		unsigned to_bits = destination.kind == TypeKind::Bool ? 1 :
			frontend_c_detail::IntegerTypeBits(destination.CArithmeticType(), data_layout);
		bool from_signed = source.type.kind != TypeKind::Bool && !source.type.is_unsigned;
		bool to_signed = destination.kind != TypeKind::Bool && !destination.is_unsigned;
		bool covers_range = to_signed ? (from_signed ? to_bits >= from_bits : to_bits > from_bits) :
			!from_signed && to_bits >= from_bits;
		if (covers_range) return true;
		narrowing = true;
		if (constant.available) {
			uint64 from_mask = from_bits == 64 ? ~(uint64)0 : (uint64(1) << from_bits) - 1;
			uint64 bits = constant.bits & from_mask;
			bool negative = from_signed && (bits & (uint64(1) << (from_bits - 1)));
			if (negative) {
				uint64 magnitude = (uint64(0) - bits) & from_mask;
				narrowing = !to_signed || magnitude > (uint64(1) << (to_bits - 1));
			}
			else {
				uint64 maximum = to_signed ? (uint64(1) << (to_bits - 1)) - 1 :
					to_bits == 64 ? ~(uint64)0 : (uint64(1) << to_bits) - 1;
				narrowing = bits > maximum;
			}
		}
	}
	else if (destination.IsFloating() && (source.type.IsInteger() ||
		TypeSizeBits(source.type) > TypeSizeBits(destination))) {
		narrowing = true;
		if (constant.available) {
			frontend_c_detail::NumericConstant converted;
			converted.type = source.type.CArithmeticType();
			converted.bits = constant.bits;
			converted.high_bits = constant.high_bits;
			if (frontend_c_detail::ConvertNumericConstant(converted,
				destination.CArithmeticType(), data_layout)) {
				if (source.type.IsInteger()) {
					if (frontend_c_detail::ConvertNumericConstant(converted,
						source.type.CArithmeticType(), data_layout))
						narrowing = converted.bits != constant.bits;
				}
				else {
					unsigned fraction = destination.kind == TypeKind::Float ? 23 : 52;
					uint64 exponent_mask = destination.kind == TypeKind::Float ? 0xFF : 0x7FF;
					narrowing = ((converted.bits >> fraction) & exponent_mask) == exponent_mask;
				}
			}
		}
	}
	return !narrowing || Error("narrowing conversion in list initializer", DiagnosticStage::Semantic);
}

bool Parser::ParseListInitializer(const Type& destination, Value& value,
	ConstantValue& constant, bool require_constant) {
	return ParseConstantInitializer(destination, value, constant, require_constant, false, true);
}

bool Parser::ParseConstantInitializer(const Type& type, Value& value,
	ConstantValue& constant, bool required, bool array_bound, bool list_initialization, bool infer_type,
	bool bit_field_width, bool static_initializer, bool template_argument) {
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
	stduint initializer_token = position;
	bool saved_template_argument = parsing_template_argument;
	parsing_template_argument = template_argument;
	bool parsed = bit_field_width ? ParseConditional(value) :
		array_bound ? ParseConditional(value) : ParseAssignment(value);
	parsing_template_argument = saved_template_argument;
	if (parsed && list_initialization) {
		parsed = ToRValue(value);
		if (parsed) {
			ConstantValue original;
			ConstantFailure original_failure;
			function.value_count = next_value;
			if (value.type.IsArithmetic())
				EvaluateConstantValue(function, begin, value.value, original, original_failure);
			function.value_count = saved_count;
			if (original_failure.internal) return Error(original_failure.message, DiagnosticStage::Semantic);
			stduint end_token = position;
			position = initializer_token;
			parsed = CheckListInitialization(value, type, original);
			if (parsed) position = end_token;
		}
	}
	if (parsed && array_bound && (!value.type.IsInteger() || value.type.scoped_enum))
		parsed = Error(bit_field_width ? "bit-field width must have integer type" :
			"array bound must have integer type", DiagnosticStage::Semantic);
	if (parsed) parsed = infer_type ? (!required || value.type.IsRecord() || ToRValue(value)) :
		array_bound ? ToRValue(value) : ConvertForAssignment(value, type);
	ExpressionReference evaluated_value = value.value;
	stduint original_nodes = function.blocks.begin()[begin].nodes.Count();
	unsigned original_next = next_value;
	if (parsed && infer_type && value.is_lvalue && !value.type.IsRecord()) {
		// Overload resolution needs the original lvalue; speculative loads are used only for constant classification.
		Value loaded = value;
		parsed = ToRValue(loaded);
		evaluated_value = loaded.value;
	}
	current_block = parent;
	if (!parsed) return false;
	function.value_count = next_value;
	ConstantFailure failure;
	bool evaluated = EvaluateConstantValue(function, begin, evaluated_value, constant, failure,
		infer_type && value.type.IsRecord() ? &value.type : nullptr, uni::String(), static_initializer, false);
	if (infer_type) {
		stduint speculative = function.blocks.begin()[begin].nodes.Count() - original_nodes;
		if (speculative) function.blocks[begin].nodes.Remove(original_nodes, speculative);
		next_value = original_next;
	}
	function.value_count = saved_count;
	if (!evaluated && (required || failure.internal)) {
		position = failure.source_token;
		return Error(failure.message ? failure.message : "initializer is not a constant expression",
			DiagnosticStage::Semantic);
	}
	if (array_bound) {
		unsigned width = frontend_c_detail::IntegerTypeBits(value.type.CArithmeticType(), data_layout);
		if ((!constant.bits && !bit_field_width) || (!value.type.is_unsigned && value.type.kind != TypeKind::Bool &&
			(constant.bits & (uint64(1) << (width - 1)))))
			return Error(bit_field_width ? "bit-field width must not be negative" :
				"array bound must be greater than zero", DiagnosticStage::Semantic);
		if (constant.bits > stduint(-1) || (target.pointer_bits < 64 &&
			constant.bits >= (uint64(1) << target.pointer_bits)))
			return Error("array bound is too large for the target", DiagnosticStage::Semantic);
	}
	if (required) {
		function.blocks.Remove(begin, function.blocks.Count() - begin);
		next_value = saved_next;
		if (array_bound || infer_type) return true;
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
		address.constant.pointer_subobject = constant.pointer_subobject;
		if (!constant.symbol.getByteCount()) {
			Value bits;
			Type integer_type = Type::FromCArithmeticType(frontend_c_detail::PointerIntegerType(data_layout, false));
			if (!EmitConstant((stdsint)constant.bits, bits, integer_type) ||
				!address.operands.Append(bits.value)) return false;
			address.forbidden_constant_cast = constant.bits != 0;
		}
		else {
			for (const FunctionSymbol& symbol : symbols)
				if (!StrCompare(symbol.linkage_name.reference(), constant.symbol.reference()))
					address.kind = SyntaxKind::FunctionAddr;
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
	if (infer_type) value.initializer_block = begin;
	return CurrentBlock().nodes.Append(evaluation) ? true :
		Error("not enough memory while recording constant initializer", DiagnosticStage::Semantic);
}

}
