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
	Void,
	Bool,
	Int,
	Record // A class, structure, or union identified by record_id.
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

enum class TypeLayerKind {
	Pointer, // One pointer indirection, from the declared object toward its base type.
	Array // One fixed-size array dimension, from the declared object inward.
};

struct TypeLayer {
	TypeLayerKind kind = TypeLayerKind::Pointer;
	bool is_const = false;
	stduint array_count = 0;
};

struct Type {
	TypeKind kind = TypeKind::Int;
	stduint record_id = 0; // One-based identity in Parser::records.
	bool is_const = false;
	uni::Vector<TypeLayer> layers; // Derived layers are stored from the base type outward.

	bool IsVoid() const { return !layers.Count() && kind == TypeKind::Void; }
	bool IsInteger() const {
		return !layers.Count() && (kind == TypeKind::Bool || kind == TypeKind::Int);
	}
	bool IsPointer() const {
		return layers.Count() && layers.begin()[layers.Count() - 1].kind ==
			TypeLayerKind::Pointer;
	}
	bool IsArray() const {
		return layers.Count() && layers.begin()[layers.Count() - 1].kind ==
			TypeLayerKind::Array;
	}
	bool IsRecord() const {
		return !layers.Count() && kind == TypeKind::Record && record_id;
	}
	bool IsSame(const Type& other) const {
		return kind == other.kind && record_id == other.record_id &&
			is_const == other.is_const && layers.Count() == other.layers.Count() &&
			LayersMatch(other);
	}
	bool LayersMatch(const Type& other) const {
		for (stduint index = 0; index < layers.Count(); index++)
			if (layers.begin()[index].kind != other.layers.begin()[index].kind ||
				layers.begin()[index].is_const != other.layers.begin()[index].is_const ||
				layers.begin()[index].array_count != other.layers.begin()[index].array_count)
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
};

struct Local {
	uni::String name;
	Type type;
	clover::Value address;
	stduint alignment = 0;
};

struct NamespaceSymbol {
	uni::String name;
	stduint parent = 0;
};

struct FunctionSymbol {
	uni::String source_name;
	uni::String linkage_name;
	NameMangleStyle name_mangle_style = NameMangleStyle::Itanium;
	Type return_type;
	uni::Vector<Type> parameter_types;
	stduint namespace_id = 0;
	stduint module_index = 0;
	bool is_defined = false;
};

struct ObjectSymbol {
	uni::String source_name;
	uni::String linkage_name;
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

class Parser {
private:
	FrontendCDiagnostics diagnostics;
	TargetInfo target;
	uni::Vector<frontend_c_preprocessor::Token> tokens;
	uni::Vector<FunctionSymbol> symbols;
	uni::Vector<NamespaceSymbol> namespaces;
	uni::Vector<stduint> namespace_stack;
	uni::Vector<ObjectSymbol> objects;
	uni::Vector<RecordSymbol> records;
	uni::Vector<Local> locals;
	uni::Vector<stduint> scope_begins;
	clover::Module generated;
	stduint position = 0;
	unsigned next_value = 0;
	unsigned next_block = 0;
	stduint current_block = 0;
	clover::Function function;
	Type current_return_type;
	bool failed = false;

	void SkipNewlines();
	const frontend_c_preprocessor::Token* Current();
	bool Is(const char* spelling);
	bool Match(const char* spelling);
	bool Require(const char* spelling, const char* message);
	bool ReadIdentifier(uni::String& name, const char* message);
	bool MatchScopeResolution();
	bool ReadQualifiedName(QualifiedName& name);
	bool Error(const char* message,
		DiagnosticStage stage = DiagnosticStage::Parser);

	stdint FindNamespace(const char* name, stduint parent) const;
	stduint CurrentNamespace() const;
	bool EnterNamespace(const uni::String& name);
	void LeaveNamespace();
	stdint FindFunction(const char* name, stduint namespace_id) const;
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
	bool CheckObjectType(const Type& type);
	bool EnterScope();
	void LeaveScope();
	bool DeclareLocal(const uni::String& name, const Type& type,
		clover::Value& address);

	clover::BasicBlock& CurrentBlock();
	bool BlockTerminated() const;
	stduint NewBlock(const char* prefix);
	clover::Value NewValue(clover::Type type);
	bool EmitConstant(stdsint immediate, Value& value);
	bool EmitLoad(Value& value);
	bool EmitStore(Value source, const Value& destination);
	bool LowerMember(Value base, const uni::String& name, Value& result);
	bool LowerPointerMember(Value pointer, const uni::String& name, Value& result);
	bool EmitUnary(char operation, Value operand, Value& result);
	bool EmitBinary(char operation, Value left, Value right, Value& result);
	bool EmitComparison(clover::ICmpPredicate predicate,
		Value left, Value right, Value& result);
	bool ToRValue(Value& value);
	bool ConvertToInt(Value& value);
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
	bool ParseDeclarator(const Type& base_type, Type& declared_type,
		uni::String& name, bool allow_unnamed = false);
	bool ConvertForAssignment(Value& source, const Type& destination);
	bool ParseParameters(uni::Vector<uni::String>& names,
		uni::Vector<Type>& types, bool& has_names);
	bool AddSymbol(const uni::String& name, const Type& return_type,
		const uni::Vector<Type>& parameter_types, stduint& symbol_index);
	bool AddObject(const uni::String& name, const Type& type,
		stdsint initializer, const uni::String& initializer_symbol,
		stduint& object_index);
	bool BindParameters(const uni::Vector<uni::String>& names,
		const uni::Vector<Type>& types);
	bool ParseFunction(const Type& return_type, const uni::String& name);
	bool ParseGlobalObject(const Type& base_type, const Type& first_type,
		const uni::String& first_name);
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
		const TargetInfo& target_information) :
		diagnostics(diagnostic_output), target(target_information) {}

	bool Lex(uni::IstreamTrait& input);
	bool ParseTranslationUnit();
	clover::Module& Generated() { return generated; }
};

}

#endif
