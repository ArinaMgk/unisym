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
	bool is_const = false;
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
	bool IsSame(const Type& other) const {
		return kind == other.kind && record_id == other.record_id &&
			(kind != TypeKind::Int || (integer_rank == other.integer_rank &&
				is_unsigned == other.is_unsigned && plain_char == other.plain_char)) &&
			is_const == other.is_const && layers.Count() == other.layers.Count() &&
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

struct Declarator {
	Type type;
	uni::String name;
	uni::Vector<uni::String> parameter_names;
	uni::Vector<Type> parameter_types;
	bool has_parameter_list = false; // Only the declared function's own suffix supplies names.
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

struct Value {
	Type type;
	clover::Value value;
	bool valid = false;
	bool is_lvalue = false;
	stduint alignment = 0;
	stduint pointee_alignment = 0;
	bool is_null_pointer_constant = false;
	stduint direct_function = 0; // One-based symbol identity until a function address is needed.
	clover::Value method_receiver;
	bool has_method_receiver = false;
};

struct Local {
	uni::String name;
	Type type;
	clover::Value address;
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
	bool namespace_visible = true;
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
};

struct QualifiedName {
	uni::String source_name;
	stduint namespace_id = 0;
	bool explicitly_qualified = false;
};

// A typedef denotes a complete type description without creating a new type identity.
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
};

enum class NameKind {
	None, // No visible declaration.
	TypeAlias, // A typedef-name, not an expression value.
	Record, // A class, struct or union type name.
	Member, // A data member visible while its record is being parsed.
	Local, // A block object or parameter.
	Object, // A namespace-scope object.
	Function, // A namespace-scope function.
	Namespace // A namespace used as a qualifier.
};

struct NameLookup {
	NameKind kind = NameKind::None;
	stduint index = 0; // Index in the table selected by kind.
};

class Parser {
private:
	FrontendCDiagnostics diagnostics;
	TargetInfo target;
	FrontendCTargetInfo data_layout; // Shared C-compatible ABI sizes, not C syntax or type identity.
	const uni::Vector<frontend_c_preprocessor::Token>& tokens;
	uni::Vector<FunctionSymbol> symbols;
	uni::Vector<NamespaceSymbol> namespaces;
	uni::Vector<stduint> namespace_stack;
	uni::Vector<ObjectSymbol> objects;
	uni::Vector<RecordSymbol> records;
	uni::Vector<Local> locals;
	uni::Vector<TypeAliasSymbol> type_aliases;
	uni::Vector<FunctionType> function_types;
	uni::Vector<ScopeFrame> scope_begins;
	clover::Module generated;
	stduint position = 0;
	unsigned next_value = 0;
	unsigned next_block = 0;
	stduint current_block = 0;
	clover::Function function;
	Type current_return_type;
	LanguageLinkage current_linkage = LanguageLinkage::Cpp;
	stduint current_method_owner = 0;
	stduint active_method_owner = 0;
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
	bool AddTypeAlias(const uni::String& name, const Type& type, stduint declaration_token);
	bool ParseTypedef();
	bool Error(const char* message,
		DiagnosticStage stage = DiagnosticStage::Parser);

	stdint FindNamespace(const char* name, stduint parent) const;
	stduint CurrentNamespace() const;
	bool EnterNamespace(const uni::String& name);
	void LeaveNamespace();
	stdint FindFunction(const char* name, stduint namespace_id, bool include_hidden = false) const;
	stdint FindFunction(const char* name) const;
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
		clover::Value& address);

	clover::BasicBlock& CurrentBlock();
	bool BlockTerminated() const;
	stduint NewBlock(const char* prefix);
	clover::Value NewValue(clover::Type type);
	bool EmitConstant(stdsint immediate, Value& value, const Type& type = Type(),
		stdsint immediate_high = 0);
	bool ParseLiteral(stdsint& immediate, Type& type, stdsint& immediate_high);
	bool EmitLoad(Value& value);
	bool EmitStore(Value source, const Value& destination, bool initializing = false);
	bool LowerMember(Value base, const uni::String& name, Value& result);
	bool LowerPointerMember(Value pointer, const uni::String& name, Value& result);
	bool EmitUnary(char operation, Value operand, Value& result);
	bool EmitBinary(char operation, Value left, Value right, Value& result);
	bool EmitComparison(clover::ICmpPredicate predicate,
		Value left, Value right, Value& result);
	bool ToRValue(Value& value);
	bool EmitCall(Value callee, Value& result);
	bool ConvertToInt(Value& value);
	bool ConvertInteger(Value& value, const Type& destination);
	bool ConvertIntegers(Value& left, Value& right);
	bool ConvertArithmetic(Value& value, const Type& destination);
	bool ConvertArithmeticOperands(Value& left, Value& right);
	bool ToCondition(Value& value);
	bool EmitJump(stduint target);
	bool EmitJump(clover::Value condition,
		stduint true_target, stduint false_target);

	bool ParsePrimary(Value& value);
	bool ParsePostfix(Value& value);
	bool ParseUnary(Value& value);
	bool ParseMultiplicative(Value& value);
	bool ParseAdditive(Value& value);
	bool ParseRelational(Value& value);
	bool ParseEquality(Value& value);
	bool ParseAssignment(Value& value);
	bool ParseExpression(Value& value);

	bool ParseType(Type& type);
	bool ParseDeclarator(const Type& base_type, Declarator& declaration,
		bool allow_unnamed = false, unsigned depth = 0);
	bool ParseDeclaratorLayers(uni::Vector<DeclaratorLayer>& layers,
		uni::String& name, bool allow_unnamed, unsigned depth = 0);
	stduint InternFunctionType(const FunctionType& signature);
	const FunctionType* FunctionSignature(const Type& type) const;
	bool ConvertForAssignment(Value& source, const Type& destination);
	bool ParseParameters(uni::Vector<uni::String>& names,
		uni::Vector<Type>& types, bool& is_variadic, unsigned depth);
	bool AddSymbol(const uni::String& name, const Type& type,
		stduint& symbol_index, bool namespace_visible = true);
	bool AddObject(const uni::String& name, const Type& type,
		stdsint initializer, const uni::String& initializer_symbol,
		stduint& object_index, stdsint initializer_high = 0);
	bool BindParameters(const uni::Vector<uni::String>& names,
		const uni::Vector<Type>& types);
	bool ParseFunction(const Declarator& declaration);
	bool ParseGlobalObject(const Declarator& declaration);
	bool ParseNamespace();
	bool ParseExternalDeclaration();

	bool ParseDeclaration();
	bool ParseReturn();
	bool ParseIf();
	bool ParseControlledStatement();
	bool ParseExpressionStatement();
	bool ParseStatement();
	bool ParseBlock(bool create_scope);

public:
	Parser(const FrontendCDiagnostics& diagnostic_output,
		const TargetInfo& target_information,
		const FrontendCTargetInfo& integer_layout,
		const uni::Vector<frontend_c_preprocessor::Token>& preprocessed_tokens) :
		diagnostics(diagnostic_output), target(target_information),
		data_layout(integer_layout),
		tokens(preprocessed_tokens) {}

	bool ParseTranslationUnit();
	clover::Module& Generated() { return generated; }
};

}

#endif
