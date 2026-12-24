// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Preprocessor Expressions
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

#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-preprocessor.hpp"

namespace uni::lango::frontend_c_preprocessor {

namespace {

	bool IsToken(const Token& token, const char* spelling) {
		return token.spelling.getByteCount() &&
			!StrCompare(token.spelling.reference(), spelling);
	}

	Value BooleanValue(bool value) {
		Value result;
		result.bits = value ? 1 : 0;
		return result;
	}

	Value CommonValue(Value value, bool make_unsigned) {
		value.is_unsigned = make_unsigned;
		return value;
	}

	class ExpressionParser {
	private:
		const uni::Vector<Token>* tokens = nullptr;
		const FrontendCDiagnostics* diagnostics = nullptr;
		const FrontendCTargetInfo* target = nullptr;
		LanguageMode language_mode = LanguageMode::C;
		stduint index = 0;
		bool valid = true;

		const Token* Peek() const {
			return index < tokens->Count() ? &tokens->begin()[index] : nullptr;
		}

		bool Match(const char* spelling) {
			const Token* token = Peek();
			if (!token || !IsToken(*token, spelling)) return false;
			index++;
			return true;
		}

		bool Error(const char* message, const Token* token = nullptr) {
			if (!token) token = Peek();
			stduint row = token ? token->row : 0;
			stduint column = token ? token->column : 0;
			diagnostics->Report(DiagnosticStage::Preprocessor,
				message, row, column);
			valid = false;
			return false;
		}

