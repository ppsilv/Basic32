CC = cc
CFLAGS = -ansi -pedantic -Wall -Wextra -O2
LDLIBS = -lm

PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share
DOCDIR ?= $(DATADIR)/doc/basic32
EXAMPLESDIR ?= $(DATADIR)/basic32/examples
MANDIR ?= $(DATADIR)/man/man1

INCLUDES = -Isrc/compiler -Isrc/vm -Isrc/runtime -Isrc/driver -Isrc/platform/memory -Isrc/platform/console -Isrc/platform/video -Isrc/platform/filesystem -Isrc/platform/clock -Isrc/platform/keyboard -Isrc/debugger

LEXER_SOURCE = src/compiler/lexer.c
LEXER_TEST_SOURCE = tests/lexer/test_lexer.c
LEXER_TEST = build/test_lexer

PARSER_SOURCE = src/compiler/parser.c
PARSER_TEST_SOURCE = tests/parser/test_parser.c
MEMORY_SOURCE = src/platform/memory/memory_stdlib.c
PARSER_TEST = build/test_parser

SEMANTIC_SOURCE = src/compiler/semantic.c
SEMANTIC_TEST_SOURCE = tests/semantic/test_semantic.c
SEMANTIC_TEST = build/test_semantic

CODEGEN_SOURCE = src/compiler/codegen.c
CODEGEN_TEST_SOURCE = tests/codegen/test_codegen.c
CODEGEN_TEST = build/test_codegen

VM_STACK_TEST_SOURCE = tests/vm/test_vm_stack.c
VM_STACK_SOURCE = src/vm/vm_stack.c
ARRAYS_SOURCE = src/runtime/arrays.c
STRINGS_SOURCE = src/runtime/strings.c
MATHINT_SOURCE = src/runtime/mathint.c
STRINGS_TEST_SOURCE = tests/runtime/test_strings.c
MATHINT_TEST_SOURCE = tests/runtime/test_mathint.c
STRINGS_TEST = build/test_strings
MATHINT_TEST = build/test_mathint
ARRAYS_TEST_SOURCE = tests/runtime/test_arrays.c
ARRAYS_TEST = build/test_arrays
VM_STACK_TEST = build/test_vm_stack

VM_SOURCE = src/vm/vm.c
VM_TEST_SOURCE = tests/vm/test_vm.c
CONSOLE_ABSTRACTION_SOURCE = src/platform/console/console.c
CONSOLE_SOURCE = src/platform/console/console_stdio.c
CONSOLE_TEST_SOURCE = tests/platform/test_console.c
CONSOLE_TEST = build/test_console
VIDEO_ABSTRACTION_SOURCE = src/platform/video/video.c
VIDEO_BACKEND_SOURCE = src/platform/video/video_ansi.c
VIDEO_TEST_SOURCE = tests/platform/test_video.c
VIDEO_TEST = build/test_video
FS_ABSTRACTION_SOURCE = src/platform/filesystem/fs.c
FS_BACKEND_SOURCE = src/platform/filesystem/fs_stdio.c
FS_TEST_SOURCE = tests/platform/test_fs.c
FS_TEST = build/test_fs

CLOCK_ABSTRACTION_SOURCE = src/platform/clock/clock.c
CLOCK_BACKEND_SOURCE = src/platform/clock/clock_posix.c
CLOCK_TEST_SOURCE = tests/platform/test_clock.c
CLOCK_TEST = build/test_clock

KEYBOARD_ABSTRACTION_SOURCE = src/platform/keyboard/keyboard.c
KEYBOARD_BACKEND_SOURCE = src/platform/keyboard/keyboard_posix.c
KEYBOARD_TEST_SOURCE = tests/platform/test_keyboard.c
KEYBOARD_TEST = build/test_keyboard
VM_TEST = build/test_vm

