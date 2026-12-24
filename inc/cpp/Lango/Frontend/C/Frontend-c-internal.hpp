// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Internals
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

#ifndef UNISYM_LANGO_FRONTEND_C_INTERNAL_HPP
#define UNISYM_LANGO_FRONTEND_C_INTERNAL_HPP

#include "../Frontend-c.hpp"
#include "../../../parse.hpp"

namespace uni::lango {

// C-specific syntax node types stored above the generic nested-parser range.
enum class FrontendCToken : stduint {
	Function = tok__continue, // Function definition followed by its body block.
	FunctionDeclaration,     // Function prototype without a body.
	TypedefDeclaration,      // Type alias declaration that emits no runtime object.
	Parameter,                // Typed function parameter normalized before expressions.
	VariadicParameter,        // Ellipsis terminating the fixed parameter list.
	Declaration,              // Function-local object declaration.
	GlobalDeclaration,        // Translation-unit object declaration.
	RecordDeclaration,        // Translation-unit struct or union forward declaration.
	RecordDefinition,         // Translation-unit struct or union type definition.
	EnumDeclaration,          // Enumeration tag declaration without an enumerator list.
	EnumDefinition,           // Translation-unit enumeration type definition.
	If,                       // If statement with its condition as children.
	Else,                     // Else marker paired by statement composition.
	While,                    // While loop with its condition as children.
	Do,                       // Post-tested loop whose trailing while follows its body.
	For,                      // For loop with init, condition, and step clauses.
	Switch,                   // Integer selection statement followed by its body.
	Case,                     // Constant selection label within the nearest switch.
	Default,                  // Fallback selection label within the nearest switch.
	Break,                    // Leave the nearest enclosing loop or switch.
	Continue,                 // Continue the nearest enclosing loop.
	Label,                    // Function-scope destination preceding one statement.
	Goto,                     // Unconditional jump to a function-scope label.
	Empty,                    // Empty statement represented by a semicolon.
	Return,                   // Return statement or inline return marker.
	ReturnVoid,               // Return statement without a value.
	CharacterLiteral,         // C ordinary character constant delimited by single quotes.
	CallExpression,           // Call through a parenthesized callee expression.
	CompoundLiteral,          // C99 object created from a parenthesized type and initializer.
	DesignatedInitializer,    // C99 designation followed by one initializer value.
	MemberDesignator,         // A .member component in a C99 designation.
	IndexDesignator,          // An [index] component in a C99 designation.
	InitializerValue,         // Expression isolated from its designation components.
	End                       // First token value available after the C frontend range.
};

// Relative rank used by the C99 integer promotions and conversions.
enum class FrontendCIntegerRank {
	Bool,     // C99 _Bool.
	Char,     // char, signed char, or unsigned char.
	Short,    // short int or unsigned short int.
	Int,      // int or unsigned int.
	Long,     // long int or unsigned long int.
	LongLong  // long long int or unsigned long long int.
};

// Arithmetic category retained independently from integer rank and signedness.
enum class FrontendCScalarKind {
	Integer,
	Float,
	Double,
	LongDouble,
	VaList // Target ABI's opaque variadic-argument cursor type.
};

// C storage-class information retained separately from the declared type.
enum class FrontendCStorageClass {
	None,
	Static,
	Extern,
	Typedef,
	Register // Automatic object with source-level restrictions on taking its address.
};

// Type qualifiers attached to one level of a C declarator.
struct FrontendCTypeQualifier {
	bool is_const = false; // The object represented by this type level is not writable.
};

// One derived declarator layer, ordered from the declared identifier outward.
enum class FrontendCTypeLayerKind {
	Pointer, // Pointer to the type represented by the following layers.
	Array,   // Array of the type represented by the following layers.
	Function // Function returning the type represented by the following layers.
};

enum class FrontendCArrayBoundKind {
	Incomplete,          // An array declarator with an empty bound: [].
	Constant,            // An integer constant expression bound: [N].
	Variable,            // A runtime-evaluated array bound: [expression].
	UnspecifiedVariable  // An unspecified VLA bound in a function prototype: [*].
};

struct FrontendCTypeLayer {
	FrontendCTypeLayerKind kind = FrontendCTypeLayerKind::Pointer;
	FrontendCTypeQualifier qualifiers;
	FrontendCArrayBoundKind array_bound_kind = FrontendCArrayBoundKind::Incomplete;
	stduint array_count = 0; // Valid only for a constant array bound.
	const uni::Nnode* array_bound_expression = nullptr; // Original VLA bound syntax.
	stduint function_type_id = 0; // One-based FrontendCFunctionType identity.
};

// Semantic C type retained independently from the declarator syntax tree.
struct FrontendCType {
	static constexpr stduint MaxTypeLayers = 32;

