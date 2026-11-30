#define CERROR_FILE "unknown.c"
#include "compiler/common.h"
#include <string.h>
#include <stdlib.h>
#include "compiler/IroDump.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/BE_symbol.h"
#include "compiler/CException.h"
#include "compiler/CExpr.h"
#include "compiler/CExpr2.h"
#include "compiler/CFunc.h"
#include "compiler/CInline.h"
#include "compiler/CInt64.h"
#include "compiler/CParser.h"
#include "compiler/CPrec.h"
#include "compiler/CPrep.h"
#include "compiler/CTemplateFunc.h"
#include "compiler/CTemplateTools.h"
#include "compiler/CompilerTools.h"
#include "compiler/DWARF.h"
#include "compiler/IROUseDef.h"
#include "compiler/InlineAsmPPC.h"
#include "compiler/IroBitVect.h"
#include "compiler/IroCSE.h"
#include "compiler/IroJump.h"
#include "compiler/IroLoop.h"
#include "compiler/IroVars.h"
#include "compiler/ObjGen_PPC_EABI.h"
#include "compiler/PCode.h"
#include "compiler/Switch.h"
#include "driver/Files.h"
#include "compiler/Explain.h"
#include <stdio.h>

Object *data_005875b8;
int INT_005882b8;

static struct _FILE *iro_dump_output;

/* Not part of mwcceppc.exe: lets the explain instrumentation turn the IR optimizer's dump on for one function. */
void IroDump_SetOutput(FILE *file, int enabled)
{
    iro_dump_output = file;
    INT_005882b8 = enabled && file != NULL;
}

/* The name of each ENode type. */
static char *enode_type_names[] = {
    "EPOSTINC",
    "EPOSTDEC",
    "EPREINC",
    "EPREDEC",
    "EINDIRECT",
    "EMONMIN",
    "EBINNOT",
    "ELOGNOT",
    "EFORCELOAD",
    "EMUL",
    "EMULV",
    "EDIV",
    "EMODULO",
    "EADDV",
    "ESUBV",
    "EADD",
    "ESUB",
    "ESHL",
    "ESHR",
    "ELESS",
    "EGREATER",
    "ELESSEQU",
    "EGREATEREQU",
    "EEQU",
    "ENOTEQU",
    "EAND",
    "EXOR",
    "EOR",
    "ELAND",
    "ELOR",
    "EASS",
    "EMULASS",
    "EDIVASS",
    "EMODASS",
    "EADDASS",
    "ESUBASS",
    "ESHLASS",
    "ESHRASS",
    "EANDASS",
    "EXORASS",
    "EORASS",
    "ECOMMA",
    "EPMODULO",
    "EROTL",
    "EROTR",
    "EBCLR",
    "EBTST",
    "EBSET",
    "ETYPCON",
    "EBITFIELD",
    "EINTCONST",
    "EFLOATCONST",
    "ESTRINGCONST",
    "ECOND",
    "EFUNCCALL",
    "EFUNCCALLP",
    "EOBJREF",
    "EQUALNAME",
    "EMFPOINTER",
    "ENULLCHECK",
    "EPRECOMP",
    "ETEMP",
    "EARGOBJ",
    "ELOCOBJ",
    "ETEMPX",
    "ELABEL",
    "ESETCONST",
    "ENEWEXCEPTION",
    "ENEWEXCEPTIONARRAY",
    "EOBJLIST",
    "EMEMBER",
    "EINSTRUCTION",
    "EDEFINE",
    "EREUSE",
    "EASSBLK",
    "EVECTOR128CONST",
};

static inline void dump_separator(void)
{
    fprintf(iro_dump_output, "\n");
}

static inline void *dump_output_handle(void)
{
    return iro_dump_output;
}

static inline void printBitIndex(const char *format, int bitIndex)
{
    fprintf(iro_dump_output, (const char *)format, bitIndex);
}

static inline void printBitSetText(const void *text)
{
    fprintf(iro_dump_output, (const char *)text);
}

