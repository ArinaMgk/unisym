// UTF-8 
// @ArinaMgk
// AASM: Preprocessor
#include "../inc/c/stdinc.h"

#include "inc/aasm.h"
#include "../inc/cpp/Lango/Archend.hpp"
#include "../inc/cpp/Lango/Archend/x86/data/tokens.h"
#include <stdarg.h>
#include <ctype.h>
#include "inc/hashtbl.hpp"
#include "../inc/cpp/pnode"
_ESYM_C char* getenv(const char* name);

// ---- ---- LOC DEF ---- ---- //

static AssemblySession* assembly_session;

/* Typical flow of text through preproc
 *
 * [pp_getline] gets tokenized lines, either
 *
 *   from a macro expansion
 *
 * or
 *   {
 *   read_line  gets raw text from stdmacpos, or predef, or current input file
 *   tokenize   converts to tokens
 *   }
 *
 * [expand_mmac_params] is used to expand %1 etc., unless a macro is being
 * defined or a false conditional is being processed (%0, %1, %+1, %-1, %%foo
 *
 * [do_directive] checks for directives
 *
 * [expand_smacro] is used to expand single line macros
 *
 * [expand_mmacro] is used to expand multi-line macros
 *
 * [detoken] is used to convert the line back to text
 */



/*
*Note on the storage of both SMacro and MMacros: the hash table
* indexes them case-insensitively, and we then have to go through a
* linked list of potential case aliases (and, for MMacros, parameter
* ranges); this is to preserve the matching semantics of the earlier
* code.  If the number of case aliases for a specific macro is a
* performance issue, you may want to reconsider your coding style.
*/

struct Cond;
struct Line;
struct SMacro;
using Token = uni::Pnode;

struct SMacro {
	SMacro *next;
	char *name;
	bool casesense;
	bool in_progress;
	unsigned int nparam;
	Token *expansion;
};// def of single-line macro

/*
 * Store the definition of a multi-line macro. This is also used to
 * store the interiors of `%rep...%endrep' blocks, which are
 * effectively self-re-invoking multi-line macros which simply
 * don't have a name or bother to appear in the hash tables. %rep
 * blocks are signified by having a NULL `name' field.
 *
 * In a MMacro describing a `%rep' block, the `in_progress' field
 * isn't merely boolean, but gives the number of repeats left to
 * run.
 *
 * The `next' field is used for storing MMacros in hash tables; the
 * `next_active' field is for stacking them on istk entries.
 *
 * When a MMacro is being expanded, `params', `iline', `nparam',
 * `paramlen', `rotate' and `unique' are local to the invocation.
 */
struct MMacro {
	MMacro *next;
	char *name;
	int nparam_min, nparam_max;
	bool casesense;
	bool plus;                   /* is the last parameter greedy? */
	bool nolist;                 /* is this macro listing-inhibited? */
	int64_t in_progress;
	Token *dlist;               /* All defaults as one list */
	Token **defaults;           /* Parameter default pointers */
	int ndefs;                  /* number of default parameters */
	Line *expansion;

	MMacro *next_active;
	MMacro *rep_nest;           /* used for nesting %rep */
	Token **params;             /* actual parameters */
	Token *iline;               /* invocation line */
	unsigned int nparam, rotate;
	int *paramlen;
	uint64_t unique;
	int lineno;                 /* Current line number on expansion */
};

/*
 * The context stack is composed of a linked list of these.
 */
struct Context {
	Context *next;
	char *name;
	hash_table localmac;
	uint32_t number;
};

/*
 * This is the internal form which we break input lines up into.
 * Typically stored in linked lists.
 *
 * Note that `type' serves a double meaning: TOK_SMAC_PARAM is not
 * necessarily used as-is, but is intended to denote the number of
 * the substituted parameter. So in the definition
 *
 *     %define a(x,y) ( (x) & ~(y) )
 *
 * the token representing `x' will have its type changed to
 * TOK_SMAC_PARAM, but the one representing `y' will be
 * TOK_SMAC_PARAM+1.
 *
 * TOK_INTERNAL_STRING is a dirty hack: it's a single string token
 * which doesn't need quotes around it. Used in the pre-include
 * mechanism as an alternative to trying to find a sensible type of
 * quote to use on the filename we were passed.
 */
enum pp_token_type {
	TOK_NONE = 0, TOK_WHITESPACE, TOK_COMMENT, TOK_ID,
	TOK_PREPROC_ID, TOK_STRING,
	TOK_NUMBER, TOK_FLOAT, TOK_SMAC_END, TOK_OTHER,
	TOK_INTERNAL_STRING,
	TOK_PREPROC_Q, TOK_PREPROC_QQ,
	TOK_PASTE,			/* %+ */
	TOK_INDIRECT,		/* %[...] */
	TOK_SMAC_PARAM,		/* MUST BE LAST IN THE LIST!!! */
	TOK_MAX = INT_MAX		/* Keep compiler from reducing the range */
};

struct PreprocessorTokenField {
	uni::TnodeField location;
	union {
		SMacro *mac;
		size_t len;
	} auxiliary;
};

/*
 * Multi-line macro definitions are stored as a linked list of
 * these, which is essentially a container to allow several linked
 * lists of Tokens.
 *
 * Note that in this module, linked lists are treated as stacks
 * wherever possible. For this reason, Lines are _pushed_ on to the
 * `expansion' field in MMacro structures, so that the linked list,
 * if walked, would give the macro lines in reverse order; this
 * means that we can walk the list when expanding a macro, and thus
 * push the lines on to the `expansion' field in _istk_ in reverse
 * order (so that when popped back off they are in the right
 * order). It may seem cockeyed, and it relies on my design having
 * an even number of steps in, but it works...
 *
 * Some of these structures, rather than being actual lines, are
 * markers delimiting the end of the expansion of a given macro.
 * This is for use in the cycle-tracking and %rep-handling code.
 * Such structures have `finishes' non-NULL, and `first' NULL. All
 * others have `finishes' NULL, but `first' may still be NULL if
 * the line is blank.
 */
struct Line {
	Line* next;
	MMacro* finishes;
	Token* first;
};

/*
 * To handle an arbitrary level of file inclusion, we maintain a
 * stack (ie linked list) of these things.
 */
struct Include {
	Include* next;
	FILE* fp;
	Cond* conds;
	Line* expansion;
	char* fname;
	int lineno, lineinc;
	MMacro* mstk;               /* stack of active macros/reps */
};

/*
 * Include search path. This is simply a list of strings which get
 * prepended, in turn, to the name of an include file, in an
 * attempt to find the file if it's not in the current directory.
 */
struct IncPath {
	IncPath* next;
	char* path;
};

/*
 * Conditional assembly: we maintain a separate stack of these for
 * each level of file inclusion. (The only reason we keep the
 * stacks separate is to ensure that a stray `%endif' in a file
 * included from within the true branch of a `%if' won't terminate
 * it and cause confusion: instead, rightly, it'll cause an error.)
 */
struct Cond {
	Cond* next;
	int state;
};
enum {
	/*
	 * These states are for use just after %if or %elif: IF_TRUE
	 * means the condition has evaluated to truth so we are
	 * currently emitting, whereas IF_FALSE means we are not
	 * currently emitting but will start doing so if a %else comes
	 * up. In these states, all directives are admissible: %elif,
	 * %else and %endif. (And of course %if.)
	 */
	COND_IF_TRUE, COND_IF_FALSE,
	/*
	 * These states come up after a %else: ELSE_TRUE means we're
	 * emitting, and ELSE_FALSE means we're not. In ELSE_* states,
	 * any %elif or %else will cause an error.
	 */
	COND_ELSE_TRUE, COND_ELSE_FALSE,
	/*
	 * These states mean that we're not emitting now, and also that
	 * nothing until %endif will be emitted at all. COND_DONE is
	 * used when we've had our moment of emission
	 * and have now started seeing %elifs. COND_NEVER is used when
	 * the condition construct in question is contained within a
	 * non-emitting branch of a larger condition construct,
	 * or if there is an error.
	 */
	COND_DONE, COND_NEVER
};
#define emitting(x) ( (x) == COND_IF_TRUE || (x) == COND_ELSE_TRUE )

/*
 * These defines are used as the possible return values for do_directive
 */
#define NO_DIRECTIVE_FOUND  0
#define DIRECTIVE_FOUND	    1

 /*
  * Condition codes. Note that we use c_ prefix not C_ because C_ is
  * used in aasm.h for the "real" condition codes. At _this_ level,
  * we treat CXZ and ECXZ as condition codes, albeit non-invertible
  * ones, so we need a different enum...
  */
static const char* const conditions[] = {
	"a", "ae", "b", "be", "c", "cxz", "e", "ecxz", "g", "ge", "l", "le",
	"na", "nae", "nb", "nbe", "nc", "ne", "ng", "nge", "nl", "nle", "no",
	"np", "ns", "nz", "o", "p", "pe", "po", "rcxz", "s", "z"
};
enum pp_conds {
	c_A, c_AE, c_B, c_BE, c_C, c_CXZ, c_E, c_ECXZ, c_G, c_GE, c_L, c_LE,
	c_NA, c_NAE, c_NB, c_NBE, c_NC, c_NE, c_NG, c_NGE, c_NL, c_NLE, c_NO,
	c_NP, c_NS, c_NZ, c_O, c_P, c_PE, c_PO, c_RCXZ, c_S, c_Z,
	c_none = -1
};
static const enum pp_conds inverse_ccs[] = {
	c_NA, c_NAE, c_NB, c_NBE, c_NC, c_none, c_NE,c_none, c_NG, c_NGE, c_NL, c_NLE,
	c_A, c_AE, c_B, c_BE, c_C, c_E, c_G, c_GE, c_L, c_LE, c_O, c_P, c_S,
	c_Z, c_NO, c_NP, c_PO, c_PE, c_none, c_NS, c_NZ
};

/*
 * Directive names.
 */
 /* If this is a an IF, ELIF, ELSE or ENDIF keyword */
static int is_condition(enum preproc_token arg)
{
	return PP_IS_COND(arg) || (arg == PP_ELSE) || (arg == PP_ENDIF);
}

/* For TASM compatibility we need to be able to recognise TASM compatible
 * conditional compilation directives. Using the NASM pre-processor does
 * not work, so we look for them specifically from the following list and
 * then jam in the equivalent NASM directive into the input stream.
 */

enum {
	TM_ARG, TM_ELIF, TM_ELSE, TM_ENDIF, TM_IF, TM_IFDEF, TM_IFDIFI,
	TM_IFNDEF, TM_INCLUDE, TM_LOCAL
};

static const char* const tasm_directives[] = {
	"arg", "elif", "else", "endif", "if", "ifdef", "ifdifi",
	"ifndef", "include", "local"
};
//{TODO} static
_ESYM_C{
int StackSize = 4;
const char* StackPointer = "ebp";
int ArgOffset = 8;
int LocalOffset = 0;
evalfunc prep_evaluate;
#define evaluate prep_evaluate

int pass;                /* HACK: pass 0 = generate dependencies only */
StrList** dephead, ** deptail; /* Dependency list */
uint64_t unique;    /* unique identifier numbers */
Line* predef = NULL;
bool do_predef;
ListGen* list;
struct hash_table mmacros;// The current set of multi-line macros we have defined.
struct hash_table smacros;// The current set of single-line macros we have defined.
MMacro* defining;// The multi-line macro we are currently defining, or the %rep block we are currently reading, if any.
uint64_t nested_mac_count;
uint64_t nested_rep_count;
}
/*
 * The number of macro parameters to allocate space for at a time.
 */
#define PARAM_DELTA 16

 /*
  * The standard macro set: defined in macros.c in the array aasm_stdmac.
  * This gives our position in the macro set, when we're processing it.
  */
  //{TODO} static
_ESYM_C macros_t* stdmacpos = NULL;

/*
 * The extra standard macros that come from the object format, if
 * any.
 */
 //{TODO} static
_ESYM_C macros_t* extrastdmac = NULL;
_ESYM_C bool any_extrastdmac = NULL;

/*
 * Tokens are allocated in blocks to improve speed
 */
#define TOKEN_BLOCKSIZE 4096
static uni::Pchain token_pool(sizeof(PreprocessorTokenField), TOKEN_BLOCKSIZE);

static PreprocessorTokenField& token_field(Token* token)
{
	return *(PreprocessorTokenField*)token_pool.GetExtnField(token);
}

static const PreprocessorTokenField& token_field(const Token* token)
{
	return *(const PreprocessorTokenField*)token_pool.GetExtnField(token);
}

/*
 * Macros for safe checking of token pointers, avoid *(NULL)
 */
#define tok_type_(x,t) ((x) && (x)->type == (t))
#define skip_white_(x) if (tok_type_((x), TOK_WHITESPACE)) (x)=(x)->next
#define tok_is_(x,v) (tok_type_((x), TOK_OTHER) && !StrCompare((x)->addr,(v)))
#define tok_isnt_(x,v) ((x) && ((x)->type!=TOK_OTHER || StrCompare((x)->addr,(v))))

//{TODO} static:
extern "C"     Context* cstk  = NULL;
extern "C"     Include* istk  = NULL;
extern "C"     IncPath* ipath = NULL;

static void verror(loglevel_t severity, const char* fmt, va_list arg)
{
	char buff[1024];
	vsnprintf(buff, sizeof(buff), fmt, arg);
	if (istk && istk->mstk && istk->mstk->name)
		aasm_log(severity, "(%s:%d) %s", istk->mstk->name, istk->mstk->lineno, buff);
	else
		aasm_log(severity, "%s", buff);
}
/*
 * Since preprocessor always operate only on the line that didn't
 * arrived yet, we should always use ERR_OFFBY1.
 */
static void error_common(loglevel_t severity, const char* fmt, ...)
{
	va_list arg;
	/* If we're in a dead branch of IF or something like it, ignore the error */
	if (istk && istk->conds && !emitting(istk->conds->state))
		return;
	va_start(arg, fmt);
	verror(severity, fmt, arg);
	va_end(arg);
}

/*
 * Because %else etc are evaluated in the state context
 * of the previous branch, errors might get lost with error():
 *   %if 0 ... %else trailing garbage ... %endif
 * So %else etc should report errors with this function.
 */
static void error_precond(int severity, const char* fmt, ...)
{
	va_list arg;

	/* Only ignore the error if it's really in a dead branch */
	if (istk && istk->conds && istk->conds->state == COND_NEVER)
		return;

	va_start(arg, fmt);
	verror((loglevel_t)severity, fmt, arg);
	va_end(arg);
}
#define aasm_log error_common

static void make_tok_num(Token* tok, int64_t val)
{
	char numbuf[20];
	snprintf(numbuf, sizeof(numbuf), "%" PRId64 "", val);
	tok->addr = StrHeap(numbuf);
	tok->type = TOK_NUMBER;
}



// ---- ---- Preprocessor ---- ---- //


void Preprocessor::include_path(char* path) {
	IncPath *i;

	i = malcof(IncPath);
	i->path = path ? StrHeap(path) : NULL;
	i->next = NULL;

	if (ipath != NULL) {
		IncPath *j = ipath;
		while (j->next != NULL)
			j = j->next;
		j->next = i;
	} else {
		ipath = i;
	}
}

static Token* new_Token(Token* next, stduint type,
	const char* text, int txtlen);
static Token* clone_Token(Token* next, const Token* source);
static Token* delete_Token(Token* t);
void Preprocessor::pre_include(char* fname) {
	Token* inc, * space, * name;
	Line* l;

	name = new_Token(NULL, TOK_INTERNAL_STRING, fname, 0);
	space = new_Token(name, TOK_WHITESPACE, NULL, 0);
	inc = new_Token(space, TOK_PREPROC_ID, "%include", 0);

	l = malcof(Line);
	l->next = predef;
	l->first = inc;
	l->finishes = NULL;
	predef = l;
}

static Token* tokenize(char* line);
static char* detoken(Token* tlist, bool expand_locals);
void Preprocessor::pre_define(char* definition) {
	Token *def, *space;
	Line *l;
	char *equals;

	equals = (char*)StrIndexChar(definition, '=');
	space = new_Token(NULL, TOK_WHITESPACE, NULL, 0);
	def = new_Token(space, TOK_PREPROC_ID, "%define", 0);
	if (equals)
		*equals = ' ';
	space->next = tokenize(definition);
	if (equals)
		*equals = '=';

	l = malcof(Line);
	l->next = predef;
	l->first = def;
	l->finishes = NULL;
	predef = l;
}

void Preprocessor::pre_undefine(char* definition) {
	Token* def, * space;

	space = new_Token(NULL, TOK_WHITESPACE, NULL, 0);
	def = new_Token(space, TOK_PREPROC_ID, "%undef", 0);
	space->next = tokenize(definition);

	Line* l = malcof(Line);
	l->next = predef;
	l->first = def;
	l->finishes = NULL;
	predef = l;
}