	FrontendCIntegerRank integer_rank = FrontendCIntegerRank::Int;
	FrontendCScalarKind scalar_kind = FrontendCScalarKind::Integer;
	bool is_complex = false; // C arithmetic domain; scalar_kind retains component precision.
	bool is_signed = true;
	bool is_void = false;
	bool is_va_list = false; // Built-in para_list; represented by the target ABI.
	bool is_incomplete = false; // The enum tag was incomplete at this use location.
	unsigned bit_field_width = 0; // Expression-only width for integer promotions; not part of type identity.
	FrontendCTypeQualifier base_qualifiers;
	stduint record_id = 0; // One-based identity in FrontendCTypeInfo::records; zero is scalar.
	stduint enum_id = 0; // One-based identity in FrontendCTypeInfo::enums; zero is not enum.
	stduint layer_count = 0;
	FrontendCTypeLayer layers[MaxTypeLayers] = {};

	bool IsPointer() const {
		return layer_count && layers[0].kind == FrontendCTypeLayerKind::Pointer;
	}
	bool IsArray() const {
		return layer_count && layers[0].kind == FrontendCTypeLayerKind::Array;
	}
	bool IsFunction() const {
		return layer_count && layers[0].kind == FrontendCTypeLayerKind::Function;
	}
	bool IsFunctionPointer() const {
		return layer_count > 1 &&
			layers[0].kind == FrontendCTypeLayerKind::Pointer &&
			layers[1].kind == FrontendCTypeLayerKind::Function;
	}
	bool IsDerived() const { return layer_count != 0; }
	bool IsVoid() const { return is_void && !layer_count; }
	bool IsRecord() const {
		return record_id != 0 && !layer_count;
	}
	bool IsEnum() const {
		return enum_id != 0 && !layer_count;
	}
	bool IsInteger() const {
		return scalar_kind == FrontendCScalarKind::Integer && !is_complex && !is_void &&
			!record_id && !layer_count;
	}
	bool IsFloating() const {
		return (scalar_kind == FrontendCScalarKind::Float ||
			scalar_kind == FrontendCScalarKind::Double ||
			scalar_kind == FrontendCScalarKind::LongDouble) && !is_void &&
			!record_id && !layer_count && !is_complex;
	}
	bool IsComplex() const {
		return is_complex && !is_void && !record_id && !layer_count;
	}
	FrontendCType RealType() const {
		FrontendCType result = *this;
		result.is_complex = false;
		result.RemoveTopLevelQualifier();
		return result;
	}
	bool IsArithmetic() const { return IsInteger() || IsFloating() || IsComplex(); }
	bool IsVaList() const { return is_va_list && !layer_count; }
	bool IsScalar() const { return IsArithmetic() || IsPointer(); }
	bool AppendLayer(const FrontendCTypeLayer& layer) {
		if (layer_count >= MaxTypeLayers) return false;
		layers[layer_count++] = layer;
		return true;
	}
	bool PrependLayer(const FrontendCTypeLayer& layer) {
		if (layer_count >= MaxTypeLayers) return false;
		for (stduint index = layer_count; index; index--)
			layers[index] = layers[index - 1];
		layers[0] = layer;
		layer_count++;
		return true;
	}
	bool AppendPointer() {
		FrontendCTypeLayer layer;
		layer.kind = FrontendCTypeLayerKind::Pointer;
		return AppendLayer(layer);
	}
	bool AppendArrayDimension(stduint count) {
		FrontendCTypeLayer layer;
		layer.kind = FrontendCTypeLayerKind::Array;
		layer.array_bound_kind = count ? FrontendCArrayBoundKind::Constant :
			FrontendCArrayBoundKind::Incomplete;
		layer.array_count = count;
		return AppendLayer(layer);
	}
	bool AppendVariableArray(const uni::Nnode* expression) {
		if (!expression) return false;
		FrontendCTypeLayer layer;
		layer.kind = FrontendCTypeLayerKind::Array;
		layer.array_bound_kind = FrontendCArrayBoundKind::Variable;
		layer.array_bound_expression = expression;
		return AppendLayer(layer);
	}
	bool AppendUnspecifiedVariableArray() {
		FrontendCTypeLayer layer;
		layer.kind = FrontendCTypeLayerKind::Array;
		layer.array_bound_kind = FrontendCArrayBoundKind::UnspecifiedVariable;
		return AppendLayer(layer);
	}
	bool HasSameShape(const FrontendCType& other) const {
		if (integer_rank != other.integer_rank || scalar_kind != other.scalar_kind ||
			is_complex != other.is_complex ||
			is_signed != other.is_signed ||
			is_void != other.is_void || is_va_list != other.is_va_list ||
			record_id != other.record_id ||
			enum_id != other.enum_id || layer_count != other.layer_count) return false;
		for (stduint index = 0; index < layer_count; index++)
			if (layers[index].kind != other.layers[index].kind ||
				(layers[index].kind == FrontendCTypeLayerKind::Array &&
				 (layers[index].array_bound_kind != other.layers[index].array_bound_kind ||
				  (layers[index].array_bound_kind == FrontendCArrayBoundKind::Constant &&
				   layers[index].array_count != other.layers[index].array_count))) ||
				layers[index].function_type_id !=
				other.layers[index].function_type_id) return false;
		return true;
	}
	bool HasCompatibleShape(const FrontendCType& other) const {
		if (integer_rank != other.integer_rank || scalar_kind != other.scalar_kind ||
			is_complex != other.is_complex ||
			is_signed != other.is_signed ||
			is_void != other.is_void || is_va_list != other.is_va_list ||
			record_id != other.record_id ||
			enum_id != other.enum_id || layer_count != other.layer_count) return false;
		for (stduint index = 0; index < layer_count; index++) {
			if (layers[index].kind != other.layers[index].kind) return false;
			if (layers[index].kind == FrontendCTypeLayerKind::Array) {
				if (layers[index].array_bound_kind ==
					FrontendCArrayBoundKind::Constant &&
					other.layers[index].array_bound_kind ==
						FrontendCArrayBoundKind::Constant &&
					layers[index].array_count !=
						other.layers[index].array_count) return false;
			}
			else if (layers[index].function_type_id !=
				other.layers[index].function_type_id) return false;
		}
		return true;
	}
	bool IsSame(const FrontendCType& other) const {
		if (!HasSameShape(other) ||
			base_qualifiers.is_const != other.base_qualifiers.is_const) return false;
		for (stduint index = 0; index < layer_count; index++)
			if (layers[index].qualifiers.is_const !=
				other.layers[index].qualifiers.is_const) return false;
		return true;
	}
	bool IsCompatible(const FrontendCType& other) const {
		if (!HasCompatibleShape(other) ||
			base_qualifiers.is_const != other.base_qualifiers.is_const) return false;
		for (stduint index = 0; index < layer_count; index++)
			if (layers[index].qualifiers.is_const !=
				other.layers[index].qualifiers.is_const) return false;
		return true;
	}
	bool CanAssignFrom(const FrontendCType& source) const {
		if (!HasCompatibleShape(source)) return false;
		if (source.base_qualifiers.is_const && !base_qualifiers.is_const) return false;
		for (stduint index = 0; index < layer_count; index++)
			if (source.layers[index].qualifiers.is_const &&
				!layers[index].qualifiers.is_const) return false;
		return true;
	}
	bool IsConstObject() const {
		return layer_count ? layers[0].qualifiers.is_const : base_qualifiers.is_const;
	}
	// Remove object qualifiers while preserving qualifiers on all nested type levels.
	void RemoveTopLevelQualifier() {
		FrontendCTypeQualifier& qualifiers = layer_count ?
			layers[0].qualifiers : base_qualifiers;
		qualifiers = {};
	}
	bool HasIncompleteArray() const {
		for (stduint index = 0; index < layer_count &&
			layers[index].kind == FrontendCTypeLayerKind::Array; index++)
			if (layers[index].array_bound_kind ==
				FrontendCArrayBoundKind::Incomplete) return true;
		return false;
	}
	bool HasVariablyModifiedType() const {
		for (stduint index = 0; index < layer_count; index++)
			if (layers[index].kind == FrontendCTypeLayerKind::Array &&
				(layers[index].array_bound_kind == FrontendCArrayBoundKind::Variable ||
				 layers[index].array_bound_kind ==
					FrontendCArrayBoundKind::UnspecifiedVariable)) return true;
		return false;
	}
	bool HasVariableArrayBound() const {
		for (stduint index = 0; index < layer_count; index++)
			if (layers[index].kind == FrontendCTypeLayerKind::Array &&
				layers[index].array_bound_kind == FrontendCArrayBoundKind::Variable)
				return true;
		return false;
	}
	stduint ArrayDimensionCount() const {
		stduint count = 0;
		while (count < layer_count &&
			layers[count].kind == FrontendCTypeLayerKind::Array) count++;
		return count;
	}
	stduint ArrayDimension(stduint index) const {
		return index < ArrayDimensionCount() ? layers[index].array_count : 0;
	}
	bool SetArrayDimension(stduint index, stduint count) {
		if (index >= ArrayDimensionCount()) return false;
		layers[index].array_count = count;
		layers[index].array_bound_kind = count ?
			FrontendCArrayBoundKind::Constant :
			FrontendCArrayBoundKind::Incomplete;
		layers[index].array_bound_expression = nullptr;
		return true;
	}
	stduint StorageElementCount() const {
		stduint count = 1;
		for (stduint index = 0; index < layer_count &&
			layers[index].kind == FrontendCTypeLayerKind::Array; index++) {
			if (layers[index].array_bound_kind !=
				FrontendCArrayBoundKind::Constant) return 0;
			count *= layers[index].array_count;
		}
		return count;
	}
	bool StorageElementIsPointer() const {
		stduint index = 0;
		while (index < layer_count &&
			layers[index].kind == FrontendCTypeLayerKind::Array) index++;
		return index < layer_count &&
			layers[index].kind == FrontendCTypeLayerKind::Pointer;
	}
	FrontendCType RemoveOuterLayer() const {
		FrontendCType result = *this;
		if (result.layer_count) {
			for (stduint index = 1; index < result.layer_count; index++)
				result.layers[index - 1] = result.layers[index];
			result.layers[--result.layer_count] = {};
		}
		return result;
	}
	FrontendCType AddressType() const {
		FrontendCType result = *this;
		FrontendCTypeLayer layer;
		layer.kind = FrontendCTypeLayerKind::Pointer;
		result.PrependLayer(layer);
		return result;
	}
	FrontendCType DecayType() const {
		FrontendCType result = IsArray() ? RemoveOuterLayer() : *this;
		if (!IsArray() && !IsFunction()) return result;
		FrontendCTypeLayer layer;
		layer.kind = FrontendCTypeLayerKind::Pointer;
		result.PrependLayer(layer);
		return result;
	}
	FrontendCType DereferenceType() const {
		return IsPointer() ? RemoveOuterLayer() : *this;
	}
};

// One ordinary member or named/unnamed bit-field in a C record definition.
struct FrontendCRecordMember {
	uni::String name;
	FrontendCType type;
	stduint source_row = 0; // Copy locations because inline type syntax can be removed during preparation.
	stduint source_column = 0;
	stduint offset_bits = 0;
	stduint bit_width = 0; // Zero is meaningful for an unnamed alignment barrier.
	bool is_bit_field = false; // Retain the declared C type independently of bN layout.
	bool is_flexible_array = false; // C99 trailing array; contributes alignment, not elements.
	bool is_anonymous_record = false; // C11 unnamed struct/union member promoting nested names.
};

// One resolved direct or promoted record member and its nested member path.
struct FrontendCResolvedMember {
	const FrontendCRecordMember* member = nullptr;
	FrontendCType type;
	uni::Vector<stduint> indices;
	stduint offset_bits = 0;
};

// Layout policy selected for one Magice record definition.
enum class FrontendCRecordLayout {
	Default, // Use the target C ABI without an explicit layout keyword.
	Padded,  // Explicitly request the target C ABI layout.
	Packed   // Omit implicit member padding.
};

// One tagged C structure or union retained independently from syntax nodes.
struct FrontendCRecord {
	uni::String tag;
	uni::Vector<FrontendCRecordMember> members;
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* tag_declaration = nullptr;
	const uni::Nnode* body = nullptr;
	const uni::Nnode* scope = nullptr;
	stduint size_bits = 0;
	stduint align_bits = 0;
	stduint source_row = 0;
	stduint source_column = 0;
	bool is_union = false;
	bool has_tag = false; // Anonymous records have identity only through record_id.
	FrontendCRecordLayout layout = FrontendCRecordLayout::Default;
	stduint explicit_align_bits = 0; // Alignment requested by alignb or aligne.
	bool members_prepared = false; // The definition is parsed; its layout may still depend on an enum.
	bool complete = false; // Member offsets, size, and alignment have been computed.
	bool HasFlexibleArrayMember() const {
		return members.Count() && members.begin()[members.Count() - 1].is_flexible_array;
	}
	bool HasBitFields() const {
		for (const FrontendCRecordMember& member : members)
			if (member.is_bit_field) return true;
		return false;
	}
};

// One enumeration constant in the ordinary C identifier namespace.
struct FrontendCEnumerator {
	uni::String name;
	stdsint value = 0;
	FrontendCType type;
	const uni::Nnode* declaration = nullptr;
};

// One tagged or anonymous C enumeration definition.
struct FrontendCEnum {
	uni::String tag;
	uni::Vector<FrontendCEnumerator> enumerators;
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* tag_declaration = nullptr;
	const uni::Nnode* body = nullptr;
	const uni::Nnode* scope = nullptr;
	FrontendCIntegerRank integer_rank = FrontendCIntegerRank::Int;
	bool is_signed = true;
	bool has_tag = false; // Anonymous enums have identity only through enum_id.
	bool complete = false;
};

// One visible tag from C's shared struct, union, and enum tag namespace.
enum class FrontendCTagKind {
	None,
	Structure,
	Union,
	Enumeration
};

struct FrontendCTagReference {
	FrontendCTagKind kind = FrontendCTagKind::None;
	stduint type_id = 0;
};

// Associates normalized syntax nodes with their C types without extending Nnode.
struct FrontendCTypedNode {
	const uni::Nnode* node = nullptr;
	FrontendCType type;
};

// Parameter information shared by declarations containing the same function type.
struct FrontendCFunctionType {
	uni::Vector<FrontendCType> parameter_types;
	bool is_variadic = false;
	bool has_prototype = false;
};

// Retains the source bound from an array parameter before parameter adjustment.
struct FrontendCArrayParameter {
	const uni::Nnode* parameter = nullptr;
	FrontendCType declared_type; // Complete array type before parameter adjustment.
	bool belongs_to_definition = false;
};

// Associates one declarator function suffix with its interned function type.
struct FrontendCFunctionTypeNode {
	const uni::Nnode* node = nullptr;
	stduint function_type_id = 0;
};

// One function declaration or definition after parameter type normalization.
struct FrontendCFunctionDeclaration {
	const uni::Nnode* node = nullptr;
	const uni::Nnode* scope = nullptr;
	uni::String name;
	FrontendCType return_type;
	uni::Vector<FrontendCType> parameter_types;
	stduint function_type_id = 0;
	bool is_variadic = false;
	bool has_prototype = false;
	bool is_definition = false;
	bool is_inline = false;
	bool is_weak = false;
};

// Associates one declaration node with its C storage-class specifier.
struct FrontendCStorageNode {
	const uni::Nnode* node = nullptr;
	FrontendCStorageClass storage_class = FrontendCStorageClass::None;
	bool is_weak = false;
};

// One typedef name in the ordinary identifier namespace.
struct FrontendCTypedef {
	uni::String name;
	FrontendCType type;
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* scope = nullptr;
};

// One non-typedef declaration in C's ordinary identifier namespace.
struct FrontendCOrdinaryName {
	uni::String name;
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* scope = nullptr;
};

// One object declarator retained before generic operator parsing rearranges it.
struct FrontendCObjectDeclarator {
	const uni::Nnode* declaration = nullptr;
	uni::Nnode* identifier = nullptr;
	uni::Nnode* initializer = nullptr;
	FrontendCType type;
	stduint alignment = 0; // Explicit object alignment in bytes; zero uses the type alignment.
};

// One lexical state entered after declaring an identifier of variably modified type.
struct FrontendCVariablyModifiedState {
	stduint parent = 0; // One-based parent state; zero is the function root state.
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* scope = nullptr;
	stduint dynamic_depth = 0; // Number of active variable-length array objects.
	bool owns_dynamic_storage = false;
};

// One function-scope label and the variably modified state at its destination.
struct FrontendCLabelControl {
	const uni::Nnode* statement = nullptr;
	uni::String name;
	stduint state = 0;
};

// One goto statement resolved to a label after the whole function is scanned.
struct FrontendCGotoControl {
	const uni::Nnode* statement = nullptr;
	const uni::Nnode* target_name = nullptr;
	const uni::Nnode* target_label = nullptr;
	stduint source_state = 0;
	stduint target_state = 0;
	stduint target_dynamic_depth = 0;
};

// Type information collected before generic operator parsing rearranges nodes.
struct FrontendCSourceMap;
struct FrontendCTypeInfo {
	FrontendCStandard standard = FrontendCLatestStandard;
	const FrontendCSourceMap* source_map = nullptr;
	uni::Vector<FrontendCTypedNode> nodes;
	uni::Vector<FrontendCStorageNode> storage_nodes;
	uni::Vector<FrontendCFunctionType> function_types;
	uni::Vector<FrontendCFunctionTypeNode> function_type_nodes;
	uni::Vector<FrontendCArrayParameter> array_parameters;
	uni::Vector<FrontendCFunctionDeclaration> functions;
	uni::Vector<FrontendCTypedef> typedefs;
	uni::Vector<FrontendCOrdinaryName> ordinary_names;
	uni::Vector<FrontendCObjectDeclarator> object_declarators;
	uni::Vector<FrontendCRecord> records;
	uni::Vector<FrontendCEnum> enums;
	uni::Vector<FrontendCVariablyModifiedState> variably_modified_states;
	uni::Vector<FrontendCLabelControl> label_controls;
	uni::Vector<FrontendCGotoControl> goto_controls;

