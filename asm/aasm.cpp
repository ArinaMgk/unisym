// ASCII C TAB4 CRLF
// Attribute: ArnCovenant Host bins(16+) 386+
// LastCheck: RFX19
// AllAuthor: @dosconio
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
// end in aasm.c
#define _CRT_SECURE_NO_WARNINGS

#include <c/stdinc.h>
#include <c/ustring.h>
#include <cpp/string>
#include <c/file.h>

#include <time.h>
#include <c/datime.h>
#include "inc/aasm.h"
#include "../inc/cpp/Format/Code.hpp"
#include "../inc/cpp/Lango/Archend.hpp"

void AssemblyTarget::Initialize(uni::lango::ArchendInterface& archend,
	uni::CodeendInterface& codeend)
{
	SelectArchend(archend);
	SelectCodeend(codeend);
}

void AssemblyTarget::SelectArchend(uni::lango::ArchendInterface& archend)
{
	ArchendDriver = &archend;
	DefaultBitWidth = archend.DumpArchend().default_bits;
	CpuLevel = archend.DefaultCpu();
	CoreLevel = 0;
	InstructionSetLevel = archend.DefaultInstructionSet(CoreLevel);
	BitWidthExplicit = false;
	InstructionSetExplicit = false;
}

void AssemblyTarget::SelectCodeend(uni::CodeendInterface& codeend)
{
	CodeendDriver = &codeend;
}

void AssemblyTarget::SelectCpu(uint32_t cpu)
{
	CpuLevel = cpu;
}

bool AssemblyTarget::SelectBits(int bits)
{
	if (bits != 16 && bits != 32 && bits != 64) return false;
	DefaultBitWidth = bits;
	BitWidthExplicit = true;
	return true;
}

bool AssemblyTarget::SelectCore(const char* name)
{
	uint32_t core = CoreLevel;
	if (!ArchendDriver || !ArchendDriver->ParseCore(name, core))
		return false;
	CoreLevel = core;
	if (!InstructionSetExplicit)
		InstructionSetLevel = ArchendDriver->DefaultInstructionSet(core);
	return true;
}

bool AssemblyTarget::SelectInstructionSet(const char* name)
{
	if (!ArchendDriver) return false;
	uint32_t instruction_set = InstructionSetLevel;
	if (ArchendDriver->ParseInstructionSet(name, instruction_set)) {
		InstructionSetLevel = instruction_set;
		InstructionSetExplicit = true;
		return true;
	}
	uint32_t cpu = CpuLevel;
	if (!ArchendDriver->ParseCpu(name, cpu)) return false;
	CpuLevel = cpu;
	return true;
}

uni::lango::ArchendInterface& AssemblyTarget::Archend() const
{
	return *ArchendDriver;
}

uni::CodeendInterface& AssemblyTarget::Codeend() const
{
	return *CodeendDriver;
}

int AssemblyTarget::DefaultBits() const
{
	return DefaultBitWidth;
}

uint32_t AssemblyTarget::Cpu() const
{
	return CpuLevel;
}

uint32_t AssemblyTarget::Core() const
{
	return CoreLevel;
}

uint32_t AssemblyTarget::InstructionSet() const
{
	return InstructionSetLevel;
}

bool AssemblyTarget::BitsExplicit() const
{
	return BitWidthExplicit;
}

bool AssemblyTarget::IsValid() const
{
	return ArchendDriver && CodeendDriver &&
		ArchendDriver->ValidateBits(DefaultBitWidth, CpuLevel) &&
		ArchendDriver->ValidateCore(CoreLevel, InstructionSetLevel) &&
		ArchendDriver->ValidateInstructionSet(
			CoreLevel, InstructionSetLevel);
}

bool AssemblyTarget::IsCodeendCompatible() const
{
	return ArchendDriver && CodeendDriver &&
		CodeendDriver->SupportsArchitecture(
			ArchendDriver->DumpArchend().architecture);
}