void dump_linear_node(IROLinear *node)
{
    int index;
    ENode *operand;
    Type *type;
    VarRecord *resolvedType;
    char buffer[64];
    ENode *integer;
    CLabel *label;

    if (INT_005882b8 == 0)
        return;

    fprintf(iro_dump_output, "%4d: ", node->index);
    switch (node->type) {
        case IROLinearNop:
            fprintf(iro_dump_output, "Nop");
            break;
        case IROLinearOperand:
            fprintf(iro_dump_output, "Operand ");
            operand = node->u.node;
            if (INT_005882b8 != 0) {
                switch (operand->type) {
                    case '8':
                        fprintf(iro_dump_output, "%s", operand->data.objref->name->name);
                        break;
                    case '2':
                        integer = operand;
                        CInt64_PrintDec(buffer, integer->data.intval);
                        fprintf(iro_dump_output, "%s", buffer);
                        break;
                    case '3':
                        fprintf(iro_dump_output, "%g", operand->data.floatval.data.value);
                        break;
                    case 'J':
                        fprintf(iro_dump_output, "%.8lX%.8lX%.8lX%.8lX", operand->data.vector128val.ul[0],
                                operand->data.vector128val.ul[1], operand->data.vector128val.ul[2],
                                operand->data.vector128val.ul[3]);
                        break;
                }
            }
            break;
        case IROLinearOp1Arg:
            fprintf(iro_dump_output, "%s %d", enode_type_names[node->nodetype],
                    ((IROLinear *)node->u.diadic.left)->index);
            break;
        case IROLinearOp2Arg:
            fprintf(iro_dump_output, "%s %d %d", enode_type_names[node->nodetype],
                    ((IROLinear *)node->u.diadic.left)->index, node->u.diadic.right->index);
            break;
        case IROLinearGoto:
            fprintf(iro_dump_output, "Goto %s", ((CLabel *)node->u.label)->name->name);
            break;
        case IROLinearIf:
            fprintf(iro_dump_output, "If %d %s", node->u.diadic.right->index, ((CLabel *)node->u.label)->name->name);
            break;
        case IROLinearIfNot:
            fprintf(iro_dump_output, "IfNot %d %s", node->u.diadic.right->index, ((CLabel *)node->u.label)->name->name);
            break;
        case IROLinearReturn:
            fprintf(iro_dump_output, "Return ");
            if (node->u.diadic.left != NULL) {
                fprintf(iro_dump_output, "%d", ((IROLinear *)node->u.diadic.left)->index);
            }
            break;
        case IROLinearLabel:
            fprintf(iro_dump_output, "Label %s", ((CLabel *)node->u.label)->name->name);
            break;
        case IROLinearSwitch:
            fprintf(iro_dump_output, "Switch %d", node->u.diadic.right->index);
            break;
        case IROLinearFunccall:
            fprintf(iro_dump_output, "Funccall %d(", node->u.funccall.callee->index);
            for (index = 0; index < node->u.funccall.argCount; ++index) {
                fprintf(iro_dump_output, "%d", node->u.funccall.args[index]->index);
                if (index < node->u.funccall.argCount - 1) {
                    fprintf(iro_dump_output, ",");
                }
            }
            fprintf(iro_dump_output, ")");
            break;
        case IROLinearBeginCatch:
            fprintf(iro_dump_output, "BeginCatch %d", ((IROLinear *)node->u.diadic.left)->index);
            break;
        case IROLinearEndCatch:
            fprintf(iro_dump_output, "EndCatch %d", ((IROLinear *)node->u.diadic.left)->index);
            break;
        case IROLinearEndCatchDtor:
            fprintf(iro_dump_output, "EndCatchDtor %d", ((IROLinear *)node->u.diadic.left)->index);
            break;
        case IROLinearEnd:
            fprintf(iro_dump_output, "End");
            break;
    }
    if ((node->flags & IROLF_Assigned) != 0) {
        fprintf(iro_dump_output, " <assigned>");
    }
    if ((node->flags & IROLF_Used) != 0) {
        fprintf(iro_dump_output, " <used>");
    }
    if ((node->flags & IROLF_Ind) != 0) {
        fprintf(iro_dump_output, " <ind>");
    }
    if ((node->flags & IROLF_Subs) != 0) {
        fprintf(iro_dump_output, " <subs>");
    }
    if ((node->flags & IROLF_LoopInvariant) != 0) {
        fprintf(iro_dump_output, " <loop invariant>");
    }
    if ((node->flags & IROLF_BeginLoop) != 0) {
        fprintf(iro_dump_output, " <begin loop>");
    }
    if ((node->flags & IROLF_EndLoop) != 0) {
        fprintf(iro_dump_output, " <end loop>");
    }
    if ((node->flags & IROLF_Ris) != 0) {
        fprintf(iro_dump_output, " <ris>");
    }
    if ((node->flags & IROLF_Immind) != 0) {
        fprintf(iro_dump_output, " <immind>");
    }
    if ((node->flags & IROLF_Reffed) != 0) {
        fprintf(iro_dump_output, " <reffed>");
    }
    if ((node->flags & IROLF_VecOp) != 0) {
        fprintf(iro_dump_output, " <vec op>");
    }
    if ((node->flags & IROLF_VecOpBase) != 0) {
        fprintf(iro_dump_output, " <vec op_base>");
    }
    if ((node->flags & IROLF_CounterLoop) != 0) {
        fprintf(iro_dump_output, " <counter loop>");
    }
    if ((type = (Type *)node->rtype) != NULL && CParser_IsVolatile(type, node->nodeflags & 3)) {
        fprintf(iro_dump_output, " <volatile>");
    }
    if (node->type == IROLinearOperand) {
        ENode *constant;
        if ((constant = node->u.node)->type == '8') {
            resolvedType = fn_0044ba70(constant->data.objref, 0, 1);
            if (resolvedType != NULL && (char)is_volatile_object(resolvedType->object)) {
                fprintf(iro_dump_output, " <volatile obj>");
            }
        }
    }
    fprintf(iro_dump_output, "\n");
}