	void Add(const uni::Nnode* node, const FrontendCType& type);
	const FrontendCType* Find(const uni::Nnode* node) const;
	stduint InternFunctionType(const FrontendCFunctionType& type);
	void AddFunctionTypeNode(const uni::Nnode* node, stduint function_type_id);
	stduint FindFunctionTypeNode(const uni::Nnode* node) const;
	const FrontendCFunctionType* GetFunctionType(stduint function_type_id) const;
	void AddStorage(const uni::Nnode* node, FrontendCStorageClass storage_class,
		bool is_weak = false);
	FrontendCStorageClass FindStorage(const uni::Nnode* node) const;
	bool IsWeak(const uni::Nnode* node) const;
	const FrontendCFunctionDeclaration* FindFunction(
		const uni::Nnode* node) const;
	const FrontendCTypedef* FindTypedef(const char* name,
		const uni::Nnode* use = nullptr) const;
	stduint FindRecord(const char* tag,
		const uni::Nnode* use = nullptr) const;
	stduint FindRecordInScope(const char* tag,
		const uni::Nnode* scope) const;
	const FrontendCRecord* GetRecord(stduint record_id) const;
	FrontendCRecord* GetRecord(stduint record_id);
	bool ResolveRecordMember(const FrontendCType& record_type,
		const char* name, FrontendCResolvedMember& result) const;
	bool ContainsFlexibleArray(const FrontendCType& type) const;
	stduint FindEnum(const char* tag, const uni::Nnode* use = nullptr) const;
	stduint FindEnumInScope(const char* tag, const uni::Nnode* scope) const;
	FrontendCTagReference FindTagInScope(const char* tag,
		const uni::Nnode* scope) const;
	FrontendCTagReference FindTag(const char* tag,
		const uni::Nnode* use = nullptr) const;
	const FrontendCEnum* GetEnum(stduint enum_id) const;
	FrontendCEnum* GetEnum(stduint enum_id);
	const FrontendCEnumerator* FindEnumerator(
		const char* name, const uni::Nnode* use) const;
	const FrontendCVariablyModifiedState* GetVariablyModifiedState(
		stduint state) const;
	const FrontendCGotoControl* FindGotoControl(
		const uni::Nnode* statement) const;
	stduint SizeBits(const FrontendCType& type,
		const FrontendCTargetInfo& target) const;
	stduint AlignBits(const FrontendCType& type,
		const FrontendCTargetInfo& target) const;
};

// Convert a scoped frontend token to the integer representation stored by Nnode.
constexpr stduint ToToken(FrontendCToken token) {
	return (stduint)token;
}

// Source text retained for one C frontend node when debug output is enabled.
struct FrontendCDebugSource {
	const uni::Nnode* node = nullptr;
	uni::String text;
};

// Source mapping consumed while lowering the C syntax tree to Clover IR.
struct FrontendCDebugInfo {
	uni::Vector<FrontendCDebugSource> sources;