_ESYM_C{
extern time_t startup_time;

static byte rest_parse_phase = 2;
bool terminate_after_phase = false;
bool treat_warn_as_erro = false;
bool enable_warning = true;
bool endian_little = true;

FILE* outfile = NULL;
time_t official_compile_time;


// ---- maybe suppressible warnings ----
// Entry zero isn't an actual warning, but it used for -w+error/-Werror.
//TODO: <Bitmap>
bool warning_on[ERR_WARN_MAX + 1]; // Current warning state.

extern const struct warning warnings[ERR_WARN_MAX + 1];
extern int opt_verbose_info;
int pass0, passn;
int maxbits = 0;
int globalrel = 0;
int64_t global_offset_changed;      // Shared pass-convergence counter.
int in_abs_seg;                 // Whether the current location is absolute.
int32_t abs_seg;                   // Current ABSOLUTE segment base.
int32_t abs_offset;                // Current ABSOLUTE offset.
//bool want_usage;
int user_nolist = 0;            // Suppress listing output when requested.

static AssemblySession assembly_session;

}

AssemblerOptions assembler_options;

_ESYM_C void getcrt(_Need_free char** const pname, stduint* const plineno)
{
	*plineno = assembly_session.GlobalLineNumber;
	*pname = assembler_options.InputName;
}

inline static void aasm_puts(const char* line, FILE* outfile)
{
	if (outfile) {
		fputs(line, outfile);
		putc('\n', outfile);
	}
	else
		puts(line);
}
static void emit_dependencies(StrList* list)
{
	FILE* deps;
	int linepos, len;
	StrList* l, * nl;
	const char* target = assembler_options.DependencyTarget ?
		assembler_options.DependencyTarget : assembler_options.OutputName;

	if (assembler_options.DependencyFile &&
		StrCompare(assembler_options.DependencyFile, "-")) {
		deps = fopen(assembler_options.DependencyFile, "w");
		if (!deps) {
			//--auto clean flag
			log_0file = 1;
			want_usage = 1;
			aasm_log(_LOG_ERROR, "unable to write dependency file `%s'",
				assembler_options.DependencyFile);
			return;
		}
	}
	else {
		deps = stdout;
	}

	linepos = fprintf(deps, "%s:", target);
	for (l = list; l; l = l->next) {
		len = StrLength(l->str);
		if (linepos + len > 62) {
			fprintf(deps, " \\\n ");
			linepos = 1;
		}
		fprintf(deps, " %s", l->str);
		linepos += len + 1;
	}
	fprintf(deps, "\n\n");

	for (l = list; l; l = nl) {
		if (assembler_options.EmitPhonyDependencies)
			fprintf(deps, "%s:\n\n", l->str);

		nl = l->next;
		memf(l);
	}

	if (deps != stdout)
		fclose(deps);
}

#define ARG_BUF_DELTA 128
void ProcessResponseFile(AssemblerOptions& options, FILE* rfile)
{
	char* buffer, * p, * q, * prevarg;
	int bufsize, prevargsize;

	bufsize = prevargsize = ARG_BUF_DELTA;
	buffer = (char*)malc(ARG_BUF_DELTA);
	prevarg = (char*)malc(ARG_BUF_DELTA);
	prevarg[0] = '\0';

	while (1) {                 // Read one response-file line.
		p = buffer;
		while (1) {             // Grow the buffer until the line is complete.
			q = fgets(p, bufsize - (p - buffer), rfile);
			if (!q)
				break;
			p += StrLength(p);
			if (p > buffer && p[-1] == '\n')
				break;
			if (p - buffer > bufsize - 10) {
				int offset;
				offset = p - buffer;
				bufsize += ARG_BUF_DELTA;
				buffer = (char*)aasm_realloc(buffer, bufsize);
				p = buffer + offset;
			}
		}

		if (!q && p == buffer) {
			if (prevarg[0])
				ProcessArgument(options, prevarg, NULL);
			memf(buffer);
			memf(prevarg);
			return;
		}

		// Strip trailing line endings and DOS end-of-file markers.
		*(p = &buffer[StrSpanExclude(buffer, "\r\n\032")]) = '\0';

		while (p > buffer && ascii_isspace(p[-1]))
			*--p = '\0';

		p = buffer;
		while (ascii_isspace(*p))
			p++;

		if (ProcessArgument(options, prevarg, p))
			*p = '\0';

		if ((int)StrLength(p) > prevargsize - 10) {
			prevargsize += ARG_BUF_DELTA;
			prevarg = (char*)aasm_realloc(prevarg, prevargsize);
		}
		StrCopyN(prevarg, p, prevargsize);
	}
}
_ESYM_C void exit(int);
void ProcessResponsePath(AssemblerOptions& options, const char* file)
{
	char str[2048];
	FILE* f = fopen(file, "r");
	if (!f) {
		perror(file);
		exit(-1);
	}
	while (fgets(str, sizeof str, f)) {
		ProcessArguments(options, str);
	}
	fclose(f);
}

