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
	TemplateParameter, // Dependent type used only in a function template pattern.
	Record // A class, structure, or union identified by record_id.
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

enum class TypeLayerKind {
	Pointer, // One pointer indirection, from the declared object toward its base type.
	Array, // One array dimension; zero is an unspecified parameter bound.
	Function // A function returning the type formed by its inner layers.
};

struct TypeLayer {
	TypeLayerKind kind = TypeLayerKind::Pointer;
	bool is_const = false;
	stduint array_count = 0;
	stduint function_type_id = 0; // One-based canonical parameter signature in Parser::function_types.
};

struct Type {
	TypeKind kind = TypeKind::Int;
	IntegerRank integer_rank = IntegerRank::Int;
	bool is_unsigned = false;
	bool plain_char = false; // char remains distinct from signed char and unsigned char.
	stduint record_id = 0; // One-based identity in Parser::records.
	stduint template_parameter_id = 0; // One-based identity in the active function template.
	bool is_const = false;
	bool is_reference = false; // A C++ lvalue reference to the described type.
	uni::Vector<TypeLayer> layers; // Derived layers are stored from the base type outward.

	bool IsVoid() const { return !layers.Count() && kind == TypeKind::Void; }
	bool IsInteger() const {
		return !layers.Count() && (kind == TypeKind::Bool || kind == TypeKind::Int);
	}
	bool IsFloating() const {
		return !layers.Count() && (kind == TypeKind::Float || kind == TypeKind::Double ||
			kind == TypeKind::LongDouble);
	}
	bool IsArithmetic() const { return IsInteger() || IsFloating(); }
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
	bool IsReference() const { return is_reference; }
	bool IsSame(const Type& other) const {
		return kind == other.kind && record_id == other.record_id &&
			template_parameter_id == other.template_parameter_id &&
			(kind != TypeKind::Int || (integer_rank == other.integer_rank &&
				is_unsigned == other.is_unsigned && plain_char == other.plain_char)) &&
			is_const == other.is_const && is_reference == other.is_reference &&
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
		if (is_reference) return;
		for (stduint index = layers.Count(); index; index--)
			if (layers[index - 1].kind != TypeLayerKind::Array) {
				if (layers[index - 1].kind != TypeLayerKind::Function)
					layers[index - 1].is_const = true;
				return;
			}
		is_const = true;
	}
	// Adapt arithmetic identity only; C++ declarations and qualifiers stay in this frontend.
	FrontendCType CArithmeticType() const;
	static Type FromCArithmeticType(const FrontendCType& type);
	bool CanConvertPointerTo(const Type& destination) const;
	bool LayersMatch(const Type& other) const {
		for (stduint index = 0; index < layers.Count(); index++)
			if (layers.begin()[index].kind != other.layers.begin()[index].kind ||
				layers.begin()[index].is_const != other.layers.begin()[index].is_const ||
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
		if (!is_reference) return false;
		result = *this;
		result.is_reference = false;
		return true;
	}
};

struct FunctionType {
	uni::Vector<Type> parameter_types; // Adjusted parameter types without top-level const.
	bool is_variadic = false;
};

struct DeclaratorLayer {
	TypeLayer type;
	uni::Vector<uni::String> parameter_names;
	uni::Vector<Type> parameter_types; // Preserve parameter-object qualifiers for definitions.
};

struct DeclarationSpecifiers {
	bool is_static = false;
	bool is_inline = false;
	bool is_constexpr = false;
};

struct ConstantValue {
	uint64 bits = 0;
	uint64 high_bits = 0; // Upper word of a target binary128 value.
	uni::String symbol; // Static addresses remain symbols, never host addresses.
	stdsint addend = 0;
	bool available = false; // A checked constant, not merely a const-qualified object.
};

struct ConstantFailure {
	const char* message = nullptr;
	stduint source_token = 0;
	bool internal = false; // Allocation failures must not become optional-folding failures.
};

struct Declarator {
	Type type;
	uni::String name;
	DeclarationSpecifiers specifiers;
	uni::Vector<uni::String> parameter_names;
	uni::Vector<Type> parameter_types;
	bool has_parameter_list = false; // Only the declared function's own suffix supplies names.
};

struct TemplateParameterSymbol {
	uni::String name;
	stduint id = 0;
};

struct FunctionTemplateInstance {
	uni::Vector<Type> arguments;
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
	stduint visible_alias_count = 0;
	stduint visible_record_count = 0;
	stduint visible_namespace_count = 0;
	stduint visible_using_count = 0;
	uni::Vector<TemplateParameterSymbol> parameters;
	uni::Vector<FunctionTemplateInstance> instances;
};

struct RecordMember {
	uni::String name;
	Type type;
	MemberAccess access = MemberAccess::Public;
	stduint offset_bits = 0;
};

struct RecordSymbol {
	uni::String source_name;
	uni::String ir_name;
	RecordKind kind = RecordKind::Structure;
	stduint namespace_id = 0;
	stduint size_bits = 0;
	stduint alignment_bits = 0;
	uni::Vector<RecordMember> members;
	uni::Vector<uni::String> referenced_aliases; // Unqualified typedef-names used while parsing members.
	bool complete = false;
	bool being_defined = false; // Distinguish a forward declaration from recursive definition.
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
	FunctionAddr, // Address of an already resolved function declaration.
	GlobalAddr, // Address of an already resolved namespace-scope object.
	Call, // Call with checked arguments and an optional implicit object argument.
	Ret, // Return statement with its checked result.
	If, // Structured selection; child blocks are not Clover branch targets.
	While, // Pre-test loop with a separately analyzed condition.
	DoWhile, // Post-test loop whose body executes before its first condition.
	For, // Initialization, condition, body and iteration expression.
	Break, // Exit the nearest enclosing loop.
	Continue, // Evaluate the nearest loop's iteration expression or condition.
	ReferenceBind, // Validate a reference's referent without reading its stored value.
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
	bool forbidden_constant_cast = false; // Runtime-valid reinterpretation is not a constant expression.
	clover::Type type = clover::Type::Void;
	bool has_object_type = false;
	bool has_result = false;
	ExpressionReference result;
	uni::Vector<ExpressionReference> operands;
	stdsint immediate = 0;
	stdsint immediate_high = 0;
	stduint alignment = 0;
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
	bool valid = false;
	bool is_lvalue = false;
	stduint alignment = 0;
	stduint pointee_alignment = 0;
	bool is_null_pointer_constant = false;
	stduint direct_function = 0; // One-based symbol identity until a function address is needed.
	ExpressionReference method_receiver;
	bool has_method_receiver = false;
};

struct Local {
	uni::String name;
	Type type;
	ConstantValue constant;
	bool is_constexpr = false;
	ExpressionReference address;
	stduint alignment = 0;
	stduint function_index = 0; // A block function declaration has no object address.
};

struct NamespaceSymbol {
	uni::String name;
	stduint parent = 0;
};

struct FunctionSymbol {
	uni::String source_name;
	uni::String linkage_name;
	LanguageLinkage language_linkage = LanguageLinkage::Cpp;
	NameMangleStyle name_mangle_style = NameMangleStyle::Itanium;
	Type type;
	stduint namespace_id = 0;
	stduint owner_record_id = 0;
	MemberAccess access = MemberAccess::Public;
	stduint module_index = 0;
	bool is_defined = false;
	bool is_static = false;
	bool is_static_member = false;
	bool is_inline = false;
	bool is_constexpr = false;
	bool namespace_visible = true;
	bool is_template_instance = false;
	stduint template_index = 0;
	stduint template_instance_index = 0;
};

struct ObjectSymbol {
	uni::String source_name;
	uni::String linkage_name;
	LanguageLinkage language_linkage = LanguageLinkage::Cpp;
	NameMangleStyle name_mangle_style = NameMangleStyle::Itanium;
	Type type;
	stduint namespace_id = 0;
	stduint module_index = 0;
	bool is_defined = false;
	bool is_static = false;
	bool is_constexpr = false;
	ConstantValue constant;
};

struct QualifiedName {
	uni::String source_name;
	stduint namespace_id = 0;
	stduint owner_record_id = 0;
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
	stduint local_begin = 0;
	stduint alias_begin = 0;
	stduint using_begin = 0;
	stduint declaration_begin = 0; // First local checked for conflicts, including a for initializer when required.
	stduint declaration_depth = 0; // Shallowest typedef scope included in the same conflict check.
};

enum class NameKind {
	None, // No visible declaration.
	TypeAlias, // A typedef-name, not an expression value.
	Record, // A class, struct or union type name.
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
};

struct UsingDirective {
	stduint target_namespace = 0;
	stduint namespace_id = 0;
	stduint scope_depth = 0; // Zero denotes a persistent namespace-scope directive.
	stduint declaration_token = 0;
};

class Parser {
	friend class ConstantEvaluator;
private:
	FrontendCDiagnostics diagnostics;
	TargetInfo target;
	FrontendCTargetInfo data_layout; // Shared C-compatible ABI sizes, not C syntax or type identity.
	const uni::Vector<frontend_c_preprocessor::Token>& tokens;
	uni::Vector<FunctionSymbol> symbols;
	uni::Vector<FunctionTemplateSymbol> function_templates;
	uni::Vector<AnalyzedFunction> analyzed_functions;
	uni::Vector<NamespaceSymbol> namespaces;
	uni::Vector<stduint> namespace_stack;
	uni::Vector<ObjectSymbol> objects;
	uni::Vector<AnalyzedGlobal> analyzed_globals;
	uni::Vector<StaticLocalObject> static_locals;
	uni::Vector<RecordSymbol> records;
	uni::Vector<Local> locals;
	uni::Vector<TypeAliasSymbol> type_aliases;
	uni::Vector<UsingDirective> using_directives;
	uni::Vector<FunctionType> function_types;
	uni::Vector<TemplateParameterSymbol> active_template_parameters;
	uni::Vector<Type> active_template_arguments;
	uni::Vector<ScopeFrame> scope_begins;
	clover::Module generated;
	stduint position = 0;
	unsigned next_value = 0;
	unsigned next_static_local = 0;
	unsigned loop_depth = 0; // Function-local semantic context; never inherited by template instances.
	stduint current_block = 0;
	AnalyzedFunction function;
	Type current_return_type;
	LanguageLinkage current_linkage = LanguageLinkage::Cpp;
	stduint current_method_owner = 0;
	stduint active_method_owner = 0;
	bool active_method_is_static = false;
	stduint active_template_lookup_limit = 0;
	stduint active_symbol_lookup_limit = 0;
	stduint active_object_lookup_limit = 0;
	stduint active_alias_lookup_limit = 0;
	stduint active_record_lookup_limit = 0;
	stduint active_namespace_lookup_limit = 0;
	stduint active_using_lookup_limit = 0;
	bool restrict_template_lookup = false;
	stduint active_template_instance_symbol = stduint(-1);
	bool analysis_complete = false;
	bool failed = false;

