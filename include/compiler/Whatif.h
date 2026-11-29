#ifndef COMPILER_WHATIF_H
#define COMPILER_WHATIF_H

/* Not part of mwcceppc.exe: lets a tool reverse single optimizer and backend decisions, to find the decision where our
 * code and the original's part ways. Active only for the function that MWCC_EXPLAIN names (see compiler/Explain.h).
 *
 * MWCC_WHATIF_OUT   the file to append the decision log to: one line per decision, "<kind>#<n> <choice>/<alternatives>:
 *                   <what the compiler decided>", numbered per kind in the order the compiler makes them
 * MWCC_WHATIF_FLIP  decisions to reverse, separated by commas: "<kind>#<n>" takes alternative 1, "<kind>#<n>:<k>"
 *                   alternative k (the scheduler has one alternative per other ready instruction)
 *
 * Every alternative that a site offers keeps the program correct (a CSE not done, a copy kept, another ready
 * instruction scheduled first): only the code's shape changes. With neither variable set nothing changes. */

#include "compiler/common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Records a decision with ALTERNATIVES other choices, described by FORMAT. Returns 0 to keep the compiler's choice, or
 * the alternative (1..ALTERNATIVES) to take instead. */
extern int Whatif_Decide(const char *kind, int alternatives, const char *format, ...);
/* The same, for a pass that may ask again about the same KEY: later calls return the first answer, unrecorded. */
extern int Whatif_DecideOnce(const char *kind, void *key, int alternatives, const char *format, ...);
/* Whether decisions are being recorded or reversed for the current function: skip building descriptions otherwise. */
extern int Whatif_Active(void);
/* Readable text for an IR expression tree and for a PCode instruction; each call returns one of a few static buffers. */
extern const char *Whatif_Linear(struct IROLinear *node);
extern const char *Whatif_Instr(struct PCodeInstruction *instr);
/* The source line of an IR node's statement, or 0. */
extern int Whatif_Line(struct IROLinear *node);
/* Records the source line of an instruction as code generation emits it, and reads it back (0 if unknown). */
extern void Whatif_NoteInstr(struct PCodeInstruction *instr, int line);
extern int Whatif_InstrLine(struct PCodeInstruction *instr);

#ifdef __cplusplus
}
#endif

#endif