BYTECODE_IO_SOURCE = src/compiler/bytecode_io.c
BYTECODE_IO_TEST_SOURCE = tests/bytecode/test_bytecode_io.c
BYTECODE_IO_TEST = build/test_bytecode_io
DRIVER_SOURCE = src/driver/driver.c
DEBUGGER_SOURCE = src/debugger/debugger.c
DRIVER_MAIN_SOURCE = src/driver/main.c
DRIVER_TEST_SOURCE = tests/driver/test_driver.c
BASIC32_EXE = build/basic32
DRIVER_TEST = build/test_driver
CONFORMANCE_TEST_SOURCE = tests/conformance/test_conformance.c
CONFORMANCE_TEST = build/test_conformance

COMPILER_SOURCES = $(LEXER_SOURCE) $(PARSER_SOURCE) $(SEMANTIC_SOURCE) $(CODEGEN_SOURCE)
DRIVER_SOURCES = $(BYTECODE_IO_SOURCE) $(DRIVER_SOURCE) $(DEBUGGER_SOURCE)
VM_RUNTIME_SOURCES = $(VM_SOURCE) $(VM_STACK_SOURCE) $(ARRAYS_SOURCE) $(STRINGS_SOURCE) $(MATHINT_SOURCE)
PLATFORM_SOURCES = $(CONSOLE_ABSTRACTION_SOURCE) $(CONSOLE_SOURCE) $(VIDEO_ABSTRACTION_SOURCE) $(VIDEO_BACKEND_SOURCE) $(FS_ABSTRACTION_SOURCE) $(FS_BACKEND_SOURCE) $(CLOCK_ABSTRACTION_SOURCE) $(CLOCK_BACKEND_SOURCE) $(KEYBOARD_ABSTRACTION_SOURCE) $(KEYBOARD_BACKEND_SOURCE) $(MEMORY_SOURCE)

.PHONY: all basic32 test test-bytecode-io test-lexer test-parser test-semantic test-codegen test-vm-stack test-vm test-arrays test-strings test-mathint test-console test-video test-fs test-clock test-keyboard test-driver test-conformance test-platform-boundaries test-cli test-install install uninstall clean FORCE

all: basic32 test