	void SkipNewlines();
	const frontend_c_preprocessor::Token* Current();
	bool Is(const char* spelling);
	bool Match(const char* spelling);
	bool Require(const char* spelling, const char* message);
	bool ReadIdentifier(uni::String& name, const char* message);
	bool MatchScopeResolution();
	bool ReadQualifiedName(QualifiedName& name);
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
	bool AddTypeAlias(const uni::String& name, const Type& type, stduint declaration_token);
	bool ParseTypedef();
	bool ParseUsing();
	bool Error(const char* message,
		DiagnosticStage stage = DiagnosticStage::Parser);

	stdint FindNamespace(const char* name, stduint parent) const;
	stduint CurrentNamespace() const;
	bool EnterNamespace(const uni::String& name);
	void LeaveNamespace();
	stdint FindFunction(const char* name, stduint namespace_id, bool include_hidden = false) const;
	stdint FindFunction(const char* name) const;
	stdint FindFunctionTemplate(const char* name, stduint namespace_id) const;
	stdint FindObject(const char* name, stduint namespace_id) const;
	stdint FindObject(const char* name) const;
	const Local* FindLocal(const char* name) const;
	stdint FindRecord(const char* name, stduint namespace_id) const;
	stdint FindRecord(const char* name) const;
	bool IsTypeStart();
	bool ParseRecordDefinition(Type& type);
	bool ParseRecordMembers(stduint record_id);
	bool LayoutRecord(stduint record_id);
	bool AppendCloverTypeDefinition(stduint record_id);
	bool BuildRecordName(RecordSymbol& record);
	clover::TypeReference CloverObjectType(const Type& type) const;
	stduint TypeSizeBits(const Type& type) const;
	stduint TypeAlignmentBytes(const Type& type) const;
	clover::Type ValueType(const Type& type) const;
	Type ABIType(const Type& type) const;
	bool CheckObjectType(const Type& type);
	bool EnterScope();
	void LeaveScope();
	bool DeclareLocal(const uni::String& name, const Type& type,
		ExpressionReference& address);