/*
 * This function is used to assist with "runtime" preprocessor
 * directives. (e.g. pp_runtime("%define __BITS__ 64");)
 *
 * ERRORS ARE IGNORED HERE, SO MAKE COMPLETELY SURE THAT YOU
 * PASS A VALID STRING TO THIS FUNCTION!!!!!
 */

static void free_tlist(Token* list);
static int do_directive(Token* tline);
void Preprocessor::runtime(char* definition) {
	/*
	 * This function is used to assist with "runtime" preprocessor
	 * directives. (e.g. pp_runtime("%define __BITS__ 64");)
	 *
	 * ERRORS ARE IGNORED HERE, SO MAKE COMPLETELY SURE THAT YOU
	 * PASS A VALID STRING TO THIS FUNCTION!!!!!
	 */
	Token* def;

	def = tokenize(definition);
	if (do_directive(def) == NO_DIRECTIVE_FOUND)
		free_tlist(def);
}


void Preprocessor::extra_stdmac(macros_t* macros) {
	extrastdmac = macros;
}

void Preprocessor::SetAssemblySession(AssemblySession* session) {
	assembly_session = session;
}

// ---- ---- STATIC ---- ---- //

/*
 *  this function creates a new Token and passes a pointer to it
 *  back to the caller.  It sets the type and text elements, and
 *  also the auxiliary and next elements to NULL.
 */
static Token *new_Token(Token * next, stduint type, const char *text, int txtlen)
{
	Token *t = (Token*)token_pool.Acquire();
	t->next = next;
	t->type = type;
	token_field(t).location.row = src_get_linnum();
	token_field(t).location.col = 0;
	if (type == TOK_WHITESPACE || text == NULL) {
		t->addr = NULL;
	} else {
		if (txtlen == 0)
			txtlen = StrLength(text);
		t->addr = (char*)malc(txtlen+1);
		MemCopyN(t->addr, text, txtlen);
		t->addr[txtlen] = '\0';
	}
	return t;
}

static Token *clone_Token(Token *next, const Token *source)
{
	Token *token = new_Token(next, source->type, source->addr, 0);
	token_field(token).location = token_field(source).location;
	return token;
}

static void inherit_token_location(Token *token, const Token *source)
{
	token_field(token).location = token_field(source).location;
}

static Token *delete_Token(Token * t)
{
	Token *next = t->next;
	memf(t->addr);
	token_pool.Release(t);
	return next;
}

// ----

/*
 * Tokenize a line of text. This is a very simple process since we
 * don't need to parse the value out of e.g. numeric tokens: we
 * simply split one string into many.
 */
static Token *tokenize(char *line)
{
	char c, *p = line;
	char *line_begin = line;
	pp_token_type type;
	Token *list = NULL;
	Token *t, **tail = &list;

	while (*line) {
		p = line;
		if (*p == '%') {
			p++;
		if (*p == '+' && !ascii_isdigit(p[1])) {
		p++;
		type = TOK_PASTE;
		} else if (ascii_isdigit(*p) ||
			   ((*p == '-' || *p == '+') && ascii_isdigit(p[1]))) {
				do {
					p++;
				}
				while (ascii_isdigit(*p));
				type = TOK_PREPROC_ID;
			} else if (*p == '{') {
				p++;
				while (*p && *p != '}') {
					p[-1] = *p;
					p++;
				}
				p[-1] = '\0';
				if (*p)
					p++;
				type = TOK_PREPROC_ID;
		} else if (*p == '[') {
		int lvl = 1;
		line += 2;	/* Skip the leading %[ */
		p++;
		while (lvl && (c = *p++)) {
			switch (c) {
			case ']':
			lvl--;
			break;
			case '%':
			if (*p == '[')
				lvl++;
			break;
			case '\'':
			case '\"':
			case '`':
			p = aasm_skip_string(p)+1;
			break;
			default:
			break;
			}
		}
		p--;
		if (*p)
			*p++ = '\0';
		if (lvl) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "unterminated %[ construct");
		}
		type = TOK_INDIRECT;
		} else if (*p == '?') {
		type = TOK_PREPROC_Q; /* %? */
		p++;
		if (*p == '?') {
			type = TOK_PREPROC_QQ; /* %?? */
			p++;
		}
			} else if (isidchar(*p) ||
					   ((*p == '!' || *p == '%' || *p == '$') &&
						isidchar(p[1]))) {
				do {
					p++;
				}
				while (isidchar(*p));
				type = TOK_PREPROC_ID;
			} else {
				type = TOK_OTHER;
				if (*p == '%')
					p++;
			}
		} else if (isidstart(*p) || (*p == '$' && isidstart(p[1]))) {
			type = TOK_ID;
			p++;
			while (*p && isidchar(*p))
				p++;
		} else if (*p == '\'' || *p == '"' || *p == '`') {
			/*
			 * A string token.
			 */
			type = TOK_STRING;
		p = aasm_skip_string(p);

			if (*p) {
				p++;
			}
			else {
				//--auto clean flag
				log_pass1 = 1;
				aasm_log(_LOG_WARN, "unterminated string");
				/* Handling unterminated strings by UNV */
				/* type = -1; */
			}
		} else if (p[0] == '$' && p[1] == '$') {
			type = TOK_OTHER;	/* TOKEN_BASE */
			p += 2;
		} else if (isnumstart(*p)) {
		bool is_hex = false;
		bool is_float = false;
		bool has_e = false;
		char c, *r;

			/*
			 * A numeric token.
			 */

		if (*p == '$') {
		p++;
		is_hex = true;
		}

		for (;;) {
		c = *p++;

		if (!is_hex && (c == 'e' || c == 'E')) {
			has_e = true;
			if (*p == '+' || *p == '-') {
			/* e can only be followed by +/- if it is either a
			   prefixed hex number or a floating-point number */
			p++;
			is_float = true;
			}
		} else if (c == 'H' || c == 'h' || c == 'X' || c == 'x') {
			is_hex = true;
		} else if (c == 'P' || c == 'p') {
			is_float = true;
			if (*p == '+' || *p == '-')
			p++;
		} else if (isnumchar(c) || c == '_')
			; /* just advance */
		else if (c == '.') {
			/* we need to deal with consequences of the legacy
			   parser, like "1.nolist" being two tokens
			   (TOK_NUMBER, TOK_ID) here; at least give it
			   a shot for now.  In the future, we probably need
			   a flex-based scanner with proper pattern matching
			   to do it as well as it can be done.  Nothing in
			   the world is going to help the person who wants
			   0x123.p16 interpreted as two tokens, though. */
			r = p;
			while (*r == '_')
			r++;

			if (ascii_isdigit(*r) || (is_hex && aasm_isxdigit(*r)) ||
			(!is_hex && (*r == 'e' || *r == 'E')) ||
			(*r == 'p' || *r == 'P')) {
			p = r;
			is_float = true;
			} else
			break;	/* Terminate the token */
		} else
			break;
		}
		p--;	/* Point to first character beyond number */

		if (p == line+1 && *line == '$') {
		type = TOK_OTHER; /* TOKEN_HERE */
		} else {
		if (has_e && !is_hex) {
			/* 1e13 is floating-point, but 1e13h is not */
			is_float = true;
		}

		type = is_float ? TOK_FLOAT : TOK_NUMBER;
		}
		} else if (ascii_isspace(*p)) {
			type = TOK_WHITESPACE;
			p++;
			while (*p && ascii_isspace(*p))
				p++;
			/*
			 * Whitespace just before end-of-line is discarded by
			 * pretending it's a comment; whitespace just before a
			 * comment gets lumped into the comment.
			 */
			if (!*p || *p == ';') {
				type = TOK_COMMENT;
				while (*p)
					p++;
			}
		} else if (*p == ';') {
			type = TOK_COMMENT;
			while (*p)
				p++;
		} else {
			/*
			 * Anything else is an operator of some kind. We check
			 * for all the double-character operators (>>, <<, //,
			 * %%, <=, >=, ==, !=, <>, &&, ||, ^^), but anything
			 * else is a single-character operator.
			 */
			type = TOK_OTHER;
			if ((p[0] == '>' && p[1] == '>') ||
				(p[0] == '<' && p[1] == '<') ||
				(p[0] == '/' && p[1] == '/') ||
				(p[0] == '<' && p[1] == '=') ||
				(p[0] == '>' && p[1] == '=') ||
				(p[0] == '=' && p[1] == '=') ||
				(p[0] == '!' && p[1] == '=') ||
				(p[0] == '<' && p[1] == '>') ||
				(p[0] == '&' && p[1] == '&') ||
				(p[0] == '|' && p[1] == '|') ||
				(p[0] == '^' && p[1] == '^')) {
				p++;
			}
			p++;
		}

		/* Handling unterminated string by UNV */
		/*if (type == -1)
		   {
		   *tail = t = new_Token(NULL, TOK_STRING, line, p-line+1);
		   t->addr[p-line] = *line;
		   tail = &t->next;
		   }
		   else */
		if (type != TOK_COMMENT) {
			*tail = t = new_Token(NULL, type, line, p - line);
			token_field(t).location.col = (stduint)(line - line_begin + 1);
			tail = &t->next;
		}
		line = p;
	}
	return list;
}


/*
 * Convert a line of tokens back into text.
 * If expand_locals is not zero, identifiers of the form "%$*xxx"
 * will be transformed into ..@ctxnum.xxx
 */
static Context* get_ctx(const char* name, const char** namep, bool all_contexts);
static char *detoken(Token * tlist, bool expand_locals)
{
	Token *t;
	int len;
	char *line, *p;
	const char *q;

	len = 0;
	for (t = tlist; t; t = t->next) {
		if (t->type == TOK_PREPROC_ID && t->addr[1] == '!') {
			char *p = getenv(t->addr + 2);
			memf(t->addr);
			if (p)
				t->addr = StrHeap(p);
			else
				t->addr = NULL;
		}
		/* Expand local macros here and not during preprocessing */
		if (expand_locals &&
			t->type == TOK_PREPROC_ID && t->addr &&
			t->addr[0] == '%' && t->addr[1] == '$') {
		const char *q;
		char *p;
			Context *ctx = get_ctx(t->addr, &q, false);
			if (ctx) {
				char buffer[40];
				snprintf(buffer, sizeof(buffer), "..@%" PRIu32 ".", ctx->number);//{} outsfmt series
				p = StrHeapAppend(buffer, q);
				memf(t->addr);
				t->addr = p;
			}
		}
		if (t->type == TOK_WHITESPACE) {
			len++;
		} else if (t->addr) {
			len += StrLength(t->addr);
		}
	}
	p = line = (char*)malc(len + 1);
	for (t = tlist; t; t = t->next) {
		if (t->type == TOK_WHITESPACE) {
			*p++ = ' ';
		} else if (t->addr) {
		q = t->addr;
		while (*q)
		*p++ = *q++;
		}
	}
	*p = '\0';
	return line;
}

// ----

/*
 * Compare a string to the name of an existing macro; this is a
 * simple wrapper which calls either StrCompare or StrCompareInsensitive
 * depending on the value of the `casesense' parameter.
 */
static int mStrCompare(const char* p, const char* q, bool casesense)
{
	return (casesense ? StrCompare : StrCompareInsensitive)(p, q);
}

/*
 * Compare a string to the name of an existing macro; this is a
 * simple wrapper which calls either StrCompare or StrCompareInsensitive
 * depending on the value of the `casesense' parameter.
 */
static int mmemcmp(const char* p, const char* q, size_t l, bool casesense)
{
	return (casesense ? MemCompare: MemCompareInsensitive)(p, q, l);
}

/*
 * Return the Context structure associated with a %$ token. Return
 * NULL, having _already_ reported an error condition, if the
 * context stack isn't deep enough for the supplied number of $
 * signs.
 * If all_contexts == true, contexts that enclose current are
 * also scanned for such smacro, until it is found; if not -
 * only the context that directly results from the number of $'s
 * in variable's name.
 *
 * If "namep" is non-NULL, set it to the pointer to the macro name
 * tail, i.e. the part beyond %$...
 */
static void* hash_findix(struct hash_table* hash, const char* str);
static Context* get_ctx(const char* name, const char** namep, bool all_contexts)
{
	Context* ctx;
	SMacro* m;
	int i;

	if (namep)
		*namep = name;

	if (!name || name[0] != '%' || name[1] != '$')
		return NULL;

	if (!cstk) {
		//--auto clean flag
		aasm_log(_LOG_ERROR, "`%s': context stack is empty", name);
		return NULL;
	}

	name += 2;
	ctx = cstk;
	i = 0;
	while (ctx && *name == '$') {
		name++;
		i++;
		ctx = ctx->next;
	}
	if (!ctx) {
		//--auto clean flag
		aasm_log(_LOG_ERROR, "`%s': context stack is only %d level%s deep", name, i, (i == 1 ? "" : "s"));
		return NULL;
	}

	if (namep)
		*namep = name;

	if (!all_contexts)
		return ctx;

	do {
		/* Search for this smacro in found context */
		m = (SMacro*)hash_findix(&ctx->localmac, name);
		while (m) {
			if (!mStrCompare(m->name, name, m->casesense))
				return ctx;
			m = m->next;
		}
		ctx = ctx->next;
	} while (ctx);
	return NULL;
}

// ----

/*
 * Search for a key in the hash index; adding it if necessary
 * (in which case we initialize the data pointer to NULL.)
 */
static void** hash_findi_add(struct hash_table* hash, const char* str)
{
	struct hash_insert hi;
	void** r;
	char* strx;

	r = hash->hash_findi(str, &hi);
	//r = hash_findi(hash, str, &hi);
	if (r)
		return r;

	strx = StrHeap(str);	/* Use a more efficient allocator here? */
	return hash_add(&hi, strx, NULL);
}

/*
 * Like hash_findi, but returns the data element rather than a pointer
 * to it.  Used only when not adding a new element, hence no third
 * argument.
 */
static void* hash_findix(struct hash_table* hash, const char* str)
{
	void** p = hash->hash_findi(str, NULL);
	return p ? *p : NULL;
}

// ---- ppscan

/*
 * A scanner, suitable for use by the expression evaluator, which
 * operates on a line of Tokens. Expects a pointer to a pointer to
 * the first token in the line to be passed in as its private_data
 * field.
 *
 * FIX: This really needs to be unified with stdscan.
 */
static int ppscan(void* private_data, struct tokenval* tokval)
{
	Token** tlineptr = (Token**)private_data;
	Token* tline;
	char ourcopy[MAX_KEYWORD + 1], * p, * r, * s;

	do {
		tline = *tlineptr;
		*tlineptr = tline ? tline->next : NULL;
	} while (tline && (tline->type == TOK_WHITESPACE ||
		tline->type == TOK_COMMENT));

	if (!tline)
		return tokval->t_type = TOKEN_EOS;

	tokval->t_charptr = tline->addr;

	if (tline->addr[0] == '$' && !tline->addr[1])
		return tokval->t_type = TOKEN_HERE;
	if (tline->addr[0] == '$' && tline->addr[1] == '$' && !tline->addr[2])
		return tokval->t_type = TOKEN_BASE;

	if (tline->type == TOK_ID) {
		p = tokval->t_charptr = tline->addr;
		if (p[0] == '$') {
			tokval->t_charptr++;
			return tokval->t_type = TOKEN_ID;
		}

		for (r = p, s = ourcopy; *r; r++) {
			if (r >= p + MAX_KEYWORD)
				return tokval->t_type = TOKEN_ID; /* Not a keyword */
			*s++ = ascii_tolower(*r);
		}
		*s = '\0';
		/* right, so we have an identifier sitting in temp storage. now,
		 * is it actually a register or instruction name, or what? */
		return aasm_token_hash(ourcopy, tokval);
	}

	if (tline->type == TOK_NUMBER) {
		bool rn_error;
		tokval->t_integer = readnum(tline->addr, &rn_error);
		tokval->t_charptr = tline->addr;
		if (rn_error)
			return tokval->t_type = TOKEN_ERRNUM;
		else
			return tokval->t_type = TOKEN_NUM;
	}

	if (tline->type == TOK_FLOAT) {
		return tokval->t_type = TOKEN_FLOAT;
	}

	if (tline->type == TOK_STRING) {
		char bq, * ep;

		bq = tline->addr[0];
		tokval->t_charptr = tline->addr;
		tokval->t_inttwo = aasm_unquote(tline->addr, &ep);

		if (ep[0] != bq || ep[1] != '\0')
			return tokval->t_type = TOKEN_ERRSTR;
		else
			return tokval->t_type = TOKEN_STR;
	}

	if (tline->type == TOK_OTHER) {
		if (!StrCompare(tline->addr, "<<"))
			return tokval->t_type = TOKEN_SHL;
		if (!StrCompare(tline->addr, ">>"))
			return tokval->t_type = TOKEN_SHR;
		if (!StrCompare(tline->addr, "//"))
			return tokval->t_type = TOKEN_SDIV;
		if (!StrCompare(tline->addr, "%%"))
			return tokval->t_type = TOKEN_SMOD;
		if (!StrCompare(tline->addr, "=="))
			return tokval->t_type = TOKEN_EQ;
		if (!StrCompare(tline->addr, "<>"))
			return tokval->t_type = TOKEN_NE;
		if (!StrCompare(tline->addr, "!="))
			return tokval->t_type = TOKEN_NE;
		if (!StrCompare(tline->addr, "<="))
			return tokval->t_type = TOKEN_LE;
		if (!StrCompare(tline->addr, ">="))
			return tokval->t_type = TOKEN_GE;
		if (!StrCompare(tline->addr, "&&"))
			return tokval->t_type = TOKEN_DBL_AND;
		if (!StrCompare(tline->addr, "^^"))
			return tokval->t_type = TOKEN_DBL_XOR;
		if (!StrCompare(tline->addr, "||"))
			return tokval->t_type = TOKEN_DBL_OR;
	}

	/*
	 * We have no other options: just return the first character of
	 * the token text.
	 */
	return tokval->t_type = (token_type)tline->addr[0];
}

