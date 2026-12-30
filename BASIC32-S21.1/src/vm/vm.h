#ifndef BASIC32_VM_H
#define BASIC32_VM_H

#include "codegen.h"
#include "vm_stack.h"
#include "arrays.h"
#include "console.h"
#include "video.h"
#include "fs.h"
#include "clock.h"
#include "keyboard.h"

typedef enum {
    VM_STATUS_READY = 0,
    VM_STATUS_RUNNING,
    VM_STATUS_HALTED,
    VM_STATUS_STOPPED,
    VM_STATUS_ERROR
} B32_VM_STATUS;

typedef enum {
    VM_ERROR_NONE = 0,
    VM_ERROR_OUT_OF_MEMORY,
    VM_ERROR_STACK_OVERFLOW,
    VM_ERROR_STACK_UNDERFLOW,
    VM_ERROR_INTEGER_OVERFLOW,
    VM_ERROR_DIVISION_BY_ZERO,
    VM_ERROR_INVALID_TYPE,
    VM_ERROR_INVALID_BYTECODE,
    VM_ERROR_UNSUPPORTED_OPCODE,
    VM_ERROR_CONSOLE,
    VM_ERROR_STEP_LIMIT,
    VM_ERROR_NEGATIVE_EXPONENT,
    VM_ERROR_CALL_STACK_OVERFLOW,
    VM_ERROR_RETURN_MISMATCH,
    VM_ERROR_ARRAY_BOUNDS,
    VM_ERROR_INVALID_ARRAY_BOUND,
    VM_ERROR_NOT_ARRAY,
    VM_ERROR_INPUT_UNAVAILABLE,
    VM_ERROR_INPUT_EOF,
    VM_ERROR_INPUT_FORMAT,
    VM_ERROR_VIDEO,
    VM_ERROR_INVALID_VIDEO_PARAMETER,
    VM_ERROR_FILESYSTEM,
    VM_ERROR_FILE_CHANNEL,
    VM_ERROR_FILE_EOF,
    VM_ERROR_FILE_FORMAT,
    VM_ERROR_INVALID_FILE_POSITION,
    VM_ERROR_RESUME_WITHOUT_ERROR,
    VM_ERROR_INVALID_ERROR_HANDLER_STATE,
    VM_ERROR_INVALID_INTRINSIC_ARGUMENT,
    VM_ERROR_NUMERIC_CONVERSION,
    VM_ERROR_OUT_OF_DATA,
    VM_ERROR_DATA_TYPE,
    VM_ERROR_CLOCK,
    VM_ERROR_KEYBOARD,
    VM_ERROR_DOUBLE_RANGE
} B32_VM_ERROR;

typedef struct {
    char *name;
    unsigned long name_length;
    B32_VALUE value;
    int declared;
    int is_array;
    B32_ARRAY *array;
} B32_VM_VARIABLE;

typedef struct {
    unsigned long return_pc;
    unsigned long call_depth;
} B32_VM_GOSUB_RETURN;

typedef struct {
    int enabled;
    unsigned long target_pc;
    unsigned long call_depth;
    B32_VALUE *stack_values;
    unsigned long stack_count;
} B32_VM_ERROR_CONTEXT;

typedef struct {
    unsigned long procedure_index;
    unsigned long return_pc;
    unsigned long stack_base;
    B32_VM_VARIABLE *locals;
    unsigned long local_count;
    unsigned long local_capacity;
    B32_VALUE *temporaries;
    unsigned long temporary_count;
    int is_function;
    B32_VM_ERROR_CONTEXT caller_error_context;
    B32_VALUE *caller_statement_stack;
    unsigned long caller_statement_stack_count;
    unsigned long caller_statement_start_pc;
    unsigned long caller_statement_id;
    int caller_statement_valid;
} B32_VM_CALL_FRAME;

#define B32_VM_MAX_FILE_CHANNELS 16UL

typedef struct {
    void *handle;
    B32_FS_MODE mode;
    int is_open;
    int skip_lf;
} B32_VM_FILE_CHANNEL;