void IroDump_PrintBitSet(char *prefix, BitVector *bitset)
{
    Boolean inRange = 0;
    Boolean firstRange = 1;
    int bitIndex;
    int rangeStart;

    if (INT_005882b8 == 0)
        return;

    printBitSetText(prefix);
    for (bitIndex = 0; bitIndex < bitset->size << 5; ++bitIndex) {
        if (((bitIndex >> 5) < bitset->size) && ((1 << bitIndex & bitset->bits[bitIndex >> 5]) != 0)) {
            if (!inRange) {
                if (!firstRange) {
                    struct _FILE *output = iro_dump_output;
                    fputc(',', output);
                }
                firstRange = 0;
                printBitIndex("%d", bitIndex);
                inRange = 1;
                rangeStart = bitIndex;
            }
        } else if (inRange) {
            inRange = 0;
            if (bitIndex != rangeStart + 1)
                printBitIndex("-%d", bitIndex - 1);
        }
    }
    if (inRange && bitIndex != rangeStart + 1)
        printBitIndex("-%d", bitIndex - 1);
    fprintf(iro_dump_output, "\n");
}

void IroDump_DumpFunction(char *value, int enabled)
{
    char *name;
    if ((unsigned char)enabled != 0U || (INT_005882b8 && explain_ir_level >= 2)) {
        if (data_005875b8 != 0U) {
            name = data_005875b8->name->name;
        } else {
            name = "Init-code";
        }
        IroDump_Print("Dumping function %s after %s \n", name, value);
        IroDump_Print("--------------------------------------------------------------------------------\n");
        dump_flowgraph();
    }
}

void dump_flowgraph(void)
{
    SInt32 i;
    SInt32 count;
    IROLinear *p;
    UInt16 *list;
    SInt32 j;
    SInt32 npred;
    UInt16 *pred;
    IRONode *node;

    if (INT_005882b8 == 0)
        return;
    if (iro_dump_output == NULL)
        return;

    fprintf(iro_dump_output, "\nFlowgraph\n");
    for (node = iro_flowgraph_head; node != NULL; node = node->nextnode) {
        fprintf(iro_dump_output, "Flowgraph node %d  First=%d, Last=%d\n", node->index, node->first->index,
                node->last->index);
        fprintf(iro_dump_output, "Succ = ");
        count = node->numsucc;
        list = node->succ;
        if (INT_005882b8) {
            for (i = 0; i < count; i++)
                fprintf(iro_dump_output, "%d ", list[i]);
            fprintf(iro_dump_output, "\n");
        }
        fprintf(iro_dump_output, "Pred = ");
        pred = node->pred;
        npred = node->numpred;
        if (INT_005882b8) {
            for (j = 0; j < npred; j++)
                fprintf(iro_dump_output, "%d ", pred[j]);
            fprintf(iro_dump_output, "\n");
        }
        fprintf(iro_dump_output, "MustReach = %d\n", node->mustreach);
        fprintf(iro_dump_output, "LoopDepth = %d\n", node->loopdepth);
        IroDump_PrintBitSet("Dom: ", node->dom);
        p = node->first;
        if (p != NULL) {
            for (;;) {
                dump_linear_node(p);
                if (p == node->last)
                    break;
                p = p->next;
            }
        }
        fprintf(iro_dump_output, "\n\n");
    }
    fprintf(iro_dump_output, "\n");
    fflush(iro_dump_output);
}

void IroDump_DumpNode(IRONode *node)
{
    SInt32 i;
    IROLinear *p;

    if (INT_005882b8 == 0)
        return;
    fprintf(iro_dump_output, "Flowgraph node %d  First=%d, Last=%d\n", node->index, node->first->index,
            node->last->index);
    fprintf(iro_dump_output, "Succ = ");
    for (i = 0; i < node->numsucc; i++)
        fprintf(iro_dump_output, "%d ", node->succ[i]);
    fprintf(iro_dump_output, "\n");
    fprintf(iro_dump_output, "Pred = ");
    for (i = 0; i < node->numpred; i++)
        fprintf(iro_dump_output, "%d ", node->pred[i]);
    fprintf(iro_dump_output, "\n");
    fprintf(iro_dump_output, "MustReach = %d\n", node->mustreach);
    fprintf(iro_dump_output, "LoopDepth = %d\n", node->loopdepth);
    IroDump_PrintBitSet("Dom: ", node->dom);
    for (p = node->first; p != NULL; p = p->next) {
        dump_linear_node(p);
        if (p == node->last)
            break;
    }
    fprintf(iro_dump_output, "\n\n");
}

void IroDump_DumpAssignments(void)
{
    IRONode *node;
    IROLinear *linear;

    if (INT_005882b8 == 0)
        return;
    fprintf(iro_dump_output, "\nAssignments\n\n");
    for (node = iro_flowgraph_head; node != NULL; node = node->nextnode) {
        for (linear = node->first; linear != NULL; linear = linear->next) {
            if (linear->flags & IROLF_Assigned) {
                fprintf(iro_dump_output, "%5d ", linear->index);
                dump_linear_node(linear);
            }
            if (linear == node->last)
                break;
        }
    }
}