		// This Magice extension accepts only built-in scalar type names and pointers.
		Value ParseSizeof(bool evaluate) {
			const Token* sizeof_token = Peek();
			if (!Match("(")) {
				Error("Magice #if sizeof extension requires a type name in parentheses",
					sizeof_token);
				return {};
			}

			bool is_signed = false;
			bool is_unsigned = false;
			bool has_char = false;
			bool has_short = false;
			bool has_int = false;
			bool has_float = false;
			bool has_double = false;
			bool has_complex = false;
			bool has_bool = false;
			bool has_void = false;
			unsigned long_count = 0;
			unsigned pointer_count = 0;
			bool has_type_word = false;

			while (const Token* token = Peek()) {
				if (IsToken(*token, ")")) break;
				if (Match("*")) {
					pointer_count++;
					continue;
				}
				if (token->kind != TokenKind::Identifier) {
					Error("unsupported type in Magice #if sizeof extension", token);
					return {};
				}
				index++;
				if (IsToken(*token, "const") || IsToken(*token, "volatile") ||
					IsToken(*token, "restrict")) continue;
				has_type_word = true;
				if (IsToken(*token, "signed")) {
					if (is_signed || is_unsigned) {
						Error("invalid signedness in Magice #if sizeof type", token);
						return {};
					}
					is_signed = true;
				}
				else if (IsToken(*token, "unsigned")) {
					if (is_signed || is_unsigned) {
						Error("invalid signedness in Magice #if sizeof type", token);
						return {};
					}
					is_unsigned = true;
				}
				else if (IsToken(*token, "char")) {
					if (has_char) {
						Error("duplicate type specifier in Magice #if sizeof type", token);
						return {};
					}
					has_char = true;
				}
				else if (IsToken(*token, "short")) {
					if (has_short) {
						Error("duplicate type specifier in Magice #if sizeof type", token);
						return {};
					}
					has_short = true;
				}
				else if (IsToken(*token, "int")) {
					if (has_int) {
						Error("duplicate type specifier in Magice #if sizeof type", token);
						return {};
					}
					has_int = true;
				}
				else if (IsToken(*token, "long")) {
					if (++long_count > 2) {
						Error("too many long specifiers in Magice #if sizeof type", token);
						return {};
					}
				}
				else if (IsToken(*token, "float")) {
					if (has_float) {
						Error("duplicate type specifier in Magice #if sizeof type", token);
						return {};
					}
					has_float = true;
				}
				else if (IsToken(*token, "_Complex")) {
					if (has_complex) {
						Error("duplicate _Complex type specifier", token);
						return {};
					}
					has_complex = true;
				}
				else if (IsToken(*token, "double")) {
					if (has_double) {
						Error("duplicate type specifier in Magice #if sizeof type", token);
						return {};
					}
					has_double = true;
				}
				else if (IsToken(*token, "_Bool") ||
					(language_mode == LanguageMode::Cpp && IsToken(*token, "bool"))) {
					if (has_bool) {
						Error("duplicate type specifier in Magice #if sizeof type", token);
						return {};
					}
					has_bool = true;
				}
				else if (IsToken(*token, "void")) {
					if (has_void) {
						Error("duplicate type specifier in Magice #if sizeof type", token);
						return {};
					}
					has_void = true;
				}
				else {
					Error("unsupported type in Magice #if sizeof extension", token);
					return {};
				}
			}

			if (!has_type_word || !Match(")")) {
				Error("expected a supported type name in Magice #if sizeof extension",
					sizeof_token);
				return {};
			}

			unsigned type_bits = 0;
			bool valid_type = true;
			if (has_void) valid_type = !(has_char || has_short || has_int ||
				long_count || has_float || has_double || has_bool || is_signed ||
				is_unsigned);
			else if (has_bool) valid_type = !(has_char || has_short || has_int ||
				long_count || has_float || has_double || is_signed || is_unsigned);
			else if (has_float) valid_type = !(has_char || has_short || has_int ||
				long_count || has_double || has_bool || has_void || is_signed ||
				is_unsigned);
			else if (has_double) valid_type = !(has_char || has_short || has_int ||
				long_count > 1 || has_bool || has_void || is_signed || is_unsigned);
			else if (has_char) valid_type = !(has_short || has_int || long_count ||
				has_bool || has_void);
			else valid_type = !(has_bool || has_void ||
				(has_short && long_count));

			if (!valid_type || (has_complex && !(has_float || has_double)) ||
				(has_void && !pointer_count)) {
				Error("invalid or incomplete type in Magice #if sizeof extension",
					sizeof_token);
				return {};
			}
			if (pointer_count) type_bits = target->pointer_bits;
			else if (has_char) type_bits = target->char_bits;
			else if (has_short) type_bits = target->short_bits;
			else if (has_float) type_bits = target->float_bits;
			else if (has_double) type_bits = long_count ?
				target->long_double_bits : target->double_bits;
			else if (has_bool) type_bits = target->char_bits;
			else if (long_count > 1) type_bits = target->long_long_bits;
			else if (long_count) type_bits = target->long_bits;
			else type_bits = target->int_bits;
			if (has_complex && !pointer_count) type_bits *= 2;

			if (!target->char_bits || !type_bits) {
				Error("target has no size for Magice #if sizeof type", sizeof_token);
				return {};
			}
			Value result;
			result.bits = (type_bits + target->char_bits - 1) / target->char_bits;
			result.is_unsigned = true;
			return evaluate ? result : Value();
		}

		Value ParsePrimary(bool evaluate) {
			const Token* token = Peek();
			if (!token) {
				Error("expected expression after #if");
				return {};
			}
			if (Match("(")) {
				Value value = ParseConditional(evaluate);
				if (!Match(")")) Error("expected ')' in #if expression");
				return value;
			}
			index++;
			if (token->kind == TokenKind::PPNumber) {
				stdsint literal = 0;
				FrontendCType type;
				if (!frontend_c_detail::ParseIntegerLiteral(
					token->spelling.reference(), *target, literal, type) ||
					!type.IsInteger()) {
					Error("#if requires an integer constant", token);
					return {};
				}
				Value value;
				value.bits = (uint64)(sint64)literal;
				value.is_unsigned = !type.is_signed;
				return value;
			}
			if (token->kind == TokenKind::CharacterConstant) {
				stduint length = token->spelling.getByteCount();
				uni::String contents;
				if (length >= 2)
					for (stduint offset = 1; offset + 1 < length; offset++)
						contents << token->spelling[offset];
				stdsint literal = 0;
				if (!frontend_c_detail::ParseCharacterLiteral(
					contents.reference(), *target, literal)) {
					Error("invalid character constant in #if expression", token);
					return {};
				}
				Value value;
				value.bits = (uint64)(sint64)literal;
				return value;
			}
			Error("invalid token in #if expression", token);
			return {};
		}

