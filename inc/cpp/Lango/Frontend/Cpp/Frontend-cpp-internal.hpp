// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Internals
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

#ifndef UNISYM_LANGO_FRONTEND_CPP_INTERNAL_HPP
#define UNISYM_LANGO_FRONTEND_CPP_INTERNAL_HPP

#include "../Frontend-cpp.hpp"
#include "../C/Frontend-c-preprocessor.hpp"

namespace uni::lango::frontend_cpp_internal {

enum class TypeKind {
	Void, // No object value.
	Bool, // Boolean value, distinct from every integer spelling.
	Int, // Integer identity is retained by rank, signedness, and plain_char.
	Float, // Target binary32 floating-point type.
	Double, // Target binary64 floating-point type.
	LongDouble, // Target binary128 floating-point type, independent of the host ABI.
	AutoReturn, // Placeholder for return deduction or an initialized namespace-scope object.
	Enum, // Distinct enumeration identity with an integer storage type.
	TemplateParameter, // Dependent type used only in a function template pattern.
	Record, // A class, structure, or union identified by record_id.
	VaList // Opaque variadic cursor; storage and IR operations are shared with the C frontend.
};

enum class IntegerRank {
	Char, // char, signed char, or unsigned char.
	Short, // short int.
	Int, // int.
	Long, // long int, including on data models where it has int's width.
	LongLong // long long int.
};

enum class RecordKind {
	Structure, // Sequential members; public access by default.
	Class, // Sequential members; private access by default.
	Union // Overlapping members; public access by default.
};

enum class MemberAccess {
	Public, // Accessible from an ordinary expression.
	Protected, // Reserved for class and derived-class access.
	Private // Reserved for access from the declaring class.
};

enum class LanguageLinkage {
	Cpp, // C++ language linkage and the frontend's C++ name encoding.
	C // C language linkage and an unmangled external name.
};

enum class FunctionKind {
	Ordinary, // A free function or an ordinary member function.
	Constructor, // Initializes an existing complete object through its implicit this parameter.
	Destructor // Finalizes an existing complete object through its implicit this parameter.
};

enum class TypeLayerKind {
	Pointer, // One pointer indirection, from the declared object toward its base type.
	Array, // One array dimension; zero is an unspecified parameter bound.
	Function, // A function returning the type formed by its inner layers.
	LValueReference // An alias to an object; an inner reference layer may be a function's return type.
};

enum class CastKind {
	Static, // Explicit standard conversions without removing cv-qualification.
	Const, // Change cv-qualification while preserving the underlying type.
	Reinterpret, // Reinterpret an address or reference; excluded from core constant expressions.
	Dynamic // Checked class conversion; identity needs no runtime type information.
};

enum class OperatorKind {
	None, // An ordinary identifier or constructor name.
	Subscript, // C++17 non-static member operator[].
	Add, // Unary positive or binary addition, distinguished by parameter count.
	Subtract, // Unary negative or binary subtraction.
	Multiply, // Unary indirection or binary multiplication.
	LogicalNot, // Unary logical negation; its declared result type is preserved.
	Complement, // Unary bitwise complement.
	Divide, // Binary division.
	Remainder, // Binary remainder.
	BitAnd, // Binary bitwise AND; unary address-of is a separate feature.
	BitOr, // Binary bitwise OR.
	BitXor, // Binary bitwise XOR.
	ShiftLeft, // Binary left shift.
	ShiftRight, // Binary right shift.
	Equal, // Binary equality.
	NotEqual, // Binary inequality.
	Less, // Binary less-than comparison.
	LessEqual, // Binary less-than-or-equal comparison.
	Greater, // Binary greater-than comparison.
	GreaterEqual // Binary greater-than-or-equal comparison.
};

struct TypeLayer {
	TypeLayerKind kind = TypeLayerKind::Pointer;
	bool is_const = false;
	bool is_volatile = false;
	stduint array_count = 0;
	stduint function_type_id = 0; // One-based canonical parameter signature in Parser::function_types.
};

struct Type {
	TypeKind kind = TypeKind::Int;
	IntegerRank integer_rank = IntegerRank::Int;
	bool is_unsigned = false;
	bool plain_char = false; // char remains distinct from signed char and unsigned char.
	stduint record_id = 0; // One-based identity in Parser::records.
	stduint enum_id = 0; // One-based identity in Parser::enums.
	bool scoped_enum = false; // Scoped enumerations have no implicit arithmetic conversion.
	stduint template_parameter_id = 0; // One-based identity in the active function template.
	stduint deduction_template_id = 0; // An object declaration awaiting class template argument deduction.
	bool is_pack_expansion = false; // A function parameter pattern ending in an ellipsis.
	bool is_const = false;
	bool is_volatile = false;
	uni::Vector<TypeLayer> layers; // Derived layers are stored from the base type outward.
	unsigned bit_field_width = 0; // Expression-only integer promotion width; excluded from type identity.