void IroDump_DumpVariables(void)
{
    VarRecord *var;

    if (INT_005882b8 == 0)
        return;
    fprintf(iro_dump_output, "\nVariables\n");
    for (var = var_records; var != NULL; var = var->next)
        fprintf(iro_dump_output, "%5d %s %s\n", var->index, var->object->name->name,
                var->noregister ? "<addressed>" : "");
}

void IroDump_DumpDataFlow(void)
{
    IRONode *node;

    if (INT_005882b8 == 0)
        return;
    for (node = iro_flowgraph_head; node != NULL; node = node->nextnode) {
        fprintf(iro_dump_output, "Node %d\n", node->index);
        IroDump_PrintBitSet("In:   ", node->in);
        IroDump_PrintBitSet("Gen:  ", node->gen);
        IroDump_PrintBitSet("Kill: ", node->kill);
        IroDump_PrintBitSet("Out:  ", node->out);
        IroDump_PrintBitSet("AA:   ", node->copyOut);
    }
}

void IroDump_DumpExpressions(void)
{
    IROExpr *entry;

    if (INT_005882b8 == 0)
        return;

    fprintf(dump_output_handle(), "Expressions\n\n");
    for (entry = expr_list; entry != NULL; entry = entry->next) {
        fprintf(dump_output_handle(), "%4d: %d FN:%d CE:%d NS:%d ", entry->index, entry->linear->index,
                entry->node->index, entry->mayTrap, entry->hasSideEffects);
        IroDump_PrintBitSet("Depends: ", entry->depends);
        dump_separator();
    }
    dump_separator();
}

void IroDump_OpenLog(char *name)
{
    char path[256];

    strcpy(path, name);
    strcat(path, ".log");
    iro_dump_output = fopen(path, "wt");
}

void IroDump_DumpAddress(IROLinear *address, IROLinear *baseTerm, IROLinear *varTerm, IROLinear *constTerm)
{
    if (INT_005882b8 == 0)
        return;
    fprintf(iro_dump_output, "\n");
    fprintf(iro_dump_output, "Address  :\n");
    dump_linear_node(address);
    fprintf(iro_dump_output, "\n");
    fprintf(iro_dump_output, "BaseTerms:\n");
    dump_linear_node(baseTerm);
    fprintf(iro_dump_output, "\n");
    fprintf(iro_dump_output, "VarTerms:\n");
    dump_linear_node(varTerm);
    fprintf(iro_dump_output, "\n");
    fprintf(iro_dump_output, "ConstTerms:\n");
    dump_linear_node(constTerm);
    fprintf(iro_dump_output, "\n");
}

void IroDump_Print(const char *message, ...)
{
    va_list arguments;
    int argumentSize;

    if (INT_005882b8 == 0)
        return;

    argumentSize = (va_list)(&message + 1) - (va_list)&message;
    arguments = (va_list)&message + (argumentSize + 3) / 4 * 4;
    vfprintf(iro_dump_output, message, arguments);
}

Object *IroDump_GetObjRef(IROLinear *linear)
{
    if (linear->type == IROLinearOp1Arg && linear->nodetype == EINDIRECT &&
        linear->u.monadic->type == IROLinearOperand && linear->u.monadic->u.node->type == EOBJREF)
        return linear->u.monadic->u.node->data.objref;
    return NULL;
}

int fn_0044d520(IROLinear *node)
{
    if (node->type == 1U &&
        (node->u.node->type == EINTCONST || node->u.node->type == EVECTOR128CONST || node->u.node->type == EFLOATCONST))
        return 1;
    return 0;
}

SInt32 IroDump_IsPowerOfTwo(IROLinear *node, SInt32 *bit)
{
    SInt32 value;
    SInt32 mask;
    UInt32 index;
    ENode *expr;

    *bit = -1;
    if (node->type == IROLinearOperand) {
        if ((expr = node->u.node)->type == EINTCONST) {
            if (expr->data.intval.hi != 0)
                return 0;
            value = expr->data.intval.lo;
            mask = 1;
            index = 0;
            do {
                if (mask == value) {
                    *bit = index;
                    return 1;
                }
                index++;
                mask += mask;
            } while (index < 31);
        }
    }
    return 0;
}

unsigned int IroDump_IsType1NodeType50(IROLinear *linear)
{
    if (linear->type == IROLinearOperand && linear->u.node->type == 50U)
        return 1U;
    return 0U;
}

/* ---- What-if instrumentation (not part of mwcceppc.exe), see compiler/Whatif.h ---- */

#include "compiler/Whatif.h"
#include "compiler/PCodeListing.h"
#include "compiler/InlineAsmPPC.h"

#define WHATIF_MAX_KINDS 16

static int whatif_initialized;
static FILE *whatif_out;
static char *whatif_flips;
static const char *whatif_kinds[WHATIF_MAX_KINDS];
static int whatif_counts[WHATIF_MAX_KINDS];
static Object *whatif_function;

/* Decisions that a pass may ask again about the same thing (a hoist refused is offered again on the next sweep). */
#define WHATIF_MAX_ONCE 4096
static struct {
    const char *kind;
    void *key;
    int choice;
} whatif_once[WHATIF_MAX_ONCE];
static int whatif_once_count;

