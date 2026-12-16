// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Complex Arithmetic Lowering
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

#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-clover-internal.hpp"

namespace clover::frontend_c_internal {

	bool IsComplexBuiltin(const char* name) {
		return name && (!StrCompare(name, "__builtin_complex") ||
			!StrCompare(name, "__builtin_creal") || !StrCompare(name, "__builtin_cimag"));
	}

	LoweredValue FunctionBuilder::ReadComplex(LoweredValue object) {
		FrontendCType component = object.type.RealType();
		stduint offset = TypeSize(component);
		Value address = object.value;
		object.value = EmitLoad(CloverType(component), address, object.alignment);
		object.imaginary = EmitLoad(CloverType(component), EmitByteOffset(address, offset),
			OffsetAlignment(object.alignment, offset));
		object.type.RemoveTopLevelQualifier();
		object.is_lvalue = false;
		object.is_address_value = false;
		object.is_register_object = false;
		return object;
	}

	void FunctionBuilder::StoreComplex(Value address, stduint alignment,
		const LoweredValue& value) {
		stduint offset = TypeSize(value.type.RealType());
		EmitStore(value.value, address, alignment);
		EmitStore(value.imaginary, EmitByteOffset(address, offset),
			OffsetAlignment(alignment, offset));
	}

	LoweredValue FunctionBuilder::MaterializeComplex(LoweredValue value) {
		if (!value.valid) return value;
		LoweredValue object = CreateTemporaryStorage(value.type);
		if (!object.valid) return object;
		StoreComplex(object.value, object.alignment, value);
		object.is_lvalue = false;
		object.is_address_value = true;
		return object;
	}

	LoweredValue FunctionBuilder::ConvertComplex(LoweredValue value,
		const FrontendCType& destination, const uni::Nnode* node) {
		// C99 6.3.1.6-8: real/complex domain conversion is separate from precision.
		bool source_complex = value.type.IsComplex();
		FrontendCType component = destination.RealType();
		Value imaginary = value.imaginary;
		FrontendCType source_component = value.type.RealType();
		value.type = source_component;
		value = ConvertArithmetic(value, component, node);
		if (!value.valid) return value;
		if (destination.IsComplex()) {
			if (source_complex) {
				LoweredValue part = { imaginary, true, source_component, false };
				part = ConvertArithmetic(part, component, node);
				if (!part.valid) return part;
				value.imaginary = part.value;
			}
			else value.imaginary = EmitFloatConst(0, component);
		}
		else value.imaginary = Value();
		value.type = destination;
		value.type.RemoveTopLevelQualifier();
		return value;
	}

	bool FunctionBuilder::ResolveComplexBuiltinType(uni::Nnode* node, FrontendCType& type) {
		uni::Vector<uni::Nnode*> arguments;
		AppendCallArguments(node->subf, arguments);
		bool construct = !StrCompare(node->addr, "__builtin_complex");
		if (arguments.Count() != (construct ? 2u : 1u)) {
			Error("complex builtin argument count mismatch", node);
			return false;
		}
		if (!ResolveExpressionType(arguments[0], type)) return false;
		type.RemoveTopLevelQualifier();
		if (!construct) {
			if (!type.IsComplex() && !type.IsFloating()) {
				Error("complex component builtin requires a floating operand", node);
				return false;
			}
			type = type.RealType();
			return true;
		}
		FrontendCType imaginary;
		if (!ResolveExpressionType(arguments[1], imaginary)) return false;
		if (!type.IsFloating() || !imaginary.IsFloating() ||
			type.scalar_kind != imaginary.scalar_kind) {
			Error("__builtin_complex requires two real floating operands of the same type", node);
			return false;
		}
		type.is_complex = true;
		return true;
	}