// ---- if


/*
 * Determine whether one of the various `if' conditions is true or
 * not.
 *
 * We must free the tline we get passed.
 */
static bool smacro_defined(Context* ctx, const char* name, int nparam, SMacro** defn, bool nocase);
static Token* expand_smacro(Token* tline);
static Token* expand_id(Token* tline);
static bool if_condition(Token* tline, enum preproc_token ct)
{
	enum pp_conditional i = PP_COND(ct);
	bool j;
	Token* t, * tt, ** tptr, * origline;
	struct tokenval tokval;
	expr* evalresult;
	enum pp_token_type needtype;

	origline = tline;

	switch (i) {
	case PPC_IFCTX:
		j = false;              /* have we matched yet? */
		while (true) {
			skip_white_(tline);
			if (!tline)
				break;
			if (tline->type != TOK_ID) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%s' expects context identifiers", pp_directives[ct]);
				free_tlist(origline);
				return -1;
			}
			if (cstk && cstk->name && !StrCompareInsensitive(tline->addr, cstk->name))
				j = true;
			tline = tline->next;
		}
		break;

	case PPC_IFDEF:
		j = false;              /* have we matched yet? */
		while (tline) {
			skip_white_(tline);
			if (!tline || (tline->type != TOK_ID &&
				(tline->type != TOK_PREPROC_ID ||
					tline->addr[1] != '$'))) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%s' expects macro identifiers", pp_directives[ct]);
				goto fail;
			}
			if (smacro_defined(NULL, tline->addr, 0, NULL, true))
				j = true;
			tline = tline->next;
		}
		break;

	case PPC_IFIDN:
	case PPC_IFIDNI:
		tline = expand_smacro(tline);
		t = tt = tline;
		while (tok_isnt_(tt, ","))
			tt = tt->next;
		if (!tt) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%s' expects two comma-separated arguments", pp_directives[ct]);
			goto fail;
		}
		tt = tt->next;
		j = true;               /* assume equality unless proved not */
		while ((t->type != TOK_OTHER || StrCompare(t->addr, ",")) && tt) {
			if (tt->type == TOK_OTHER && !StrCompare(tt->addr, ",")) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%s': more than one comma on line", pp_directives[ct]);
				goto fail;
			}
			if (t->type == TOK_WHITESPACE) {
				t = t->next;
				continue;
			}
			if (tt->type == TOK_WHITESPACE) {
				tt = tt->next;
				continue;
			}
			if (tt->type != t->type) {
				j = false;      /* found mismatching tokens */
				break;
			}
			/* When comparing strings, need to unquote them first */
			if (t->type == TOK_STRING) {
				size_t l1 = aasm_unquote(t->addr, NULL);
				size_t l2 = aasm_unquote(tt->addr, NULL);

				if (l1 != l2) {
					j = false;
					break;
				}
				if (mmemcmp(t->addr, tt->addr, l1, i == PPC_IFIDN)) {
					j = false;
					break;
				}
			}
			else if (mStrCompare(tt->addr, t->addr, i == PPC_IFIDN) != 0) {
				j = false;      /* found mismatching tokens */
				break;
			}

			t = t->next;
			tt = tt->next;
		}
		if ((t->type != TOK_OTHER || StrCompare(t->addr, ",")) || tt)
			j = false;          /* trailing gunk on one end or other */
		break;

	case PPC_IFMACRO:
	{
		bool found = false;
		MMacro searching, * mmac;

		skip_white_(tline);
		tline = expand_id(tline);
		if (!tok_type_(tline, TOK_ID)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%s' expects a macro name", pp_directives[ct]);
			goto fail;
		}
		searching.name = StrHeap(tline->addr);
		searching.casesense = true;
		searching.plus = false;
		searching.nolist = false;
		searching.in_progress = 0;
		searching.rep_nest = NULL;
		searching.nparam_min = 0;
		searching.nparam_max = INT_MAX;
		tline = expand_smacro(tline->next);
		skip_white_(tline);
		if (!tline) {
		}
		else if (!tok_type_(tline, TOK_NUMBER)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%s' expects a parameter count or nothing", pp_directives[ct]);
		}
		else {
			searching.nparam_min = searching.nparam_max =
				readnum(tline->addr, &j);
			if (j) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "unable to parse parameter count `%s'", tline->addr);
			}
		}
		if (tline && tok_is_(tline->next, "-")) {
			tline = tline->next->next;
			if (tok_is_(tline, "*"))
				searching.nparam_max = INT_MAX;
			else if (!tok_type_(tline, TOK_NUMBER)) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%s' expects a parameter count after `-'", pp_directives[ct]);
			}
			else {
				searching.nparam_max = readnum(tline->addr, &j);
				if (j) {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "unable to parse parameter count `%s'", tline->addr);
				}
				if (searching.nparam_min > searching.nparam_max) {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "minimum parameter count exceeds maximum");
				}
			}
		}
		if (tline && tok_is_(tline->next, "+")) {
			tline = tline->next;
			searching.plus = true;
		}
		mmac = (MMacro*)hash_findix(&mmacros, searching.name);
		while (mmac) {
			if (!StrCompare(mmac->name, searching.name) &&
				(mmac->nparam_min <= searching.nparam_max
					|| searching.plus)
				&& (searching.nparam_min <= mmac->nparam_max
					|| mmac->plus)) {
				found = true;
				break;
			}
			mmac = mmac->next;
		}
		if (tline && tline->next) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after %%ifmacro ignored");
		}
		memf(searching.name);
		j = found;
		break;
	}

	case PPC_IFID:
		needtype = TOK_ID;
		goto iftype;
	case PPC_IFNUM:
		needtype = TOK_NUMBER;
		goto iftype;
	case PPC_IFSTR:
		needtype = TOK_STRING;
		goto iftype;

	iftype:
		t = tline = expand_smacro(tline);

		while (tok_type_(t, TOK_WHITESPACE) ||
			(needtype == TOK_NUMBER &&
				tok_type_(t, TOK_OTHER) &&
				(t->addr[0] == '-' || t->addr[0] == '+') &&
				!t->addr[1]))
			t = t->next;

		j = tok_type_(t, needtype);
		break;

	case PPC_IFTOKEN:
		t = tline = expand_smacro(tline);
		while (tok_type_(t, TOK_WHITESPACE))
			t = t->next;

		j = false;
		if (t) {
			t = t->next;	/* Skip the actual token */
			while (tok_type_(t, TOK_WHITESPACE))
				t = t->next;
			j = !t;		/* Should be nothing left */
		}
		break;

	case PPC_IFEMPTY:
		t = tline = expand_smacro(tline);
		while (tok_type_(t, TOK_WHITESPACE))
			t = t->next;

		j = !t;			/* Should be empty */
		break;

	case PPC_IF:
		t = tline = expand_smacro(tline);
		tptr = &t;
		tokval.t_type = TOKEN_INVALID;
		evalresult = evaluate(ppscan, tptr, &tokval,
			NULL, pass | CRITICAL, NULL);
		if (!evalresult)
			return -1;
		if (tokval.t_type) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after expression ignored");
		}
		if (!is_simple(evalresult)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "non-constant value given to `%s'", pp_directives[ct]);
			goto fail;
		}
		j = reloc_value(evalresult) != 0;
		break;

	default:
		//--auto clean flag
		aasm_log(_LOG_FATAL, "preprocessor directive `%s' not yet implemented", pp_directives[ct]);
		goto fail;
	}

	free_tlist(origline);
	return j ^ PP_NEGATIVE(ct);

fail:
	free_tlist(origline);
	return -1;
}


// ---- init & free


/*
 * Free a linked list of tokens.
 */
static void free_tlist(Token* list)
{
	while (list) {
		list = delete_Token(list);
	}
}

/*
 * Free a linked list of lines.
 */
static void free_llist(Line* list)
{
	Line* l;
	while (list) {
		l = list;
		list = list->next;
		free_tlist(l->first);
		memf(l);
	}
}

/*
 * Free an MMacro
 */
static void free_mmacro(MMacro* m)
{
	memf(m->name);
	free_tlist(m->dlist);
	memf(m->defaults);
	free_llist(m->expansion);
	memf(m);
}

/*
 * Free all currently defined macros, and free the hash tables
 */
static void free_smacro_table(struct hash_table* smt)
{
	SMacro* s;
	const char* key;
	struct hash_tbl_node* it = NULL;

	while ((s = (SMacro*)smt->hash_iterate(&it, &key)) != NULL) {
		memf((void*)key);
		while (s) {
			SMacro* ns = s->next;
			memf(s->name);
			free_tlist(s->expansion);
			memf(s);
			s = ns;
		}
	}
	smt->hash_free();
}

static void free_mmacro_table(hash_table* mmt)
{
	MMacro* m;
	const char* key;
	hash_tbl_node* it = NULL;

	while ((m = (MMacro*)mmt->hash_iterate(&it, &key)) != NULL) {
	//while ((m = (MMacro*)hash_iterate(mmt , &it, &key)) != NULL) {
		memf((void*)key);
		while (m) {
			MMacro* nm = m->next;
			free_mmacro(m);
			m = nm;
		}
	}
	mmt->hash_free();
	//hash_free(mmt);
}

static void init_macros(void)
{
	smacros.hash_init(HASH_LARGE);
	mmacros.hash_init(HASH_LARGE);
}
static void free_macros(void)
{
	free_smacro_table(&smacros);
	free_mmacro_table(&mmacros);
}

// ---- (un)define'


/*
 * Common code for defining an smacro
 */
static bool define_smacro(Context* ctx, const char* mname, bool casesense, int nparam, Token* expansion)
{
	SMacro* smac, ** smhead;
	struct hash_table* smtbl;

	if (smacro_defined(ctx, mname, nparam, &smac, casesense)) {
		if (!smac) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "single-line macro `%s' defined both with and without parameters", mname);

			/* Some instances of the old code considered this a failure,
			   some others didn't.  What is the right thing to do here? */
			free_tlist(expansion);
			return false;	/* Failure */
		}
		else {
			/*
			 * We're redefining, so we have to take over an
			 * existing SMacro structure. This means freeing
			 * what was already in it.
			 */
			memf(smac->name);
			free_tlist(smac->expansion);
		}
	}
	else {
		smtbl = ctx ? &ctx->localmac : &smacros;
		smhead = (SMacro**)hash_findi_add(smtbl, mname);
		smac = malcof(SMacro);
		smac->next = *smhead;
		*smhead = smac;
	}
	smac->name = StrHeap(mname);
	smac->casesense = casesense;
	smac->nparam = nparam;
	smac->expansion = expansion;
	smac->in_progress = false;
	return true;		/* Success */
}


/*
 * Undefine an smacro
 */
static void undef_smacro(Context* ctx, const char* mname)
{
	SMacro** smhead, * s, ** sp;
	struct hash_table* smtbl;

	smtbl = ctx ? &ctx->localmac : &smacros;
	smhead = (SMacro**)smtbl->hash_findi(mname, NULL);
	//smhead = (SMacro**)hash_findi(smtbl, mname, NULL);

	if (smhead) {
		/*
		 * We now have a macro name... go hunt for it.
		 */
		sp = smhead;
		while ((s = *sp) != NULL) {
			if (!mStrCompare(s->name, mname, s->casesense)) {
				*sp = s->next;
				memf(s->name);
				free_tlist(s->expansion);
				memf(s);
			}
			else {
				sp = &s->next;
			}
		}
	}
}


/*
 * Determine if we should warn on defining a single-line macro of
 * name `name', with `nparam' parameters. If nparam is 0 or -1, will
 * return true if _any_ single-line macro of that name is defined.
 * Otherwise, will return true if a single-line macro with either
 * `nparam' or no parameters is defined.
 *
 * If a macro with precisely the right number of parameters is
 * defined, or nparam is -1, the address of the definition structure
 * will be returned in `defn'; otherwise NULL will be returned. If `defn'
 * is NULL, no action will be taken regarding its contents, and no
 * error will occur.
 *
 * Note that this is also called with nparam zero to resolve
 * `ifdef'.
 *
 * If you already know which context macro belongs to, you can pass
 * the context pointer as first parameter; if you won't but name begins
 * with %$ the context will be automatically computed. If all_contexts
 * is true, macro will be searched in outer contexts as well.
 */
static bool smacro_defined(Context* ctx, const char* name, int nparam, SMacro** defn, bool nocase)
{
	struct hash_table* smtbl;
	SMacro* m;

	if (ctx) {
		smtbl = &ctx->localmac;
	}
	else if (name[0] == '%' && name[1] == '$') {
		if (cstk)
			ctx = get_ctx(name, &name, false);
		if (!ctx)
			return false;       /* got to return _something_ */
		smtbl = &ctx->localmac;
	}
	else {
		smtbl = &smacros;
	}
	m = (SMacro*)hash_findix(smtbl, name);

	while (m) {
		if (!mStrCompare(m->name, name, m->casesense && nocase) &&
			(nparam <= 0 || m->nparam == 0 || nparam == (int)m->nparam)) {
			if (defn) {
				if (nparam == (int)m->nparam || nparam == -1)
					*defn = m;
				else
					*defn = NULL;
			}
			return true;
		}
		m = m->next;
	}

	return false;
}



// ---- include'


/*
 * Open an include file. This routine must always return a valid
 * file pointer if it returns - it's responsible for throwing an
 * _LOG_FATAL and bombing out completely if not. It should also try
 * the include path one by one until it finds the file or reaches
 * the end of the path.
 */
static bool in_list(const StrList* list, const char* str);
static FILE* inc_fopen(const char* file, StrList** dhead, StrList*** dtail, bool missing_ok)
{
	FILE* fp;
	char* prefix = (char*)"";
	IncPath* ip = ipath;
	int len = StrLength(file);
	size_t prefix_len = 0;
	StrList* sl;

	while (1) {
		sl = (StrList*)malc(prefix_len + len + 1 + sizeof(sl->next));
		MemCopyN(sl->str, prefix, prefix_len);
		MemCopyN(sl->str + prefix_len, file, len + 1);
		fp = fopen(sl->str, "r");
		if (fp && dhead && !in_list(*dhead, sl->str)) {
			sl->next = NULL;
			**dtail = sl;
			*dtail = &sl->next;
		}
		else {
			memf(sl);
		}
		if (fp)
			return fp;
		if (!ip) {
			if (!missing_ok)
				break;
			prefix = NULL;
		}
		else {
			prefix = ip->path;
			ip = ip->next;
		}
		if (prefix) {
			prefix_len = StrLength(prefix);
		}
		else {
			/* -MG given and file not found */
			if (dhead && !in_list(*dhead, file)) {
				sl = (StrList*)malc(len + 1 + sizeof(sl->next));
				sl->next = NULL;
				StrCopy(sl->str, file);
				**dtail = sl;
				*dtail = &sl->next;
			}
			return NULL;
		}
	}
	//--auto clean flag
	aasm_log(_LOG_FATAL, "unable to open include file `%s'", file);
	return NULL;                /* never reached - placate compilers */
}

// ---- StrList'

/*
 * Check to see if a file is already in a string list
 */
static bool in_list(const StrList* list, const char* str)
{
	while (list) {
		if (!StrCompare(list->str, str))
			return true;
		list = list->next;
	}
	return false;
}


// ---- content stack

static void ctx_pop(void)
{
	Context* c = cstk;

	cstk = cstk->next;
	free_smacro_table(&c->localmac);
	memf(c->name);
	memf(c);
}

// ---- TASM

/* Handle TASM specific directives, which do not contain a % in
 * front of them. We do it here because I could not find any other
 * place to do it for the moment, and it is a hack (ideally it would
 * be nice to be able to use the NASM pre-processor to do it).
 */