/* Whatif_Why's reason for the next decision logged, and Whatif_Remember's map. */
static char whatif_why[512];
#define WHATIF_MAX_MAP 8192
static struct {
    const char *kind;
    void *key;
    void *value;
} whatif_map[WHATIF_MAX_MAP];
static int whatif_map_count;
static const char whatif_near_kind[] = "near";

static void Whatif_Init(void)
{
    char *value;

    whatif_initialized = 1;
    whatif_flips = getenv("MWCC_WHATIF_FLIP");
    value = getenv("MWCC_WHATIF_OUT");
    if (value != NULL && *value)
        whatif_out = fopen(value, "ab");
}

int Whatif_Active(void)
{
    if (!whatif_initialized)
        Whatif_Init();
    if (!explain_active || (whatif_out == NULL && whatif_flips == NULL))
        return 0;
    if (whatif_function != data_005875b8) {
        /* A new function: number its decisions from 1. */
        whatif_function = data_005875b8;
        memset(whatif_counts, 0, sizeof(whatif_counts));
        whatif_once_count = 0;
        whatif_map_count = 0;
        whatif_why[0] = 0;
    }
    return 1;
}

/* Reads a decimal number at *P and moves *P past it. */
static int Whatif_Number(const char **p)
{
    int value = 0;

    while (**p >= '0' && **p <= '9') {
        value = value * 10 + (**p - '0');
        (*p)++;
    }
    return value;
}

/* The alternative that MWCC_WHATIF_FLIP asks for at KIND#N, or 0. */
static int Whatif_Flip(const char *kind, int n)
{
    const char *p;
    const char *end;
    size_t length;
    int number;

    if (whatif_flips == NULL)
        return 0;
    length = strlen(kind);
    for (p = whatif_flips; *p;) {
        if (strncmp(p, kind, length) == 0 && p[length] == '#') {
            end = p + length + 1;
            number = Whatif_Number(&end);
            if (number == n) {
                if (*end == ':') {
                    end++;
                    return Whatif_Number(&end);
                }
                return 1;
            }
        }
        while (*p && *p != ',')
            p++;
        if (*p == ',')
            p++;
    }
    return 0;
}

static int Whatif_DecideArgs(const char *kind, int alternatives, const char *format, char *args)
{
    int i;
    int n;
    int choice;

    for (i = 0; i < WHATIF_MAX_KINDS && whatif_kinds[i] != NULL; i++) {
        if (strcmp(whatif_kinds[i], kind) == 0)
            break;
    }
    if (i == WHATIF_MAX_KINDS)
        return 0;
    whatif_kinds[i] = kind;
    n = ++whatif_counts[i];
    choice = Whatif_Flip(kind, n);
    if (choice > alternatives)
        choice = 0;
    if (whatif_out != NULL) {
        fprintf(whatif_out, "%s#%d %d/%d: ", kind, n, choice, alternatives);
        vfprintf(whatif_out, format, args);
        fputc('\n', whatif_out);
        if (whatif_why[0])
            fprintf(whatif_out, "why: %s\n", whatif_why);
        fflush(whatif_out);
    }
    whatif_why[0] = 0;
    return choice;
}

int Whatif_Decide(const char *kind, int alternatives, const char *format, ...)
{
    if (alternatives <= 0 || !Whatif_Active())
        return 0;
    return Whatif_DecideArgs(kind, alternatives, format, (char *)&format + sizeof(format));
}

int Whatif_DecideOnce(const char *kind, void *key, int alternatives, const char *format, ...)
{
    int i;
    int choice;
    const char *nearKind;

    if (alternatives <= 0 || !Whatif_Active())
        return 0;
    for (i = 0; i < whatif_once_count; i++) {
        if (whatif_once[i].key == key && whatif_once[i].kind == kind) {
            whatif_why[0] = 0;
            return whatif_once[i].choice;
        }
    }
    choice = Whatif_DecideArgs(kind, alternatives, format, (char *)&format + sizeof(format));
    /* A near miss of an earlier run of the pass that this run did after all: the tools drop it. */
    if (whatif_out != NULL && (nearKind = Whatif_Recall(whatif_near_kind, key)) != NULL && strcmp(nearKind, kind) == 0) {
        fprintf(whatif_out, "done @%lx\n", (unsigned long)key);
        fflush(whatif_out);
    }
    if (whatif_once_count < WHATIF_MAX_ONCE) {
        whatif_once[whatif_once_count].kind = kind;
        whatif_once[whatif_once_count].key = key;
        whatif_once[whatif_once_count].choice = choice;
        whatif_once_count++;
    }
    return choice;
}

int Whatif_Line(IROLinear *node)
{
    if (node == NULL || node->stmt == NULL)
        return 0;
    return node->stmt->sourceoffset;
}