	LoweredValue FunctionBuilder::LowerComplexBuiltin(uni::Nnode* node) {
		FrontendCType type;
		if (!ResolveComplexBuiltinType(node, type)) return LoweredValue();
		uni::Vector<uni::Nnode*> arguments;
		AppendCallArguments(node->subf, arguments);
		LoweredValue first = ToRValue(LowerExpression(arguments[0]), arguments[0]);
		if (!first.valid) return first;
		if (!StrCompare(node->addr, "__builtin_complex")) {
			LoweredValue second = ToRValue(LowerExpression(arguments[1]), arguments[1]);
			if (!second.valid) return second;
			first.imaginary = second.value;
		}
		else if (!StrCompare(node->addr, "__builtin_cimag"))
			first.value = first.type.IsComplex() ? first.imaginary : EmitFloatConst(0, type);
		first.type = type;
		return first;
	}

	LoweredValue FunctionBuilder::LowerComplexBinary(const char* operation,
		LoweredValue left, LoweredValue right, const uni::Nnode* node) {
		bool left_complex = left.type.IsComplex(), right_complex = right.type.IsComplex();
		bool add = !StrCompare(operation, "OP@ARIADD");
		bool subtract = !StrCompare(operation, "OP@ARISUB");
		bool multiply = !StrCompare(operation, "OP@ARIMUL");
		bool divide = !StrCompare(operation, "OP@ARIDIV");
		bool equal = !StrCompare(operation, "OP@JEQUAL");
		bool unequal = !StrCompare(operation, "OP@JNOTEQ");
		if (!(add || subtract || multiply || divide || equal || unequal))
			return Error("operator is not defined for complex operands", node);
		if ((multiply && left_complex && right_complex) || (divide && right_complex))
			return Error("complex multiplication/division requiring runtime helpers is not supported yet", node);
		FrontendCType type = CommonArithmeticType(left.type, right.type);
		FrontendCType component = type.RealType();
		left = ConvertArithmetic(left, type, node);
		right = ConvertArithmetic(right, type, node);
		if (!left.valid || !right.valid) return LoweredValue();
		if (equal || unequal) {
			auto compare = [&](Value lhs, Value rhs) -> Value {
				Instruction instruction;
				instruction.opcode = Opcode::FCmp;
				instruction.type = CloverType(component);
				instruction.has_result = true;
				instruction.result = NewValue(Type::I1);
				instruction.float_predicate = equal ? FCmpPredicate::EQ : FCmpPredicate::NE;
				instruction.operands.Append(lhs);
				instruction.operands.Append(rhs);
				CurrentBlock().instructions.Append(instruction);
				return instruction.result;
			};
			Value real = compare(left.value, right.value);
			Value imaginary = compare(left.imaginary, right.imaginary);
			Value result = EmitResult(equal ? Opcode::And : Opcode::Or, Type::I1, real, imaginary);
			return { EmitConversion(Opcode::ZExt, Type::I32, result), true, IntType(), false };
		}
		LoweredValue result;
		result.valid = true;
		result.type = type;
		Type ir_type = CloverType(component);
		Opcode opcode = add ? Opcode::FAdd : subtract ? Opcode::FSub :
			multiply ? Opcode::FMul : Opcode::FDiv;
		result.value = EmitResult(opcode, ir_type, left.value, right.value);
		if (add || subtract) {
			if (left_complex && right_complex)
				result.imaginary = EmitResult(opcode, ir_type, left.imaginary, right.imaginary);
			else if (left_complex) result.imaginary = left.imaginary;
			else if (add) result.imaginary = right.imaginary;
			else {
				stdsint low = 0, high = 0;
				if (component.scalar_kind == FrontendCScalarKind::LongDouble)
					high = (stdsint)UINT64_C(0x8000000000000000);
				else low = component.scalar_kind == FrontendCScalarKind::Float ?
					(stdsint)UINT32_C(0x80000000) : (stdsint)UINT64_C(0x8000000000000000);
				result.imaginary = EmitResult(Opcode::FSub, ir_type,
					EmitFloatConst(low, component, high), right.imaginary);
			}
		}
		else if (left_complex)
			result.imaginary = EmitResult(opcode, ir_type, left.imaginary, right.value);
		else result.imaginary = EmitResult(opcode, ir_type, left.value, right.imaginary);
		return result;
	}