static char* check_tasm_directive(char* line)
{
	int32_t i, j, k, m, len;
	char* p = line, * oldline, oldchar;

	/* Skip whitespace */
	while (ascii_isspace(*p) && *p != 0)
		p++;

	/* Binary search for the directive name */
	i = -1;
	j = numsof(tasm_directives);
	len = 0;
	while (!ascii_isspace(p[len]) && p[len] != 0)
		len++;
	if (len) {
		oldchar = p[len];
		p[len] = 0;
		while (j - i > 1) {
			k = (j + i) / 2;
			m = StrCompareInsensitive(p, tasm_directives[k]);
			if (m == 0) {
				/* We have found a directive, so jam a % in front of it
				 * so that NASM will then recognise it as one if it's own.
				 */
				p[len] = oldchar;
				len = StrLength(p);
				oldline = line;
				line = (char*)malc(len + 2);
				line[0] = '%';
				if (k == TM_IFDIFI) {
					/*
			 * NASM does not recognise IFDIFI, so we convert
			 * it to %if 0. This is not used in NASM
			 * compatible code, but does need to parse for the
			 * TASM macro package.
					 */
					StrCopy(line + 1, "if 0");
				}
				else {
					MemCopyN(line + 1, p, len + 1);
				}
				memf(oldline);
				return line;
			}
			else if (m < 0) {
				j = k;
			}
			else
				i = k;
		}
		p[len] = oldchar;
	}
	return line;
}

// ---- do_directive


/**
 * find and process preprocessor directive in passed line
 * Find out if a line contains a preprocessor directive, and deal
 * with it if so.
 *
 * If a directive _is_ found, it is the responsibility of this routine
 * (and not the caller) to free_tlist() the line.
 *
 * @param tline a pointer to the current tokeninzed line linked list
 * @return DIRECTIVE_FOUND or NO_DIRECTIVE_FOUND
 *
 */
