#ifndef COMPILER_WHATIF_H
#define COMPILER_WHATIF_H

/* Not part of mwcceppc.exe: lets a tool reverse single optimizer and backend decisions, to find the decision where our
 * code and the original's part ways. Active only for the function that MWCC_EXPLAIN names (see compiler/Explain.h).
 *
 * MWCC_WHATIF_OUT   the file to append the decision log to: one line per decision, "<kind>#<n> <choice>/<alternatives>:
 *                   <what the compiler decided>", numbered per kind in the order the compiler makes them, each
 *                   maybe followed by "why: <reason>"; and "near <kind>: <text>" lines for near misses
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

/* Why the compiler decides as it does, for the tools to say which source change would make it decide otherwise.
 *
 * Whatif_Why gives the reason for the next decision that is logged: it is written on the line after it as
 * "why: <text>". A decision that Whatif_DecideOnce answers from its memory logs nothing and drops the reason.
 * Whatif_Near logs, once per KEY, a near miss: something the pass found again but did not reuse (an expression whose
 * value was killed, a load after a store that may write it), as "near <kind>: <text>". Near misses are not decisions:
 * they can't be reversed, only explained. */
extern void Whatif_Why(const char *format, ...);
extern void Whatif_Near(const char *kind, void *key, const char *format, ...);
/* KEY's near miss, if any, was undone by a later pass (a kept copy merged by the colouring): the tools drop it. */
extern void Whatif_Done(void *key);
/* A small map for the passes' own bookkeeping (what killed a value), cleared with each new function. */
extern void Whatif_Remember(const char *kind, void *key, void *value);
extern void *Whatif_Recall(const char *kind, void *key);
/* The variables that an IR dependency set names, as "a, b, memory through a pointer"; and whether a write that kills
 * every expression reading memory (a call, a store through a pointer) kills one with these dependencies. */
extern const char *Whatif_Depends(struct BitVector *depends);
extern int Whatif_ReadsMemory(struct BitVector *depends);
/* What an IR node writes, for a reason: "the call to f at line 12", "the assignment to x at line 12", "the store
 * through a pointer at line 12". */
extern const char *Whatif_Writer(struct IROLinear *node);
/* What KILLER writes of an expression with DEPENDS, as "writes x" or "may write g, memory through a pointer". */
extern const char *Whatif_Killed(struct IROLinear *killer, struct BitVector *depends);
/* The source lines of an IR block, as "lines 10-14" or "line 10". */
extern const char *Whatif_BlockLines(struct IRONode *block);

#ifdef __cplusplus
}
#endif

#endif