static const char *Whatif_TypeName(Type *type)
{
    static char buffer[16];

    if (type == NULL)
        return "?";
    if (type->type == TYPEFLOAT)
        return type->size == 4 ? "f32" : "f64";
    if (type->type == TYPEPOINTER)
        return "ptr";
    if (type->type == TYPEINT) {
        switch (((TypeIntegral *)type)->integral) {
            case IT_BOOL:
                return "bool";
            case IT_CHAR:
            case IT_SCHAR:
                return "s8";
            case IT_UCHAR:
                return "u8";
            case IT_SHORT:
                return "s16";
            case IT_USHORT:
                return "u16";
            case IT_INT:
            case IT_LONG:
                return "s32";
            case IT_UINT:
            case IT_ULONG:
                return "u32";
            case IT_LONGLONG:
                return "s64";
            case IT_ULONGLONG:
                return "u64";
        }
    }
    sprintf(buffer, "type%d:%ld", type->type, (long)type->size);
    return buffer;
}

static const char *Whatif_BinaryOp(int nodetype)
{
    switch (nodetype) {
        case EMUL:
        case EMULV:
            return "*";
        case EDIV:
            return "/";
        case EMODULO:
        case EPMODULO:
            return "%";
        case EADD:
        case EADDV:
            return "+";
        case ESUB:
        case ESUBV:
            return "-";
        case ESHL:
            return "<<";
        case ESHR:
            return ">>";
        case ELESS:
            return "<";
        case EGREATER:
            return ">";
        case ELESSEQU:
            return "<=";
        case EGREATEREQU:
            return ">=";
        case EEQU:
            return "==";
        case ENOTEQU:
            return "!=";
        case EAND:
            return "&";
        case EXOR:
            return "^";
        case EOR:
            return "|";
        case ELAND:
            return "&&";
        case ELOR:
            return "||";
        case EASS:
            return "=";
        case EMULASS:
            return "*=";
        case EDIVASS:
            return "/=";
        case EMODASS:
            return "%=";
        case EADDASS:
            return "+=";
        case ESUBASS:
            return "-=";
        case ESHLASS:
            return "<<=";
        case ESHRASS:
            return ">>=";
        case EANDASS:
            return "&=";
        case EXORASS:
            return "^=";
        case EORASS:
            return "|=";
        case ECOMMA:
            return ",";
    }
    return NULL;
}

/* Appends TEXT to the buffer, keeping it terminated. */
static void Whatif_Put(char *buffer, int size, const char *text)
{
    int used = (int)strlen(buffer);

    if (used < size - 1) {
        strncpy(buffer + used, text, size - 1 - used);
        buffer[size - 1] = 0;
    }
}

static void Whatif_Format(IROLinear *node, char *buffer, int size, int depth)
{
    char text[64];
    const char *op;
    ENode *operand;
    IROLinear *address;
    IROLinear *base;
    int i;

    if (node == NULL) {
        Whatif_Put(buffer, size, "?");
        return;
    }
    if (depth > 12) {
        Whatif_Put(buffer, size, "...");
        return;
    }
    switch (node->type) {
        case IROLinearOperand:
            operand = node->u.node;
            switch (operand->type) {
                case EOBJREF:
                    Whatif_Put(buffer, size, "&");
                    Whatif_Put(buffer, size, Explain_ObjectName(operand->data.objref));
                    return;
                case EINTCONST:
                    CInt64_PrintDec(text, operand->data.intval);
                    Whatif_Put(buffer, size, text);
                    return;
                case EFLOATCONST:
                    sprintf(text, "%gf", operand->data.floatval.data.value);
                    Whatif_Put(buffer, size, text);
                    return;
                case ESTRINGCONST:
                    Whatif_Put(buffer, size, "\"...\"");
                    return;
            }
            sprintf(text, "operand%d", operand->type);
            Whatif_Put(buffer, size, text);
            return;
        case IROLinearOp1Arg:
            address = node->u.monadic;
            switch (node->nodetype) {
                case EINDIRECT:
                    /* A variable, a member at a constant offset, or a load through a pointer. */
                    if (address->type == IROLinearOperand && address->u.node->type == EOBJREF) {
                        Whatif_Put(buffer, size, Explain_ObjectName(address->u.node->data.objref));
                        return;
                    }
                    if (address->type == IROLinearOp2Arg && address->nodetype == EADD &&
                        address->u.diadic.right->type == IROLinearOperand &&
                        address->u.diadic.right->u.node->type == EINTCONST) {
                        base = address->u.diadic.left;
                        sprintf(text, "0x%lX", (unsigned long)address->u.diadic.right->u.node->data.intval.lo);
                        if (base->type == IROLinearOperand && base->u.node->type == EOBJREF) {
                            Whatif_Put(buffer, size, Explain_ObjectName(base->u.node->data.objref));
                            Whatif_Put(buffer, size, ".");
                        } else {
                            Whatif_Format(base, buffer, size, depth + 1);
                            Whatif_Put(buffer, size, "->");
                        }
                        Whatif_Put(buffer, size, text);
                        return;
                    }
                    Whatif_Put(buffer, size, "*(");
                    Whatif_Format(address, buffer, size, depth + 1);
                    Whatif_Put(buffer, size, ")");
                    return;
                case ETYPCON:
                    Whatif_Put(buffer, size, "(");
                    Whatif_Put(buffer, size, Whatif_TypeName(node->rtype));
                    Whatif_Put(buffer, size, ")");
                    break;
                case EMONMIN:
                    Whatif_Put(buffer, size, "-");
                    break;
                case EBINNOT:
                    Whatif_Put(buffer, size, "~");
                    break;
                case ELOGNOT:
                    Whatif_Put(buffer, size, "!");
                    break;
                case EPREINC:
                    Whatif_Put(buffer, size, "++");
                    break;
                case EPREDEC:
                    Whatif_Put(buffer, size, "--");
                    break;
                case EPOSTINC:
                case EPOSTDEC:
                    Whatif_Format(address, buffer, size, depth + 1);
                    Whatif_Put(buffer, size, node->nodetype == EPOSTINC ? "++" : "--");
                    return;
                default:
                    sprintf(text, "op%d ", node->nodetype);
                    Whatif_Put(buffer, size, text);
                    break;
            }
            Whatif_Format(address, buffer, size, depth + 1);
            return;
        case IROLinearOp2Arg:
            op = Whatif_BinaryOp(node->nodetype);
            if (depth > 0)
                Whatif_Put(buffer, size, "(");
            Whatif_Format(node->u.diadic.left, buffer, size, depth + 1);
            if (op != NULL) {
                Whatif_Put(buffer, size, " ");
                Whatif_Put(buffer, size, op);
                Whatif_Put(buffer, size, " ");
            } else {
                sprintf(text, " op%d ", node->nodetype);
                Whatif_Put(buffer, size, text);
            }
            Whatif_Format(node->u.diadic.right, buffer, size, depth + 1);
            if (depth > 0)
                Whatif_Put(buffer, size, ")");
            return;
        case IROLinearFunccall:
            Whatif_Format(node->u.funccall.callee, buffer, size, depth + 1);
            Whatif_Put(buffer, size, "(");
            for (i = 0; i < node->u.funccall.argCount; i++) {
                if (i)
                    Whatif_Put(buffer, size, ", ");
                Whatif_Format(node->u.funccall.args[i], buffer, size, depth + 1);
            }
            Whatif_Put(buffer, size, ")");
            return;
    }
    sprintf(text, "node%d", node->type);
    Whatif_Put(buffer, size, text);
}