static Token* expand_smacro(Token* tline);
static int parse_size(const char* str);
static Token* expand_id(Token* tline);
static Token* expand_mmac_params(Token* tline);
static bool parse_mmacro_spec(Token* tline, MMacro* def, const char* directive);
_ESYM_C enum preproc_token pp_token_hash(const char* token);
static int do_directive(Token* tline)
{
	enum preproc_token i;
	int j;
	bool err;
	int nparam;
	bool nolist;
	bool casesense;
	int k, m;
	int offset;
	char* p, * pp;
	const char* mname;
	Include* inc;
	Context* ctx;
	Cond* cond;
	MMacro* mmac, ** mmhead;
	Token* t, * tt, * param_start, * macro_start, * last, ** tptr, * origline;
	Line* l;
	struct tokenval tokval;
	expr* evalresult;
	MMacro* tmp_defining;       /* Used when manipulating rep_nest */
	int64_t count;
	size_t len;
	int severity;

	origline = tline;

	skip_white_(tline);
	if (!tline || !tok_type_(tline, TOK_PREPROC_ID) ||
		(tline->addr[1] == '%' || tline->addr[1] == '$'
			|| tline->addr[1] == '!'))
		return NO_DIRECTIVE_FOUND;

	i = pp_token_hash(tline->addr);

	/*
	 * If we're in a non-emitting branch of a condition construct,
	 * or walking to the end of an already terminated %rep block,
	 * we should ignore all directives except for condition
	 * directives.
	 */
	if (((istk->conds && !emitting(istk->conds->state)) ||
		(istk->mstk && !istk->mstk->in_progress)) && !is_condition(i)) {
		return NO_DIRECTIVE_FOUND;
	}

	/*
	 * If we're defining a macro or reading a %rep block, we should
	 * ignore all directives except for %macro/%imacro (which nest),
	 * %endm/%endmacro, and (only if we're in a %rep block) %endrep.
	 * If we're in a %rep block, another %rep nests, so should be let through.
	 */
	if (defining && i != PP_MACRO && i != PP_IMACRO &&
		i != PP_ENDMACRO && i != PP_ENDM &&
		(defining->name || (i != PP_ENDREP && i != PP_REP))) {
		return NO_DIRECTIVE_FOUND;
	}

	if (defining) {
		if (i == PP_MACRO || i == PP_IMACRO) {
			nested_mac_count++;
			return NO_DIRECTIVE_FOUND;
		}
		else if (nested_mac_count > 0) {
			if (i == PP_ENDMACRO) {
				nested_mac_count--;
				return NO_DIRECTIVE_FOUND;
			}
		}
		if (!defining->name) {
			if (i == PP_REP) {
				nested_rep_count++;
				return NO_DIRECTIVE_FOUND;
			}
			else if (nested_rep_count > 0) {
				if (i == PP_ENDREP) {
					nested_rep_count--;
					return NO_DIRECTIVE_FOUND;
				}
			}
		}
	}

	switch (i) {
	case PP_INVALID:
		//--auto clean flag
		aasm_log(_LOG_ERROR, "unknown preprocessor directive `%s'", tline->addr);
		return NO_DIRECTIVE_FOUND;      /* didn't get it */

	case PP_STACKSIZE:
		/* Directive to tell NASM what the default stack size is. The
		 * default is for a 16-bit stack, and this can be overriden with
		 * %stacksize large.
		 * the following form:
		 *
		 *      ARG arg1:WORD, arg2:DWORD, arg4:QWORD
		 */
		tline = tline->next;
		if (tline && tline->type == TOK_WHITESPACE)
			tline = tline->next;
		if (!tline || tline->type != TOK_ID) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%stacksize' missing size parameter");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		if (StrCompareInsensitive(tline->addr, "flat") == 0) {
			/* All subsequent ARG directives are for a 32-bit stack */
			StackSize = 4;
			StackPointer = "ebp";
			ArgOffset = 8;
			LocalOffset = 0;
		}
		else if (StrCompareInsensitive(tline->addr, "flat64") == 0) {
			/* All subsequent ARG directives are for a 64-bit stack */
			StackSize = 8;
			StackPointer = "rbp";
			ArgOffset = 8;
			LocalOffset = 0;
		}
		else if (StrCompareInsensitive(tline->addr, "large") == 0) {
			/* All subsequent ARG directives are for a 16-bit stack,
			 * far function call.
			 */
			StackSize = 2;
			StackPointer = "bp";
			ArgOffset = 4;
			LocalOffset = 0;
		}
		else if (StrCompareInsensitive(tline->addr, "small") == 0) {
			/* All subsequent ARG directives are for a 16-bit stack,
			 * far function call. We don't support near functions.
			 */
			StackSize = 2;
			StackPointer = "bp";
			ArgOffset = 6;
			LocalOffset = 0;
		}
		else {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%stacksize' invalid size type");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_ARG:
		/* TASM like ARG directive to define arguments to functions, in
		 * the following form:
		 *
		 *      ARG arg1:WORD, arg2:DWORD, arg4:QWORD
		 */
		offset = ArgOffset;
		do {
			char* arg, directive[256];
			int size = StackSize;

			/* Find the argument name */
			tline = tline->next;
			if (tline && tline->type == TOK_WHITESPACE)
				tline = tline->next;
			if (!tline || tline->type != TOK_ID) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%%arg' missing argument parameter");
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			arg = tline->addr;

			/* Find the argument size type */
			tline = tline->next;
			if (!tline || tline->type != TOK_OTHER
				|| tline->addr[0] != ':') {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "Syntax error processing `%%arg' directive");
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			tline = tline->next;
			if (!tline || tline->type != TOK_ID) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%%arg' missing size type parameter");
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}

			/* Allow macro expansion of type parameter */
			tt = tokenize(tline->addr);
			tt = expand_smacro(tt);
			size = parse_size(tt->addr);
			if (!size) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "Invalid size type for `%%arg' missing directive");
				free_tlist(tt);
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			free_tlist(tt);

			/* Round up to even stack slots */
			size = (size + StackSize - 1) & ~(StackSize - 1);

			/* Now define the macro for the argument */
			snprintf(directive, sizeof(directive), "%%define %s (%s+%d)",
				arg, StackPointer, offset);
			do_directive(tokenize(directive));
			offset += size;

			/* Move to the next argument in the list */
			tline = tline->next;
			if (tline && tline->type == TOK_WHITESPACE)
				tline = tline->next;
		} while (tline && tline->type == TOK_OTHER && tline->addr[0] == ',');
		ArgOffset = offset;
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_LOCAL:
		/* TASM like LOCAL directive to define local variables for a
		 * function, in the following form:
		 *
		 *      LOCAL local1:WORD, local2:DWORD, local4:QWORD = LocalSize
		 *
		 * The '= LocalSize' at the end is ignored by NASM, but is
		 * required by TASM to define the local parameter size (and used
		 * by the TASM macro package).
		 */
		offset = LocalOffset;
		do {
			char* local, directive[256];
			int size = StackSize;

			/* Find the argument name */
			tline = tline->next;
			if (tline && tline->type == TOK_WHITESPACE)
				tline = tline->next;
			if (!tline || tline->type != TOK_ID) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%%local' missing argument parameter");
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			local = tline->addr;

			/* Find the argument size type */
			tline = tline->next;
			if (!tline || tline->type != TOK_OTHER
				|| tline->addr[0] != ':') {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "Syntax error processing `%%local' directive");
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			tline = tline->next;
			if (!tline || tline->type != TOK_ID) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%%local' missing size type parameter");
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}

			/* Allow macro expansion of type parameter */
			tt = tokenize(tline->addr);
			tt = expand_smacro(tt);
			size = parse_size(tt->addr);
			if (!size) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "Invalid size type for `%%local' missing directive");
				free_tlist(tt);
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			free_tlist(tt);

			/* Round up to even stack slots */
			size = (size + StackSize - 1) & ~(StackSize - 1);

			offset += size;	/* Negative offset, increment before */

			/* Now define the macro for the argument */
			snprintf(directive, sizeof(directive), "%%define %s (%s-%d)",
				local, StackPointer, offset);
			do_directive(tokenize(directive));

			/* Now define the assign to setup the enter_c macro correctly */
			snprintf(directive, sizeof(directive),
				"%%assign %%$localsize %%$localsize+%d", size);
			do_directive(tokenize(directive));

			/* Move to the next argument in the list */
			tline = tline->next;
			if (tline && tline->type == TOK_WHITESPACE)
				tline = tline->next;
		} while (tline && tline->type == TOK_OTHER && tline->addr[0] == ',');
		LocalOffset = offset;
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_CLEAR:
		if (tline->next) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after `%%clear' ignored");
		}
		free_macros();
		init_macros();
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_DEPEND:
		t = tline->next = expand_smacro(tline->next);
		skip_white_(t);
		if (!t || (t->type != TOK_STRING && t->type != TOK_INTERNAL_STRING)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%depend' expects a file name");
			free_tlist(origline);
			return DIRECTIVE_FOUND;     /* but we did _something_ */
		}
		if (t->next) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after `%%depend' ignored");
		}
		p = t->addr;
		if (t->type != TOK_INTERNAL_STRING)
			aasm_unquote(p, NULL);
		if (dephead && !in_list(*dephead, p)) {
			StrList* sl = (StrList*)malc(StrLength(p) + 1 + sizeof sl->next);
			sl->next = NULL;
			StrCopy(sl->str, p);
			*deptail = sl;
			deptail = &sl->next;
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_INCLUDE:
		t = tline->next = expand_smacro(tline->next);
		skip_white_(t);

		if (!t || (t->type != TOK_STRING && t->type != TOK_INTERNAL_STRING)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%include' expects a file name");
			free_tlist(origline);
			return DIRECTIVE_FOUND;     /* but we did _something_ */
		}
		if (t->next) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after `%%include' ignored");
		}
		p = t->addr;
		if (t->type != TOK_INTERNAL_STRING)
			aasm_unquote(p, NULL);
		inc = malcof(Include);
		inc->next = istk;
		inc->conds = NULL;
		inc->fp = inc_fopen(p, dephead, &deptail, pass == 0);
		if (!inc->fp) {
			/* -MG given but file not found */
			memf(inc);
		}
		else {
			inc->fname = src_set_fname(StrHeap(p));
			inc->lineno = src_set_linnum(0);
			inc->lineinc = 1;
			inc->expansion = NULL;
			inc->mstk = NULL;
			istk = inc;
			list->uplevel(LIST_INCLUDE);
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_USE:
	{
		static macros_t* use_pkg;
		const char* pkg_macro;

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);

		if (!tline || (tline->type != TOK_STRING &&
			tline->type != TOK_INTERNAL_STRING &&
			tline->type != TOK_ID)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%use' expects a package name");
			free_tlist(origline);
			return DIRECTIVE_FOUND;     /* but we did _something_ */
		}
		if (tline->next) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after `%%use' ignored");
		}
		if (tline->type == TOK_STRING)
			aasm_unquote(tline->addr, NULL);
		use_pkg = aasm_stdmac_find_package(tline->addr);
		if (!use_pkg) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "unknown `%%use' package: %s", tline->addr);
		}
		/* The first string will be <%define>__USE_*__ */
		pkg_macro = (char*)use_pkg + 1;
		if (!smacro_defined(NULL, pkg_macro, 0, NULL, true)) {
			/* Not already included, go ahead and include it */
			stdmacpos = use_pkg;
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;
	}
	case PP_PUSH:
	case PP_REPL:
	case PP_POP:
		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (tline) {
			if (!tok_type_(tline, TOK_ID)) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%s' expects a context identifier", pp_directives[i]);
				free_tlist(origline);
				return DIRECTIVE_FOUND;     /* but we did _something_ */
			}
			if (tline->next) {
				//--auto clean flag
				log_pass1 = 1;
				aasm_log(_LOG_WARN, "trailing garbage after `%s' ignored", pp_directives[i]);
			}
			p = StrHeap(tline->addr);
		}
		else {
			p = NULL;		/* Anonymous */
		}

		if (i == PP_PUSH) {
			ctx = malcof(Context);
			ctx->next = cstk;
			ctx->localmac.hash_init(HASH_SMALL);
			//hash_init(&ctx->localmac, HASH_SMALL);
			ctx->name = p;
			ctx->number = unique++;
			cstk = ctx;
		}
		else {
			/* %pop or %repl */
			if (!cstk) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%s': context stack is empty", pp_directives[i]);
			}
			else if (i == PP_POP) {
				if (p && (!cstk->name || StrCompareInsensitive(p, cstk->name))) {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "`%%pop' in wrong context: %s, expected %s", cstk->name ? cstk->name : "anonymous", p);
				}
				else ctx_pop();
			}
			else {
				/* i == PP_REPL */
				memf(cstk->name);
				cstk->name = p;
				p = NULL;
			}
			memf(p);
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;
	case PP_FATAL:
		//--auto clean flag
		severity = _LOG_FATAL;
		goto issue_error;
	case PP_ERROR:
		//--auto clean flag
		severity = _LOG_ERROR;
		goto issue_error;
	case PP_WARNING:
		//--auto clean flag
		severity = _LOG_WARN; log_warnt = ERR_WARN_USER;
		goto issue_error;

	issue_error:
		{
			/* Only error out if this is the final pass */
			if (pass != 2 && i != PP_FATAL)
				return DIRECTIVE_FOUND;

			tline->next = expand_smacro(tline->next);
			tline = tline->next;
			skip_white_(tline);
			t = tline ? tline->next : NULL;
			skip_white_(t);
			if (tok_type_(tline, TOK_STRING) && !t) {
				/* The line contains only a quoted string */
				p = tline->addr;
				aasm_unquote(p, NULL);
				aasm_log((loglevel_t)severity, "%s", p);
			}
			else {
				/* Not a quoted string, or more than a quoted string */
				p = detoken(tline, false);
				aasm_log((loglevel_t)severity, "%s", p);
				memf(p);
			}
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}

	CASE_PP_IF:
		if (istk->conds && !emitting(istk->conds->state))
			j = COND_NEVER;
		else {
			j = if_condition(tline->next, i);
			tline->next = NULL; /* it got freed */
			j = j < 0 ? COND_NEVER : j ? COND_IF_TRUE : COND_IF_FALSE;
		}
		cond = malcof(Cond);
		cond->next = istk->conds;
		cond->state = j;
		istk->conds = cond;
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	CASE_PP_ELIF:
		if (!istk->conds) {
			//--auto clean flag
			aasm_log(_LOG_FATAL, "`%s': no matching `%%if'", pp_directives[i]);
		}
		switch (istk->conds->state) {
		case COND_IF_TRUE:
			istk->conds->state = COND_DONE;
			break;

		case COND_DONE:
		case COND_NEVER:
			break;

		case COND_ELSE_TRUE:
		case COND_ELSE_FALSE:
			//--auto clean flag
			log_pass1 = 1;
			error_precond(_LOG_WARN, "`%%elif' after `%%else' ignored");
			istk->conds->state = COND_NEVER;
			break;

		case COND_IF_FALSE:
			/*
			 * IMPORTANT: In the case of %if, we will already have
			 * called expand_mmac_params(); however, if we're
			 * processing an %elif we must have been in a
			 * non-emitting mode, which would have inhibited
			 * the normal invocation of expand_mmac_params().
	 * Therefore, we have to do it explicitly here.
			 */
			j = if_condition(expand_mmac_params(tline->next), i);
			tline->next = NULL; /* it got freed */
			istk->conds->state =
				j < 0 ? COND_NEVER : j ? COND_IF_TRUE : COND_IF_FALSE;
			break;
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_ELSE:
		if (tline->next) {
			//--auto clean flag
			log_pass1 = 1;
			error_precond(_LOG_WARN, "trailing garbage after `%%else' ignored");
		}
		if (!istk->conds) {
			//--auto clean flag
			aasm_log(_LOG_FATAL, "`%%else': no matching `%%if'");
		}
		switch (istk->conds->state) {
		case COND_IF_TRUE:
		case COND_DONE:
			istk->conds->state = COND_ELSE_FALSE;
			break;

		case COND_NEVER:
			break;

		case COND_IF_FALSE:
			istk->conds->state = COND_ELSE_TRUE;
			break;

		case COND_ELSE_TRUE:
		case COND_ELSE_FALSE:
			//--auto clean flag
			log_pass1 = 1;
			error_precond(_LOG_WARN, "`%%else' after `%%else' ignored.");
			istk->conds->state = COND_NEVER;
			break;
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_ENDIF:
		if (tline->next) {
			//--auto clean flag
			log_pass1 = 1;
			error_precond(_LOG_WARN, "trailing garbage after `%%endif' ignored");
		}
		if (!istk->conds) {
			//--auto clean flag
			aasm_log(_LOG_FATAL, "`%%endif': no matching `%%if'");
		}
		cond = istk->conds;
		istk->conds = cond->next;
		memf(cond);
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_MACRO:
	case PP_IMACRO:
		if (defining) {
			//--auto clean flag
			aasm_log(_LOG_FATAL, "`%%%smacro': already defining a macro", (i == PP_IMACRO ? "i" : ""));
			return DIRECTIVE_FOUND;
		}
		defining = malcof(MMacro);
		defining->casesense = (i == PP_MACRO);
		if (!parse_mmacro_spec(tline, defining, pp_directives[i])) {
			memf(defining);
			defining = NULL;
			return DIRECTIVE_FOUND;
		}

		mmac = (MMacro*)hash_findix(&mmacros, defining->name);
		while (mmac) {
			if (!StrCompare(mmac->name, defining->name) &&
				(mmac->nparam_min <= defining->nparam_max
					|| defining->plus)
				&& (defining->nparam_min <= mmac->nparam_max
					|| mmac->plus)) {
				//--auto clean flag
				log_pass1 = 1;
				aasm_log(_LOG_WARN, "redefining multi-line macro `%s'", defining->name);
				return DIRECTIVE_FOUND;
			}
			mmac = mmac->next;
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_ENDM:
	case PP_ENDMACRO:
		if (!(defining && defining->name)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%s': not defining a macro", tline->addr);
			return DIRECTIVE_FOUND;
		}
		mmhead = (MMacro**)hash_findi_add(&mmacros, defining->name);
		defining->next = *mmhead;
		*mmhead = defining;
		defining = NULL;
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_UNMACRO:
	case PP_UNIMACRO:
	{
		MMacro** mmac_p;
		MMacro spec;

		spec.casesense = (i == PP_UNMACRO);
		if (!parse_mmacro_spec(tline, &spec, pp_directives[i])) {
			return DIRECTIVE_FOUND;
		}
		mmac_p = (MMacro**)mmacros.hash_findi(spec.name, NULL);
		//mmac_p = (MMacro**)hash_findi(&mmacros, spec.name, NULL);
		while (mmac_p && *mmac_p) {
			mmac = *mmac_p;
			if (mmac->casesense == spec.casesense &&
				!mStrCompare(mmac->name, spec.name, spec.casesense) &&
				mmac->nparam_min == spec.nparam_min &&
				mmac->nparam_max == spec.nparam_max &&
				mmac->plus == spec.plus) {
				*mmac_p = mmac->next;
				free_mmacro(mmac);
			}
			else {
				mmac_p = &mmac->next;
			}
		}
		free_tlist(origline);
		free_tlist(spec.dlist);
		return DIRECTIVE_FOUND;
	}

	case PP_ROTATE:
		if (tline->next && tline->next->type == TOK_WHITESPACE)
			tline = tline->next;
		if (tline->next == NULL) {
			free_tlist(origline);
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%rotate' missing rotate count");
			return DIRECTIVE_FOUND;
		}
		t = expand_smacro(tline->next);
		tline->next = NULL;
		free_tlist(origline);
		tline = t;
		tptr = &t;
		tokval.t_type = TOKEN_INVALID;
		evalresult = evaluate(ppscan, tptr, &tokval, NULL, pass, NULL);
		free_tlist(tline);
		if (!evalresult)
			return DIRECTIVE_FOUND;
		if (tokval.t_type) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after expression ignored");
		}
		if (!is_simple(evalresult)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "non-constant value given to `%%rotate'");
			return DIRECTIVE_FOUND;
		}
		mmac = istk->mstk;
		while (mmac && !mmac->name)     /* avoid mistaking %reps for macros */
			mmac = mmac->next_active;
		if (!mmac) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%rotate' invoked outside a macro call");
		}
		else if (mmac->nparam == 0) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%rotate' invoked within macro without parameters");
		}
		else {
			int rotate = mmac->rotate + reloc_value(evalresult);

			rotate %= (int)mmac->nparam;
			if (rotate < 0)
				rotate += mmac->nparam;

			mmac->rotate = rotate;
		}
		return DIRECTIVE_FOUND;

	case PP_REP:
		nolist = false;
		do {
			tline = tline->next;
		} while (tok_type_(tline, TOK_WHITESPACE));

		if (tok_type_(tline, TOK_ID) &&
			StrCompareInsensitive(tline->addr, ".nolist") == 0) {
			nolist = true;
			do {
				tline = tline->next;
			} while (tok_type_(tline, TOK_WHITESPACE));
		}

		if (tline) {
			t = expand_smacro(tline);
			tptr = &t;
			tokval.t_type = TOKEN_INVALID;
			evalresult =
				evaluate(ppscan, tptr, &tokval, NULL, pass, NULL);
			if (!evalresult) {
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			if (tokval.t_type) {
				//--auto clean flag
				log_pass1 = 1;
				aasm_log(_LOG_WARN, "trailing garbage after expression ignored");
			}
			if (!is_simple(evalresult)) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "non-constant value given to `%%rep'");
				return DIRECTIVE_FOUND;
			}
			count = reloc_value(evalresult) + 1;
		}
		else {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%rep' expects a repeat count");
			count = 0;
		}
		free_tlist(origline);

		tmp_defining = defining;
		defining = malcof(MMacro);
		defining->name = NULL;  /* flags this macro as a %rep block */
		defining->casesense = false;
		defining->plus = false;
		defining->nolist = nolist;
		defining->in_progress = count;
		defining->nparam_min = defining->nparam_max = 0;
		defining->defaults = NULL;
		defining->dlist = NULL;
		defining->expansion = NULL;
		defining->next_active = istk->mstk;
		defining->rep_nest = tmp_defining;
		return DIRECTIVE_FOUND;

	case PP_ENDREP:
		if (!defining || defining->name) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%endrep': no matching `%%rep'");
			return DIRECTIVE_FOUND;
		}

		/*
		 * Now we have a "macro" defined - although it has no name
		 * and we won't be entering it in the hash tables - we must
		 * push a macro-end marker for it on to istk->expansion.
		 * After that, it will take care of propagating itself (a
		 * macro-end marker line for a macro which is really a %rep
		 * block will cause the macro to be re-expanded, complete
		 * with another macro-end marker to ensure the process
		 * continues) until the whole expansion is forcibly removed
		 * from istk->expansion by a %exitrep.
		 */
		l = malcof(Line);
		l->next = istk->expansion;
		l->finishes = defining;
		l->first = NULL;
		istk->expansion = l;

		istk->mstk = defining;

		list->uplevel(defining->nolist ? LIST_MACRO_NOLIST : LIST_MACRO);
		tmp_defining = defining;
		defining = defining->rep_nest;
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_EXITREP:
		/*
		 * We must search along istk->expansion until we hit a
		 * macro-end marker for a macro with no name. Then we set
		 * its `in_progress' flag to 0.
		 */
		for (l = istk->expansion; l; l = l->next)
			if (l->finishes && !l->finishes->name)
				break;

		if (l)
			l->finishes->in_progress = 1;
		else {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%exitrep' not within `%%rep' block");
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_XDEFINE:
	case PP_IXDEFINE:
	case PP_DEFINE:
	case PP_IDEFINE:
		casesense = (i == PP_DEFINE || i == PP_XDEFINE);

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%s' expects a macro identifier", pp_directives[i]);
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}

		ctx = get_ctx(tline->addr, &mname, false);
		last = tline;
		param_start = tline = tline->next;
		nparam = 0;

		/* Expand the macro definition now for %xdefine and %ixdefine */
		if ((i == PP_XDEFINE) || (i == PP_IXDEFINE))
			tline = expand_smacro(tline);

		if (tok_is_(tline, "(")) {
			/*
			 * This macro has parameters.
			 */

			tline = tline->next;
			while (1) {
				skip_white_(tline);
				if (!tline) {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "parameter identifier expected");
					free_tlist(origline);
					return DIRECTIVE_FOUND;
				}
				if (tline->type != TOK_ID) {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "`%s': parameter identifier expected", tline->addr);
					free_tlist(origline);
					return DIRECTIVE_FOUND;
				}
				tline->type = pp_token_type(TOK_SMAC_PARAM + nparam++);
				tline = tline->next;
				skip_white_(tline);
				if (tok_is_(tline, ",")) {
					tline = tline->next;
				}
				else {
					if (!tok_is_(tline, ")")) {
						//--auto clean flag
						aasm_log(_LOG_ERROR, "`)' expected to terminate macro template");
						free_tlist(origline);
						return DIRECTIVE_FOUND;
					}
					break;
				}
			}
			last = tline;
			tline = tline->next;
		}
		if (tok_type_(tline, TOK_WHITESPACE))
			last = tline, tline = tline->next;
		macro_start = NULL;
		last->next = NULL;
		t = tline;
		while (t) {
			if (t->type == TOK_ID) {
				for (tt = param_start; tt; tt = tt->next)
					if (tt->type >= TOK_SMAC_PARAM &&
						!StrCompare(tt->addr, t->addr))
						t->type = tt->type;
			}
			tt = t->next;
			t->next = macro_start;
			macro_start = t;
			t = tt;
		}
		/*
		 * Good. We now have a macro name, a parameter count, and a
		 * token list (in reverse order) for an expansion. We ought
		 * to be OK just to create an SMacro, store it, and let
		 * free_tlist have the rest of the line (which we have
		 * carefully re-terminated after chopping off the expansion
		 * from the end).
		 */
		define_smacro(ctx, mname, casesense, nparam, macro_start);
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_UNDEF:
		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%undef' expects a macro identifier");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		if (tline->next) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after macro name ignored");
		}

		/* Find the context that symbol belongs to */
		ctx = get_ctx(tline->addr, &mname, false);
		undef_smacro(ctx, mname);
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_DEFSTR:
	case PP_IDEFSTR:
		casesense = (i == PP_DEFSTR);

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%s' expects a macro identifier", pp_directives[i]);
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}

		ctx = get_ctx(tline->addr, &mname, false);
		last = tline;
		tline = expand_smacro(tline->next);
		last->next = NULL;

		while (tok_type_(tline, TOK_WHITESPACE))
			tline = delete_Token(tline);

		p = detoken(tline, false);
		macro_start = new_Token(NULL, TOK_STRING, NULL, 0);
		macro_start->addr = aasm_quote(p, StrLength(p));
		memf(p);

		/*
		 * We now have a macro name, an implicit parameter count of
		 * zero, and a string token to use as an expansion. Create
		 * and store an SMacro.
		 */
		define_smacro(ctx, mname, casesense, 0, macro_start);
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_PATHSEARCH:
	{
		FILE* fp;
		StrList* xsl = NULL;
		StrList** xst = &xsl;

		casesense = true;

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%pathsearch' expects a macro identifier as first parameter");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		ctx = get_ctx(tline->addr, &mname, false);
		last = tline;
		tline = expand_smacro(tline->next);
		last->next = NULL;

		t = tline;
		while (tok_type_(t, TOK_WHITESPACE))
			t = t->next;

		if (!t || (t->type != TOK_STRING &&
			t->type != TOK_INTERNAL_STRING)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%pathsearch' expects a file name");
			free_tlist(tline);
			free_tlist(origline);
			return DIRECTIVE_FOUND;     /* but we did _something_ */
		}
		if (t->next) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after `%%pathsearch' ignored");
		}
		p = t->addr;
		if (t->type != TOK_INTERNAL_STRING)
			aasm_unquote(p, NULL);

		fp = inc_fopen(p, &xsl, &xst, true);
		if (fp) {
			p = xsl->str;
			fclose(fp);		/* Don't actually care about the file */
		}
		macro_start = new_Token(NULL, TOK_STRING, NULL, 0);
		macro_start->addr = aasm_quote(p, StrLength(p));
		if (xsl)
			memf(xsl);

		/*
		 * We now have a macro name, an implicit parameter count of
		 * zero, and a string token to use as an expansion. Create
		 * and store an SMacro.
		 */
		define_smacro(ctx, mname, casesense, 0, macro_start);
		free_tlist(tline);
		free_tlist(origline);
		return DIRECTIVE_FOUND;
	}

	case PP_STRLEN:
		casesense = true;

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%StrLength' expects a macro identifier as first parameter");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		ctx = get_ctx(tline->addr, &mname, false);
		last = tline;
		tline = expand_smacro(tline->next);
		last->next = NULL;

		t = tline;
		while (tok_type_(t, TOK_WHITESPACE))
			t = t->next;
		/* t should now point to the string */
		if (t->type != TOK_STRING) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%StrLength` requires string as second parameter");
			free_tlist(tline);
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}

		macro_start = new_Token(NULL, TOK_NUMBER, NULL, 0);
		make_tok_num(macro_start, aasm_unquote(t->addr, NULL));

		/*
		 * We now have a macro name, an implicit parameter count of
		 * zero, and a numeric token to use as an expansion. Create
		 * and store an SMacro.
		 */
		define_smacro(ctx, mname, casesense, 0, macro_start);
		free_tlist(tline);
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_STRCAT:
		casesense = true;

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%strcat' expects a macro identifier as first parameter");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		ctx = get_ctx(tline->addr, &mname, false);
		last = tline;
		tline = expand_smacro(tline->next);
		last->next = NULL;

		len = 0;
		for (t = tline; t; t = t->next) {
			switch (t->type) {
			case TOK_WHITESPACE:
				break;
			case TOK_STRING:
				len += token_field(t).auxiliary.len = aasm_unquote(t->addr, NULL);
				break;
			case TOK_OTHER:
				if (!StrCompare(t->addr, ",")) /* permit comma separators */
					break;
				/* else fall through */
			default:
				//--auto clean flag
				aasm_log(_LOG_ERROR, "non-string passed to `%%strcat' (%d)", t->type);
				free_tlist(tline);
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
		}

		p = pp = (char*)malc(len);
		t = tline;
		for (t = tline; t; t = t->next) {
			if (t->type == TOK_STRING) {
				MemCopyN(p, t->addr, token_field(t).auxiliary.len);
				p += token_field(t).auxiliary.len;
			}
		}

		/*
		 * We now have a macro name, an implicit parameter count of
		 * zero, and a numeric token to use as an expansion. Create
		 * and store an SMacro.
		 */
		macro_start = new_Token(NULL, TOK_STRING, NULL, 0);
		macro_start->addr = aasm_quote(pp, len);
		memf(pp);
		define_smacro(ctx, mname, casesense, 0, macro_start);
		free_tlist(tline);
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_SUBSTR:
	{
		int64_t a1, a2;
		size_t len;

		casesense = true;

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%substr' expects a macro identifier as first parameter");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		ctx = get_ctx(tline->addr, &mname, false);
		last = tline;
		tline = expand_smacro(tline->next);
		last->next = NULL;

		t = tline->next;
		while (tok_type_(t, TOK_WHITESPACE))
			t = t->next;

		/* t should now point to the string */
		if (t->type != TOK_STRING) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%substr` requires string as second parameter");
			free_tlist(tline);
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}

		tt = t->next;
		tptr = &tt;
		tokval.t_type = TOKEN_INVALID;
		evalresult = evaluate(ppscan, tptr, &tokval, NULL, pass, NULL);
		if (!evalresult) {
			free_tlist(tline);
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		else if (!is_simple(evalresult)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "non-constant value given to `%%substr`");
			free_tlist(tline);
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		a1 = evalresult->value - 1;

		while (tok_type_(tt, TOK_WHITESPACE))
			tt = tt->next;
		if (!tt) {
			a2 = 1;		/* Backwards compatibility: one character */
		}
		else {
			tokval.t_type = TOKEN_INVALID;
			evalresult = evaluate(ppscan, tptr, &tokval, NULL,
				pass, NULL);
			if (!evalresult) {
				free_tlist(tline);
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			else if (!is_simple(evalresult)) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "non-constant value given to `%%substr`");
				free_tlist(tline);
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			a2 = evalresult->value;
		}

		len = aasm_unquote(t->addr, NULL);
		if (a2 < 0)
			a2 = a2 + 1 + len - a1;
		if (a1 + a2 > (int64_t)len)
			a2 = len - a1;

		macro_start = new_Token(NULL, TOK_STRING, NULL, 0);
		macro_start->addr = aasm_quote((a1 < 0) ? (char*)"" : t->addr + a1, a2);

		/*
		 * We now have a macro name, an implicit parameter count of
		 * zero, and a numeric token to use as an expansion. Create
		 * and store an SMacro.
		 */
		define_smacro(ctx, mname, casesense, 0, macro_start);
		free_tlist(tline);
		free_tlist(origline);
		return DIRECTIVE_FOUND;
	}

	case PP_ASSIGN:
	case PP_IASSIGN:
		casesense = (i == PP_ASSIGN);

		tline = tline->next;
		skip_white_(tline);
		tline = expand_id(tline);
		if (!tline || (tline->type != TOK_ID &&
			(tline->type != TOK_PREPROC_ID ||
				tline->addr[1] != '$'))) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%%sassign' expects a macro identifier", (i == PP_IASSIGN ? "i" : ""));
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		ctx = get_ctx(tline->addr, &mname, false);
		last = tline;
		tline = expand_smacro(tline->next);
		last->next = NULL;

		t = tline;
		tptr = &t;
		tokval.t_type = TOKEN_INVALID;
		evalresult =
			evaluate(ppscan, tptr, &tokval, NULL, pass, NULL);
		free_tlist(tline);
		if (!evalresult) {
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}

		if (tokval.t_type) {
			//--auto clean flag
			log_pass1 = 1;
			aasm_log(_LOG_WARN, "trailing garbage after expression ignored");
		}

		if (!is_simple(evalresult)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "non-constant value given to `%%%sassign'", (i == PP_IASSIGN ? "i" : ""));
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}

		macro_start = new_Token(NULL, TOK_NUMBER, NULL, 0);
		make_tok_num(macro_start, reloc_value(evalresult));

		/*
		 * We now have a macro name, an implicit parameter count of
		 * zero, and a numeric token to use as an expansion. Create
		 * and store an SMacro.
		 */
		define_smacro(ctx, mname, casesense, 0, macro_start);
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	case PP_LINE:
		/*
		 * Syntax is `%line nnn[+mmm] [filename]'
		 */
		tline = tline->next;
		skip_white_(tline);
		if (!tok_type_(tline, TOK_NUMBER)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%%line' expects line number");
			free_tlist(origline);
			return DIRECTIVE_FOUND;
		}
		k = readnum(tline->addr, &err);
		m = 1;
		tline = tline->next;
		if (tok_is_(tline, "+")) {
			tline = tline->next;
			if (!tok_type_(tline, TOK_NUMBER)) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%%line' expects line increment");
				free_tlist(origline);
				return DIRECTIVE_FOUND;
			}
			m = readnum(tline->addr, &err);
			tline = tline->next;
		}
		skip_white_(tline);
		src_set_linnum(k);
		istk->lineinc = m;
		if (tline) {
			memf(src_set_fname(detoken(tline, false)));
		}
		free_tlist(origline);
		return DIRECTIVE_FOUND;

	default:
		//--auto clean flag
		aasm_log(_LOG_FATAL, "preprocessor directive `%s' not yet implemented", pp_directives[i]);
		return DIRECTIVE_FOUND;
	}
}