	bool IsVoid() const { return !layers.Count() && kind == TypeKind::Void; }
	bool IsVaList() const { return !layers.Count() && kind == TypeKind::VaList; }
	bool IsInteger() const {
		return !layers.Count() && (kind == TypeKind::Bool || kind == TypeKind::Int || kind == TypeKind::Enum);
	}
	bool IsFloating() const {
		return !layers.Count() && (kind == TypeKind::Float || kind == TypeKind::Double ||
			kind == TypeKind::LongDouble);
	}
	bool IsArithmetic() const { return (IsInteger() && !scoped_enum) || IsFloating(); }
	bool IsPointer() const {
		return layers.Count() && layers.begin()[layers.Count() - 1].kind ==
			TypeLayerKind::Pointer;
	}
	bool IsArray() const {
		return layers.Count() && layers.begin()[layers.Count() - 1].kind ==
			TypeLayerKind::Array;
	}
	bool IsFunction() const {
		return layers.Count() && layers.begin()[layers.Count() - 1].kind ==
			TypeLayerKind::Function;
	}
	bool IsRecord() const {
		return !layers.Count() && kind == TypeKind::Record && record_id;
	}
	bool IsReference() const {
		return layers.Count() && layers.begin()[layers.Count() - 1].kind ==
			TypeLayerKind::LValueReference;
	}
	bool IsSame(const Type& other) const {
		return kind == other.kind && record_id == other.record_id && enum_id == other.enum_id &&
			template_parameter_id == other.template_parameter_id &&
			deduction_template_id == other.deduction_template_id && is_pack_expansion == other.is_pack_expansion &&
			(kind != TypeKind::Int || (integer_rank == other.integer_rank &&
				is_unsigned == other.is_unsigned && plain_char == other.plain_char)) &&
			is_const == other.is_const && is_volatile == other.is_volatile &&
			layers.Count() == other.layers.Count() &&
			LayersMatch(other);
	}
	// C++17 [dcl.typedef]: cv-qualification applies to the aliased type, not its spelling.
	bool IsConst() const {
		for (stduint index = layers.Count(); index; index--)
			if (layers.begin()[index - 1].kind != TypeLayerKind::Array)
				return layers.begin()[index - 1].is_const;
		return is_const;
	}
	void AddConst() {
		if (IsReference()) return;
		for (stduint index = layers.Count(); index; index--)
			if (layers[index - 1].kind != TypeLayerKind::Array) {
				if (layers[index - 1].kind != TypeLayerKind::Function)
					layers[index - 1].is_const = true;
				return;
			}
		is_const = true;
	}
	bool IsVolatile() const {
		for (stduint index = layers.Count(); index; index--)
			if (layers.begin()[index - 1].kind != TypeLayerKind::Array)
				return layers.begin()[index - 1].is_volatile;
		return is_volatile;
	}
	void AddVolatile() {
		if (IsReference()) return;
		for (stduint index = layers.Count(); index; index--)
			if (layers[index - 1].kind != TypeLayerKind::Array) {
				if (layers[index - 1].kind != TypeLayerKind::Function)
					layers[index - 1].is_volatile = true;
				return;
			}
		is_volatile = true;
	}
	void RemoveTopLevelCV() {
		for (stduint index = layers.Count(); index; index--)
			if (layers[index - 1].kind != TypeLayerKind::Array) {
				layers[index - 1].is_const = layers[index - 1].is_volatile = false;
				return;
			}
		is_const = is_volatile = false;
	}
	// Adapt builtin storage and arithmetic identity; C++ declarations and qualifiers stay here.
	FrontendCType CArithmeticType() const;
	static Type FromCArithmeticType(const FrontendCType& type);
	bool CanConvertPointerTo(const Type& destination) const;
	bool LayersMatch(const Type& other) const {
		for (stduint index = 0; index < layers.Count(); index++)
			if (layers.begin()[index].kind != other.layers.begin()[index].kind ||
				layers.begin()[index].is_const != other.layers.begin()[index].is_const ||
				layers.begin()[index].is_volatile != other.layers.begin()[index].is_volatile ||
				layers.begin()[index].array_count != other.layers.begin()[index].array_count ||
				layers.begin()[index].function_type_id != other.layers.begin()[index].function_type_id)
				return false;
		return true;
	}
	bool AddPointer(bool pointer_const = false) {
		TypeLayer layer;
		layer.kind = TypeLayerKind::Pointer;
		layer.is_const = pointer_const;
		return layers.Append(layer);
	}
	bool AddArray(stduint count) {
		TypeLayer layer;
		layer.kind = TypeLayerKind::Array;
		layer.array_count = count;
		return layers.Append(layer);
	}
	bool RemovePointer(Type& result) const {
		if (!IsPointer()) return false;
		result = *this;
		result.layers.Remove(result.layers.Count() - 1);
		return true;
	}
	bool RemoveArray(Type& result) const {
		if (!IsArray()) return false;
		result = *this;
		result.layers.Remove(result.layers.Count() - 1);
		return true;
	}
	bool RemoveFunction(Type& result) const {
		if (!IsFunction()) return false;
		result = *this;
		result.layers.Remove(result.layers.Count() - 1);
		return true;
	}
	bool RemoveReference(Type& result) const {
		if (!IsReference()) return false;
		result = *this;
		result.layers.Remove(result.layers.Count() - 1);
		return true;
	}
};

struct FunctionType {
	uni::Vector<Type> parameter_types; // Adjusted parameter types without top-level cv-qualification.
	bool is_variadic = false;
	bool is_const_member = false; // Trailing const qualifies the implicit object, not the return type.
};

struct DeclaratorLayer {
	TypeLayer type;
	uni::Vector<uni::String> parameter_names;
	uni::Vector<Type> parameter_types; // Preserve parameter-object qualifiers for definitions.
	uni::Vector<stduint> parameter_defaults; // One-based declaration-owned expressions, never part of FunctionType.
};

struct DeclarationSpecifiers {
	bool is_static = false;
	bool is_extern = false;
	bool explicit_language_linkage = false; // A surrounding language-linkage specification constrains redeclarations.
	bool is_inline = false;
	bool is_constexpr = false;
	bool is_deleted = false; // A deleted definition must be the function's first declaration.
	bool is_virtual = false; // A member function participates in the class virtual interface.
	bool is_override = false; // The member must override a virtual function from a base class.
	bool is_final = false; // The member cannot be overridden by a derived class.
	bool is_pure_virtual = false; // The member declares a pure virtual function with '= 0'.
	bool is_packed = false;
	stduint alignment = 0; // Explicit object or record alignment, in target bytes.
};

struct ConstantValue {
	uint64 bits = 0;
	uint64 high_bits = 0; // Upper word of a target binary128 value.
	uni::String symbol; // Static addresses remain symbols, never host addresses.
	stdsint addend = 0;
	stduint pointer_subobject = 0; // Stable subobject identity within a symbolic pointer's target layout.
	stduint aggregate_id = 0; // One-based immutable value in Parser::constant_aggregates.
	bool available = false; // A checked constant, not merely a const-qualified object.
	bool requires_static_folding = false; // Reinterpretation may form static data without being a core constant expression.
};

struct EnumSymbol {
	uni::String name;
	stduint namespace_id = 0;
	Type type;
	bool fixed_underlying = false;
	bool defined = false;
};

struct EnumeratorSymbol {
	uni::String name;
	Type type;
	uint64 bits = 0;
	stduint enum_id = 0;
	stduint namespace_id = 0;
	stduint scope_depth = 0;
	stduint declaration_token = 0;
	bool active = true; // Block constants leave lookup without invalidating analyzed type identities.
};

struct ConstantSubobject {
	Type type;
	stduint parent = stduint(-1);
	stduint index = 0; // Member ordinal or array element index within parent.
	stduint offset = 0; // Byte offset from the complete object.
	unsigned bit_offset = 0; // Starting bit within the first byte of a bit-field.
	stduint active_member = stduint(-1); // Union member ordinal; -1 means no active member.
	bool initialized = false;
	ConstantValue value;
};

struct ConstantAggregate {
	uni::Vector<ConstantSubobject> subobjects; // Preorder layout, including inactive union alternatives.
};

struct ConstantFailure {
	const char* message = nullptr;
	stduint source_token = 0;
	bool internal = false; // Allocation failures must not become optional-folding failures.
};

struct Declarator {
	Type type;
	uni::String name;
	OperatorKind operator_kind = OperatorKind::None;
	stduint owner_record_id = 0; // Explicit class qualifier on an out-of-class member definition.
	DeclarationSpecifiers specifiers;
	uni::Vector<uni::String> parameter_names;
	uni::Vector<Type> parameter_types;
	uni::Vector<stduint> parameter_defaults;
	stduint default_binding = 0; // A deferred member body must not register its declaration twice.
	bool has_parameter_list = false; // Only the declared function's own suffix supplies names.
	FunctionKind function_kind = FunctionKind::Ordinary;
};

struct PendingMemberDefinition {
	Declarator declaration;
	stduint record_id = 0;
	stduint body_token = 0; // Constructor initializer list, or ordinary function opening brace.
};

// C++17 [temp.arg]: a type argument and an integral constant have distinct identities.
struct TemplateArgument {
	Type type;
	uint64 bits = 0;
	stduint parameter_id = 0; // A direct value-parameter pattern in a partial specialization.
	bool is_value = false;
	bool is_pack = false;
	uni::Vector<Type> pack_types; // One bound entry per type parameter pack, including an empty pack.