$(BASIC32_EXE): FORCE $(COMPILER_SOURCES) $(VM_RUNTIME_SOURCES) $(PLATFORM_SOURCES) \
                $(DRIVER_SOURCES) $(DRIVER_MAIN_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(BASIC32_EXE) \
		$(COMPILER_SOURCES) $(VM_RUNTIME_SOURCES) $(PLATFORM_SOURCES) \
		$(DRIVER_SOURCES) $(DRIVER_MAIN_SOURCE) $(LDLIBS)

basic32: $(BASIC32_EXE)

install: basic32
	sudo cp build/basic32 /usr/local/bin/.
	@echo "Installed"
	
intall1:
	mkdir -p "$(DESTDIR)$(BINDIR)"
	mkdir -p "$(DESTDIR)$(DOCDIR)"
	mkdir -p "$(DESTDIR)$(EXAMPLESDIR)"
	mkdir -p "$(DESTDIR)$(MANDIR)"
	cp "$(BASIC32_EXE)" "$(DESTDIR)$(BINDIR)/basic32"
	cp README.md ./docs/INSTALL.md ./docs/VERSION ./docs/CONFORMANCE.md PORTABILITY-MATRIX.md \
		./docs/RELEASE-CHECKLIST.md ./docs/RELEASE-NOTES-0.20.0.md ./docs/RELEASE-NOTES-0.20.1.md ./docs/RELEASE-NOTES-0.21.0.md "$(DESTDIR)$(DOCDIR)/"
	cp ./docs/SPEC-*.md "$(DESTDIR)$(DOCDIR)/"
	cp docs/*.md "$(DESTDIR)$(DOCDIR)/"
	cp examples/*.bas "$(DESTDIR)$(EXAMPLESDIR)/"
	cp man/basic32.1 "$(DESTDIR)$(MANDIR)/basic32.1"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/basic32"
	rm -f "$(DESTDIR)$(MANDIR)/basic32.1"
	rm -rf "$(DESTDIR)$(DOCDIR)"
	rm -rf "$(DESTDIR)$(EXAMPLESDIR)"

$(BYTECODE_IO_TEST): FORCE $(BYTECODE_IO_SOURCE) src/compiler/bytecode_io.h \
                     src/compiler/codegen.h $(FS_ABSTRACTION_SOURCE) \
                     $(FS_BACKEND_SOURCE) $(MEMORY_SOURCE) \
                     $(BYTECODE_IO_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(BYTECODE_IO_TEST) \
		$(BYTECODE_IO_SOURCE) $(FS_ABSTRACTION_SOURCE) \
		$(FS_BACKEND_SOURCE) $(MEMORY_SOURCE) $(BYTECODE_IO_TEST_SOURCE)

test-bytecode-io: $(BYTECODE_IO_TEST)
	./$(BYTECODE_IO_TEST)

$(DRIVER_TEST): FORCE $(COMPILER_SOURCES) $(VM_RUNTIME_SOURCES) $(PLATFORM_SOURCES) \
                $(DRIVER_SOURCES) $(DRIVER_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(DRIVER_TEST) \
		$(COMPILER_SOURCES) $(VM_RUNTIME_SOURCES) $(PLATFORM_SOURCES) \
		$(DRIVER_SOURCES) $(DRIVER_TEST_SOURCE) $(LDLIBS)

test-driver: $(DRIVER_TEST)
	./$(DRIVER_TEST)


$(CONFORMANCE_TEST): FORCE $(COMPILER_SOURCES) $(VM_RUNTIME_SOURCES) \
                      $(PLATFORM_SOURCES) $(DRIVER_SOURCES) \
                      $(CONFORMANCE_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(CONFORMANCE_TEST) \
		$(COMPILER_SOURCES) $(VM_RUNTIME_SOURCES) $(PLATFORM_SOURCES) \
		$(DRIVER_SOURCES) $(CONFORMANCE_TEST_SOURCE) $(LDLIBS)

test-conformance: $(CONFORMANCE_TEST)
	./$(CONFORMANCE_TEST)

test-platform-boundaries:
	sh tests/architecture/check_platform_boundaries.sh .

test-cli: basic32
	sh tests/cli/test_cli.sh

test-install: basic32
	sh tests/cli/test_install.sh

$(LEXER_TEST): FORCE $(LEXER_SOURCE) src/compiler/lexer.h $(LEXER_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(LEXER_TEST) $(LEXER_SOURCE) $(LEXER_TEST_SOURCE)

$(PARSER_TEST): FORCE $(LEXER_SOURCE) src/compiler/lexer.h $(PARSER_SOURCE) \
                src/compiler/parser.h $(MEMORY_SOURCE) src/platform/memory/memory.h \
                $(PARSER_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(PARSER_TEST) \
		$(LEXER_SOURCE) $(PARSER_SOURCE) $(MEMORY_SOURCE) $(PARSER_TEST_SOURCE)

test-lexer: $(LEXER_TEST)
	./$(LEXER_TEST)

test-parser: $(PARSER_TEST)
	./$(PARSER_TEST)

$(SEMANTIC_TEST): FORCE $(LEXER_SOURCE) src/compiler/lexer.h $(PARSER_SOURCE) \
                  src/compiler/parser.h $(SEMANTIC_SOURCE) \
                  src/compiler/semantic.h $(MEMORY_SOURCE) \
                  src/platform/memory/memory.h $(SEMANTIC_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(SEMANTIC_TEST) \
		$(LEXER_SOURCE) $(PARSER_SOURCE) $(SEMANTIC_SOURCE) \
		$(MEMORY_SOURCE) $(SEMANTIC_TEST_SOURCE)

test-semantic: $(SEMANTIC_TEST)
	./$(SEMANTIC_TEST)

$(CODEGEN_TEST): FORCE $(LEXER_SOURCE) src/compiler/lexer.h $(PARSER_SOURCE) \
                  src/compiler/parser.h $(SEMANTIC_SOURCE) src/compiler/semantic.h \
                  $(CODEGEN_SOURCE) src/compiler/codegen.h $(MEMORY_SOURCE) \
                  src/platform/memory/memory.h $(CODEGEN_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(CODEGEN_TEST) \
		$(LEXER_SOURCE) $(PARSER_SOURCE) $(SEMANTIC_SOURCE) \
		$(CODEGEN_SOURCE) $(MEMORY_SOURCE) $(CODEGEN_TEST_SOURCE)

test-codegen: $(CODEGEN_TEST)
	./$(CODEGEN_TEST)

$(VM_STACK_TEST): FORCE $(VM_STACK_SOURCE) src/vm/vm_stack.h src/compiler/codegen.h \
                   $(ARRAYS_SOURCE) src/runtime/arrays.h $(MEMORY_SOURCE) \
                   src/platform/memory/memory.h $(VM_STACK_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(VM_STACK_TEST) \
		$(VM_STACK_SOURCE) $(ARRAYS_SOURCE) $(MEMORY_SOURCE) $(VM_STACK_TEST_SOURCE)

$(CONSOLE_TEST): FORCE $(CONSOLE_ABSTRACTION_SOURCE) src/platform/console/console.h \
                  $(CONSOLE_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(CONSOLE_TEST) \
		$(CONSOLE_ABSTRACTION_SOURCE) $(CONSOLE_TEST_SOURCE)

test-console: $(CONSOLE_TEST)
	./$(CONSOLE_TEST)

$(VIDEO_TEST): FORCE $(VIDEO_ABSTRACTION_SOURCE) $(VIDEO_BACKEND_SOURCE) \
                src/platform/video/video.h $(VIDEO_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(VIDEO_TEST) \
		$(VIDEO_ABSTRACTION_SOURCE) $(VIDEO_BACKEND_SOURCE) $(VIDEO_TEST_SOURCE)

test-video: $(VIDEO_TEST)
	./$(VIDEO_TEST)

$(FS_TEST): FORCE $(FS_ABSTRACTION_SOURCE) $(FS_BACKEND_SOURCE) \
              src/platform/filesystem/fs.h $(FS_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(FS_TEST) \
		$(FS_ABSTRACTION_SOURCE) $(FS_BACKEND_SOURCE) $(FS_TEST_SOURCE)

test-fs: $(FS_TEST)
	./$(FS_TEST)

$(STRINGS_TEST): FORCE $(STRINGS_SOURCE) src/runtime/strings.h $(MEMORY_SOURCE) \
                    src/platform/memory/memory.h $(STRINGS_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(STRINGS_TEST) \
		$(STRINGS_SOURCE) $(MEMORY_SOURCE) $(STRINGS_TEST_SOURCE)

test-strings: $(STRINGS_TEST)
	./$(STRINGS_TEST)

$(MATHINT_TEST): FORCE $(MATHINT_SOURCE) src/runtime/mathint.h $(MATHINT_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(MATHINT_TEST) \
		$(MATHINT_SOURCE) $(MATHINT_TEST_SOURCE)

test-mathint: $(MATHINT_TEST)
	./$(MATHINT_TEST)

$(CLOCK_TEST): FORCE $(CLOCK_ABSTRACTION_SOURCE) src/platform/clock/clock.h $(CLOCK_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(CLOCK_TEST) \
		$(CLOCK_ABSTRACTION_SOURCE) $(CLOCK_BACKEND_SOURCE) $(CLOCK_TEST_SOURCE)

test-clock: $(CLOCK_TEST)
	./$(CLOCK_TEST)

$(KEYBOARD_TEST): FORCE $(KEYBOARD_ABSTRACTION_SOURCE) $(KEYBOARD_BACKEND_SOURCE) src/platform/keyboard/keyboard.h $(KEYBOARD_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(KEYBOARD_TEST) \
		$(KEYBOARD_ABSTRACTION_SOURCE) $(KEYBOARD_BACKEND_SOURCE) $(KEYBOARD_TEST_SOURCE)

test-keyboard: $(KEYBOARD_TEST)
	./$(KEYBOARD_TEST)

$(VM_TEST): FORCE $(LEXER_SOURCE) $(PARSER_SOURCE) $(SEMANTIC_SOURCE) \
            $(CODEGEN_SOURCE) $(VM_SOURCE) $(VM_STACK_SOURCE) $(ARRAYS_SOURCE) \
            $(STRINGS_SOURCE) src/runtime/strings.h $(MATHINT_SOURCE) src/runtime/mathint.h \
            $(CONSOLE_ABSTRACTION_SOURCE) $(CONSOLE_SOURCE) $(VIDEO_ABSTRACTION_SOURCE) \
            $(FS_ABSTRACTION_SOURCE) $(FS_BACKEND_SOURCE) src/platform/filesystem/fs.h \
            $(CLOCK_ABSTRACTION_SOURCE) src/platform/clock/clock.h \
            $(KEYBOARD_ABSTRACTION_SOURCE) src/platform/keyboard/keyboard.h \
            src/platform/video/video.h $(MEMORY_SOURCE) $(VM_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(VM_TEST) \
		$(LEXER_SOURCE) $(PARSER_SOURCE) $(SEMANTIC_SOURCE) \
		$(CODEGEN_SOURCE) $(VM_SOURCE) $(VM_STACK_SOURCE) $(ARRAYS_SOURCE) \
		$(STRINGS_SOURCE) $(MATHINT_SOURCE) $(CONSOLE_ABSTRACTION_SOURCE) $(CONSOLE_SOURCE) $(VIDEO_ABSTRACTION_SOURCE) \
		$(FS_ABSTRACTION_SOURCE) $(FS_BACKEND_SOURCE) $(CLOCK_ABSTRACTION_SOURCE) $(KEYBOARD_ABSTRACTION_SOURCE) $(MEMORY_SOURCE) $(VM_TEST_SOURCE) $(LDLIBS)

test-vm-stack: $(VM_STACK_TEST)
	./$(VM_STACK_TEST)

test-vm: $(VM_TEST)
	./$(VM_TEST)

$(ARRAYS_TEST): FORCE $(ARRAYS_SOURCE) src/runtime/arrays.h $(MEMORY_SOURCE) \
                src/platform/memory/memory.h $(ARRAYS_TEST_SOURCE)
	mkdir -p build
	$(CC) $(CFLAGS) $(INCLUDES) -o $(ARRAYS_TEST) \
		$(ARRAYS_SOURCE) $(MEMORY_SOURCE) $(ARRAYS_TEST_SOURCE)

test-arrays: $(ARRAYS_TEST)
	./$(ARRAYS_TEST)

test: test-bytecode-io test-lexer test-parser test-semantic test-codegen test-vm-stack test-arrays test-strings test-mathint test-console test-video test-fs test-clock test-keyboard test-vm test-driver test-conformance test-platform-boundaries test-cli test-install

# Always relink test runners so an old build/ binary cannot survive source updates.
FORCE:

clean:
	rm -f $(LEXER_TEST) $(PARSER_TEST) $(SEMANTIC_TEST) $(CODEGEN_TEST) \
		$(VM_STACK_TEST) $(ARRAYS_TEST) $(STRINGS_TEST) $(MATHINT_TEST) \
		$(CONSOLE_TEST) $(VIDEO_TEST) $(FS_TEST) $(CLOCK_TEST) $(KEYBOARD_TEST) \
		$(VM_TEST) $(DRIVER_TEST) $(BYTECODE_IO_TEST) $(CONFORMANCE_TEST) \
		$(BASIC32_EXE) build/*.b32