// ---- others'


/*
 * Ensure that a macro parameter contains a condition code and
 * nothing else. Return the condition code index if so, or -1
 * otherwise.
 */
static int find_cc(Token* t)
{
	Token* tt;
	int i, j, k, m;

	if (!t)
		return -1;		/* Probably a %+ without a space */

	skip_white_(t);
	if (t->type != TOK_ID)
		return -1;
	tt = t->next;
	skip_white_(tt);
	if (tt && (tt->type != TOK_OTHER || StrCompare(tt->addr, ",")))
		return -1;

	i = -1;
	j = numsof(conditions);
	while (j - i > 1) {
		k = (j + i) / 2;
		m = StrCompareInsensitive(t->addr, conditions[k]);
		if (m == 0) {
			i = k;
			j = -2;
			break;
		}
		else if (m < 0) {
			j = k;
		}
		else
			i = k;
	}
	if (j != -2)
		return -1;
	return i;
}


static bool paste_tokens(Token** head, bool handle_paste_tokens)
{
	Token** tail, * t, * tt;
	Token** paste_head;
	bool did_paste = false;
	char* tmp;

	/* Now handle token pasting... */
	paste_head = NULL;
	tail = head;
	while ((t = *tail) && (tt = t->next)) {
		switch (t->type) {
		case TOK_WHITESPACE:
			if (tt->type == TOK_WHITESPACE) {
				/* Zap adjacent whitespace tokens */
				t->next = delete_Token(tt);
			}
			else {
				/* Do not advance paste_head here */
				tail = &t->next;
			}
			break;
		case TOK_ID:
		case TOK_PREPROC_ID:
		case TOK_NUMBER:
		case TOK_FLOAT:
		{
			size_t len = 0;
			char* tmp, * p;

			while (tt && (tt->type == TOK_ID || tt->type == TOK_PREPROC_ID ||
				tt->type == TOK_NUMBER || tt->type == TOK_FLOAT ||
				tt->type == TOK_OTHER)) {
				len += StrLength(tt->addr);
				tt = tt->next;
			}

			/* Now tt points to the first token after the potential
			   paste area... */
			if (tt != t->next) {
				/* We have at least two tokens... */
				len += StrLength(t->addr);
				p = tmp = (char*)malc(len + 1);

				while (t != tt) {
					StrCopy(p, t->addr);
					p = (char*)StrIndexChar(p, '\0');
					t = delete_Token(t);
				}

				t = *tail = tokenize(tmp);
				memf(tmp);

				while (t->next) {
					tail = &t->next;
					t = t->next;
				}
				t->next = tt;	/* Attach the remaining token chain */

				did_paste = true;
			}
			paste_head = tail;
			tail = &t->next;
			break;
		}
		case TOK_PASTE:		/* %+ */
			if (handle_paste_tokens) {
				/* Zap %+ and whitespace tokens to the right */
				while (t && (t->type == TOK_WHITESPACE ||
					t->type == TOK_PASTE))
					t = *tail = delete_Token(t);
				if (!paste_head || !t)
					break;	/* Nothing to paste with */
				tail = paste_head;
				t = *tail;
				tt = t->next;
				while (tok_type_(tt, TOK_WHITESPACE))
					tt = t->next = delete_Token(tt);

				if (tt) {
					tmp = StrHeapAppend(t->addr, tt->addr);
					delete_Token(t);
					tt = delete_Token(tt);
					t = *tail = tokenize(tmp);
					memf(tmp);
					while (t->next) {
						tail = &t->next;
						t = t->next;
					}
					t->next = tt; /* Attach the remaining token chain */
					did_paste = true;
				}
				paste_head = tail;
				tail = &t->next;
				break;
			}
			/* else fall through */
		default:
			tail = paste_head = &t->next;
			break;
		}
	}
	return did_paste;
}


/*
 * Determine whether the given line constitutes a multi-line macro
 * call, and return the MMacro structure called if so. Doesn't have
 * to check for an initial label - that's taken care of in
 * expand_mmacro - but must check numbers of parameters. Guaranteed
 * to be called with tline->type == TOK_ID, so the putative macro
 * name is easy to find.
 */
static void count_mmac_params(Token* t, int* nparam, Token*** params);
static MMacro* is_mmacro(Token* tline, Token*** params_array)
{
	MMacro* head, * m;
	Token** params;
	int nparam;

	head = (MMacro*)hash_findix(&mmacros, tline->addr);

	/*
	 * Efficiency: first we see if any macro exists with the given
	 * name. If not, we can return NULL immediately. _Then_ we
	 * count the parameters, and then we look further along the
	 * list if necessary to find the proper MMacro.
	 */
	for (m = head; m; m = m->next)
		if (!mStrCompare(m->name, tline->addr, m->casesense))
			break;
	if (!m)
		return NULL;

	/*
	 * OK, we have a potential macro. Count and demarcate the
	 * parameters.
	 */
	count_mmac_params(tline->next, &nparam, &params);

	/*
	 * So we know how many parameters we've got. Find the MMacro
	 * structure that handles this number.
	 */
	while (m) {
		if (m->nparam_min <= nparam
			&& (m->plus || nparam <= m->nparam_max)) {
			/*
			 * This one is right. Just check if cycle removal
			 * prohibits us using it before we actually celebrate...
			 */
			if (m->in_progress) {
#if 0
				//--auto clean flag
				aasm_log(_LOG_ERROR, "self-reference in multi-line macro `%s'", m->name);
#endif
				memf(params);
				return NULL;
			}
			/*
			 * It's right, and we can use it. Add its default
			 * parameters to the end of our list if necessary.
			 */
			if (m->defaults && nparam < m->nparam_min + m->ndefs) {
				params = (Token**)aasm_realloc(params, ((m->nparam_min + m->ndefs + 1) * sizeof(*params)));
				while (nparam < m->nparam_min + m->ndefs) {
					params[nparam] = m->defaults[nparam - m->nparam_min];
					nparam++;
				}
			}
			/*
			 * If we've gone over the maximum parameter count (and
			 * we're in Plus mode), ignore parameters beyond
			 * nparam_max.
			 */
			if (m->plus && nparam > m->nparam_max)
				nparam = m->nparam_max;
			/*
			 * Then terminate the parameter list, and leave.
			 */
			if (!params) {      /* need this special case */
				params = (Token**)malc(sizeof(*params));
				nparam = 0;
			}
			params[nparam] = NULL;
			*params_array = params;
			return m;
		}
		/*
		 * This one wasn't right: look for the next one with the
		 * same name.
		 */
		for (m = m->next; m; m = m->next)
			if (!mStrCompare(m->name, tline->addr, m->casesense))
				break;
	}

	/*
	 * After all that, we didn't find one with the right number of
	 * parameters. Issue a warning, and fail to expand the macro.
	 */
	 //--auto clean flag
	log_pass1 = 1;
	log_warnt = ERR_WARN_MNP;
	aasm_log(_LOG_WARN, "macro `%s' exists, but not taking %d parameters", tline->addr, nparam);
	memf(params);
	return NULL;
}

// ---- expand'


/*
 * Count and mark off the parameters in a multi-line macro call.
 * This is called both from within the multi-line macro expansion
 * code, and also to mark off the default parameters when provided
 * in a %macro definition line.
 */
static void count_mmac_params(Token* t, int* nparam, Token*** params)
{
	int paramsize, brace;

	*nparam = paramsize = 0;
	*params = NULL;
	while (t) {
		/* +1: we need space for the final NULL */
		if (*nparam + 1 >= paramsize) {
			paramsize += PARAM_DELTA;
			*params = (Token**)aasm_realloc(*params, sizeof(**params) * paramsize);
		}
		skip_white_(t);
		brace = false;
		if (tok_is_(t, "{"))
			brace = true;
		(*params)[(*nparam)++] = t;
		while (tok_isnt_(t, brace ? "}" : ","))
			t = t->next;
		if (t) {                /* got a comma/brace */
			t = t->next;
			if (brace) {
				/*
				 * Now we've found the closing brace, look further
				 * for the comma.
				 */
				skip_white_(t);
				if (tok_isnt_(t, ",")) {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "braces do not enclose all of macro parameter");
					while (tok_isnt_(t, ","))
						t = t->next;
				}
				if (t)
					t = t->next;        /* eat the comma */
			}
		}
	}
}
/*
 * Expand MMacro-local things: parameter references (%0, %n, %+n,
 * %-n) and MMacro-local identifiers (%%foo) as well as
 * macro indirection (%[...]).
 */
static Token* expand_mmac_params(Token* tline)
{
	Token* t, * tt, ** tail, * thead;
	bool changed = false;

	tail = &thead;
	thead = NULL;

	while (tline) {
		if (tline->type == TOK_PREPROC_ID &&
			(((tline->addr[1] == '+' || tline->addr[1] == '-')
				&& tline->addr[2]) || tline->addr[1] == '%'
				|| (tline->addr[1] >= '0' && tline->addr[1] <= '9'))) {
			char* text = NULL;
			int type = 0, cc;   /* type = 0 to placate optimisers */
			char tmpbuf[30];
			unsigned int n;
			int i;
			MMacro* mac;

			t = tline;
			tline = tline->next;

			mac = istk->mstk;
			while (mac && !mac->name)   /* avoid mistaking %reps for macros */
				mac = mac->next_active;
			if (!mac) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "`%s': not in a macro call", t->addr);
			}
			else
				switch (t->addr[1]) {
					/*
					 * We have to make a substitution of one of the
					 * forms %1, %-1, %+1, %%foo, %0.
					 */
				case '0':
					type = TOK_NUMBER;
					snprintf(tmpbuf, sizeof(tmpbuf), "%d", mac->nparam);
					text = StrHeap(tmpbuf);
					break;
				case '%':
					type = TOK_ID;
					snprintf(tmpbuf, sizeof(tmpbuf), "..@%" PRIu64 ".",
						mac->unique);
					text = StrHeapAppend(tmpbuf, t->addr + 2);
					break;
				case '-':
					n = atoins(t->addr + 2) - 1;
					if (n >= mac->nparam)
						tt = NULL;
					else {
						if (mac->nparam > 1)
							n = (n + mac->rotate) % mac->nparam;
						tt = mac->params[n];
					}
					cc = find_cc(tt);
					if (cc == -1) {
						//--auto clean flag
						aasm_log(_LOG_ERROR, "macro parameter %d is not a condition code", n + 1);
						text = NULL;
					}
					else {
						type = TOK_ID;
						if (inverse_ccs[cc] == -1) {
							//--auto clean flag
							aasm_log(_LOG_ERROR, "condition code `%s' is not invertible", conditions[cc]);
							text = NULL;
						}
						else
							text = StrHeap(conditions[inverse_ccs[cc]]);
					}
					break;
				case '+':
					n = atoins(t->addr + 2) - 1;
					if (n >= mac->nparam)
						tt = NULL;
					else {
						if (mac->nparam > 1)
							n = (n + mac->rotate) % mac->nparam;
						tt = mac->params[n];
					}
					cc = find_cc(tt);
					if (cc == -1) {
						//--auto clean flag
						aasm_log(_LOG_ERROR, "macro parameter %d is not a condition code", n + 1);
						text = NULL;
					}
					else {
						type = TOK_ID;
						text = StrHeap(conditions[cc]);
					}
					break;
				default:
					n = atoins(t->addr + 1) - 1;
					if (n >= mac->nparam)
						tt = NULL;
					else {
						if (mac->nparam > 1)
							n = (n + mac->rotate) % mac->nparam;
						tt = mac->params[n];
					}
					if (tt) {
						for (i = 0; i < mac->paramlen[n]; i++) {
							*tail = clone_Token(NULL, tt);
							tail = &(*tail)->next;
							tt = tt->next;
						}
					}
					text = NULL;        /* we've done it here */
					break;
				}
			if (!text) {
				delete_Token(t);
			}
			else {
				*tail = t;
				tail = &t->next;
				t->type = (pp_token_type)type;
				memf(t->addr);
				t->addr = text;
				token_field(t).auxiliary.mac = NULL;
			}
			changed = true;
			continue;
		}
		else if (tline->type == TOK_INDIRECT) {
			t = tline;
			tline = tline->next;
			tt = tokenize(t->addr);
			tt = expand_mmac_params(tt);
			tt = expand_smacro(tt);
			*tail = tt;
			while (tt) {
				token_field(tt).auxiliary.mac = NULL; /* Necessary? */
				tail = &tt->next;
				tt = tt->next;
			}
			delete_Token(t);
			changed = true;
		}
		else {
			t = *tail = tline;
			tline = tline->next;
			token_field(t).auxiliary.mac = NULL;
			tail = &t->next;
		}
	}
	*tail = NULL;

	if (changed)
		paste_tokens(&thead, false);

	return thead;
}


/*
 * Expand all single-line macro calls made in the given line.
 * Return the expanded version of the line. The original is deemed
 * to be destroyed in the process. (In reality we'll just move
 * Tokens from input to output a lot of the time, rather than
 * actually bothering to destroy and replicate.)
 */
#define DEADMAN_LIMIT _IMM1S(20)