	bool IsSame(const TemplateArgument& other) const {
		if (is_pack != other.is_pack || pack_types.Count() != other.pack_types.Count()) return false;
		for (stduint index = 0; index < pack_types.Count(); index++)
			if (!pack_types.begin()[index].IsSame(other.pack_types.begin()[index])) return false;
		return is_value == other.is_value && parameter_id == other.parameter_id &&
			type.IsSame(other.type) && (!is_value || bits == other.bits);
	}
};

struct TemplateParameterSymbol {
	uni::String name;
	stduint id = 0;
	Type type; // Declared type of an integral or enumeration non-type parameter.
	bool is_value = false;
	bool is_pack = false; // This batch supports trailing type parameter packs.
};

struct FunctionTemplateInstance {
	uni::Vector<TemplateArgument> arguments;
	stduint symbol_index = 0;
	bool analyzed = false;
	bool analyzing = false;
};

struct FunctionTemplateSymbol {
	uni::String source_name;
	stduint namespace_id = 0;
	Declarator declaration;
	stduint body_token = 0;
	stduint visible_symbol_count = 0;
	stduint visible_object_count = 0;
	stduint visible_template_count = 0;
	stduint visible_record_template_count = 0;
	stduint visible_alias_count = 0;
	stduint visible_alias_template_count = 0;
	stduint visible_record_count = 0;
	stduint visible_namespace_count = 0;
	stduint visible_using_count = 0;
	uni::Vector<TemplateParameterSymbol> parameters;
	uni::Vector<FunctionTemplateInstance> instances;
};

struct AliasTemplateSymbol {
	uni::String source_name;
	stduint namespace_id = 0;
	stduint rhs_begin = 0;
	stduint rhs_end = 0;
	stduint declaration_token = 0;
	stduint visible_symbol_count = 0;
	stduint visible_object_count = 0;
	stduint visible_template_count = 0;
	stduint visible_record_template_count = 0;
	stduint visible_alias_count = 0;
	stduint visible_alias_template_count = 0;
	stduint visible_record_count = 0;
	stduint visible_namespace_count = 0;
	stduint visible_using_count = 0;
	bool instantiating = false;
	uni::Vector<TemplateParameterSymbol> parameters;
};

struct DeductionGuideSymbol {
	FunctionTemplateSymbol pattern; // Deduction uses the ordinary function-template parameter rules.
	AliasTemplateSymbol result; // The dependent trailing type is resolved in the declaration's scope.
	stduint target_template_id = 0;
};

struct RecordTemplateInstance {
	uni::Vector<TemplateArgument> arguments;
	stduint record_id = 0;
	stduint specialization_index = 0; // Zero selects the primary definition; otherwise one-based.
	bool complete = false;
	bool instantiating = false;
};

struct RecordTemplateSpecialization {
	uni::Vector<TemplateParameterSymbol> parameters;
	uni::Vector<TemplateArgument> argument_patterns;
	stduint body_token = 0;
	stduint declaration_token = 0;
	stduint visible_symbol_count = 0;
	stduint visible_object_count = 0;
	stduint visible_template_count = 0;
	stduint visible_record_template_count = 0;
	stduint visible_alias_count = 0;
	stduint visible_alias_template_count = 0;
	stduint visible_record_count = 0;
	stduint visible_namespace_count = 0;
	stduint visible_using_count = 0;
};

struct RecordTemplateSymbol {
	uni::String source_name;
	stduint namespace_id = 0;
	RecordKind kind = RecordKind::Structure;
	stduint body_token = 0;
	stduint closing_token = 0;
	stduint visible_symbol_count = 0;
	stduint visible_object_count = 0;
	stduint visible_template_count = 0;
	stduint visible_record_template_count = 0;
	stduint visible_alias_count = 0;
	stduint visible_alias_template_count = 0;
	stduint visible_record_count = 0;
	stduint visible_namespace_count = 0;
	stduint visible_using_count = 0;
	uni::Vector<TemplateParameterSymbol> parameters;
	uni::Vector<RecordTemplateSpecialization> specializations;
	uni::Vector<RecordTemplateInstance> instances;
};

struct RecordMember {
	uni::String name;
	Type type;
	MemberAccess access = MemberAccess::Public;
	stduint offset_bits = 0;
	stduint alignment = 0;
	stduint bit_width = 0; // The declared width includes any C++ excess padding bits.
	bool is_bit_field = false; // An unnamed zero-width member is an allocation barrier.
	bool is_anonymous_record = false; // A real subobject whose data member names are injected into its enclosing record.
};

struct RecordTypeAlias {
	uni::String name;
	Type type;
	MemberAccess access = MemberAccess::Public;
	stduint declaration_token = 0;
};

struct TypeAliasAccess {
	stduint record_id = 0;
	stduint alias_index = 0;
	stduint source_token = 0;
	bool is_record = false;
};

struct RecordBase {
	stduint record_id = 0;
	MemberAccess access = MemberAccess::Public;
	stduint offset_bits = 0;
	bool is_virtual = false;
};

struct RecordSymbol {
	uni::String source_name;
	uni::String ir_name;
	uni::String typedef_name; // C++17 [dcl.typedef]: the first direct, unqualified typedef-name supplies linkage only.
	stduint unnamed_index = 0;
	bool is_unnamed = false; // No injected class name; aliases retain their ordinary lookup rules.
	RecordKind kind = RecordKind::Structure;
	stduint namespace_id = 0;
	stduint size_bits = 0;
	stduint non_virtual_size_bits = 0;
	stduint owner_record_id = 0; // Zero denotes a namespace-owned type.
	MemberAccess access = MemberAccess::Public;
	stduint alignment_bits = 0;
	stduint explicit_alignment = 0;
	bool is_packed = false;
	uni::Vector<RecordMember> members;
	uni::Vector<RecordTypeAlias> type_aliases; // Class-owned names survive function and parameter scope cleanup.
	uni::Vector<uni::String> referenced_aliases; // Unqualified typedef-names used while parsing members.
	uni::Vector<TemplateArgument> template_arguments; // Concrete arguments when this is a class-template instance.
	bool is_template_instance = false;
	bool complete = false;
	bool being_defined = false; // Distinguish a forward declaration from recursive definition.
	bool has_constructor = false;
	bool has_user_provided_constructor = false; // A constructor deleted on its first declaration is not user-provided in C++17.
	bool has_virtual_functions = false;
	bool is_abstract = false;
	bool has_vptr = false;
	stduint vptr_offset_bits = 0;
	uni::String vtable_name;
	uni::Vector<RecordBase> bases;
	uni::Vector<stduint> virtual_functions; // One-based function symbols in virtual-table order.
};

struct ExpressionReference {
	clover::Type type = clover::Type::Void;
	unsigned id = 0; // Function-local semantic value, not a Clover SSA value.
};

enum class SyntaxKind {
	Const, // Integer or null literal.
	FConst, // Floating-point literal represented by target bits.
	Local, // Automatic object declaration.
	Load, // Lvalue-to-rvalue conversion.
	Store, // Initialization or assignment of an object.
	Add, // Integer addition after the usual arithmetic conversions.
	Sub, // Integer subtraction.
	Mul, // Integer multiplication.
	SDiv, // Signed integer division.
	UDiv, // Unsigned integer division.
	SRem, // Signed integer remainder.
	URem, // Unsigned integer remainder.
	And, // Integer bitwise conjunction.
	Xor, // Integer bitwise exclusive disjunction.
	Or, // Integer bitwise disjunction.
	Shl, // Integer left shift after independent operand promotions.
	AShr, // Signed integer right shift.
	LShr, // Unsigned integer right shift.
	FAdd, // Floating-point addition.
	FSub, // Floating-point subtraction.
	FMul, // Floating-point multiplication.
	FDiv, // Floating-point division.
	FNeg, // Floating-point sign inversion.
	ICmp, // Integer or pointer comparison.
	FCmp, // Floating-point comparison.
	Trunc, // Integer narrowing conversion.
	SExt, // Signed integer widening conversion.
	ZExt, // Unsigned integer widening conversion.
	SIToFP, // Signed integer to floating-point conversion.
	UIToFP, // Unsigned integer to floating-point conversion.
	FPToSI, // Floating-point to signed integer conversion.
	FPToUI, // Floating-point to unsigned integer conversion.
	FPExt, // Floating-point widening conversion.
	FPTrunc, // Floating-point narrowing conversion.
	IntToPtr, // Null-pointer conversion.
	PtrToInt, // Explicit pointer-to-integer conversion.
	PtrAdd, // Object-member or array-element addressing.
	PtrDiff, // Element distance; retain object identities until constant evaluation finishes.
	MemberAddr, // Record-member identity, including members at byte offset zero.
	AggregateInit, // Begin aggregate initialization and activate a union's first member.
	RecordCopy, // Trivial copy initialization; source and destination retain separate object identities.
	ObjectInit, // Begin constructor initialization without choosing an active union member.
	FunctionAddr, // Address of an already resolved function declaration.
	GlobalAddr, // Address of an already resolved namespace-scope object.
	VaStart, // Initialize the shared variadic cursor from this function's ABI arguments.
	VaArg, // Read one supported variadic argument and advance the cursor.
	VaEnd, // Finish using the variadic cursor.
	Call, // Call with checked arguments and an optional implicit object argument.
	Ret, // Return statement with its checked result.
	If, // Structured selection; child blocks are not Clover branch targets.
	While, // Pre-test loop with a separately analyzed condition.
	DoWhile, // Post-test loop whose body executes before its first condition.
	For, // Initialization, condition, body and iteration expression.
	Break, // Exit the nearest enclosing loop.
	Continue, // Evaluate the nearest loop's iteration expression or condition.
	Switch, // Integer selection statement with ordered case fallthrough.
	Case, // Constant selection label within the nearest switch.
	Default, // Fallback selection label within the nearest switch.
	ReferenceBind, // Bind a reference without reading its referent; preserve constant-expression eligibility.
	Block // Nested statement or sequenced expression evaluation.
};

struct AnalyzedCallArgument {
	ExpressionReference value;
};

struct AnalyzedNode {
	SyntaxKind kind = SyntaxKind::Const;
	stduint source_token = 0;
	Type source_type; // C++ operation type, retaining qualifiers, rank and declaration identity.
	ConstantValue constant; // Constant-object reads retain their declaration-time value.
	bool is_initialization = false; // Distinguish object initialization from later stores.
	bool is_volatile = false; // Observable scalar memory access, not an atomic operation.
	unsigned bit_offset = 0; // Bit-field position within its first storage byte.
	bool forbidden_constant_cast = false; // Runtime-valid reinterpretation is not a constant expression.
	clover::Type type = clover::Type::Void;
	bool has_object_type = false;
	bool has_result = false;
	ExpressionReference result;
	uni::Vector<ExpressionReference> operands;
	stdsint immediate = 0;
	stdsint immediate_high = 0;
	stduint alignment = 0;
	stduint source_alignment = 0; // Source memory alignment for a record copy.
	stduint member_index = 0;
	uni::String name;
	uni::String callee;
	ExpressionReference callee_value;
	bool has_callee_value = false;
	uni::Vector<AnalyzedCallArgument> call_arguments;
	bool is_variadic_call = false;
	stduint fixed_argument_count = 0;
	clover::ICmpPredicate predicate = clover::ICmpPredicate::EQ;
	clover::FCmpPredicate float_predicate = clover::FCmpPredicate::EQ;
	stduint then_block = 0;
	stduint else_block = 0;
	stduint init_block = stduint(-1);
	stduint condition_block = stduint(-1);
	stduint body_block = stduint(-1);
	stduint step_block = stduint(-1);
};

struct AnalyzedBlock {
	uni::Vector<AnalyzedNode> nodes;
	bool object_scope = false; // Objects allocated here expire on every exit, including jumps.
	bool temporary_scope = false; // Only materialized temporaries expire at a full-expression boundary.
};

struct LowerSwitchLabel {
	const AnalyzedNode* node = nullptr;
	stduint block = 0;
	bool is_default = false;
};

struct LowerSwitchContext {
	stduint source_block = 0;
	stduint end_block = 0;
	uni::Vector<LowerSwitchLabel> labels;
};

struct AnalyzedParameter {
	uni::String name;
	Type source_type;
	ExpressionReference value;
};

struct AnalyzedFunction {
	stduint symbol_index = 0;
	unsigned value_count = 0;
	uni::Vector<AnalyzedParameter> parameters;
	uni::Vector<AnalyzedBlock> blocks; // Structured statement and expression lists, never a control-flow graph.
};

struct AnalyzedGlobal {
	stdsint initializer = 0;
	stdsint initializer_high = 0;
	uni::String initializer_symbol;
	stdsint initializer_addend = 0;
	uni::Vector<clover::GlobalInitializerFragment> initializer_fragments;
};

struct StaticLocalObject {
	uni::String name;
	Type type;
	stduint alignment = 0;
	stdsint initializer = 0;
	stdsint initializer_high = 0;
	uni::String initializer_symbol;
	stdsint initializer_addend = 0;
	ConstantValue constant;
};

struct Value {
	Type type;
	ConstantValue constant;
	ExpressionReference value;
	uni::Vector<stduint> function_candidates;
	uni::Vector<stduint> template_candidates;
	uni::Vector<TemplateArgument> explicit_template_arguments;
	bool valid = false;
	bool is_lvalue = false;
	bool is_temporary = false; // Address-backed record prvalue, or a subobject of that temporary.
	bool discarded_read = false; // C++17 [expr]/12 permits volatile reads only for designated expression forms.
	unsigned bit_offset = 0; // Meaningful when type.bit_field_width is nonzero.
	bool under_aligned = false; // Known layout violation, unlike a merely conservative memory-access alignment.
	bool pointee_under_aligned = false;
	stduint alignment = 0;
	stduint pointee_alignment = 0;
	bool is_null_pointer_constant = false;
	stduint direct_function = 0; // One-based symbol identity until a function address is needed.
	ExpressionReference method_receiver;
	Type method_receiver_type; // Preserve object qualifiers until member overload resolution.
	bool has_method_receiver = false;
	bool namespace_defaults = false; // Qualified calls cannot inherit a block declaration's defaults.
	stduint initializer_block = stduint(-1); // Deferred argument conversions execute with their own initializer expression.
};

struct Local {
	uni::String name;
	Type type;
	ConstantValue constant;
	bool is_constexpr = false;
	ExpressionReference address;
	stduint alignment = 0;
	stduint function_index = 0; // A block function declaration has no object address.
	stduint default_binding = 0;
	stduint external_object_id = 0; // One-based module object identity for a block-scope extern alias.
};

struct NamespaceSymbol {
	uni::String name;
	stduint parent = 0;
};

struct FunctionSymbol {
	uni::String source_name;
	uni::String linkage_name;
	OperatorKind operator_kind = OperatorKind::None;
	LanguageLinkage language_linkage = LanguageLinkage::Cpp;
	NameMangleStyle name_mangle_style = NameMangleStyle::Itanium;
	Type type;
	FunctionKind function_kind = FunctionKind::Ordinary;
	stduint namespace_id = 0;
	stduint owner_record_id = 0;
	MemberAccess access = MemberAccess::Public;
	stduint module_index = 0;
	bool is_defined = false;
	bool is_deleted = false; // Participate in overload resolution but never emit a Clover function.
	bool is_static = false;
	bool is_static_member = false;
	bool is_inline = false;
	bool is_constexpr = false;
	bool is_virtual = false;
	bool is_pure_virtual = false;
	bool is_override = false;
	bool is_final = false;
	stduint overridden_function = 0; // One-based base function identity, zero when this starts a virtual slot.
	bool has_deduced_auto_return = false;
	bool namespace_visible = true;
	bool is_template_instance = false;
	stduint template_index = 0;
	stduint template_instance_index = 0;
	stduint default_binding = 0; // Namespace or class declaration, independent of block declarations.
};

struct ObjectSymbol {
	uni::String source_name;
	uni::String linkage_name;
	LanguageLinkage language_linkage = LanguageLinkage::Cpp;
	NameMangleStyle name_mangle_style = NameMangleStyle::Itanium;
	Type type;
	stduint alignment = 0;
	stduint namespace_id = 0;
	stduint module_index = 0;
	bool is_defined = false;
	bool is_static = false;
	bool is_constexpr = false;
	bool namespace_visible = true;
	ConstantValue constant;
};

struct QualifiedName {
	uni::String source_name;
	OperatorKind operator_kind = OperatorKind::None;
	stduint namespace_id = 0;
	stduint owner_record_id = 0;
	stduint owner_enum_id = 0;
	bool explicitly_qualified = false;
};

// A typedef or alias-declaration names a type without creating a new type identity.
struct TypeAliasSymbol {
	uni::String name;
	Type type;
	stduint namespace_id = 0;
	stduint scope_depth = 0; // Zero denotes namespace scope; positive depths are active blocks.
	stduint declaration_token = 0;
};

struct ScopeFrame {
	stduint identity = 0; // Stable even when scope depths are reused by later functions.
	stduint local_begin = 0;
	stduint enumerator_begin = 0;
	stduint alias_begin = 0;
	stduint using_begin = 0;
	stduint declaration_begin = 0; // First local checked for conflicts, including a for initializer when required.
	stduint declaration_depth = 0; // Shallowest typedef scope included in the same conflict check.
};

enum class NameKind {
	None, // No visible declaration.
	TypeAlias, // A typedef-name, not an expression value.
	RecordTypeAlias, // A typedef-name owned by NameLookup::owner_record_id.
	Record, // A class, struct or union type name.
	Enumerator, // A named enumeration constant, without object storage.
	Member, // A data member visible while its record is being parsed.
	Local, // A block object or parameter.
	Object, // A namespace-scope object.
	Function, // A namespace-scope function.
	FunctionTemplate, // A namespace-scope function template.
	Namespace, // A namespace used as a qualifier.
	Ambiguous, // Distinct non-function entities found at the same lookup level.
	LookupFailure // Allocation or namespace graph traversal failed.
};

struct NameLookup {
	NameKind kind = NameKind::None;
	stduint index = 0; // Index in the table selected by kind.
	uni::Vector<stduint> function_candidates;
	uni::Vector<stduint> template_candidates;
	stduint owner_record_id = 0; // Class member indices belong to this record, never the namespace alias table.
	uni::Vector<stduint> member_path; // Anonymous subobject indices from the lookup record to the declaring record.
	bool inherited_base = false; // Lookup found the name through a base class, not an anonymous member.
};

struct UsingDirective {
	stduint target_namespace = 0;
	stduint namespace_id = 0;
	stduint scope_depth = 0; // Zero denotes a persistent namespace-scope directive.
	stduint declaration_token = 0;
};

struct DefaultArgument {
	stduint begin = 0;
	stduint end = 0;
	stduint owner_record_id = 0;
	Type parameter_type;
	uni::Vector<Local> declaration_locals; // Parameter names remain visible in unevaluated operands.
	uni::Vector<ScopeFrame> declaration_scopes;
	uni::Vector<stduint> declaration_namespaces;
	AnalyzedFunction expression;
	Value result;
	bool analyzed = false;
	bool analyzing = false;
};

struct DefaultArgumentBinding {
	stduint symbol_index = 0;
	stduint scope_identity = 0;
	uni::Vector<stduint> arguments; // Effective defaults accumulated only within this declaration scope.
};

class Parser {
	friend class ConstantEvaluator;
private:
	FrontendCDiagnostics diagnostics;
	TargetInfo target;
	FrontendCTargetInfo data_layout; // Shared C-compatible ABI sizes, not C syntax or type identity.
	const uni::Vector<frontend_c_preprocessor::Token>& tokens;
	uni::Vector<FunctionSymbol> symbols;
	uni::Vector<DefaultArgument> default_arguments;
	uni::Vector<DefaultArgumentBinding> default_bindings;
	stduint next_scope_identity = 0;
	bool analyzing_default_argument = false;
	bool unevaluated_operand = false;
	uni::Vector<FunctionTemplateSymbol> function_templates;
	uni::Vector<DeductionGuideSymbol> deduction_guides;
	uni::Vector<AliasTemplateSymbol> alias_templates;
	uni::Vector<RecordTemplateSymbol> record_templates;
	uni::Vector<AnalyzedFunction> analyzed_functions;
	uni::Vector<NamespaceSymbol> namespaces;
	uni::Vector<stduint> namespace_stack;
	uni::Vector<ObjectSymbol> objects;
	uni::Vector<AnalyzedGlobal> analyzed_globals;
	uni::Vector<StaticLocalObject> static_locals;
	uni::Vector<ConstantAggregate> constant_aggregates;
	uni::Vector<PendingMemberDefinition> pending_member_definitions;
	uni::Vector<RecordSymbol> records;
	uni::Vector<EnumSymbol> enums;
	uni::Vector<EnumeratorSymbol> enumerators;
	stduint active_enum_id = 0; // Enumerators already declared in the current enum initializer list.
	uni::Vector<Local> locals;
	uni::Vector<TypeAliasSymbol> type_aliases;
	uni::Vector<TypeAliasAccess> type_alias_accesses;
	uni::Vector<UsingDirective> using_directives;
	uni::Vector<FunctionType> function_types;
	uni::Vector<TemplateParameterSymbol> active_template_parameters;
	uni::Vector<TemplateArgument> active_template_arguments;
	uni::Vector<ScopeFrame> scope_begins;
	clover::Module generated;
	stduint position = 0;
	stduint pending_template_closers = 0;
	bool parsing_template_argument = false; // C++17 [temp.names]: a non-nested '>' closes the argument list.
	unsigned next_value = 0;
	unsigned next_static_local = 0;
	unsigned loop_depth = 0; // Function-local semantic context; never inherited by template instances.
	unsigned switch_depth = 0;
	uni::Vector<Type> switch_types;
	stduint current_block = 0;
	AnalyzedFunction function;
	Type current_return_type;
	bool current_function_auto_return = false;
	bool current_auto_return_deduced = false;
	LanguageLinkage current_linkage = LanguageLinkage::Cpp;
	unsigned language_linkage_depth = 0;
	stduint current_method_owner = 0;
	stduint active_method_owner = 0;
	bool active_method_is_static = false;
	stduint active_template_lookup_limit = 0;
	stduint active_record_template_lookup_limit = 0;
	stduint active_symbol_lookup_limit = 0;
	stduint active_object_lookup_limit = 0;
	stduint active_alias_lookup_limit = 0;
	stduint active_alias_template_lookup_limit = 0;
	stduint active_record_lookup_limit = 0;
	stduint active_namespace_lookup_limit = 0;
	stduint active_using_lookup_limit = 0;
	bool restrict_template_lookup = false;
	stduint active_template_instance_symbol = stduint(-1);
	bool analysis_complete = false;
	bool failed = false;
	bool defer_type_alias_access = false; // A qualified function declarator may grant access to its prefix return type.

