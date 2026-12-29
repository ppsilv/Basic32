#ifndef BASIC32_DEBUGGER_H
#define BASIC32_DEBUGGER_H

#include "vm.h"
#include "console.h"

/*
 * Interactive source-level debugger. It uses only the VM and console
 * abstractions; it has no operating-system dependencies.
 */
int b32_debugger_run(B32_VM *vm, const B32_CONSOLE *console,
                     const char *source_path, const char *source_text);

#endif