static Token* expand_smacro(Token* tline)
{
	Token* t, * tt, * mstart, ** tail, * thead;
	struct hash_table* smtbl;
	SMacro* head = NULL, * m;
	Token** params;
	int* paramsize;
	unsigned int nparam, sparam;
	int brackets;
	Token* org_tline = tline;
	Context* ctx;
	const char* mname;
	int deadman = DEADMAN_LIMIT;
	bool expanded;

	/*
	 * Trick: we should avoid changing the start token pointer since it can
	 * be contained in "next" field of other token. Because of this
	 * we allocate a copy of first token and work with it; at the end of
	 * routine we copy it back
	 */
	if (org_tline) {
		tline = clone_Token(org_tline->next, org_tline);
		token_field(tline).auxiliary.mac = token_field(org_tline).auxiliary.mac;
		memf(org_tline->addr);
		org_tline->addr = NULL;
	}

	expanded = true;		/* Always expand %+ at least once */

again:
	tail = &thead;
	thead = NULL;

	while (tline) {             /* main token loop */
		if (!--deadman) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "interminable macro recursion");
			break;
		}

		if ((mname = tline->addr)) {
			/* if this token is a local macro, look in local context */
			if (tline->type == TOK_ID || tline->type == TOK_PREPROC_ID)
				ctx = get_ctx(mname, &mname, true);
			else
				ctx = NULL;
			smtbl = ctx ? &ctx->localmac : &smacros;
			head = (SMacro*)hash_findix(smtbl, mname);

			/*
			 * We've hit an identifier. As in is_mmacro below, we first
			 * check whether the identifier is a single-line macro at
			 * all, then think about checking for parameters if
			 * necessary.
			 */
			for (m = head; m; m = m->next)
				if (!mStrCompare(m->name, mname, m->casesense))
					break;
			if (m) {
				mstart = tline;
				params = NULL;
				paramsize = NULL;
				if (m->nparam == 0) {
					/*
					 * Simple case: the macro is parameterless. Discard the
					 * one token that the macro call took, and push the
					 * expansion back on the to-do stack.
					 */
					if (!m->expansion) {
						if (!StrCompare("__FILE__", m->name)) {
							int32_t num = 0;
							char* file = NULL;
							src_get(&num, &file);
							tline->addr = aasm_quote(file, StrLength(file));
							tline->type = TOK_STRING;
							memf(file);
							continue;
						}
						if (!StrCompare("__LINE__", m->name)) {
							memf(tline->addr);
							make_tok_num(tline, src_get_linnum());
							continue;
						}
						if (!StrCompare("__BITS__", m->name)) {
							memf(tline->addr);
							make_tok_num(tline, globalbits);
							continue;
						}
						if (!StrCompare("__ARCH__", m->name)) {
							const char* architecture = assembly_session &&
								assembly_session->ActiveArchend ?
								assembly_session->ActiveArchend->DumpArchend().shortname :
								"x86";
							memf(tline->addr);
							tline->addr = StrHeap(architecture);
							tline->type = TOK_ID;
							continue;
						}
						if (!StrCompare("__CORE__", m->name) ||
							!StrCompare("__INST__", m->name)) {
							char name[128];
							bool formatted = false;
							if (assembly_session &&
								assembly_session->ActiveArchend) {
								// Architecture backends own the canonical spelling and state encoding.
								if (!StrCompare("__CORE__", m->name))
									formatted = assembly_session->ActiveArchend->FormatCoreName(
										assembly_session->CurrentCore, name, sizeof(name));
								else
									formatted = assembly_session->ActiveArchend->FormatInstructionSetName(
										assembly_session->CurrentCpu,
										assembly_session->CurrentCore,
										assembly_session->CurrentInstructionSet,
										name, sizeof(name));
							}
							if (formatted && *name) {
								memf(tline->addr);
								tline->addr = StrHeap(name);
								tline->type = TOK_ID;
								continue;
							}
							tline = delete_Token(tline);
							continue;
						}
						tline = delete_Token(tline);
						continue;
					}
				}
				else {
					/*
					 * Complicated case: at least one macro with this name
							 * exists and takes parameters. We must find the
							 * parameters in the call, count them, find the SMacro
							 * that corresponds to that form of the macro call, and
							 * substitute for the parameters when we expand. What a
							 * pain.
							 */
							 /*tline = tline->next;
								skip_white_(tline); */
					do {
						t = tline->next;
						while (tok_type_(t, TOK_SMAC_END)) {
							token_field(t).auxiliary.mac->in_progress = false;
							t->addr = NULL;
							t = tline->next = delete_Token(t);
						}
						tline = t;
					} while (tok_type_(tline, TOK_WHITESPACE));
					if (!tok_is_(tline, "(")) {
						/*
						 * This macro wasn't called with parameters: ignore
						 * the call. (Behaviour borrowed from gnu cpp.)
						 */
						tline = mstart;
						m = NULL;
					}
					else {
						int paren = 0;
						int white = 0;
						brackets = 0;
						nparam = 0;
						sparam = PARAM_DELTA;
						params = (Token**)malc(sparam * sizeof(Token*));
						params[0] = tline->next;
						paramsize = (int*)malc(sparam * sizeof(int));
						paramsize[0] = 0;
						while (true) {  /* parameter loop */
							/*
							 * For some unusual expansions
							 * which concatenates function call
							 */
							t = tline->next;
							while (tok_type_(t, TOK_SMAC_END)) {
								token_field(t).auxiliary.mac->in_progress = false;
								t->addr = NULL;
								t = tline->next = delete_Token(t);
							}
							tline = t;

							if (!tline) {
								//--auto clean flag
								aasm_log(_LOG_ERROR, "macro call expects terminating `)'");
								break;
							}
							if (tline->type == TOK_WHITESPACE
								&& brackets <= 0) {
								if (paramsize[nparam])
									white++;
								else
									params[nparam] = tline->next;
								continue;       /* parameter loop */
							}
							if (tline->type == TOK_OTHER
								&& tline->addr[1] == 0) {
								char ch = tline->addr[0];
								if (ch == ',' && !paren && brackets <= 0) {
									if (++nparam >= sparam) {
										sparam += PARAM_DELTA;
										params = (Token**)aasm_realloc(params, sparam * sizeof(Token*));
										paramsize = (int*)
											aasm_realloc(paramsize, sparam * sizeof(int));
									}
									params[nparam] = tline->next;
									paramsize[nparam] = 0;
									white = 0;
									continue;   /* parameter loop */
								}
								if (ch == '{' &&
									(brackets > 0 || (brackets == 0 &&
										!paramsize[nparam])))
								{
									if (!(brackets++)) {
										params[nparam] = tline->next;
										continue;       /* parameter loop */
									}
								}
								if (ch == '}' && brackets > 0)
									if (--brackets == 0) {
										brackets = -1;
										continue;       /* parameter loop */
									}
								if (ch == '(' && !brackets)
									paren++;
								if (ch == ')' && brackets <= 0)
									if (--paren < 0)
										break;
							}
							if (brackets < 0) {
								brackets = 0;
								//--auto clean flag
								aasm_log(_LOG_ERROR, "braces do not enclose all of macro parameter");
							}
							paramsize[nparam] += white + 1;
							white = 0;
						}       /* parameter loop */
						nparam++;
						while (m && (m->nparam != nparam ||
							mStrCompare(m->name, mname,
								m->casesense)))
							m = m->next;
						if (!m) {
							//--auto clean flag
							log_pass1 = 1;
							log_warnt = ERR_WARN_MNP;
							aasm_log(_LOG_WARN, "macro `%s' exists, but not taking %d parameters", mstart->addr, nparam);
						}
					}
				}
				if (m && m->in_progress)
					m = NULL;
				if (!m) {       /* in progess or didn't find '(' or wrong nparam */
					/*
					 * Design question: should we handle !tline, which
					 * indicates missing ')' here, or expand those
					 * macros anyway, which requires the (t) test a few
					 * lines down?
					 */
					memf(params);
					memf(paramsize);
					tline = mstart;
				}
				else {
					/*
					 * Expand the macro: we are placed on the last token of the
					 * call, so that we can easily split the call from the
					 * following tokens. We also start by pushing an SMAC_END
					 * token for the cycle removal.
					 */
					t = tline;
					if (t) {
						tline = t->next;
						t->next = NULL;
					}
					tt = new_Token(tline, TOK_SMAC_END, NULL, 0);
					token_field(tt).auxiliary.mac = m;
					m->in_progress = true;
					tline = tt;
					for (t = m->expansion; t; t = t->next) {
						if (t->type >= TOK_SMAC_PARAM) {
							Token* pcopy = tline, ** ptail = &pcopy;
							Token* ttt, * pt;
							int i;

							ttt = params[t->type - TOK_SMAC_PARAM];
							for (i = paramsize[t->type - TOK_SMAC_PARAM];
								--i >= 0;) {
								pt = *ptail = clone_Token(tline, ttt);
								ptail = &pt->next;
								ttt = ttt->next;
							}
							tline = pcopy;
						}
						else if (t->type == TOK_PREPROC_Q) {
							tt = new_Token(tline, TOK_ID, mname, 0);
							inherit_token_location(tt, t);
							tline = tt;
						}
						else if (t->type == TOK_PREPROC_QQ) {
							tt = new_Token(tline, TOK_ID, m->name, 0);
							inherit_token_location(tt, t);
							tline = tt;
						}
						else {
							tt = clone_Token(tline, t);
							tline = tt;
						}
					}

					/*
					 * Having done that, get rid of the macro call, and clean
					 * up the parameters.
					 */
					memf(params);
					memf(paramsize);
					free_tlist(mstart);
					expanded = true;
					continue;   /* main token loop */
				}
			}
		}

		if (tline->type == TOK_SMAC_END) {
			token_field(tline).auxiliary.mac->in_progress = false;
			tline = delete_Token(tline);
		}
		else {
			t = *tail = tline;
			tline = tline->next;
			token_field(t).auxiliary.mac = NULL;
			t->next = NULL;
			tail = &t->next;
		}
	}

	/*
	 * Now scan the entire line and look for successive TOK_IDs that resulted
	 * after expansion (they can't be produced by tokenize()). The successive
	 * TOK_IDs should be concatenated.
	 * Also we look for %+ tokens and concatenate the tokens before and after
	 * them (without white spaces in between).
	 */
	if (expanded && paste_tokens(&thead, true)) {
		/*
		 * If we concatenated something, *and* we had previously expanded
		 * an actual macro, scan the lines again for macros...
		 */
		tline = thead;
		expanded = false;
		goto again;
	}

	if (org_tline) {
		if (thead) {
			*org_tline = *thead;
			/* since we just gave text to org_line, don't free it */
			thead->addr = NULL;
			delete_Token(thead);
		}
		else {
			/* the expression expanded to empty line;
			   we can't return NULL for some reasons
			   we just set the line to a single WHITESPACE token. */
			MemSet(org_tline, 0, sizeof(*org_tline));
			org_tline->addr = NULL;
			org_tline->type = TOK_WHITESPACE;
		}
		thead = org_tline;
	}

	return thead;
}


/*
 * Similar to expand_smacro but used exclusively with macro identifiers
 * right before they are fetched in. The reason is that there can be
 * identifiers consisting of several subparts. We consider that if there
 * are more than one element forming the name, user wants a expansion,
 * otherwise it will be left as-is. Example:
 *
 *	%define %$abc cde
 *
 * the identifier %$abc will be left as-is so that the handler for %define
 * will suck it and define the corresponding value. Other case:
 *
 *	%define _%$abc cde
 *
 * In this case user wants name to be expanded *before* %define starts
 * working, so we'll expand %$abc into something (if it has a value;
 * otherwise it will be left as-is) then concatenate all successive
 * PP_IDs into one.
 */
static Token* expand_id(Token* tline)
{
	Token* cur, * oldnext = NULL;

	if (!tline || !tline->next)
		return tline;

	cur = tline;
	while (cur->next &&
		(cur->next->type == TOK_ID ||
			cur->next->type == TOK_PREPROC_ID
			|| cur->next->type == TOK_NUMBER))
		cur = cur->next;

	/* If identifier consists of just one token, don't expand */
	if (cur == tline)
		return tline;

	if (cur) {
		oldnext = cur->next;    /* Detach the tail past identifier */
		cur->next = NULL;       /* so that expand_smacro stops here */
	}

	tline = expand_smacro(tline);

	if (cur) {
		/* expand_smacro possibly changhed tline; re-scan for EOL */
		cur = tline;
		while (cur && cur->next)
			cur = cur->next;
		if (cur)
			cur->next = oldnext;
	}

	return tline;
}



// ---- parse'


/*
 * Parse a mmacro specification.
 */
static bool parse_mmacro_spec(Token* tline, MMacro* def, const char* directive)
{
	bool err;

	tline = tline->next;
	skip_white_(tline);
	tline = expand_id(tline);
	if (!tok_type_(tline, TOK_ID)) {
		//--auto clean flag
		aasm_log(_LOG_ERROR, "`%s' expects a macro name", directive);
		return false;
	}

	def->name = StrHeap(tline->addr);
	def->plus = false;
	def->nolist = false;
	def->in_progress = 0;
	def->rep_nest = NULL;
	def->nparam_min = 0;
	def->nparam_max = 0;

	tline = expand_smacro(tline->next);
	skip_white_(tline);
	if (!tok_type_(tline, TOK_NUMBER)) {
		//--auto clean flag
		aasm_log(_LOG_ERROR, "`%s' expects a parameter count", directive);
	}
	else {
		def->nparam_min = def->nparam_max =
			readnum(tline->addr, &err);
		if (err) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "unable to parse parameter count `%s'", tline->addr);
		}
	}
	if (tline && tok_is_(tline->next, "-")) {
		tline = tline->next->next;
		if (tok_is_(tline, "*")) {
			def->nparam_max = INT_MAX;
		}
		else if (!tok_type_(tline, TOK_NUMBER)) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`%s' expects a parameter count after `-'", directive);
		}
		else {
			def->nparam_max = readnum(tline->addr, &err);
			if (err) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "unable to parse parameter count `%s'",
					tline->addr);
			}
			if (def->nparam_min > def->nparam_max) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "minimum parameter count exceeds maximum");
			}
		}
	}
	if (tline && tok_is_(tline->next, "+")) {
		tline = tline->next;
		def->plus = true;
	}
	if (tline && tok_type_(tline->next, TOK_ID) &&
		!StrCompareInsensitive(tline->next->addr, ".nolist")) {
		tline = tline->next;
		def->nolist = true;
	}

	/*
	 * Handle default parameters.
	 */
	if (tline && tline->next) {
		def->dlist = tline->next;
		tline->next = NULL;
		count_mmac_params(def->dlist, &def->ndefs, &def->defaults);
	}
	else {
		def->dlist = NULL;
		def->defaults = NULL;
	}
	def->expansion = NULL;

	if (def->defaults &&
		def->ndefs > def->nparam_max - def->nparam_min &&
		!def->plus) {
		//--auto clean flag
		log_pass1 = 1;
		log_warnt = ERR_WARN_MDP;
		aasm_log(_LOG_WARN, "too many default macro parameters");
	}

	return true;
}


/*
 * Decode a size directive
 */
static int parse_size(const char* str) {
	static const char* size_names[] =
	{
		"byt10", "byt16", "byt2", "byt32", "byt4", "byt8", "byte",
		"dword", "oword", "qword", "tword", "word", "yword"
	};
	static const int sizes[] =
	{ 0, 10, 16, 2, 32, 4, 8, 1, 4, 16, 8, 10, 2, 32 };

	return sizes[bsii(str, size_names, numsof(size_names)) + 1];
}

// ---- ---- TODEL ---- ---- //

_ESYM_C void pp_include_path(char*) {
	Preprocessor::include_path(NULL);
}

// ---- ---- STATIC ---- ---- //

static void
pp_reset(char* file, int apass, evalfunc eval, ListGen* listgen, StrList** deplist)
{
	Token* t;

	cstk = NULL;
	istk = malcof(Include);
	istk->next = NULL;
	istk->conds = NULL;
	istk->expansion = NULL;
	istk->mstk = NULL;
	istk->fp = fopen(file, "r");
	istk->fname = NULL;
	src_set_fname(StrHeap(file));
	src_set_linnum(0);
	istk->lineinc = 1;
	if (!istk->fp) {
		//--auto clean flag
		log_0file = 1;
		aasm_log(_LOG_FATAL, "unable to open input file `%s'", file);
	}
	defining = NULL;
	nested_mac_count = 0;
	nested_rep_count = 0;
	init_macros();
	unique = 0;
	if (tasm_compatible_mode) {
		stdmacpos = aasm_stdmac;
	}
	else {
		stdmacpos = aasm_stdmac_after_tasm;
	}
	any_extrastdmac = extrastdmac && *extrastdmac;
	do_predef = true;
	list = listgen;
	evaluate = eval;

	/*
	 * 0 for dependencies, 1 for preparatory passes, 2 for final pass.
	 * The caller, however, will also pass in 3 for preprocess-only so
	 * we can set __PASS__ accordingly.
	 */
	pass = apass > 2 ? 2 : apass;

	dephead = deptail = deplist;
	if (deplist) {
		StrList* sl = (StrList*)malc(StrLength(file) + 1 + sizeof sl->next);
		sl->next = NULL;
		StrCopy(sl->str, file);
		*deptail = sl;
		deptail = &sl->next;
	}

	/*
	 * Define the __PASS__ macro.  This is defined here unlike
	 * all the other builtins, because it is special -- it varies between
	 * passes.
	 */
	t = new_Token(NULL, TOK_NUMBER, NULL, 0);
	make_tok_num(t, apass);
	define_smacro(NULL, "__PASS__", true, 0, t);
}