	void SkipNewlines();
	const frontend_c_preprocessor::Token* Current();
	bool Is(const char* spelling);
	bool Match(const char* spelling);
	bool Require(const char* spelling, const char* message);
	bool ReadIdentifier(uni::String& name, const char* message,
		OperatorKind* operator_kind = nullptr);
	bool MatchScopeResolution();
	bool MatchTemplateClose();
	bool ParseTemplateTypeArguments(uni::Vector<TemplateArgument>& arguments,
		const uni::Vector<TemplateParameterSymbol>* parameters = nullptr);
	bool ParseAliasTemplate(stduint alias_index, const uni::Vector<TemplateArgument>& arguments, Type& type);
	bool ReadQualifiedName(QualifiedName& name, bool allow_operator = false);
	NameLookup LookupQualifiedName(const QualifiedName& name) const;
	NameLookup LookupRecordName(const char* name, stduint record_id) const;
	const Type* AliasType(const NameLookup& found) const;
	bool ResolveTypeAlias(const NameLookup& found, Type& type);
	bool CheckTypeAliasAccess(stduint begin, stduint record_context);
	NameLookup LookupName(const char* name, stduint namespace_id) const;
	NameLookup LookupName(const char* name) const;
	NameLookup LookupDirectName(const char* name, stduint namespace_id,
		bool namespace_only = false) const;
	NameLookup LookupNamespaceName(const char* name, stduint namespace_id,
		bool qualified, bool namespace_only = false) const;
	bool CollectNamespaceNames(const char* name, stduint namespace_id,
		NameLookup& result, uni::Vector<stduint>& visited, bool qualified,
		stduint origin_namespace, stduint lookup_namespace, bool namespace_only) const;
	bool MergeNameLookup(NameLookup& result, const NameLookup& candidate) const;
	bool AddTypeAlias(const uni::String& name, const Type& type, stduint declaration_token,
		stduint record_id = 0, MemberAccess access = MemberAccess::Public);
	bool ParseTypedef(stduint record_id = 0, MemberAccess access = MemberAccess::Public);
	bool ParseUsing(stduint record_id = 0, MemberAccess access = MemberAccess::Public);
	bool Error(const char* message,
		DiagnosticStage stage = DiagnosticStage::Parser);