	namespace {
		bool ConstantIsTrue(const ComplexConstant& value) {
			if (value.type.IsInteger()) return value.real != 0;
			if (value.type.scalar_kind == FrontendCScalarKind::LongDouble)
				return value.real || ((uint64)value.real_high & UINT64_C(0x7FFFFFFFFFFFFFFF)) ||
					(value.type.IsComplex() && (value.imaginary ||
					 ((uint64)value.imaginary_high & UINT64_C(0x7FFFFFFFFFFFFFFF))));
			uint64 mask = value.type.scalar_kind == FrontendCScalarKind::Float ?
				UINT64_C(0x7FFFFFFF) : UINT64_C(0x7FFFFFFFFFFFFFFF);
			return ((uint64)value.real & mask) ||
				(value.type.IsComplex() && ((uint64)value.imaginary & mask));
		}

		double DecodeComponent(stdsint bits, const FrontendCType& type,
			const FrontendCTargetInfo& target) {
			if (type.IsInteger()) {
				frontend_c_detail::NumericConstant integer;
				integer.type = type;
				integer.bits = (uint64)bits;
				return type.is_signed ?
					(double)frontend_c_detail::SignedConstantValue(integer, target) : (double)integer.bits;
			}
			if (type.scalar_kind == FrontendCScalarKind::Float) {
				union { uint32 bits; float value; } decoded;
				decoded.bits = (uint32)bits;
				return decoded.value;
			}
			union { uint64 bits; double value; } decoded;
			decoded.bits = (uint64)bits;
			return decoded.value;
		}

		stdsint EncodeComponent(double value, FrontendCScalarKind kind) {
			if (kind == FrontendCScalarKind::Float) {
				union { float value; uint32 bits; } encoded;
				encoded.value = (float)value;
				return (stdsint)encoded.bits;
			}
			union { double value; uint64 bits; } encoded;
			encoded.value = value;
			return (stdsint)encoded.bits;
		}

		bool ConvertComponent(stdsint& low, stdsint& high,
			const FrontendCType& source, const FrontendCType& destination,
			const FrontendCTargetInfo& target) {
			if (source.scalar_kind == destination.scalar_kind && !source.IsInteger()) return true;
			if (destination.IsInteger()) {
				if (source.scalar_kind == FrontendCScalarKind::LongDouble) return false;
				frontend_c_detail::NumericConstant number;
				number.type = source;
				number.bits = (uint64)low;
				if (!frontend_c_detail::ConvertNumericConstant(number, destination, target)) return false;
				low = (stdsint)number.bits;
				high = 0;
				return true;
			}
			if (source.scalar_kind == FrontendCScalarKind::LongDouble) return false;
			if (destination.scalar_kind != FrontendCScalarKind::LongDouble) {
				low = EncodeComponent(DecodeComponent(low, source, target), destination.scalar_kind);
				high = 0;
				return true;
			}
			// Widen finite binary32/binary64 and integer constants without host long double.
			uint64 significand;
			int exponent = 0;
			bool negative;
			if (source.IsInteger()) {
				frontend_c_detail::NumericConstant number;
				number.type = source;
				number.bits = (uint64)low;
				int64 signed_value = frontend_c_detail::SignedConstantValue(number, target);
				negative = source.is_signed && signed_value < 0;
				significand = negative ? uint64(0) - (uint64)signed_value :
					source.is_signed ? (uint64)signed_value : number.bits;
			}
			else {
				unsigned fraction = source.scalar_kind == FrontendCScalarKind::Float ? 23 : 52;
				unsigned exponent_bits = fraction == 23 ? 8 : 11;
				uint64 raw = (uint64)low;
				negative = (raw >> (fraction + exponent_bits)) != 0;
				uint64 field = (raw >> fraction) & ((uint64(1) << exponent_bits) - 1);
				significand = raw & ((uint64(1) << fraction) - 1);
				if (field == (uint64(1) << exponent_bits) - 1) {
					high = (stdsint)((uint64(negative) << 63) | UINT64_C(0x7FFF000000000000) |
						(significand ? UINT64_C(0x800000000000) : 0));
					low = 0;
					return true;
				}
				exponent = (field ? (int)field : 1) - (fraction == 23 ? 127 : 1023) - (int)fraction;
				if (field) significand |= uint64(1) << fraction;
			}
			low = 0;
			high = (stdsint)(uint64(negative) << 63);
			if (!significand) return true;
			unsigned leading = 0;
			for (uint64 remaining = significand; remaining >>= 1;) leading++;
			unsigned shift = 112 - leading;
			uint64 fraction_high;
			if (shift >= 64) fraction_high = significand << (shift - 64);
			else {
				low = (stdsint)(significand << shift);
				fraction_high = significand >> (64 - shift);
			}
			high = (stdsint)((uint64)high | ((uint64)(exponent + leading + 16383) << 48) |
				(fraction_high & UINT64_C(0xFFFFFFFFFFFF)));
			return true;
		}