/*
 * The pre-preprocessing stage... This function translates line
 * number indications as they emerge from GNU cpp (`# lineno "file"
 * flags') into NASM preprocessor line number indications (`%line
 * lineno file').
 */
static char* prepreproc(char* line)
{
	int lineno, fnlen;
	char* fname, * oldline;

	if (line[0] == '#' && line[1] == ' ') {
		oldline = line;
		fname = oldline + 2;
		lineno = atoins(fname);
		fname += StrSpanInclude(fname, "0123456789 ");
		if (*fname == '"')
			fname++;
		fnlen = StrSpanExclude(fname, "\"");
		line = (char*)malc(20 + fnlen);
		snprintf(line, 20 + fnlen, "%%line %d %.*s", lineno, fnlen, fname);
		memf(oldline);
	}
	if (tasm_compatible_mode)
		return check_tasm_directive(line);
	return line;
}



#define BUF_DELTA 512
/*
 * Read a line from the top file in istk, handling multiple CR/LFs
 * at the end of the line read, and handling spurious ^Zs. Will
 * return lines from the standard macro set if this has not already
 * been done.
 */
static char* read_line(void)
{
	char* buffer, * p, * q;
	int bufsize, continued_count;

	if (stdmacpos) {
		unsigned char c;
		const unsigned char* p = stdmacpos;
		char* ret, * q;
		size_t len = 0;
		while ((c = *p++)) {
			if (c >= 0x80)
				len += pp_directives_len[c - 0x80] + 1;
			else
				len++;
		}
		ret = (char*)malc(len + 1);
		q = ret;
		while ((c = *stdmacpos++)) {
			if (c >= 0x80) {
				MemCopyN(q, pp_directives[c - 0x80], pp_directives_len[c - 0x80]);
				q += pp_directives_len[c - 0x80];
				*q++ = ' ';
			}
			else {
				*q++ = c;
			}
		}
		stdmacpos = p;
		*q = '\0';

		if (!*stdmacpos) {
			/* This was the last of the standard macro chain... */
			stdmacpos = NULL;
			if (any_extrastdmac) {
				stdmacpos = extrastdmac;
				any_extrastdmac = false;
			}
			else if (do_predef) {
				Line* pd, * l;
				Token* head, ** tail, * t;

				/*
				 * Nasty hack: here we push the contents of
				 * `predef' on to the top-level expansion stack,
				 * since this is the most convenient way to
				 * implement the pre-include and pre-define
				 * features.
				 */
				for (pd = predef; pd; pd = pd->next) {
					head = NULL;
					tail = &head;
					for (t = pd->first; t; t = t->next) {
						*tail = clone_Token(NULL, t);
						tail = &(*tail)->next;
					}
					l = malcof(Line);
					l->next = istk->expansion;
					l->first = head;
					l->finishes = NULL;
					istk->expansion = l;
				}
				do_predef = false;
			}
		}
		return ret;
	}

	bufsize = BUF_DELTA;
	buffer = (char*)malc(BUF_DELTA);
	p = buffer;
	continued_count = 0;
	while (1) {
		q = fgets(p, bufsize - (p - buffer), istk->fp);
		if (!q)
			break;
		p += StrLength(p);
		if (p > buffer && p[-1] == '\n') {
			/* Convert backslash-CRLF line continuation sequences into
			   nothing at all (for DOS and Windows) */
			if (((p - 2) > buffer) && (p[-3] == '\\') && (p[-2] == '\r')) {
				p -= 3;
				*p = 0;
				continued_count++;
			}
			/* Also convert backslash-LF line continuation sequences into
			   nothing at all (for Unix) */
			else if (((p - 1) > buffer) && (p[-2] == '\\')) {
				p -= 2;
				*p = 0;
				continued_count++;
			}
			else {
				break;
			}
		}
		if (p - buffer > bufsize - 10) {
			int32_t offset = p - buffer;
			bufsize += BUF_DELTA;
			buffer = (char*)aasm_realloc(buffer, bufsize);
			p = buffer + offset;        /* prevent stale-pointer problems */
		}
	}

	if (!q && p == buffer) {
		memf(buffer);
		return NULL;
	}

	src_set_linnum(src_get_linnum() + istk->lineinc +
		(continued_count * istk->lineinc));

	/*
	 * Play safe: remove CRs as well as LFs, if any of either are
	 * present at the end of the line.
	 */
	while (--p >= buffer && (*p == '\n' || *p == '\r'))
		*p = '\0';

	/*
	 * Handle spurious ^Z, which may be inserted into source files
	 * by some file transfer utilities.
	 */
	buffer[StrSpanExclude(buffer, "\032")] = '\0';

	list->line(LIST_READ, buffer);

	return buffer;
}

/*
 * Expand the multi-line macro call made by the given line, if
 * there is one to be expanded. If there is, push the expansion on
 * istk->expansion and return 1. Otherwise return 0.
 */
static int expand_mmacro(Token* tline)
{
	Token* startline = tline;
	Token* label = NULL;
	int dont_prepend = 0;
	Token** params, * t, * mtok, * tt;
	MMacro* m;
	Line* l, * ll;
	int i, nparam, * paramlen;
	const char* mname;

	t = tline;
	skip_white_(t);
	/*    if (!tok_type_(t, TOK_ID))  Lino 02/25/02 */
	if (!tok_type_(t, TOK_ID) && !tok_type_(t, TOK_PREPROC_ID))
		return 0;
	mtok = t;
	m = is_mmacro(t, &params);
	if (m) {
		mname = t->addr;
	}
	else {
		Token* last;
		/*
		 * We have an id which isn't a macro call. We'll assume
		 * it might be a label; we'll also check to see if a
		 * colon follows it. Then, if there's another id after
		 * that lot, we'll check it again for macro-hood.
		 */
		label = last = t;
		t = t->next;
		if (tok_type_(t, TOK_WHITESPACE))
			last = t, t = t->next;
		if (tok_is_(t, ":")) {
			dont_prepend = 1;
			last = t, t = t->next;
			if (tok_type_(t, TOK_WHITESPACE))
				last = t, t = t->next;
		}
		if (!tok_type_(t, TOK_ID) || (m = is_mmacro(t, &params)) == NULL)
			return 0;
		last->next = NULL;
		mname = t->addr;
		tline = t;
	}

	/*
	 * Fix up the parameters: this involves stripping leading and
	 * trailing whitespace, then stripping braces if they are
	 * present.
	 */
	for (nparam = 0; params[nparam]; nparam++);
	paramlen = nparam ? (int*)malc(nparam * sizeof(*paramlen)) : NULL;

	for (i = 0; params[i]; i++) {
		int brace = false;
		int comma = (!m->plus || i < nparam - 1);

		t = params[i];
		skip_white_(t);
		if (tok_is_(t, "{"))
			t = t->next, brace = true, comma = false;
		params[i] = t;
		paramlen[i] = 0;
		while (t) {
			if (comma && t->type == TOK_OTHER && !StrCompare(t->addr, ","))
				break;          /* ... because we have hit a comma */
			if (comma && t->type == TOK_WHITESPACE
				&& tok_is_(t->next, ","))
				break;          /* ... or a space then a comma */
			if (brace && t->type == TOK_OTHER && !StrCompare(t->addr, "}"))
				break;          /* ... or a brace */
			t = t->next;
			paramlen[i]++;
		}
	}

	/*
	 * OK, we have a MMacro structure together with a set of
	 * parameters. We must now go through the expansion and push
	 * copies of each Line on to istk->expansion. Substitution of
	 * parameter tokens and macro-local tokens doesn't get done
	 * until the single-line macro substitution process; this is
	 * because delaying them allows us to change the semantics
	 * later through %rotate.
	 *
	 * First, push an end marker on to istk->expansion, mark this
	 * macro as in progress, and set up its invocation-specific
	 * variables.
	 */
	ll = malcof(Line);
	ll->next = istk->expansion;
	ll->finishes = m;
	ll->first = NULL;
	istk->expansion = ll;

	m->in_progress = true;
	m->params = params;
	m->iline = tline;
	m->nparam = nparam;
	m->rotate = 0;
	m->paramlen = paramlen;
	m->unique = unique++;
	m->lineno = 0;

	m->next_active = istk->mstk;
	istk->mstk = m;

	for (l = m->expansion; l; l = l->next) {
		Token** tail;

		ll = malcof(Line);
		ll->finishes = NULL;
		ll->next = istk->expansion;
		istk->expansion = ll;
		tail = &ll->first;

		for (t = l->first; t; t = t->next) {
			Token* x = t;
			switch (t->type) {
			case TOK_PREPROC_Q:
				tt = *tail = new_Token(NULL, TOK_ID, mname, 0);
				inherit_token_location(tt, t);
				break;
			case TOK_PREPROC_QQ:
				tt = *tail = new_Token(NULL, TOK_ID, m->name, 0);
				inherit_token_location(tt, t);
				break;
			case TOK_PREPROC_ID:
				if (t->addr[1] == '0' && t->addr[2] == '0') {
					dont_prepend = -1;
					x = label;
					if (!x)
						continue;
				}
				/* fall through */
			default:
				tt = *tail = clone_Token(NULL, x);
				break;
			}
			tail = &tt->next;
		}
		*tail = NULL;
	}

	/*
	 * If we had a label, push it on as the first line of
	 * the macro expansion.
	 */
	if (label) {
		if (dont_prepend < 0)
			free_tlist(startline);
		else {
			ll = malcof(Line);
			ll->finishes = NULL;
			ll->next = istk->expansion;
			istk->expansion = ll;
			ll->first = startline;
			if (!dont_prepend) {
				while (label->next)
					label = label->next;
				label->next = tt = new_Token(NULL, TOK_OTHER, ":", 0);
				inherit_token_location(tt, label);
			}
		}
	}

	list->uplevel(m->nolist ? LIST_MACRO_NOLIST : LIST_MACRO);

	return 1;
}
static char* pp_getline(void)
{
	char* line;
	Token* tline;

	while (1) {
		/*
		 * Fetch a tokenized line, either from the macro-expansion
		 * buffer or from the input file.
		 */
		tline = NULL;
		while (istk->expansion && istk->expansion->finishes) {
			Line* l = istk->expansion;
			if (!l->finishes->name && l->finishes->in_progress > 1) {
				Line* ll;

				/*
				 * This is a macro-end marker for a macro with no
				 * name, which means it's not really a macro at all
				 * but a %rep block, and the `in_progress' field is
				 * more than 1, meaning that we still need to
				 * repeat. (1 means the natural last repetition; 0
				 * means termination by %exitrep.) We have
				 * therefore expanded up to the %endrep, and must
				 * push the whole block on to the expansion buffer
				 * again. We don't bother to remove the macro-end
				 * marker: we'd only have to generate another one
				 * if we did.
				 */
				l->finishes->in_progress--;
				for (l = l->finishes->expansion; l; l = l->next) {
					Token* t, * tt, ** tail;

					ll = malcof(Line);
					ll->next = istk->expansion;
					ll->finishes = NULL;
					ll->first = NULL;
					tail = &ll->first;

					for (t = l->first; t; t = t->next) {
						if (t->addr || t->type == TOK_WHITESPACE) {
							tt = *tail = clone_Token(NULL, t);
							tail = &tt->next;
						}
					}

					istk->expansion = ll;
				}
			}
			else {
				/*
				 * Check whether a `%rep' was started and not ended
				 * within this macro expansion. This can happen and
				 * should be detected. It's a fatal error because
				 * I'm too confused to work out how to recover
				 * sensibly from it.
				 */
				if (defining) {
					if (defining->name) {
						//--auto clean flag
						aasm_log(_LOG_PANIC, "defining with name in expansion");
					}
					else if (istk->mstk->name) {
						//--auto clean flag
						aasm_log(_LOG_FATAL, "`%%rep' without `%%endrep' within expansion of macro `%s'", istk->mstk->name);
					}
				}

				/*
				 * FIXME:  investigate the relationship at this point between
				 * istk->mstk and l->finishes
				 */
				{
					MMacro* m = istk->mstk;
					istk->mstk = m->next_active;
					if (m->name) {
						/*
						 * This was a real macro call, not a %rep, and
						 * therefore the parameter information needs to
						 * be freed.
						 */
						memf(m->params);
						free_tlist(m->iline);
						memf(m->paramlen);
						l->finishes->in_progress = false;
					}
					else
						free_mmacro(m);
				}
				istk->expansion = l->next;
				memf(l);
				list->downlevel(LIST_MACRO);
			}
		}
		while (1) {             /* until we get a line we can use */

			if (istk->expansion) {      /* from a macro expansion */
				char* p;
				Line* l = istk->expansion;
				if (istk->mstk)
					istk->mstk->lineno++;
				tline = l->first;
				istk->expansion = l->next;
				memf(l);
				p = detoken(tline, false);
				list->line(LIST_MACRO, p);
				memf(p);
				break;
			}
			line = read_line();
			if (line) {         /* from the current input file */
				line = prepreproc(line);
				tline = tokenize(line);
				memf(line);
				break;
			}
			/*
			 * The current file has ended; work down the istk
			 */
			{
				Include* i = istk;
				fclose(i->fp);
				if (i->conds) {
					//--auto clean flag
					aasm_log(_LOG_FATAL, "expected `%%endif' before end of file");
				}
				/* only set line and file name if there's a next node */
				if (i->next) {
					src_set_linnum(i->lineno);
					memf(src_set_fname(i->fname));
				}
				istk = i->next;
				list->downlevel(LIST_INCLUDE);
				memf(i);
				if (!istk)
					return NULL;
				if (istk->expansion && istk->expansion->finishes)
					break;
			}
		}

		/*
		 * We must expand MMacro parameters and MMacro-local labels
		 * _before_ we plunge into directive processing, to cope
		 * with things like `%define something %1' such as STRUC
		 * uses. Unless we're _defining_ a MMacro, in which case
		 * those tokens should be left alone to go into the
		 * definition; and unless we're in a non-emitting
		 * condition, in which case we don't want to meddle with
		 * anything.
		 */
		if (!defining && !(istk->conds && !emitting(istk->conds->state))
			&& !(istk->mstk && !istk->mstk->in_progress)) {
			tline = expand_mmac_params(tline);
		}

		/*
		 * Check the line to see if it's a preprocessor directive.
		 */
		if (do_directive(tline) == DIRECTIVE_FOUND) {
			continue;
		}
		else if (defining) {
			/*
			 * We're defining a multi-line macro. We emit nothing
			 * at all, and just
			 * shove the tokenized line on to the macro definition.
			 */
			Line* l = malcof(Line);
			l->next = defining->expansion;
			l->first = tline;
			l->finishes = NULL;
			defining->expansion = l;
			continue;
		}
		else if (istk->conds && !emitting(istk->conds->state)) {
			/*
			 * We're in a non-emitting branch of a condition block.
			 * Emit nothing at all, not even a blank line: when we
			 * emerge from the condition we'll give a line-number
			 * directive so we keep our place correctly.
			 */
			free_tlist(tline);
			continue;
		}
		else if (istk->mstk && !istk->mstk->in_progress) {
			/*
			 * We're in a %rep block which has been terminated, so
			 * we're walking through to the %endrep without
			 * emitting anything. Emit nothing at all, not even a
			 * blank line: when we emerge from the %rep block we'll
			 * give a line-number directive so we keep our place
			 * correctly.
			 */
			free_tlist(tline);
			continue;
		}
		else {
			tline = expand_smacro(tline);
			if (!expand_mmacro(tline)) {
				/*
				 * De-tokenize the line again, and emit it.
				 */
				line = detoken(tline, true);
				free_tlist(tline);
				break;
			}
			else {
				continue;       /* expand_mmacro calls free_tlist */
			}
		}
	}

	return line;
}

static void pp_cleanup(int pass)
{
	if (defining) {
		//--auto clean flag
		if (defining->name) {
			aasm_log(_LOG_ERROR, "end of file while still defining macro `%s'", defining->name);
		}
		else {
			aasm_log(_LOG_ERROR, "end of file while still in %%rep");
		}

		free_mmacro(defining);
	}
	while (cstk)
		ctx_pop();
	free_macros();
	while (istk) {
		Include* i = istk;
		istk = istk->next;
		fclose(i->fp);
		memf(i->fname);
		memf(i);
	}
	while (cstk)
		ctx_pop();
	memf(src_set_fname(NULL));
	if (pass == 0) {
		IncPath* i;
		free_llist(predef);
		token_pool.Clear();
		while ((i = ipath)) {
			ipath = i->next;
			if (i->path)
				memf(i->path);
			memf(i);
		}
	}
}

Preproc nasmpp = {
	pp_reset,
	pp_getline,
	pp_cleanup
};//{TODO} a trait