		Value ParseUnary(bool evaluate) {
			const Token* token = Peek();
			if (token && token->kind == TokenKind::Identifier &&
				IsToken(*token, "sizeof")) {
				index++;
				return ParseSizeof(evaluate);
			}
			if (Match("+")) return ParseUnary(evaluate);
			if (Match("-")) {
				Value value = ParseUnary(evaluate);
				if (evaluate) value.bits = uint64(0) - value.bits;
				return value;
			}
			if (Match("!")) return BooleanValue(!ParseUnary(evaluate).Truth());
			if (Match("~")) {
				Value value = ParseUnary(evaluate);
				if (evaluate) value.bits = ~value.bits;
				return value;
			}
			return ParsePrimary(evaluate);
		}

		Value ParseMultiplicative(bool evaluate) {
			Value left = ParseUnary(evaluate);
			for (;;) {
				const Token* operation = Peek();
				if (!operation || (!IsToken(*operation, "*") &&
					!IsToken(*operation, "/") && !IsToken(*operation, "%")))
					return left;
				index++;
				Value right = ParseUnary(evaluate);
				if (!evaluate || !valid) continue;
				bool unsigned_operation = left.is_unsigned || right.is_unsigned;
				if (IsToken(*operation, "*")) left.bits *= right.bits;
				else {
					if (!right.bits) {
						Error("division by zero in #if expression", operation);
						return {};
					}
					if (unsigned_operation) {
						left.bits = IsToken(*operation, "/") ?
							left.bits / right.bits : left.bits % right.bits;
					}
					else {
						sint64 signed_left = (sint64)left.bits;
						sint64 signed_right = (sint64)right.bits;
						if (signed_left == (sint64)(uint64(1) << 63) && signed_right == -1) {
							Error("signed division overflows in #if expression", operation);
							return {};
						}
						left.bits = (uint64)(IsToken(*operation, "/") ?
							signed_left / signed_right : signed_left % signed_right);
					}
				}
				left.is_unsigned = unsigned_operation;
			}
		}

		Value ParseAdditive(bool evaluate) {
			Value left = ParseMultiplicative(evaluate);
			for (;;) {
				const Token* operation = Peek();
				if (!operation || (!IsToken(*operation, "+") && !IsToken(*operation, "-")))
					return left;
				index++;
				Value right = ParseMultiplicative(evaluate);
				if (evaluate && valid)
					left.bits = IsToken(*operation, "+") ?
						left.bits + right.bits : left.bits - right.bits;
				left.is_unsigned = left.is_unsigned || right.is_unsigned;
			}
		}

		Value ParseShift(bool evaluate) {
			Value left = ParseAdditive(evaluate);
			for (;;) {
				const Token* operation = Peek();
				if (!operation || (!IsToken(*operation, "<<") && !IsToken(*operation, ">>")))
					return left;
				index++;
				Value right = ParseAdditive(evaluate);
				if (!evaluate || !valid) continue;
				if (right.bits >= 64) {
					Error("shift count is outside the supported range", operation);
					return {};
				}
				if (IsToken(*operation, "<<")) left.bits <<= right.bits;
				else if (left.is_unsigned) left.bits >>= right.bits;
				else left.bits = (uint64)((sint64)left.bits >> right.bits);
			}
		}

