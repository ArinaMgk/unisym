// UTF-8 C++-20 TAB4 CRLF
// Attribute: ArnCovenant Host[Allocation]
// LastCheck: 20240312
// AllAuthor: @dosconio
// ModuTitle: Nested Node and Syntax Parser
// Depend-on: Nnode.cpp Tnode.cpp
/*
	Copyright 2023 ArinaMgk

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

#include "../../../../inc/cpp/unisym"
#include "../../../../inc/cpp/nnode"
#include "../../../../inc/cpp/string"


static bool NestedTokenParse(uni::NestedParseUnit* npu);

namespace uni {
	// Origin from Haruno yo RFT27, principle of "Every action is a function, every object is in memory."; RFB19, RFV13, 20240706 Rewrite
	NestedParseUnit::NestedParseUnit(const TnodeChain& tchain, NodeChain* TOGCChain, stduint extn_fielen) : TokenOperatorGroupChain(TOGCChain) {
		chain = zalcof(NnodeChain);
		new (chain) NnodeChain(true);
		chain->extn_field = maxof(byteof(TnodeField), extn_fielen);

		// Structure for nested ---- Line ---> Nest ----
		if (auto crttn = (Tnode*)tchain.Root()) do chain->Append(crttn); while ((crttn = crttn->next));
	}

	bool NestedParseUnit::ParseParen(Nnode* tnod, bool merge_parensd,
		bool isolate_subscripts) {
		if (!tnod) return true;
		NnodeChain* chain = this->chain;
		bool state = true;
		Nnode* crt = tnod;
		bool exist_sym{ false };
		int cases;
		char c;
		// Below: for ( )
		stduint crtnest = 0;
		char crtnest_type = 0;// 0 or ( or [
		char crtnest_endp = 0;//(helpful)
		Nnode* last_parens = 0;

		// Process what are not prefix, suffix or midfix, whose priority is the highest
		// - paren     ()
		// - subscript []
		while (crt) {
			if (crt->type == tok_symbol) for0(i, StrLength(crt->addr)) {
				c = crt->addr[i];
				if (!crtnest_type && (c == '(' || c == '[' || c == '{') || (c == crtnest_type))
				{
					crtnest++;
					if (crtnest == 1) {
						last_parens = crt;
						crtnest_type = c;
						crtnest_endp = (c == '(') ? ')' : (c == '[') ? ']' : '}';
						//
						cases = chain->DivideSymbols(crt, 1, i);
						if (crtnest == 1 && (cases == NNODE_DIVSYM_TAIL || cases == NNODE_DIVSYM_MIDD))
						{
							exist_sym = true;
							if (tnod->getLeft()) tnod = tnod->getLeft();
						}
						break;
					}
				}
				else if (c == crtnest_endp)
				{
					crtnest--;
					if (crtnest == 0) {
						crtnest_type = crtnest_endp = 0;
						cases = chain->DivideSymbols(crt, 1, i);
						if (cases == NNODE_DIVSYM_HEAD || cases == NNODE_DIVSYM_MIDD) exist_sym = true;
						Nnode* fn = last_parens->getLeft();
						bool anonymity = !(last_parens->getLeft() && last_parens->getLeft()->type == tok_identy);
						//
						if (c == ')') {
							// a(b), +(b)
							if (anonymity) fn = chain->Append(nullptr, true, last_parens);
							NnodeBlock(fn, last_parens->next, crt->getLeft())->type = tok_func;// chain->Adopt(fn, last_parens->next, crt->getLeft());
							if (anonymity)
								*fn->GetTnodeField() = *last_parens->GetTnodeField();
							chain->Remove(last_parens); if (last_parens == tnod) tnod = fn;
							chain->Remove(crt);
						}
						else if (c == ']') {
							// [], +[a] => fn(NULL,a), a [ b ] => fn( a b )
							// e,g, (-a[1][2])[3], [a]([b][v]), ([(a)])
							Nnode* left_value = last_parens->getLeft();
							bool valued = left_value && maynotsym(left_value->type);
							if (anonymity && !valued) (fn = chain->Append(NULL, true, last_parens))->type = tok_string;
							chain->Exchange(fn, last_parens); xchgptr(fn, last_parens);// xchg a and [, now fn is a
							NnodeBlock(last_parens, last_parens->next, crt->getLeft())->type = tok_func;
							srs(last_parens->addr, StrHeap("operator[]"));
							chain->Remove(crt);
							fn = last_parens;
							if (isolate_subscripts) {
								Nnode* index = fn->subf ? fn->subf->next : nullptr;
								if (index && index->next) {
									Nnode* expression = chain->Append(nullptr, true, index);
									*expression->GetTnodeField() = *index->GetTnodeField();
									chain->Adopt(expression, index, index->Tail());
								}
							}
						}
						else {// {}
							fn = chain->Append(nullptr, true, last_parens);
							NnodeBlock(fn, last_parens->next, crt->getLeft())->type = tok_block;// chain->Adopt
							fn->GetTnodeField()->col = last_parens->GetTnodeField()->col;
							fn->GetTnodeField()->row = last_parens->GetTnodeField()->row;
							fn->GetTnodeField()->source_file =
								last_parens->GetTnodeField()->source_file;
							if (last_parens == crt) chain->Remove(last_parens);
							else {
								chain->Remove(last_parens);
								chain->Remove(crt);
							}
						}
						crt = fn;
						/* A C subscript is a separate expression; its leading parentheses
						   must never be combined with the array base as a function call. */
						Nnode* contents = fn->subf;
						if (c == ']' && isolate_subscripts)
							contents = contents ? contents->next : nullptr;
						if (!ParseParen(contents, merge_parensd, isolate_subscripts))
						{
							return false;
						}
						if (c == ')' && merge_parensd && fn->type == tok_func && !fn->addr) {
							if (fn->subf && fn->subf->next == 0) {
								Nnode* child = fn->subf;

								if (fn->isEldest()) {
									if (fn->pare) {
										fn->pare->subf = child;
									}
									else if (chain->Root() == fn) {
										chain->RootRef() = child;
									}
								}
								else {
									if (fn->left) fn->left->next = child; // 哥哥认弟弟
								}

								asserv(fn->next)->left = child;

								child->left = fn->left;
								child->next = fn->next;
								fn->subf = 0;// cut connection
								fn->left = fn->next = 0;// cut connection
								chain->Remove(fn);
								crt = child;
								if (fn == tnod) tnod = crt;
							}
						}
						/// exist_sym = 0; ま
						break;
					}
					else if (!last_parens) { // crtnest > 0
						return false;
					}
				}
			}
			else if (crt->subf) {
				if (!ParseParen(crt->subf, merge_parensd, isolate_subscripts))
					return false;
			}
			if (!crt) return true;
			crt = crt->next;
		}
		if (crtnest)
			return false;
		return true;
	}

	NestedParseUnit::~NestedParseUnit() {
		if (!this) return;
		// if (TokenOperatorGroupChain) {
		// 	TokenOperatorGroupChain->~NodeChain();
		// 	mfree(TokenOperatorGroupChain);
		// }
		if (chain) {
			chain->~NnodeChain();
			mfree(chain);
		}
	}

}