	stdint FindNamespace(const char* name, stduint parent) const;
	stduint CurrentNamespace() const;
	bool EnterNamespace(const uni::String& name);
	void LeaveNamespace();
	stdint FindFunction(const char* name, stduint namespace_id, bool include_hidden = false) const;
	stdint FindFunction(const char* name) const;
	stdint FindFunctionTemplate(const char* name, stduint namespace_id) const;
	stdint FindRecordTemplate(const char* name, stduint namespace_id) const;
	stdint FindObject(const char* name, stduint namespace_id, bool include_hidden = false) const;
	stdint FindObject(const char* name) const;
	const Local* FindLocal(const char* name) const;
	stdint FindRecord(const char* name, stduint namespace_id, stduint owner_record_id = 0) const;
	stdint FindRecord(const char* name) const;
	bool IsTypeStart();
	bool ParseRecordDefinition(Type& type, const DeclarationSpecifiers* specifiers = nullptr,
		bool defer_unnamed_members = false);
	bool ParseRecordBases(stduint record_id);
	bool FinalizeRecordVirtuals(stduint record_id);
	bool IsDerivedFrom(stduint derived_record_id, stduint base_record_id) const;
	bool CheckObjectMaterialization(const Type& type);
	bool BuildVTableName(stduint record_id, uni::String& name);
	bool InstantiateRecordTemplate(stduint template_index, Type& type);
	bool InstantiateRecordTemplate(stduint template_index,
		const uni::Vector<TemplateArgument>& arguments, Type& type);
	bool MatchRecordTemplatePattern(const RecordTemplateSpecialization& specialization,
		const uni::Vector<TemplateArgument>& arguments, uni::Vector<TemplateArgument>& deduced) const;
	bool IsRecordTemplateMoreSpecialized(const RecordTemplateSpecialization& left,
		const RecordTemplateSpecialization& right, bool& result) const;
	bool ParseRecordMembers(stduint record_id);
	bool ParseConstructor(stduint record_id, MemberAccess access,
		const DeclarationSpecifiers& specifiers, bool out_of_class = false);
	bool ParseDestructor(stduint record_id, MemberAccess access,
		const DeclarationSpecifiers& specifiers, bool out_of_class = false);
	bool ParseOutOfClassDestructor(const DeclarationSpecifiers& specifiers, bool& matched);
	bool DeferMemberDefinition(const Declarator& declaration, stduint record_id);
	bool SkipBalancedGroup();
	bool AnalyzeMemberDefinitions(stduint record_id);
	bool ParseConstructorInitializers(stduint record_id);
	bool ParseConstructorCall(Value& destination, bool list_initialization,
		bool base_subobject = false);
	bool EmitConstructorCall(Value& destination, uni::Vector<Value>& arguments, bool list_initialization);
	bool InitializeVirtualPointer(const Value& destination);
	bool EmitVirtualCallTarget(const ExpressionReference& receiver, const Type& receiver_type,
		stduint function_index, ExpressionReference& call_target);
	bool ParseObjectInitializer(Value& destination, bool zero_initialize = false,
		bool copy_initialization = false);
	bool DefaultInitializeObject(Value& destination);
	bool RequiresConstruction(const Type& type, unsigned depth = 0) const;
	bool EmitRecordCopy(Value source, const Value& destination);
	bool CheckTrivialRecordCopy(const Type& type, unsigned depth = 0);
	bool LayoutRecord(stduint record_id);
	bool CheckAggregateInitialization(const Type& type);
	bool AppendCloverTypeDefinition(stduint record_id);
	bool AppendCloverVTable(stduint record_id);
	bool BuildRecordName(RecordSymbol& record);
	clover::TypeReference CloverObjectType(const Type& type) const;
	stduint TypeSizeBits(const Type& type) const;
	stduint TypeAlignmentBytes(const Type& type) const;
	clover::Type ValueType(const Type& type) const;
	Type ABIType(const Type& type) const;
	bool CheckObjectType(const Type& type);
	bool CanConvertDerivedPointerTo(const Type& source, const Type& destination) const;
	bool EnterScope();
	void LeaveScope();
	bool DeclareLocal(const uni::String& name, const Type& type,
		ExpressionReference& address, stduint alignment = 0);