		Value ParseRelational(bool evaluate) {
			Value left = ParseShift(evaluate);
			for (;;) {
				const Token* operation = Peek();
				if (!operation || (!IsToken(*operation, "<") &&
					!IsToken(*operation, "<=") && !IsToken(*operation, ">") &&
					!IsToken(*operation, ">="))) return left;
				index++;
				Value right = ParseShift(evaluate);
				if (!evaluate || !valid) {
					left = {};
					continue;
				}
				bool result;
				if (left.is_unsigned || right.is_unsigned) {
					if (IsToken(*operation, "<")) result = left.bits < right.bits;
					else if (IsToken(*operation, "<=")) result = left.bits <= right.bits;
					else if (IsToken(*operation, ">")) result = left.bits > right.bits;
					else result = left.bits >= right.bits;
				}
				else {
					sint64 signed_left = (sint64)left.bits;
					sint64 signed_right = (sint64)right.bits;
					if (IsToken(*operation, "<")) result = signed_left < signed_right;
					else if (IsToken(*operation, "<=")) result = signed_left <= signed_right;
					else if (IsToken(*operation, ">")) result = signed_left > signed_right;
					else result = signed_left >= signed_right;
				}
				left = BooleanValue(result);
			}
		}

		Value ParseEquality(bool evaluate) {
			Value left = ParseRelational(evaluate);
			for (;;) {
				const Token* operation = Peek();
				if (!operation || (!IsToken(*operation, "==") && !IsToken(*operation, "!=")))
					return left;
				index++;
				Value right = ParseRelational(evaluate);
				if (evaluate && valid) left = BooleanValue(IsToken(*operation, "==") ?
					left.bits == right.bits : left.bits != right.bits);
				else left = {};
			}
		}

		Value ParseBitAnd(bool evaluate) {
			Value left = ParseEquality(evaluate);
			while (Match("&")) {
				Value right = ParseEquality(evaluate);
				if (evaluate && valid) left.bits &= right.bits;
				left.is_unsigned = left.is_unsigned || right.is_unsigned;
			}
			return left;
		}

		Value ParseBitXor(bool evaluate) {
			Value left = ParseBitAnd(evaluate);
			while (Match("^")) {
				Value right = ParseBitAnd(evaluate);
				if (evaluate && valid) left.bits ^= right.bits;
				left.is_unsigned = left.is_unsigned || right.is_unsigned;
			}
			return left;
		}

		Value ParseBitOr(bool evaluate) {
			Value left = ParseBitXor(evaluate);
			while (Match("|")) {
				Value right = ParseBitXor(evaluate);
				if (evaluate && valid) left.bits |= right.bits;
				left.is_unsigned = left.is_unsigned || right.is_unsigned;
			}
			return left;
		}

		Value ParseLogicalAnd(bool evaluate) {
			Value left = ParseBitOr(evaluate);
			while (Match("&&")) {
				bool left_truth = left.Truth();
				Value right = ParseBitOr(evaluate && left_truth);
				if (evaluate) left = BooleanValue(left_truth && right.Truth());
			}
			return left;
		}

		Value ParseLogicalOr(bool evaluate) {
			Value left = ParseLogicalAnd(evaluate);
			while (Match("||")) {
				bool left_truth = left.Truth();
				Value right = ParseLogicalAnd(evaluate && !left_truth);
				if (evaluate) left = BooleanValue(left_truth || right.Truth());
			}
			return left;
		}

		Value ParseConditional(bool evaluate) {
			Value condition = ParseLogicalOr(evaluate);
			if (!Match("?")) return condition;
			bool condition_truth = condition.Truth();
			Value true_value = ParseConditional(evaluate && condition_truth);
			if (!Match(":")) {
				Error("expected ':' in #if conditional expression");
				return {};
			}
			Value false_value = ParseConditional(evaluate && !condition_truth);
			if (!evaluate) return {};
			Value result = condition_truth ? true_value : false_value;
			return CommonValue(result,
				true_value.is_unsigned || false_value.is_unsigned);
		}