	AnalyzedBlock& CurrentBlock();
	ExpressionReference NewValue(clover::Type type);
	bool EmitConstant(stdsint immediate, Value& value, const Type& type = Type(),
		stdsint immediate_high = 0);
	bool ParseLiteral(stdsint& immediate, Type& type, stdsint& immediate_high);
	bool EmitLoad(Value& value);
	bool EmitStore(Value source, const Value& destination, bool initializing = false);
	bool LowerMember(Value base, const uni::String& name, Value& result);
	bool LowerPointerMember(Value pointer, const uni::String& name, Value& result);
	bool EmitUnary(char operation, Value operand, Value& result);
	bool EmitBinary(const char* operation, Value left, Value right, Value& result);
	bool EmitIncrement(Value operand, bool increment, bool return_updated, Value& result);
	bool EmitPointerOffset(Value pointer, Value index, bool subtract, Value& result);
	bool EmitComparison(clover::ICmpPredicate predicate,
		Value left, Value right, Value& result);
	bool ToRValue(Value& value);
	bool EmitCall(Value callee, Value& result);
	bool SelectFunctionOverload(const uni::Vector<stduint>& candidates,
		const uni::Vector<Value>& arguments, stduint& selected);
	bool ConvertToInt(Value& value);
	bool ConvertInteger(Value& value, const Type& destination);
	bool ConvertIntegers(Value& left, Value& right);
	bool ConvertArithmetic(Value& value, const Type& destination);
	bool ConvertArithmeticOperands(Value& left, Value& right);
	bool ConvertExplicitCast(Value& value, const Type& destination);
	bool ToCondition(Value& value);