	AnalyzedBlock& CurrentBlock();
	ExpressionReference NewValue(clover::Type type);
	bool EmitConstant(stdsint immediate, Value& value, const Type& type = Type(),
		stdsint immediate_high = 0);
	bool ParseLiteral(stdsint& immediate, Type& type, stdsint& immediate_high);
	bool EmitLoad(Value& value);
	bool EmitStore(Value source, const Value& destination, bool initializing = false);
	bool LowerMember(Value base, const uni::String& name, Value& result,
		stduint member_index = stduint(-1));
	bool AdjustToBase(Value& object, stduint base_record_id);
	bool LowerPointerMember(Value pointer, const uni::String& name, Value& result);
	bool EmitUnary(char operation, Value operand, Value& result);
	bool EmitBinary(const char* operation, Value left, Value right, Value& result);
	bool EmitIncrement(Value operand, bool increment, bool return_updated, Value& result);
	bool EmitPointerOffset(Value pointer, Value index, bool subtract, Value& result);
	bool EmitComparison(clover::ICmpPredicate predicate,
		Value left, Value right, Value& result);
	bool ToRValue(Value& value);
	bool DiscardValue(Value& value);
	bool EmitCall(Value callee, Value& result);
	bool EmitCall(Value callee, uni::Vector<Value>& arguments, Value& result);
	bool EmitCall(const char* operation, Value receiver, const Value* argument, Value& result);
	bool EmitDelete(Value operand, bool array, Value& result);
	bool AnalyzeDefaultArgument(stduint argument_id);
	bool RegisterDefaultArguments(Declarator& declaration, stduint symbol_index);
	stduint FindDefaultBinding(stduint symbol_index, bool namespace_only = false) const;
	bool HasDefaultArguments(stduint symbol_index, stduint supplied, bool namespace_only = false) const;
	bool EmitDefaultArguments(stduint symbol_index, uni::Vector<Value>& arguments,
		bool namespace_only = false);
	bool SelectFunctionOverload(const uni::Vector<stduint>& candidates,
		const uni::Vector<Value>& arguments, stduint& selected, bool namespace_only = false,
		const Type* receiver_type = nullptr);
	bool ConvertToInt(Value& value);
	bool ConvertInteger(Value& value, const Type& destination);
	bool ConvertIntegers(Value& left, Value& right);
	bool ConvertArithmetic(Value& value, const Type& destination);
	bool ConvertArithmeticOperands(Value& left, Value& right);
	bool ConvertExplicitCast(Value& value, const Type& destination);
	bool ConvertExplicitCast(Value& value, const Type& destination, CastKind kind);
	bool ToCondition(Value& value);

