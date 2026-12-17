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
	Int
};

struct Type {
	TypeKind kind = TypeKind::Int;
	bool is_const = false;

	bool IsVoid() const { return kind == TypeKind::Void; }
	bool IsInteger() const { return kind == TypeKind::Bool || kind == TypeKind::Int; }
	bool IsSame(const Type& other) const {
		return kind == other.kind && is_const == other.is_const;
	}
};

struct Value {
	Type type;
	clover::Value value;
	bool valid = false;
	bool is_lvalue = false;
	stduint alignment = 0;
};

struct Local {
	uni::String name;
	Type type;
	clover::Value address;
	stduint alignment = 0;
};

struct FunctionSymbol {
	uni::String source_name;
	uni::String linkage_name;
	NameMangleStyle name_mangle_style = NameMangleStyle::Itanium;
	Type return_type;
	uni::Vector<Type> parameter_types;
	stduint module_index = 0;
	bool is_defined = false;
};

class Parser {
private:
	FrontendCDiagnostics diagnostics;
	uni::Vector<frontend_c_preprocessor::Token> tokens;
	uni::Vector<FunctionSymbol> symbols;
	uni::Vector<Local> locals;
	uni::Vector<stduint> scope_begins;
	clover::Module generated;
	stduint position = 0;
	unsigned next_value = 0;
	unsigned next_block = 0;
	stduint current_block = 0;
	clover::Function function;
	bool failed = false;

	void SkipNewlines();
	const frontend_c_preprocessor::Token* Current();
	bool Is(const char* spelling);
	bool Match(const char* spelling);
	bool Require(const char* spelling, const char* message);
	bool ReadIdentifier(uni::String& name, const char* message);
	bool Error(const char* message,
		DiagnosticStage stage = DiagnosticStage::Parser);

	stdint FindFunction(const char* name) const;
	Local* FindLocal(const char* name);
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
	bool ParseUnary(Value& value);
	bool ParseMultiplicative(Value& value);
	bool ParseAdditive(Value& value);
	bool ParseRelational(Value& value);
	bool ParseEquality(Value& value);
	bool ParseAssignment(Value& value);
	bool ParseExpression(Value& value);

	bool ParseType(Type& type);
	bool ParseParameters(uni::Vector<uni::String>& names,
		uni::Vector<Type>& types, bool& has_names);
	bool AddSymbol(const uni::String& name, const Type& return_type,
		const uni::Vector<Type>& parameter_types, stduint& symbol_index);
	bool BindParameters(const uni::Vector<uni::String>& names,
		const uni::Vector<Type>& types);
	bool ParseFunction();

	bool ParseDeclaration();
	bool ParseReturn();
	bool ParseIf();
	bool ParseControlledStatement();
	bool ParseExpressionStatement();
	bool ParseStatement();
	bool ParseBlock(bool create_scope);

public:
	Parser(const FrontendCDiagnostics& diagnostic_output) :
		diagnostics(diagnostic_output) {}

	bool Lex(uni::IstreamTrait& input);
	bool ParseTranslationUnit();
	clover::Module& Generated() { return generated; }
};

}

#endif