		void NegateComponent(stdsint& low, stdsint& high, FrontendCScalarKind kind) {
			if (kind == FrontendCScalarKind::LongDouble)
				high ^= (stdsint)UINT64_C(0x8000000000000000);
			else low ^= kind == FrontendCScalarKind::Float ?
				(stdsint)UINT32_C(0x80000000) : (stdsint)UINT64_C(0x8000000000000000);
		}

		class ComplexConstantEvaluator {
			const FrontendCTargetInfo& target;
			const FrontendCTypeInfo& types;

			void Arguments(const uni::Nnode* node, uni::Vector<const uni::Nnode*>& arguments) {
				if (node && node->addr && !StrCompare(node->addr, "OP@COMMA")) {
					for (const uni::Nnode* child = node->subf; child; child = child->next)
						Arguments(child, arguments);
				}
				else if (node) arguments.Append(node);
			}

		public:
			ComplexConstantEvaluator(const FrontendCTargetInfo& target_info,
				const FrontendCTypeInfo& semantic_types) : target(target_info), types(semantic_types) {}

			bool Evaluate(const uni::Nnode* node, ComplexConstant& value) {
				if (!node) return false;
				frontend_c_detail::NumericConstant numeric;
				if (frontend_c_detail::EvaluateNumericConstant(node, target, types, numeric, nullptr, false)) {
					value.type = numeric.type;
					value.real = (stdsint)numeric.bits;
					return true;
				}
				if (node->type == tok_number) {
					if (!ParseLongDoubleLiteral(node->addr, value.real, value.real_high)) return false;
					value.type.scalar_kind = FrontendCScalarKind::LongDouble;
					return true;
				}
				if (node->type != tok_func) return false;
				if (!node->addr) return node->subf && !node->subf->next && Evaluate(node->subf, value);
				if (IsComplexBuiltin(node->addr)) {
					uni::Vector<const uni::Nnode*> arguments;
					for (const uni::Nnode* child = node->subf; child; child = child->next)
						Arguments(child, arguments);
					bool construct = !StrCompare(node->addr, "__builtin_complex");
					if (arguments.Count() != (construct ? 2u : 1u) || !Evaluate(arguments[0], value))
						return false;
					if (!construct) {
						if (!value.type.IsComplex() && !value.type.IsFloating()) return false;
						if (!StrCompare(node->addr, "__builtin_cimag")) {
							value.real = value.imaginary;
							value.real_high = value.imaginary_high;
						}
						value.type = value.type.RealType();
						value.imaginary = value.imaginary_high = 0;
						return true;
					}
					ComplexConstant imaginary;
					if (!Evaluate(arguments[1], imaginary) || !value.type.IsFloating() ||
						!imaginary.type.IsFloating() || value.type.scalar_kind != imaginary.type.scalar_kind)
						return false;
					value.type.is_complex = true;
					value.imaginary = imaginary.real;
					value.imaginary_high = imaginary.real_high;
					return true;
				}
				const uni::Nnode* left_node = node->subf;
				const uni::Nnode* right_node = left_node ? left_node->next : nullptr;
				if (!left_node) return false;
				if (!StrCompare(node->addr, "OP@CAST")) {
					const FrontendCType* destination = types.Find(node);
					return !right_node && destination && destination->IsArithmetic() &&
						Evaluate(left_node, value) && ConvertComplexConstant(value, *destination, target);
				}
				ComplexConstant left, right;
				if (!Evaluate(left_node, left)) return false;
				if (!right_node) {
					value = left;
					if (!StrCompare(node->addr, "OP@LOGNOT")) {
						value = ComplexConstant();
						value.real = !ConstantIsTrue(left);
						return true;
					}
					if (!left.type.IsComplex() && !left.type.IsFloating()) return false;
					if (!StrCompare(node->addr, "OP@PREPOSI")) return true;
					if (StrCompare(node->addr, "OP@PRENEGA")) return false;
					NegateComponent(value.real, value.real_high, value.type.scalar_kind);
					if (value.type.IsComplex())
						NegateComponent(value.imaginary, value.imaginary_high, value.type.scalar_kind);
					return true;
				}
				if (!StrCompare(node->addr, "OP@TERNAR")) {
					const uni::Nnode* otherwise = right_node->next;
					ComplexConstant alternative;
					if (!otherwise || otherwise->next || !Evaluate(right_node, right) ||
						!Evaluate(otherwise, alternative)) return false;
					FrontendCType result = frontend_c_detail::CommonArithmeticType(right.type, alternative.type, target);
					value = ConstantIsTrue(left) ? right : alternative;
					return ConvertComplexConstant(value, result, target);
				}
				if (right_node->next || !Evaluate(right_node, right)) return false;
				bool add = !StrCompare(node->addr, "OP@ARIADD");
				bool subtract = !StrCompare(node->addr, "OP@ARISUB");
				bool multiply = !StrCompare(node->addr, "OP@ARIMUL");
				bool divide = !StrCompare(node->addr, "OP@ARIDIV");
				if (!(add || subtract || multiply || divide)) return false;
				bool left_complex = left.type.IsComplex(), right_complex = right.type.IsComplex();
				if ((multiply && left_complex && right_complex) || (divide && right_complex)) return false;
				FrontendCType result = frontend_c_detail::CommonArithmeticType(left.type, right.type, target);
				if (!ConvertComplexConstant(left, result, target) ||
					!ConvertComplexConstant(right, result, target) ||
					result.scalar_kind == FrontendCScalarKind::LongDouble) return false;
				double a = DecodeComponent(left.real, result.RealType(), target);
				double b = DecodeComponent(left.imaginary, result.RealType(), target);
				double c = DecodeComponent(right.real, result.RealType(), target);
				double d = DecodeComponent(right.imaginary, result.RealType(), target);
				value.type = result;
				value.real = EncodeComponent(add ? a + c : subtract ? a - c :
					multiply ? a * c : a / c, result.scalar_kind);
				if (add || subtract) {
					if (left_complex && right_complex)
						value.imaginary = EncodeComponent(add ? b + d : b - d, result.scalar_kind);
					else if (left_complex) value.imaginary = left.imaginary;
					else if (right_complex) {
						value.imaginary = right.imaginary;
						if (subtract) NegateComponent(value.imaginary, value.imaginary_high, result.scalar_kind);
					}
				}
				else value.imaginary = EncodeComponent(left_complex ?
					(multiply ? b * c : b / c) : a * d, result.scalar_kind);
				return true;
			}
		};
	}

	bool ConvertComplexConstant(ComplexConstant& value, const FrontendCType& destination,
		const FrontendCTargetInfo& target) {
		if (destination.IsInteger() && destination.integer_rank == FrontendCIntegerRank::Bool) {
			bool truth = ConstantIsTrue(value);
			value = ComplexConstant();
			value.type = destination;
			value.real = truth;
			return true;
		}
		FrontendCType source_component = value.type.RealType();
		FrontendCType component = destination.RealType();
		bool source_complex = value.type.IsComplex();
		if (!ConvertComponent(value.real, value.real_high, source_component, component, target)) return false;
		if (destination.IsComplex() && source_complex) {
			if (!ConvertComponent(value.imaginary, value.imaginary_high,
				source_component, component, target)) return false;
		}
		else value.imaginary = value.imaginary_high = 0;
		value.type = destination;
		value.type.RemoveTopLevelQualifier();
		return true;
	}

	bool EvaluateComplexConstant(const uni::Nnode* node,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		ComplexConstant& value) {
		ComplexConstantEvaluator evaluator(target, type_info);
		value = ComplexConstant();
		return evaluator.Evaluate(node, value);
	}
}