	void Add(const uni::Nnode* node, const uni::String& text);
	const uni::String* Find(const uni::Nnode* node) const;
};

struct FrontendCSourceMap {
	struct Source {
		uni::String file;
		stduint parent = 0;
		stduint include_row = 0;
		stduint include_column = 0;
	};
	uni::Vector<Source> sources;

	stduint Add(const uni::String& file, stduint parent = 0,
		stduint row = 0, stduint column = 0) {
		Source source;
		source.file = file;
		source.parent = parent;
		source.include_row = row;
		source.include_column = column;
		return sources.Append(source) ? sources.Count() : 0;
	}
	const uni::String* Find(stduint id) const {
		return id && id <= sources.Count() ? &sources.begin()[id - 1].file : nullptr;
	}
	bool Precedes(stduint left_source, stduint left_row, stduint left_column,
		stduint right_source, stduint right_row, stduint right_column) const;
};

// Diagnostic destination and source identity shared by C frontend phases.
struct FrontendCDiagnostics {
	DiagnosticInterface* output = nullptr;
	const char* source_name = nullptr;
	FrontendCSourceMap* source_map = nullptr;
	stduint source_id = 0;

	void Report(DiagnosticStage stage, const char* message,
		const uni::Nnode* node = nullptr) const;
	void Report(DiagnosticStage stage, const char* message,
		stduint row, stduint column) const;
	void Report(DiagnosticStage stage, const char* message,
		stduint source, stduint row, stduint column) const;
};

namespace frontend_c_detail {