	bool ParsePrimary(Value& value);
	bool ParsePostfix(Value& value);
	bool ParseUnary(Value& value);
	bool ParseSizeof(Value& value);
	bool ParseMultiplicative(Value& value);
	bool ParseAdditive(Value& value);
	bool ParseShift(Value& value);
	bool ParseRelational(Value& value);
	bool ParseEquality(Value& value);
	bool ParseBitwiseAnd(Value& value);
	bool ParseBitwiseXor(Value& value);
	bool ParseBitwiseOr(Value& value);
	bool ParseLogicalAnd(Value& value);
	bool ParseLogicalOr(Value& value);
	bool ParseConditional(Value& value);
	bool ParseAssignment(Value& value);
	bool ParseExpression(Value& value);

	bool ParseType(Type& type, const DeclarationSpecifiers* specifiers = nullptr,
		bool defer_unnamed_members = false);
	bool ParseDeclarationSpecifiers(DeclarationSpecifiers& specifiers);
	bool ApplyConstexprObject(Type& type, const DeclarationSpecifiers& specifiers);
	bool CheckConstantObjectType(const Type& type, unsigned depth = 0);
	bool ParseConstantInitializer(const Type& type, Value& value,
		ConstantValue& constant, bool required, bool array_bound = false,
		bool list_initialization = false, bool infer_type = false, bool bit_field_width = false,
		bool static_initializer = false, bool template_argument = false);
	bool ParseListInitializer(const Type& destination, Value& value,
		ConstantValue& constant, bool require_constant);
	bool CheckListInitialization(Value& source, const Type& destination,
		const ConstantValue& constant);
	bool ParseLocalAggregateInitializer(const Type& type, Value& destination,
		bool zero_initialize = false, const Value* first = nullptr,
		const ConstantValue* first_constant = nullptr, bool opening_consumed = false,
		bool anonymous_elision = false);
	bool ParseConstantAggregateInitializer(Value& destination, ConstantValue& constant,
		const uni::String& symbol = uni::String(), bool copy_initialization = false,
		bool static_initializer = false);
	bool AppendConstantAggregateFragments(const ConstantValue& constant,
		uni::Vector<clover::GlobalInitializerFragment>& fragments);
	bool EvaluateConstantValue(const AnalyzedFunction& source, stduint block,
		ExpressionReference value, ConstantValue& result, ConstantFailure& failure,
		const Type* aggregate_type = nullptr, const uni::String& symbol = uni::String(),
		bool static_initializer = false, bool initialize_aggregate = true);
	bool ParseDeclarator(const Type& base_type, Declarator& declaration,
		bool allow_unnamed = false, unsigned depth = 0, bool allow_initializer = false,
		bool allow_incomplete_array = false);
	bool ParseDeclaratorLayers(uni::Vector<DeclaratorLayer>& layers,
		uni::String& name, stduint& owner_record_id, OperatorKind& operator_kind,
		bool allow_unnamed, unsigned depth = 0,
		bool allow_initializer = false, bool allow_incomplete_array = false);
	stduint InternFunctionType(const FunctionType& signature);
	const FunctionType* FunctionSignature(const Type& type) const;
	bool ConvertForAssignment(Value& source, const Type& destination);
	bool ParseParameters(uni::Vector<uni::String>& names,
		uni::Vector<Type>& types, uni::Vector<stduint>& defaults, bool& is_variadic, unsigned depth);
	bool AddSymbol(const uni::String& name, const Type& type,
		stduint& symbol_index, bool namespace_visible = true,
		const DeclarationSpecifiers& specifiers = DeclarationSpecifiers(),
		FunctionKind function_kind = FunctionKind::Ordinary,
		OperatorKind operator_kind = OperatorKind::None);
	bool AddObject(const uni::String& name, const Type& type,
		stdsint initializer, const uni::String& initializer_symbol,
		stduint& object_index, stdsint initializer_high = 0,
		const DeclarationSpecifiers& specifiers = DeclarationSpecifiers(), bool namespace_visible = true,
		stduint namespace_id = stduint(-1));
	bool BindParameters(const uni::Vector<uni::String>& names,
		const uni::Vector<Type>& types);
	bool ParseFunction(const Declarator& declaration);
	bool ParseFunctionTemplate();
	bool ParseGlobalObject(const Declarator& declaration);
	bool TryTemplateInstance(stduint template_index,
		const uni::Vector<Value>& arguments, const uni::Vector<TemplateArgument>& explicit_arguments,
		stduint& symbol_index, bool& viable);
	bool TryTemplateInstance(const FunctionTemplateSymbol& pattern,
		const uni::Vector<Value>& arguments, const uni::Vector<TemplateArgument>& explicit_arguments,
		uni::Vector<TemplateArgument>& deduced, bool& viable);
	bool SubstituteTemplateType(const Type& pattern,
		const uni::Vector<TemplateArgument>& arguments, Type& result,
		stduint pack_element = stduint(-1)) const;
	bool SubstituteTemplateType(const Declarator& pattern,
		const uni::Vector<TemplateArgument>& arguments, Declarator& result);
	bool AnalyzeTemplateInstance(stduint symbol_index);
	bool BuildTemplateLinkageName(const FunctionTemplateSymbol& function_template,
		const uni::Vector<TemplateArgument>& arguments, const FunctionType& signature,
		uni::String& linkage_name);
	bool ParseNamespace();
	bool ParseExternalDeclaration(bool implicit_extern = false);