const char *Whatif_Linear(IROLinear *node)
{
    static char buffers[4][256];
    static int next;
    char *buffer = buffers[next++ & 3];

    buffer[0] = 0;
    Whatif_Format(node, buffer, sizeof(buffers[0]), 0);
    return buffer;
}

const char *Whatif_Instr(PCodeInstruction *instr)
{
    static char buffers[4][320];
    static int next;
    char *buffer = buffers[next++ & 3];

    long line = Explain_InstrLine(instr);

    char *comment;

    sprintf(buffer, "%s ", gPCodeOpcodeDescriptors[instr->opcode].mnemonic);
    fn_004c4bf0(instr, buffer + strlen(buffer));
    /* Drop the listing's flag comments ("; fIsConst"). */
    if ((comment = strchr(buffer, ';')) != NULL) {
        while (comment > buffer && comment[-1] == ' ')
            comment--;
        *comment = 0;
    }
    if (line > 0)
        sprintf(buffer + strlen(buffer), " (line %ld)", line);
    return buffer;
}

void Whatif_Why(const char *format, ...)
{
    if (!Whatif_Active())
        return;
    vsnprintf(whatif_why, sizeof(whatif_why), format, (char *)&format + sizeof(format));
}

void Whatif_Near(const char *kind, void *key, const char *format, ...)
{
    const char *seen;

    if (!Whatif_Active() || whatif_out == NULL)
        return;
    if ((seen = Whatif_Recall(whatif_near_kind, key)) != NULL && strcmp(seen, kind) == 0)
        return;
    Whatif_Remember(whatif_near_kind, key, (void *)kind);
    fprintf(whatif_out, "near %s @%lx: ", kind, (unsigned long)key);
    vfprintf(whatif_out, format, (char *)&format + sizeof(format));
    fputc('\n', whatif_out);
    fflush(whatif_out);
}

void Whatif_Done(void *key)
{
    if (whatif_out != NULL && Whatif_Recall(whatif_near_kind, key) != NULL) {
        fprintf(whatif_out, "done @%lx\n", (unsigned long)key);
        fflush(whatif_out);
    }
}

void Whatif_Remember(const char *kind, void *key, void *value)
{
    int i;

    for (i = 0; i < whatif_map_count; i++) {
        if (whatif_map[i].key == key && whatif_map[i].kind == kind) {
            whatif_map[i].value = value;
            return;
        }
    }
    if (whatif_map_count < WHATIF_MAX_MAP) {
        whatif_map[whatif_map_count].kind = kind;
        whatif_map[whatif_map_count].key = key;
        whatif_map[whatif_map_count].value = value;
        whatif_map_count++;
    }
}