	// C and C++ share ABI data models, while retaining separate language standards and types.
	bool ResolveDataLayout(const FrontendOptions& options,
		const FrontendCDiagnostics& diagnostics, FrontendCTargetInfo& target);

	// A typed numeric bit pattern; symbolic addresses stay relocations.
	struct NumericConstant {
		uint64 bits = 0;
		uint64 high_bits = 0; // Upper word of a binary128 constant; zero for narrower values.
		FrontendCType type;
	};

	// Keep failure details independent of diagnostics for callers probing constants.
	struct ConstantFailure {
		const char* message = nullptr;
		const uni::Nnode* node = nullptr;
	};

	unsigned IntegerTypeBits(const FrontendCType& type,
		const FrontendCTargetInfo& target);
	FrontendCType SizeType(const FrontendCTargetInfo& target);
	FrontendCType PointerIntegerType(const FrontendCTargetInfo& target, bool is_signed);
	FrontendCType PromoteIntegerType(FrontendCType type,
		const FrontendCTargetInfo& target);
	FrontendCType CommonIntegerType(FrontendCType left, FrontendCType right,
		const FrontendCTargetInfo& target);
	FrontendCType CommonArithmeticType(FrontendCType left, FrontendCType right,
		const FrontendCTargetInfo& target);
	bool ConvertNumericConstant(NumericConstant& value,
		const FrontendCType& destination, const FrontendCTargetInfo& target);
	// Evaluate normalized C expressions without executing or reading runtime objects.
	bool EvaluateNumericConstant(const uni::Nnode* node,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		NumericConstant& value, ConstantFailure* failure = nullptr,
		bool allow_pointers = true);
	int64 SignedConstantValue(const NumericConstant& value,
		const FrontendCTargetInfo& target);

