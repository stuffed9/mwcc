#ifndef COMPILER_EXPLAIN_H
#define COMPILER_EXPLAIN_H

/* Not part of mwcceppc.exe: instrumentation that explains the code generation of chosen functions.
 *
 * MWCC_EXPLAIN      function names, separated by commas, or * for every function
 * MWCC_EXPLAIN_OUT  the file to append the report to (default mwcc_explain.txt)
 * MWCC_EXPLAIN_IR   0: no optimizer IR; 1 (default): the IR optimizer's messages and the statements before and after it;
 *                   2: also the IR flowgraph after every IR pass
 *
 * Nothing here may change what the compiler generates: it only reads the compiler's state. copts.debug_listing is not
 * set, because one of its gates in GlobalOptimizer.c runs an extra constant propagation. */

#include "compiler/common.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

extern int explain_active;
extern int explain_ir_level;
extern FILE *explain_out;
extern const char *explain_statement_stage;

#define EXPLAIN_LISTING (copts.debug_listing || explain_active)

extern void Explain_BeginFunction(Object *function);
extern void Explain_EndFunction(void);
extern const char *Explain_ObjectName(Object *object);
extern const char *Explain_ClassName(int reg_class);
extern void Explain_ListBlocks(const char *stage);
extern void Explain_DumpGraph(int reg_class, int register_count, int available, int spill_limit);
extern void Explain_RegisterNumbers(void);
extern void Explain_TagStatement(long line);
/* The source line of the statement that generated INSTR, or 0 (instructions made by later passes have none). */
extern long Explain_InstrLine(struct PCodeInstruction *instr);
extern const unsigned char *Registers_UsedPhysical(int reg_class);
extern void Explain_DumpStack(struct InterferenceNode *stack);
extern void Explain_SelectNode(int reg_class, struct InterferenceNode *node, unsigned int colors, int claimed);
extern void Explain_DumpAssignments(int reg_class, int register_count);
extern void Explain_CoalesceWindow(int reg_class, int first, int last);
extern void Explain_Copy(PCodeInstruction *instr, int dest, int src, int dest_root, int src_root, const char *result);
extern void Explain_Slot(Object *object, int size, int alignment, int offset);
extern void Explain_FrameLayout(void);
/* The inliner made OBJECT for the parameter (IS_ARGUMENT 1) or local (0) NAME of the inlined FUNCTION, or for its
 * result (2, NAME NULL). Recorded for the whole unit, because the inliner runs before the function's code generation
 * (and, with -inline deferred, long before). */
extern void Explain_InlineVar(Object *object, Object *function, struct HashNameNode *name, int is_argument);
/* The optimizer made the temporary OBJECT; MAKER says how, VARIABLE (or NULL) is the variable it stands for. */
extern void Explain_TempObject(Object *object, const char *maker, Object *variable);
/* The register allocator made OBJECT as the stack slot of the spilled virtual register REG of REG_CLASS. */
extern void Explain_SpillObject(Object *object, int reg_class, int reg);
/* Basic blocks. Code generation cuts a block at a statement start because the current one holds over 100 instructions
 * (Explain_BlockCut, with the new block current); Explain_BlockStarts writes the BLOCKS section, why each block starts.
 * Explain_BlockLines gives a block's source lines ("lines 10-14"); Peephole_MergeAdjacentBlocks reports each pair of
 * neighbours it merged or left apart, with Explain_BlockMerge. */
extern void Explain_BlockCut(void);
extern void Explain_BlockStarts(void);
extern const char *Explain_BlockLines(struct PCodeBlock *block);
extern void Explain_BlockMerge(const char *format, ...);

extern void IroDump_SetOutput(FILE *file, int enabled);
extern void DumpIR_SetOutput(FILE *file);

#ifdef __cplusplus
}
#endif

#endif