void mainx();

//{TODO} UNI DATIME
void define_macros_early(time_t* startup_time)
{
	char temp[128];
	tm lt, * lt_p, gm, * gm_p;
	int64_t posix_time = 0;

	if (lt_p = localtime(startup_time)) {
		lt = *lt_p;

		strftime(temp, sizeof temp, "__DATE__=\"%Y-%m-%d\"", &lt);
		Preprocessor::pre_define(temp);
		strftime(temp, sizeof temp, "__DATE_NUM__=%Y%m%d", &lt);
		Preprocessor::pre_define(temp);
		strftime(temp, sizeof temp, "__TIME__=\"%H:%M:%S\"", &lt);
		Preprocessor::pre_define(temp);
		strftime(temp, sizeof temp, "__TIME_NUM__=%H%M%S", &lt);
		Preprocessor::pre_define(temp);
	}

	if (gm_p = gmtime(startup_time)) {
		gm = *gm_p;

		strftime(temp, sizeof temp, "__UTC_DATE__=\"%Y-%m-%d\"", &gm);
		Preprocessor::pre_define(temp);
		strftime(temp, sizeof temp, "__UTC_DATE_NUM__=%Y%m%d", &gm);
		Preprocessor::pre_define(temp);
		strftime(temp, sizeof temp, "__UTC_TIME__=\"%H:%M:%S\"", &gm);
		Preprocessor::pre_define(temp);
		strftime(temp, sizeof temp, "__UTC_TIME_NUM__=%H%M%S", &gm);
		Preprocessor::pre_define(temp);
	}

	if (gm_p)
		posix_time = POSIXGetSeconds(&gm);
	else if (lt_p)
		posix_time = POSIXGetSeconds(&lt);

	if (posix_time) {
		Preprocessor::pre_define(uni::String::newFormat("__POSIX_TIME__=%[64I]", posix_time).reflect());
	}
}

void define_macros_late(rostr ofmt_shortname)
{
	Preprocessor::pre_define(uni::String::newFormat("__OUTPUT_FORMAT__=%s\n", ofmt_shortname).reflect());
}

_ESYM_C void pp_include_path(char*);
void printlog0(loglevel_t level, const char* fmt, ...);

static void InitializeAssemblerOptions(AssemblerOptions& options)
{
	options = AssemblerOptions{};
	options.Mode = AssemblyMode::Assemble;
	options.OptimizationLevel = -1;
	options.Preprocessor = &nasmpp;
	options.Target.Initialize(
		uni::lango::DefaultArchend(), uni::DefaultCodeend());
}