typedef struct {
    const B32_BYTECODE *bytecode;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_CLOCK clock_service;
    B32_KEYBOARD keyboard;
    B32_VM_FILE_CHANNEL file_channels[B32_VM_MAX_FILE_CHANNELS];
    B32_VALUE_STACK stack;
    B32_VM_VARIABLE *globals;
    unsigned long global_count;
    unsigned long global_capacity;
    B32_VALUE *temporaries;
    unsigned long temporary_count;
    B32_VM_GOSUB_RETURN *gosub_returns;
    unsigned long gosub_count;
    unsigned long gosub_capacity;
    B32_VM_CALL_FRAME *call_frames;
    unsigned long call_depth;
    unsigned long call_capacity;
    B32_VM_ERROR_CONTEXT error_context;
    int handling_error;
    B32_VM_ERROR last_error;
    B32_VM_CALL_FRAME *suspended_frames;
    unsigned long suspended_frame_count;
    B32_VM_GOSUB_RETURN *suspended_gosubs;
    unsigned long suspended_gosub_count;
    unsigned long suspended_gosub_base;
    B32_VALUE *statement_stack;
    unsigned long statement_stack_count;
    unsigned long statement_start_pc;
    unsigned long statement_id;
    int statement_valid;
    B32_VALUE *resume_stack;
    unsigned long resume_stack_count;
    unsigned long resume_statement_pc;
    unsigned long resume_statement_id;
    unsigned long resume_error_pc;
    char *input_buffer;
    unsigned long input_length;
    unsigned long input_offset;
    unsigned long input_capacity;
    int input_line_active;
    int console_skip_lf;
    unsigned long pc;
    unsigned long steps;
    unsigned long step_limit;
    unsigned long random_state;
    unsigned long data_index;
    unsigned long error_pc;
    unsigned long error_line;
    unsigned long error_column;
    B32_VM_STATUS status;
    B32_VM_ERROR error;
} B32_VM;

void vm_init(B32_VM *vm, const B32_BYTECODE *bytecode,
             const B32_CONSOLE *console);
void vm_set_step_limit(B32_VM *vm, unsigned long step_limit);
void vm_set_video(B32_VM *vm, const B32_VIDEO *video);
void vm_set_filesystem(B32_VM *vm, const B32_FILESYSTEM *filesystem);
void vm_set_clock(B32_VM *vm, const B32_CLOCK *clock_service);
void vm_set_keyboard(B32_VM *vm, const B32_KEYBOARD *keyboard);
int vm_run(B32_VM *vm);
/* Debugger support: stop before the next BASIC statement, then execute one
 * statement while leaving the VM positioned before the following statement. */
int vm_debug_next_statement(B32_VM *vm, unsigned long *line,
                            unsigned long *column);
int vm_debug_step_statement(B32_VM *vm);
/* Execute one BASIC statement while stepping over nested SUB/FUNCTION calls. */
int vm_debug_step_over_statement(B32_VM *vm);
/* Finish the current SUB/FUNCTION and stop in its caller. */
int vm_debug_step_out(B32_VM *vm);
/* Call-frame inspection. Index zero is the currently active procedure. */
unsigned long vm_debug_get_call_depth(const B32_VM *vm);
int vm_debug_get_call_frame(const B32_VM *vm, unsigned long index,
                            const char **name, unsigned long *name_length,
                            unsigned long *line, unsigned long *column,
                            int *is_function);
/* Initialize value with b32_value_init() before calling these functions. */
int vm_debug_get_variable(B32_VM *vm, const char *name,
                          unsigned long name_length, B32_VALUE *value,
                          int *is_array, long *lower_bound,
                          long *upper_bound);
int vm_debug_get_array_element(B32_VM *vm, const char *name,
                               unsigned long name_length, long array_index,
                               B32_VALUE *value, long *lower_bound,
                               long *upper_bound);
void vm_debug_stop(B32_VM *vm);
void vm_destroy(B32_VM *vm);
const char *vm_error_string(B32_VM_ERROR error);

#endif