	public:
		ExpressionParser(const uni::Vector<Token>& expression,
			const FrontendCDiagnostics& diagnostic_output,
			const FrontendCTargetInfo& target_information, LanguageMode mode) :
			tokens(&expression), diagnostics(&diagnostic_output),
			target(&target_information), language_mode(mode) {}

		bool Parse(Value& value) {
			if (!tokens->Count()) return Error("#if requires an expression");
			value = ParseConditional(true);
			if (valid && index != tokens->Count())
				return Error("unexpected token in #if expression");
			return valid;
		}
	};

}

bool Preprocessor::EvaluateIfExpression(const uni::Vector<Token>& input,
	stduint begin, stduint end, Value& value) {
	struct ConditionalExpansionScope {
		bool& active;
		bool previous;
		ConditionalExpansionScope(bool& state) : active(state), previous(state) { active = true; }
		~ConditionalExpansionScope() { active = previous; }
	} conditional_expansion_scope(evaluating_if_expression);
	uni::Vector<Token> protected_expression;
	for (stduint index = begin; index < end;) {
		const Token& token = input.begin()[index];
		if (token.kind != TokenKind::Identifier ||
			StrCompare(token.spelling.reference(), "defined")) {
			protected_expression.Append(token);
			index++;
			continue;
		}
		stduint operand = index + 1;
		while (operand < end && input.begin()[operand].kind == TokenKind::Newline)
			operand++;
		bool parenthesized = operand < end && IsToken(input.begin()[operand], "(");
		if (parenthesized) {
			operand++;
			while (operand < end && input.begin()[operand].kind == TokenKind::Newline)
				operand++;
		}
		if (operand >= end || input.begin()[operand].kind != TokenKind::Identifier)
			return Report("defined requires an identifier", token);
		const Token& name = input.begin()[operand++];
		if (parenthesized) {
			while (operand < end && input.begin()[operand].kind == TokenKind::Newline)
				operand++;
			if (operand >= end || !IsToken(input.begin()[operand], ")"))
				return Report("expected ')' after defined operand", token);
			operand++;
		}
		Token result = token;
		result.kind = TokenKind::PPNumber;
		result.spelling = FindMacro(name.spelling.reference()) ? "1" : "0";
		protected_expression.Append(result);
		index = operand;
	}

	uni::Vector<Token> expanded;
	uni::Vector<uni::String> disabled;
	if (!ExpandSequence(protected_expression, 0, protected_expression.Count(),
		expanded, disabled, 0)) return false;
	uni::Vector<Token> normalized;
	for (stduint index = 0; index < expanded.Count();) {
		Token token = expanded.begin()[index++];
		if (token.kind == TokenKind::Newline) continue;
		if (token.kind == TokenKind::Identifier &&
			!StrCompare(token.spelling.reference(), "sizeof")) {
			normalized.Append(token);
			if (index < expanded.Count() &&
				IsToken(expanded.begin()[index], "(")) {
				stduint depth = 0;
				do {
					Token operand = expanded.begin()[index++];
					if (operand.kind != TokenKind::Newline) normalized.Append(operand);
					if (IsToken(operand, "(")) depth++;
					else if (IsToken(operand, ")") && depth) depth--;
				} while (index < expanded.Count() && depth);
			}
			continue;
		}
		if (token.kind == TokenKind::Identifier) {
			bool is_true = language_mode == LanguageMode::Cpp &&
				!StrCompare(token.spelling.reference(), "true");
			token.kind = TokenKind::PPNumber;
			token.spelling = is_true ? "1" : "0";
		}
		normalized.Append(token);
	}
	ExpressionParser parser(normalized, diagnostics, *target, language_mode);
	return parser.Parse(value);
}

}
