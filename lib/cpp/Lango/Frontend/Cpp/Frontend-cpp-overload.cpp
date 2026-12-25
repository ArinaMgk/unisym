// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Function Overload Resolution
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

namespace {

	struct CandidateRank {
		stduint symbol_index = 0;
		bool is_template = false;
		bool is_variadic = false;
		int receiver_rank = -1; // Static functions have no implicit object conversion.
		uni::Vector<stduint> arguments;
	};

	bool RemoveTopLevelCV(Type& type) {
		type.RemoveTopLevelCV();
		return true;
	}

	int ConversionRank(const Value& argument, const Type& destination,
		const FrontendCTargetInfo& target) {
		Type source = argument.type;
		if (destination.IsReference()) {
			if (!argument.is_lvalue) return -1;
			Type referred;
			if (!destination.RemoveReference(referred)) return -1;
			bool source_const = source.IsConst();
			bool target_const = referred.IsConst();
			if (argument.is_temporary && (!target_const || referred.IsVolatile())) return -1;
			if (source_const && !target_const) return -1;
			bool source_volatile = source.IsVolatile(), target_volatile = referred.IsVolatile();
			if (source_volatile && !target_volatile) return -1;
			RemoveTopLevelCV(source);
			RemoveTopLevelCV(referred);
			return source.IsSame(referred) ?
				(target_const == source_const && target_volatile == source_volatile ? 0 : 1) : -1;
		}
		if (source.IsArray()) {
			Type element;
			if (!source.RemoveArray(element) || !element.AddPointer()) return -1;
			source = element;
		}
		else if (source.IsFunction() && !source.AddPointer()) return -1;
		RemoveTopLevelCV(source);
		if (source.IsSame(destination)) return 0;
		if (source.IsInteger() && !source.scoped_enum && source.bit_field_width) {
			Type promoted = Type::FromCArithmeticType(frontend_c_detail::PromoteIntegerType(source.CArithmeticType(), target));
			if (promoted.IsSame(destination)) return 1;
		}
		if (destination.kind == TypeKind::Enum && destination.IsInteger()) return -1;
		if (argument.is_null_pointer_constant && destination.IsPointer()) return 2;
		if (source.IsPointer() && destination.IsPointer() &&
			source.CanConvertPointerTo(destination)) return 2;
		if (source.IsPointer() && destination.kind == TypeKind::Bool &&
			!destination.layers.Count()) return 2;
		if (!source.IsArithmetic() || !destination.IsArithmetic()) return -1;
		if (source.kind == TypeKind::Enum && destination.kind == TypeKind::Int &&
			source.integer_rank == destination.integer_rank && source.is_unsigned == destination.is_unsigned) return 1;
		if (source.IsInteger() && destination.IsInteger() &&
			destination.kind == TypeKind::Int &&
			destination.integer_rank == IntegerRank::Int &&
			(source.kind == TypeKind::Bool || source.integer_rank == IntegerRank::Char ||
				source.integer_rank == IntegerRank::Short)) return 1;
		if (source.kind == TypeKind::Float && destination.kind == TypeKind::Double)
			return 1;
		return 2;
	}

	bool BetterRank(const CandidateRank& left, const CandidateRank& right,
		bool& equivalent) {
		bool left_better = false, right_better = false;
		if (left.receiver_rank >= 0 && right.receiver_rank >= 0) {
			left_better = left.receiver_rank < right.receiver_rank;
			right_better = left.receiver_rank > right.receiver_rank;
		}
		if (left.arguments.Count() != right.arguments.Count()) return false;
		for (stduint index = 0; index < left.arguments.Count(); index++) {
		if (left.arguments.begin()[index] < right.arguments.begin()[index]) left_better = true;
		else if (left.arguments.begin()[index] > right.arguments.begin()[index]) right_better = true;
		}
		equivalent = !left_better && !right_better;
		if (equivalent) {
			if (left.is_template != right.is_template) return !left.is_template;
			if (left.is_variadic != right.is_variadic) return !left.is_variadic;
		}
		return left_better && !right_better;
	}

}