	bool ParsePrimary(Value& value);
	bool ParsePostfix(Value& value);
	bool ParseUnary(Value& value);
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

	bool ParseType(Type& type);
	bool ParseDeclarationSpecifiers(DeclarationSpecifiers& specifiers);
	bool ApplyConstexprObject(Type& type, const DeclarationSpecifiers& specifiers);
	bool ParseConstantInitializer(const Type& type, Value& value,
		ConstantValue& constant, bool required, bool array_bound = false);
	bool EvaluateConstantValue(const AnalyzedFunction& source, stduint block,
		ExpressionReference value, ConstantValue& result, ConstantFailure& failure);
	bool ParseDeclarator(const Type& base_type, Declarator& declaration,
		bool allow_unnamed = false, unsigned depth = 0);
	bool ParseDeclaratorLayers(uni::Vector<DeclaratorLayer>& layers,
		uni::String& name, bool allow_unnamed, bool& reference, unsigned depth = 0);
	stduint InternFunctionType(const FunctionType& signature);
	const FunctionType* FunctionSignature(const Type& type) const;
	bool ConvertForAssignment(Value& source, const Type& destination);
	bool ParseParameters(uni::Vector<uni::String>& names,
		uni::Vector<Type>& types, bool& is_variadic, unsigned depth);
	bool AddSymbol(const uni::String& name, const Type& type,
		stduint& symbol_index, bool namespace_visible = true,
		const DeclarationSpecifiers& specifiers = DeclarationSpecifiers());
	bool AddObject(const uni::String& name, const Type& type,
		stdsint initializer, const uni::String& initializer_symbol,
		stduint& object_index, stdsint initializer_high = 0,
		const DeclarationSpecifiers& specifiers = DeclarationSpecifiers());
	bool BindParameters(const uni::Vector<uni::String>& names,
		const uni::Vector<Type>& types);
	bool ParseFunction(const Declarator& declaration);
	bool ParseFunctionTemplate();
	bool ParseGlobalObject(const Declarator& declaration);
	bool TryTemplateInstance(stduint template_index,
		const uni::Vector<Value>& arguments, stduint& symbol_index, bool& viable);
	bool SubstituteTemplateType(const Type& pattern,
		const uni::Vector<Type>& arguments, Type& result) const;
	bool AnalyzeTemplateInstance(stduint symbol_index);
	bool BuildTemplateLinkageName(const FunctionTemplateSymbol& function_template,
		const uni::Vector<Type>& arguments, const FunctionType& signature,
		uni::String& linkage_name);
	bool ParseNamespace();
	bool ParseExternalDeclaration();

	bool ParseDeclaration();
	bool ParseStaticLocal(const uni::String& name, const Type& type,
		const DeclarationSpecifiers& specifiers);
	bool ParseReturn();
	bool ParseIf();
	bool ParseWhile();
	bool ParseDoWhile();
	bool ParseFor();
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