static void InitializeAssemblySession(AssemblySession& session,
	AssemblerOptions& options)
{
	session = AssemblySession{};
	session.Options = &options;
	session.ActiveArchend = &options.Target.Archend();
	ConfigureDebugInfo(options);
	session.ActiveDebuginfo = &uni::DebugInfoFor(options.Target.Codeend());
	session.Listing = &aasmlist;
	session.CurrentBits = options.Target.DefaultBits();
	session.SectionBits = options.Target.DefaultBits();
	session.CurrentCpu = options.Target.Cpu();
	session.CurrentCore = options.Target.Core();
	session.CurrentInstructionSet = options.Target.InstructionSet();
	session.CurrentAbi = session.ActiveArchend->DefaultAbi(
		session.CurrentBits, session.CurrentCpu);
	session.AbiExplicit = false;
	session.OutputArchitecture = uni::lango::ArchitectureKind::Unknown;
	session.DebugOutput = nullptr;
	session.DebugInitialized = false;
	session.PassPhase = 0;
	session.PassNumber = 0;
	session.Location.known = false;
}

static void SelectCompatibleDefaultBits(AssemblyTarget& target)
{
	if (target.BitsExplicit()) return;
	const uni::lango::ArchendInfo& arch_info =
		target.Archend().DumpArchend();
	if (target.Codeend().SupportsBitWidth(
		arch_info.architecture, target.DefaultBits())) return;
	static const int candidate_bits[] = { 16, 32, 64 };
	for (stduint i = 0;
		i < sizeof(candidate_bits) / sizeof(candidate_bits[0]); ++i) {
		int bits = candidate_bits[i];
		if (target.Archend().ValidateBits(bits, target.Cpu()) &&
			target.Codeend().SupportsBitWidth(arch_info.architecture, bits)) {
			target.SelectBits(bits);
			return;
		}
	}
}