bool Parser::SelectFunctionOverload(const uni::Vector<stduint>& candidates,
	const uni::Vector<Value>& arguments, stduint& selected, bool namespace_only,
	const Type* receiver_type) {
	uni::Vector<CandidateRank> viable;
	for (stduint candidate_index : candidates) {
		if (candidate_index >= symbols.Count())
			return Error("invalid function overload candidate", DiagnosticStage::Semantic);
		const FunctionSymbol& symbol = symbols.begin()[candidate_index];
		const FunctionType* signature = FunctionSignature(symbol.type);
		if (!signature || (arguments.Count() < signature->parameter_types.Count() &&
			!HasDefaultArguments(candidate_index, arguments.Count(), namespace_only)) ||
			(!signature->is_variadic && arguments.Count() > signature->parameter_types.Count()))
			continue;
		CandidateRank rank;
		rank.symbol_index = candidate_index;
		rank.is_template = symbol.is_template_instance;
		rank.is_variadic = signature->is_variadic;
		// C++17 [over.match.funcs]: include the implicit object's qualification conversion.
		if (symbol.owner_record_id && !symbol.is_static_member &&
			symbol.function_kind != FunctionKind::Constructor) {
			if (!receiver_type ||
				(receiver_type->record_id != symbol.owner_record_id &&
					!IsDerivedFrom(receiver_type->record_id, symbol.owner_record_id)) ||
				receiver_type->IsVolatile() || (receiver_type->IsConst() && !signature->is_const_member)) continue;
			rank.receiver_rank = receiver_type->record_id == symbol.owner_record_id ?
				(signature->is_const_member == receiver_type->IsConst() ? 0 : 1) : 2;
		}
		bool possible = true;
		for (stduint index = 0; index < arguments.Count(); index++) {
			int conversion = index < signature->parameter_types.Count() ?
				ConversionRank(arguments.begin()[index],
					signature->parameter_types.begin()[index], data_layout) : 8;
			if (conversion < 0 && index < signature->parameter_types.Count()) {
				const Value& argument = arguments.begin()[index];
				const Type& parameter = signature->parameter_types.begin()[index];
				Type source_object, target_object;
				bool derived_conversion = false;
				if (parameter.IsReference() && argument.is_lvalue && argument.type.IsRecord() &&
					parameter.RemoveReference(target_object)) {
					source_object = argument.type;
					derived_conversion = source_object.IsRecord() && target_object.IsRecord() &&
						IsDerivedFrom(source_object.record_id, target_object.record_id) &&
						(!source_object.IsConst() || target_object.IsConst()) &&
						(!source_object.IsVolatile() || target_object.IsVolatile());
				}
				else if (argument.type.IsPointer() && parameter.IsPointer() &&
					argument.type.RemovePointer(source_object) && parameter.RemovePointer(target_object))
					derived_conversion = source_object.IsRecord() && target_object.IsRecord() &&
						IsDerivedFrom(source_object.record_id, target_object.record_id) &&
						(!source_object.IsConst() || target_object.IsConst()) &&
						(!source_object.IsVolatile() || target_object.IsVolatile());
				if (derived_conversion) conversion = 2;
			}
			if (conversion < 0) {
				possible = false;
				break;
			}
			if (!rank.arguments.Append((stduint)conversion))
				return Error("not enough memory while ranking function overloads",
					DiagnosticStage::Semantic);
		}
		if (possible && !viable.Append(rank))
			return Error("not enough memory while collecting function overloads",
				DiagnosticStage::Semantic);
	}
	if (!viable.Count())
		return Error("no matching function overload", DiagnosticStage::Semantic);
	stduint best_count = 0;
	selected = 0;
	for (stduint left = 0; left < viable.Count(); left++) {
		bool dominated = false;
		for (stduint right = 0; right < viable.Count(); right++) {
			if (left == right) continue;
			bool equivalent = false;
			if (BetterRank(viable.begin()[right], viable.begin()[left], equivalent)) {
				dominated = true;
				break;
			}
		}
		if (!dominated) {
			selected = viable.begin()[left].symbol_index;
			best_count++;
		}
	}
	if (best_count != 1) return Error("ambiguous function call", DiagnosticStage::Semantic);
	// C++17 [dcl.fct.def.delete]: deleted candidates are checked after overload resolution.
	return !symbols[selected].is_deleted || Error("use of deleted function", DiagnosticStage::Semantic);
}

}