	// Parse one C99 integer constant and select its target-dependent C type.
	bool ParseIntegerLiteral(const char* text, const FrontendCTargetInfo& target,
		stdsint& value, FrontendCType& type);
	bool ParseCharacterLiteral(const char* text, const FrontendCTargetInfo& target,
		stdsint& value);
	bool ParseFloatingLiteral(const char* text, stdsint& bits, FrontendCType& type);
	bool ParseLongDoubleLiteral(const char* text, stdsint& low, stdsint& high);
	bool EvaluateIntegerConstant(uni::Nnode* node,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		stdsint& value);

	// Append each C operator stage only when its operands are ready to fold.
	void ListPostfixOperators(uni::Chain& operators);
	void ListPrefixOperators(uni::Chain& operators);
	void ListBinaryOperators(uni::Chain& operators);
	void ListTrailingOperators(uni::Chain& operators);
	// Distinguish parenthesized type names from ordinary grouped expressions.
	bool ParseCastOperators(uni::Nchain& syntax_tree,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info);
	bool PreserveCompoundLiteralSyntax(uni::Nchain& syntax_tree);
	bool PrepareCompoundLiterals(uni::Nchain& syntax_tree,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info);
	bool ParseConditionalOperators(uni::Nchain& syntax_tree,
		const FrontendCDiagnostics& diagnostics);
	bool ParseCallExpressions(uni::Nchain& syntax_tree);
	bool FinalizeEnums(uni::Nchain& syntax_tree,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info);
	bool FinalizeArrayBounds(const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info);
	bool FinalizeRecordLayouts(const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info);
	// Resolve labels and validate jumps across variably modified identifier scopes.
	bool AnalyzeControlFlow(uni::Nchain& syntax_tree,
		const FrontendCDiagnostics& diagnostics, FrontendCTypeInfo& type_info);
	// Parse one complete C type-name without modifying its syntax nodes.
	bool ParseTypeName(const uni::Nnode* node, FrontendCType& type,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		const uni::Nnode* end = nullptr);
	// Read pointer layers and their qualifiers in source order without changing syntax nodes.
	bool ParsePointerPrefix(const uni::Nnode*& current, const uni::Nnode* end,
		uni::Vector<FrontendCTypeLayer>& pointers);
	// Parse one normalized declarator using function suffixes prepared earlier.
	bool ParseDeclarator(uni::Nnode* node, FrontendCType& type,
		uni::Nnode*& identifier, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info, const uni::Nnode* end = nullptr);
	// Prepare function suffixes while parsing one declaration for the first time.
	bool PrepareDeclarator(uni::Nchain& syntax_tree, uni::Nnode* node,
		FrontendCType& type, uni::Nnode*& identifier,
		const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
		bool require_function_parameter_names = false,
		const uni::Nnode* end = nullptr,
		bool allow_unspecified_array_bound = false);
	// Normalize one function suffix parameter list and return its semantic signature.
	bool PrepareFunctionType(uni::Nchain& syntax_tree, uni::Nnode*& parameters,
		const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
		FrontendCFunctionType& function_type, bool require_names);
	// Isolate C99 designators before generic operator parsing handles their values.
	bool PrepareInitializer(uni::Nchain& syntax_tree, uni::Nnode* initializer,
		const FrontendCDiagnostics& diagnostics);

	// Classify C statements before and validate them after operator parsing.
	bool Prepare(uni::Nchain& syntax_tree, const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
		FrontendCDebugInfo* debug_info = nullptr);
	bool Validate(uni::Nchain& syntax_tree, const FrontendCDiagnostics& diagnostics);

	// Lower an analyzed C syntax tree to an in-memory Clover module.
	bool Lower(uni::Nchain& syntax_tree, clover::Module& module,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info,
		const FrontendCDebugInfo* debug_info = nullptr);

}

}

#endif