int main(int argc, char** argv) {
	time(&startup_time);
	error_file = stderr;
	_call_serious = handlog;
	_logstyle = _LOG_STYLE_GCC;
	_f_printlog = printlog0;
	//
	SegInit();
	pass0 = 0;
	mainx();
	OutfileFormat::setMode();
	InitializeAssemblerOptions(assembler_options);
	// return drop();
	// : contain 5 leaks
	define_macros_early(&startup_time);


	ParseCommandLine(assembler_options, argc, argv);
	SelectCompatibleDefaultBits(assembler_options.Target);
	if (!assembler_options.Target.IsValid()) {
		aasm_log(_LOG_FATAL,
			"selected architecture has an invalid default target");
	}
	if (!assembler_options.Target.IsCodeendCompatible()) {
		aasm_log(_LOG_FATAL,
			"output format `%s' does not support architecture `%s'",
			assembler_options.Target.Codeend().DumpCodeend().shortname,
			assembler_options.Target.Archend().DumpArchend().shortname);
	}
	if (!assembler_options.Target.Codeend().SupportsBitWidth(
		assembler_options.Target.Archend().DumpArchend().architecture,
		assembler_options.Target.DefaultBits())) {
		aasm_log(_LOG_FATAL,
			"output format `%s' does not support %d-bit `%s' code",
			assembler_options.Target.Codeend().DumpCodeend().shortname,
			assembler_options.Target.DefaultBits(),
			assembler_options.Target.Archend().DumpArchend().shortname);
	}
	uni::SelectCodeend(assembler_options.Target.Codeend());
	InitializeAssemblySession(assembly_session, assembler_options);
	Preprocessor::SetAssemblySession(&assembly_session);
	if (terminate_after_phase) {
		if (want_usage)
			usage();
		want_usage = 0;
		drop();
		return 1;
	}

	uni::CodeendInterface& codeend = assembler_options.Target.Codeend();
	if (!assembler_options.EnableDebugInfo)
		uni::DisableDebugFormat(codeend);

	if (codeend.StandardMacros())
		Preprocessor::extra_stdmac(codeend.StandardMacros());
	EvalGlobalInfo(codeend, Labelsys::Lookup, &assembly_session.Location);

	define_macros_late(codeend.DumpCodeend().shortname);

	StrList** depend_ptr;
	depend_ptr = (assembler_options.DependencyFile ||
		(assembler_options.Mode == AssemblyMode::Dependency))
		? &assembly_session.Dependencies : NULL;
	switch (assembler_options.Mode) {
	case AssemblyMode::Dependency:
	{
		char* line;

		if (assembler_options.AllowMissingDependencies)
			pp_include_path(NULL);	// Treat missing includes as generated dependencies.

		assembler_options.Preprocessor->reset(assembler_options.InputName, 0, eval_evaluate, &aasmlist.Legacy(),
			depend_ptr);
		if (assembler_options.OutputName[0] == '\0')
			codeend.PrepareFilename(assembler_options.InputName, assembler_options.OutputName);
		outfile = NULL;
		while ((line = assembler_options.Preprocessor->getline()))
			memf(line);
		assembler_options.Preprocessor->cleanup(0);
	}
	break;

	case AssemblyMode::Preprocess:
	{
		char* line;
		char* file_name = NULL;
		int32_t prior_linnum = 0;
		int lineinc = 0;

		if (*assembler_options.OutputName) {
			outfile = fopen(assembler_options.OutputName, "w");
			if (!outfile) {
				//--auto clean flag
				log_0file = 1;
				aasm_log(_LOG_FATAL, "unable to open output file `%s'", assembler_options.OutputName);
			}
		}
		else
			outfile = NULL;

		assembly_session.Location.known = false;

		// pass = 1;
		assembler_options.Preprocessor->reset(assembler_options.InputName, 3, eval_evaluate, &aasmlist.Legacy(),
			depend_ptr);

		while ((line = assembler_options.Preprocessor->getline())) {
			// Emit %line directives when source locations change.
			int32_t linnum = prior_linnum += lineinc;
			int altline = src_get(&linnum, &file_name);
			if (altline) {
				if (altline == 1 && lineinc == 1)
					aasm_puts("", outfile);
				else {
					lineinc = (altline != -1 || lineinc != 1);
					fprintf(outfile ? outfile : stdout,
						"%%line %" PRId32 "+%d %s\n", linnum, lineinc,
						file_name);
				}
				prior_linnum = linnum;
			}
			aasm_puts(line, outfile);
			memf(line);
		}
		memf(file_name);
		assembler_options.Preprocessor->cleanup(0);
		if (outfile)
			fclose(outfile);
		if (outfile && terminate_after_phase)
			remove(assembler_options.OutputName);
	}
	break;

	case AssemblyMode::Assemble:
	{
		codeend.PrepareFilename(assembler_options.InputName, assembler_options.OutputName);

		bool text_output =
			(codeend.DumpCodeend().flags & uni::CodeendFlag::Text) !=
			uni::CodeendFlag::None;
		outfile = fopen(assembler_options.OutputName, text_output ? "w" : "wb");
		assembly_session.OutputFile = outfile;
		if (!outfile) {
			//--auto clean flag
			log_0file = 1;
			aasm_log(_LOG_FATAL, "unable to open output file `%s'", assembler_options.OutputName);
		}

		// Some formats define labels during initialization.
		Labelsys::Initialize(assembly_session);

		codeend.Initialize(outfile, {
			assembler_options.Target.Archend().DumpArchend().architecture,
			assembler_options.Target.DefaultBits(),
			assembler_options.Target.Cpu(),
			assembler_options.Target.Core(),
			assembler_options.Target.InstructionSet(),
			0,
			false
		});
		uni::HostFile debug_output(outfile,
			text_output ? uni::FileOpenType::WriteText : uni::FileOpenType::Write);
		// Debug register mappings depend on the source-selected architecture.
		assembly_session.DebugOutput = &debug_output;

		Assembler assembler(assembly_session);
		assembler.AssembleFile(assembler_options.InputName, depend_ptr);

		if (!terminate_after_phase) {
			if (!CommitAssemblyTarget(assembly_session))
				terminate_after_phase = true;
		}
		if (!terminate_after_phase) {
			if (!assembly_session.ActiveDebuginfo->Finalize())
				ReportDebugFailure(*assembly_session.ActiveDebuginfo, "unable to finalize debug information");
			codeend.Cleanup(assembler_options.EnableDebugInfo);
			Labelsys::Cleanup();
		}
		else {
			// Codeend cleanup normally owns the file closure.
			fclose(outfile);

			remove(assembler_options.OutputName);
		}
	}
	break;
	}

	if (assembly_session.Dependencies && !terminate_after_phase)
		emit_dependencies(assembly_session.Dependencies);
	assembly_session.TerminateAfterPhase = terminate_after_phase;
	eval_cleanup();
	stdscan_cleanup();
	//{} {} {} return terminate_after_phase;
	//return drop() _TEMP - 5 - 3;
	// return drop() & 0;
	return terminate_after_phase;
}