void *Whatif_Recall(const char *kind, void *key)
{
    int i;

    for (i = 0; i < whatif_map_count; i++) {
        if (whatif_map[i].key == key && whatif_map[i].kind == kind)
            return whatif_map[i].value;
    }
    return NULL;
}

static int Whatif_Bit(BitVector *vector, UInt32 bit)
{
    return vector != NULL && (bit >> 5) < vector->size && (vector->bits[bit >> 5] & (1 << (bit & 31))) != 0;
}

const char *Whatif_Depends(BitVector *depends)
{
    static char buffers[2][320];
    static int next;
    char *buffer = buffers[next++ & 1];
    VarRecord *var;

    buffer[0] = 0;
    for (var = var_records; var != NULL; var = var->next) {
        /* Reading through a pointer adds every variable in memory: "memory through a pointer" stands for them. */
        if (Whatif_Bit(depends, 0) && Whatif_Bit(noregister_bitvector, var->index))
            continue;
        if (var->index != 0 && Whatif_Bit(depends, var->index) && var->object != NULL) {
            if (buffer[0])
                Whatif_Put(buffer, sizeof(buffers[0]), ", ");
            Whatif_Put(buffer, sizeof(buffers[0]), Explain_ObjectName(var->object));
        }
    }
    if (Whatif_Bit(depends, 0)) {
        if (buffer[0])
            Whatif_Put(buffer, sizeof(buffers[0]), ", ");
        Whatif_Put(buffer, sizeof(buffers[0]), "memory through a pointer");
    }
    if (!buffer[0])
        Whatif_Put(buffer, sizeof(buffers[0]), "no variable");
    return buffer;
}

const char *Whatif_Killed(IROLinear *killer, BitVector *depends)
{
    static char buffers[2][360];
    static int next;
    char *buffer = buffers[next++ & 1];
    VarRecord *var = NULL;

    if (killer->type == IROLinearOp1Arg || killer->type == IROLinearOp2Arg)
        var = IroVars_GetOperandVarRecord(killer);
    if (var != NULL && var->index != 0 && Whatif_Bit(depends, var->index) && var->object != NULL) {
        sprintf(buffer, "writes %.300s", Explain_ObjectName(var->object));
        return buffer;
    }
    /* A call or a store through a pointer kills what reads memory: the variables that live in memory. An expression
       that reads through a pointer depends on all of them (fn_0044f6a0 adds noregister_bitvector), so say only that. */
    if (Whatif_Bit(depends, 0)) {
        sprintf(buffer, "may write the memory it reads through a pointer");
        return buffer;
    }
    strcpy(buffer, "may write ");
    for (var = var_records; var != NULL; var = var->next) {
        if (var->index != 0 && Whatif_Bit(depends, var->index) && Whatif_Bit(noregister_bitvector, var->index) &&
            var->object != NULL) {
            if (buffer[10])
                Whatif_Put(buffer, sizeof(buffers[0]), ", ");
            Whatif_Put(buffer, sizeof(buffers[0]), Explain_ObjectName(var->object));
        }
    }
    if (Whatif_Bit(depends, 0)) {
        if (buffer[10])
            Whatif_Put(buffer, sizeof(buffers[0]), ", ");
        Whatif_Put(buffer, sizeof(buffers[0]), "memory through a pointer");
    }
    if (!buffer[10])
        Whatif_Put(buffer, sizeof(buffers[0]), Whatif_Depends(depends));
    return buffer;
}

int Whatif_ReadsMemory(BitVector *depends)
{
    return depends != NULL && noregister_bitvector != NULL && IroBitVect_Intersects(depends, noregister_bitvector);
}

const char *Whatif_Writer(IROLinear *node)
{
    static char buffers[2][320];
    static int next;
    char *buffer = buffers[next++ & 1];
    VarRecord *var;
    int line = Whatif_Line(node);

    switch (node->type) {
        case IROLinearFunccall:
            sprintf(buffer, "the call to %.200s at line %d", Whatif_Linear(node->u.funccall.callee), line);
            break;
        case IROLinearAsm:
            sprintf(buffer, "the asm at line %d", line);
            break;
        default:
            var = IroVars_GetOperandVarRecord(node);
            if (var != NULL && var->object != NULL)
                sprintf(buffer, "the assignment at line %d", line);
            else
                sprintf(buffer, "the store %.240s at line %d", Whatif_Linear(node), line);
            break;
    }
    return buffer;
}

const char *Whatif_BlockLines(IRONode *block)
{
    static char buffers[2][48];
    static int next;
    char *buffer = buffers[next++ & 1];
    IROLinear *node;
    int line, low = 0, high = 0;

    for (node = block->first; node != NULL; node = node->next) {
        line = Whatif_Line(node);
        if (line > 0) {
            if (low == 0 || line < low)
                low = line;
            if (line > high)
                high = line;
        }
        if (node == block->last)
            break;
    }
    if (low == 0)
        sprintf(buffer, "a block with no source line");
    else if (low == high)
        sprintf(buffer, "line %d", low);
    else
        sprintf(buffer, "lines %d-%d", low, high);
    return buffer;
}