	bool ParseDeclaration();
	bool ParseStaticLocal(const uni::String& name, const Type& type,
		const DeclarationSpecifiers& specifiers);
	bool ParseReturn();
	bool ParseIf();
	bool ParseWhile();
	bool ParseDoWhile();
	bool ParseFor();
	bool ParseSwitch();
	bool ParseCase(bool is_default);
	bool ParseBreak();
	bool ParseContinue();
	bool ParseControlledStatement(bool check_parent_declarations = false);
	bool ParseExpressionStatement();
	bool ParseStatement();
	bool ParseBlock(bool create_scope);
	bool LowerBlock(const AnalyzedFunction& source, stduint source_block,
		clover::Function& destination, stduint& destination_block,
		uni::Vector<clover::Value>& lowered_values, unsigned& next_ir_value,
		unsigned depth = 0, stduint break_block = stduint(-1),
		stduint continue_block = stduint(-1));
	uni::Vector<LowerSwitchContext> lower_switch_contexts;

public:
	Parser(const FrontendCDiagnostics& diagnostic_output,
		const TargetInfo& target_information,
		const FrontendCTargetInfo& integer_layout,
		const uni::Vector<frontend_c_preprocessor::Token>& preprocessed_tokens) :
		diagnostics(diagnostic_output), target(target_information),
		data_layout(integer_layout),
		tokens(preprocessed_tokens) {}

	bool ParseTranslationUnit();
	bool Lower();
	clover::Module& Generated() { return generated; }
};

}

#endif