#define BUF_DELTA 512

static FILE* no_pp_fp;
// static efunc no_pp_err;
static ListGen* no_pp_list;
static int32_t no_pp_lineinc;



_ESYM_C
void no_pp_reset(char* file, int pass, evalfunc eval, ListGen* listgen, StrList** deplist)
{
	src_set_fname(StrHeap(file));
	src_set_linnum(0);
	no_pp_lineinc = 1;
	no_pp_fp = fopen(file, "r");
	if (!no_pp_fp) {
		//--auto clean flag
		log_0file = 1;
		aasm_log(_LOG_FATAL, "unable to open input file `%s'", file);//:no_pp_err
	}
	no_pp_list = listgen;
	(void)pass;                 // Silence unused-parameter warnings.
	(void)eval;                 // Silence unused-parameter warnings.

	if (deplist) {
		StrList* sl = (StrList*)malc(StrLength(file) + 1 + sizeof sl->next);
		sl->next = NULL;
		StrCopy(sl->str, file);
		*deplist = sl;
	}
}
_ESYM_C
char* no_pp_getline(void)
{
	char* buffer, * p, * q;
	int bufsize;

	bufsize = BUF_DELTA;
	buffer = (char*)malc(BUF_DELTA);
	src_set_linnum(src_get_linnum() + no_pp_lineinc);

	while (1) {                 // Read until a usable source line is found.

		p = buffer;
		while (1) {             // Grow the buffer until the line is complete.
			q = fgets(p, bufsize - (p - buffer), no_pp_fp);
			if (!q)
				break;
			p += StrLength(p);
			if (p > buffer && p[-1] == '\n')
				break;
			if (p - buffer > bufsize - 10) {
				int offset;
				offset = p - buffer;
				bufsize += BUF_DELTA;
				buffer = (char*)aasm_realloc(buffer, bufsize);
				p = buffer + offset;
			}
		}

		if (!q && p == buffer) {
			memf(buffer);
			return NULL;
		}

		// Strip trailing line endings and DOS end-of-file markers.
		buffer[StrSpanExclude(buffer, "\r\n\032")] = '\0';

		if (!StrCompareNInsensitive(buffer, "%line", 5)) {
			int32_t ln;
			int li;
			char* nm = (char*)malc(StrLength(buffer));
			if (sscanf(buffer + 5, "%" PRId32 "+%d %s", &ln, &li, nm) == 3) {
				memf(src_set_fname(nm));
				src_set_linnum(ln);
				no_pp_lineinc = li;
				continue;
			}
			memf(nm);
		}
		break;
	}

	no_pp_list->line(LIST_READ, buffer);

	return buffer;
}
_ESYM_C
void no_pp_cleanup(int pass)
{
	(void)pass;// placate GCC
	fclose(no_pp_fp);
}



int drop() {
	if (want_usage) usage();
#ifdef _DEBUG
	 //printinfo();
#endif
	assembly_session.Offsets.Clear();
	//{TODO} eval_cleanup();
	//{TODO} stdscan_cleanup();
	return malc_count;
}
