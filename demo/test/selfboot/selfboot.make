# ASCII Makefile TAB4 LF
# Self Boot Test
# TempFolder: $uobjpath/magboot-riscv
# - C
# - C++

SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c
.ONESHELL:
.NOTPARALLEL:
.DEFAULT_GOAL := c

SELFBOOT_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
MGC ?= mgc
CLOVER_RISCV ?= clover-riscv
AASM ?= aasm
SOURCE ?=
ARCH ?= riscv
BITS ?= 64
INST ?= imfd
ABI ?= lp64d
STD ?= c11
uobjpath ?= /tmp

export SELFBOOT_ROOT MGC CLOVER_RISCV AASM SOURCE ARCH BITS INST ABI STD uobjpath

.PHONY: all c cpp help
all: c

# Reuse objects newer than both their source file and the selected frontend.
c cpp:
	@cd "$$SELFBOOT_ROOT"
	case '$@' in
		c) language=C; extension=c; source_root=lib/c; prefix=_cc_ ;;
		cpp) language=C++; extension=cpp; source_root=lib/cpp; prefix=_cx_ ;;
	esac
	for tool in "$$MGC" "$$CLOVER_RISCV" "$$AASM"; do
		command -v "$$tool" >/dev/null || { printf 'Tool not found: %s\n' "$$tool" >&2; exit 1; }
	done
	mgc_path="$$(realpath -e -- "$$(command -v "$$MGC")")"
	if [[ "$$ARCH" != riscv ]]; then
		printf 'Object generation currently requires ARCH=riscv\n' >&2
		exit 1
	fi
	input="$${SOURCE:-$$source_root}"
	if [[ ! -e "$$input" ]]; then
		printf 'Source path does not exist: %s\n' "$$input" >&2
		exit 1
	fi
	input="$$(realpath -e -- "$$input")"
	case "$$input" in
		"$$SELFBOOT_ROOT/$$source_root"|"$$SELFBOOT_ROOT/$$source_root/"*) ;;
		*) printf 'SOURCE must name a file or directory under %s: %s\n' "$$source_root" "$$input" >&2; exit 1 ;;
	esac
	if [[ -f "$$input" && "$$input" != *."$$extension" ]]; then
		printf 'SOURCE is not a %s source file: %s\n' "$$language" "$$input" >&2
		exit 1
	fi
	if [[ -z "$$uobjpath" ]]; then
		printf 'uobjpath must not be empty\n' >&2
		exit 1
	fi
	temp_root="$${uobjpath%/}/magboot-riscv"
	mkdir -p -- "$$temp_root"
	workspace="$$(mktemp -d "$$temp_root/$@.XXXXXX")"
	cleanup() {
		status=$$?
		trap - EXIT
		if [[ -n "$${sources_fd:-}" ]]; then
			exec {sources_fd}<&-
		fi
		if ! find "$$workspace" -depth -delete; then
			printf 'Cannot fully clean temporary workspace: %s\n' "$$workspace" >&2
			if [[ $$status -eq 0 ]]; then status=1; fi
		fi
		exit "$$status"
	}
	trap cleanup EXIT
	trap 'exit 130' INT
	trap 'exit 143' TERM
	RunStage() {
		stage="$$1"
		shift
		printf '  %s\n' "$$stage"
		if "$$@"; then
			return 0
		else
			status=$$?
			printf 'FAILED: %s [%s] (exit %s)\nCommand: ' "$$relative" "$$stage" "$$status" >&2
			printf '%q ' "$$@" >&2
			printf '\n' >&2
			exit "$$status"
		fi
	}
	find "$$input" -type f -name "*.$$extension" -print0 | LC_ALL=C sort -z > "$$workspace/sources"
	exec {sources_fd}< "$$workspace/sources"
	count=0
	while IFS= read -r -d '' -u "$$sources_fd" source; do
		relative="$${source#"$$SELFBOOT_ROOT"/}"
		filename="$${source##*/}"
		stem="$$prefix$${filename%.$$extension}"
		output="$$workspace/$$stem.ir"
		assembly="$$workspace/$$stem.s"
		object="$$workspace/$$stem.o"
		destination="$$temp_root/$$stem.o"
		count=$$((count + 1))
		printf '[%s] %s\n' "$$count" "$$relative"
		if [[ -f "$$destination" && "$$destination" -nt "$$source" &&
			"$$destination" -nt "$$mgc_path" ]]; then
			@# printf 'skipped: %s (object is up to date)\n' "$$relative"
			continue
		fi
		compile=("$$MGC" --emit-ir)
		if [[ '$@' == c ]]; then
			compile+=(--lango=c "--std=$$STD")
		fi
		compile+=(
			"-march=$$ARCH" "-mbits=$$BITS" "-minst=$$INST" "-mabi=$$ABI"
			"$$source" -o "$$output")
		RunStage "$$language -> IR" "$${compile[@]}"
		RunStage 'IR -> assembly' "$$CLOVER_RISCV" "$$output" --asm=aasm -o "$$assembly"
		RunStage 'Assembly -> object' "$$AASM" "-felf$$BITS" \
			-o "$$object" "$$assembly"
		mv -- "$$object" "$$destination"
		printf 'passed: %s -> %s\n' "$$relative" "$$destination"
	done
	if [[ $$count -eq 0 ]]; then
		printf 'No %s source files found: %s\n' "$$language" "$$input" >&2
		exit 1
	fi
	printf '%s selfboot check passed: %s objects in %s\n' "$$language" "$$count" "$$temp_root"

help:
	@printf '%s\n' \
		'make -f demo/test/selfboot/selfboot.make c' \
		'make -f demo/test/selfboot/selfboot.make c SOURCE=lib/c/arith.c' \
		'make -f demo/test/selfboot/selfboot.make c SOURCE=lib/c/node' \
		'make -f demo/test/selfboot/selfboot.make cpp' \
		'make -f demo/test/selfboot/selfboot.make cpp SOURCE=lib/cpp/parse.cpp' \
		'Pipeline: mgc -> clover-riscv --asm=aasm -> aasm -> .o' \
		'Overrides: MGC CLOVER_RISCV AASM SOURCE ARCH BITS INST ABI STD uobjpath' \
		'Default target: riscv, 64, imfd, lp64d; STD=c11 applies only to c' \
		'Default sources: c scans lib/c/*.c recursively; cpp scans lib/cpp/*.cpp recursively' \
		'Objects: $uobjpath/magboot-riscv/_cc_<basename>.o or _cx_<basename>.o (uobjpath defaults to /tmp)' \
		'Objects newer than both their source and MGC are skipped; header changes are not tracked.' \
		'The first failed stage stops the scan; completed objects remain, temporary files are removed.'
