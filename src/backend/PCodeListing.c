#define CERROR_FILE "PCodeListing.c"
#include "compiler/common.h"
#include "compiler/PCodeListing.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/CError.h"
#include "compiler/CMangler.h"
#include "compiler/CPrec.h"
#include "compiler/CParser.h"
#include "compiler/CInline.h"
#include "compiler/CodeGen.h"
#include "compiler/PCode.h"
#include "compiler/PCodeUtilities.h"
#include "compiler/Explain.h"
#include "compiler/Coloring.h"
#include "compiler/InterferenceGraph.h"
#include "compiler/InlineAsmPPC.h"
#include "compiler/StackFrameEABI.h"
#include "compiler/Registers.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* The condition register bits, and the condition each BO field value tests. */
static char *data_005621b0[4] = {"lt", "gt", "eq", "un"};
static char *data_005621e0[31] = {"",   "lgt", "llt", "", "eq", "lge", "lle", "", "gt", "", "", "", "ge", "", "", "",
                                  "lt", "",    "",    "", "le", "",    "",    "", "ne", "", "", "", "",   "", ""};

static inline void formatdataflowset(char *name, UInt32 *vec, UInt32 size)
{
    UInt32 i;

    fprintf(stdout, "%s = {", name);
    for (i = 0; i < size; i++) {
        if (i && !(i & 7))
            fprintf(stdout, "\n\t\t");
        fprintf(stdout, "B%ld ", vec[i]);
    }
    fprintf(stdout, " }\n");
}

/* Instruction data consumed by the PowerPC instruction formatter. */
static inline void FormatFirstOperand(PCodeInstruction *instruction, char *out)
{
    {
        const char *sign;
        int *symbol;
        if (instruction->operandData.operands[0].kind == PCOp_MEMORY) {
            sprintf(out, "%.200s", COptimizer_GetFunctionObject(instruction->operandData.operands[0].object)->name);
        } else if (instruction->operandData.operands[0].kind != PCOp_LABEL) {
            if (instruction->operandData.operands[0].value.signed_value >= 0)
                sign = "+";
            else
                sign = "";
            sprintf(out, "*%s%ld", sign, instruction->operandData.operands[0].value.unsigned_value);
        } else {
            if ((symbol = (int *)((int *)instruction->operandData.operands[0].value.signed_value)[1]) == NULL)
                sprintf(out, "B<unknown>");
            else
                sprintf(out, "B%ld", symbol[7]);
        }
    }
}

void format_operand(PCodeOperand *n, char *ctx)
{
    char buf[20];

    if (n->kind == 7) {
        if (((struct PCodeLabelDifference *)n)->negate == 1)
            CPrep_AppendStringBounded(ctx, "-", 300);
        CPrep_AppendStringBounded(ctx, "(B", 300);
        if (((struct PCodeLabelDifference *)n)->subtractLabel->target.block == NULL)
            CPrep_AppendStringBounded(ctx, "<unknown>-B", 300);
        else {
            sprintf(buf, "%ld-B", ((struct PCodeLabelDifference *)n)->subtractLabel->target.block->index);
            CPrep_AppendStringBounded(ctx, buf, 300);
        }
        if (((struct PCodeLabelDifference *)n)->addLabel->target.block == NULL)
            CPrep_AppendStringBounded(ctx, "<unknown>+", 300);
        else {
            sprintf(buf, "%ld+", ((struct PCodeLabelDifference *)n)->addLabel->target.block->index);
            CPrep_AppendStringBounded(ctx, buf, 300);
        }
        sprintf(buf, "%ld)", ((struct PCodeLabelDifference *)n)->addend);
        CPrep_AppendStringBounded(ctx, buf, 300);
    } else if (n->kind == 4) {
        sprintf(buf, "%ld", n->value.immediate_value);
        CPrep_AppendStringBounded(ctx, buf, 300);
        if (n->object != NULL) {
            CPrep_AppendStringBounded(ctx, "{", 300);
            CPrep_AppendStringBounded(ctx, COptimizer_GetFunctionObject(n->object)->name, 300);
            CPrep_AppendStringBounded(ctx, "}", 300);
        }
    } else {
        sprintf(buf, "?unknown operand kind=%d", n->kind);
        CPrep_AppendStringBounded(ctx, buf, 300);
    }
}

void fn_004c4bf0(PCodeInstruction *instruction, char *out)
{
    char extraOperands[20];
    char operandSuffix[20];
    char addressSuffix[20];

    switch (instruction->opcode) {
        case PC_BL: {
            const char *sign;
            PCodeBlock *target;
            if (instruction->operandData.operands[0].kind == PCOp_MEMORY) {
                sprintf(out, "%.200s", COptimizer_GetFunctionObject(instruction->operandData.operands[0].object)->name);
            } else if (instruction->operandData.operands[0].kind != PCOp_LABEL) {
                if (instruction->operandData.operands[0].value.signed_value >= 0)
                    sign = "+";
                else
                    sign = "";
                sprintf(out, "*%s%ld", sign, instruction->operandData.operands[0].value.unsigned_value);
            } else {
                if ((target = instruction->operandData.operands[0].value.label->target.block) == NULL)
                    sprintf(out, "B<unknown>");
                else
                    sprintf(out, "B%ld", target->index);
            }
        } break;

        case PC_B:
        case PC_BDNZ:
        case PC_BDZ:
            FormatFirstOperand(instruction, out);
            break;

        case PC_BC: {
            const char *sign;
            PCodeBlock *target;
            if (instruction->operandData.operands[3].kind == PCOp_MEMORY) {
                sprintf(out, "%.200s", COptimizer_GetFunctionObject(instruction->operandData.operands[3].object)->name);
            } else if (instruction->operandData.operands[3].kind != PCOp_LABEL) {
                if (instruction->operandData.operands[3].value.signed_value >= 0)
                    sign = "+";
                else
                    sign = "";
                sprintf(out, "%d,cr%d,%s,*%s%ld", instruction->operandData.operands[0].value.unsigned_value,
                        instruction->operandData.operands[1].value.reg,
                        data_005621b0[instruction->operandData.operands[2].value.unsigned_value & 3], sign,
                        instruction->operandData.operands[3].value.unsigned_value);
            } else {
                if ((target = instruction->operandData.operands[3].value.label->target.block) == NULL)
                    sprintf(out, "B<unknown>");
                else
                    sprintf(out, "%d,cr%d,%s,B%ld", instruction->operandData.operands[0].value.unsigned_value,
                            instruction->operandData.operands[1].value.reg,
                            data_005621b0[instruction->operandData.operands[2].value.unsigned_value & 3],
                            target->index);
            }
        } break;

        case PC_BT:
        case PC_BF:
        case PC_BDNZT:
        case PC_BDNZF:
        case PC_BDZT:
        case PC_BDZF: {
            const char *sign;
            PCodeBlock *target;
            if (instruction->operandData.operands[2].kind == PCOp_MEMORY) {
                sprintf(out, "%.200s", COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name);
            } else if (instruction->operandData.operands[2].kind != PCOp_LABEL) {
                if (instruction->operandData.operands[2].value.signed_value >= 0)
                    sign = "+";
                else
                    sign = "";
                sprintf(out, "cr%d,%s,*%s%ld", instruction->operandData.operands[0].value.reg,
                        data_005621b0[instruction->operandData.operands[1].value.unsigned_value & 3], sign,
                        instruction->operandData.operands[2].value.unsigned_value);
            } else {
                if ((target = instruction->operandData.operands[2].value.label->target.block) == NULL)
                    sprintf(out, "B<unknown>");
                else
                    sprintf(out, "cr%d,%s,B%ld", instruction->operandData.operands[0].value.reg,
                            data_005621b0[instruction->operandData.operands[1].value.unsigned_value & 3],
                            target->index);
            }
        } break;

        case PC_BTLR:
        case PC_BFLR:
            sprintf(out, "cr%d,%s", instruction->operandData.operands[0].value.reg,
                    data_005621b0[instruction->operandData.operands[1].value.unsigned_value & 3]);
            break;
        case PC_BCLR:
        case PC_BCCTR:
            sprintf(out, "%d,cr%d,%s", instruction->operandData.operands[0].value.unsigned_value,
                    instruction->operandData.operands[1].value.reg,
                    data_005621b0[instruction->operandData.operands[2].value.unsigned_value & 3]);
            break;
        case PC_CRAND:
        case PC_CRANDC:
        case PC_CREQV:
        case PC_CRNAND:
        case PC_CRNOR:
        case PC_CROR:
        case PC_CRORC:
        case PC_CRXOR:
            sprintf(out, "cr%d[%s],cr%d[%s],cr%d[%s]", instruction->operandData.operands[0].value.reg,
                    data_005621b0[instruction->operandData.operands[1].value.unsigned_value & 3],
                    instruction->operandData.operands[2].value.reg,
                    data_005621b0[instruction->operandData.operands[3].value.unsigned_value & 3],
                    instruction->operandData.operands[4].value.reg,
                    data_005621b0[instruction->operandData.operands[5].value.unsigned_value & 3]);
            break;
        case PC_MCRF:
            sprintf(out, "cr%d,cr%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_LBZ:
        case PC_LBZU:
        case PC_LHZ:
        case PC_LHZU:
        case PC_LHA:
        case PC_LHAU:
        case PC_LWZ:
        case PC_LWZU:
        case PC_LMW:
        case PC_STB:
        case PC_STBU:
        case PC_STH:
        case PC_STHU:
        case PC_STW:
        case PC_STWU:
        case PC_STMW:
        case PC_PSQ_L:
        case PC_PSQ_LU:
        case PC_PSQ_LX:
        case PC_PSQ_LUX:
        case PC_PSQ_ST:
        case PC_PSQ_STU:
        case PC_PSQ_STX:
        case PC_PSQ_STUX:
            if (instruction->operandData.operands[2].kind == PCOp_MEMORY) {
                unsigned char operandFlags = instruction->operandData.operands[2].flags;
                switch (operandFlags) {
                    case 6:
                        if (instruction->operandData.operands[2].value.signed_value == 0)
                            sprintf(out, "r%d,LO(%.200s)(r%d)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    instruction->operandData.operands[1].value.reg);
                        else
                            sprintf(out, "r%d,LO(%.200s)+%d(r%d)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    instruction->operandData.operands[2].value.unsigned_value,
                                    instruction->operandData.operands[1].value.reg);
                        break;
                    default: {
                        int displacement;
                        if ((displacement = instruction->operandData.operands[2].value.signed_value) == 0)
                            sprintf(out, "r%d,%.200s(r%d)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    instruction->operandData.operands[1].value.reg);
                        else if (displacement > 0)
                            sprintf(out, "r%d,%.200s+%d(r%d)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    instruction->operandData.operands[2].value.unsigned_value,
                                    instruction->operandData.operands[1].value.reg);
                        else
                            sprintf(out, "r%d,%.200s-%d(r%d)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    -instruction->operandData.operands[2].value.unsigned_value,
                                    instruction->operandData.operands[1].value.reg);
                    } break;
                }
                switch (instruction->opcode) {
                    case PC_PSQ_L:
                    case PC_PSQ_LU:
                    case PC_PSQ_LX:
                    case PC_PSQ_LUX:
                    case PC_PSQ_ST:
                    case PC_PSQ_STU:
                    case PC_PSQ_STX:
                    case PC_PSQ_STUX:
                        sprintf(extraOperands, ",%d,%d", instruction->operandData.operands[3].value.unsigned_value,
                                instruction->operandData.operands[4].value.unsigned_value);
                        CPrep_AppendStringBounded(out, extraOperands, 300);
                        break;
                    default:
                        break;
                }
            } else {
                sprintf(out, "r%d,", instruction->operandData.operands[0].value.reg);
                format_operand((PCodeOperand *)&instruction->operandData.operands[2], out);
                sprintf(operandSuffix, "(r%d)", instruction->operandData.operands[1].value.reg);
                CPrep_AppendStringBounded(out, operandSuffix, 300);
            }
            break;
        case PC_LBZX:
        case PC_LBZUX:
        case PC_LHZX:
        case PC_LHZUX:
        case PC_LHAX:
        case PC_LHAUX:
        case PC_LHBRX:
        case PC_LWZX:
        case PC_LWZUX:
        case PC_LWBRX:
        case PC_STBX:
        case PC_STBUX:
        case PC_STHX:
        case PC_STHUX:
        case PC_STHBRX:
        case PC_STWX:
        case PC_STWUX:
        case PC_STWBRX:
        case PC_LWARX:
        case PC_LSWX:
        case PC_STSWX:
        case PC_STWCX:
        case PC_ECIWX:
        case PC_ECOWX:
            sprintf(out, "r%d,(r%d,r%d)", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_DCBF:
        case PC_DCBST:
        case PC_DCBT:
        case PC_DCBTST:
        case PC_DCBZ:
        case PC_DCBI:
        case PC_ICBI:
        case PC_DCBA:
        case PC_DCBZ_L:
            sprintf(out, "r%d,r%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_ADD:
        case PC_ADDC:
        case PC_ADDE:
        case PC_DIVW:
        case PC_DIVWU:
        case PC_MULHW:
        case PC_MULHWU:
        case PC_MULLW:
        case PC_SUBF:
        case PC_SUBFC:
        case PC_SUBFE:
        case PC_AND:
        case PC_OR:
        case PC_XOR:
        case PC_NAND:
        case PC_NOR:
        case PC_EQV:
        case PC_ANDC:
        case PC_ORC:
        case PC_SLW:
        case PC_SRW:
        case PC_SRAW:
            sprintf(out, "r%d,r%d,r%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_CMP:
        case PC_CMPL:
            sprintf(out, "cr%d,r%d,r%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_ADDI:
        case PC_ORI:
            if (instruction->operandData.operands[2].kind == PCOp_MEMORY) {
                unsigned char operandFlags = instruction->operandData.operands[2].flags;
                switch (operandFlags) {
                    case 6:
                        sprintf(out, "r%d,r%d,LO(%.200s)", instruction->operandData.operands[0].value.reg,
                                instruction->operandData.operands[1].value.reg,
                                COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name);
                        break;
                    default: {
                        int displacement;
                        if ((displacement = instruction->operandData.operands[2].value.signed_value) == 0)
                            sprintf(out, "r%d,r%d,%.200s", instruction->operandData.operands[0].value.reg,
                                    instruction->operandData.operands[1].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name);
                        else if (displacement > 0)
                            sprintf(out, "r%d,r%d,%.200s+%d", instruction->operandData.operands[0].value.reg,
                                    instruction->operandData.operands[1].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    instruction->operandData.operands[2].value.unsigned_value);
                        else
                            sprintf(out, "r%d,r%d,%.200s-%d", instruction->operandData.operands[0].value.reg,
                                    instruction->operandData.operands[1].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    -instruction->operandData.operands[2].value.unsigned_value);
                    } break;
                }
            } else {
                sprintf(out, "r%d,r%d,", instruction->operandData.operands[0].value.reg,
                        instruction->operandData.operands[1].value.reg);
                format_operand((PCodeOperand *)&instruction->operandData.operands[2], out);
            }
            break;
        case PC_ADDIS:
            if (instruction->operandData.operands[2].kind == PCOp_MEMORY) {
                unsigned char operandFlags = instruction->operandData.operands[2].flags;
                switch (operandFlags) {
                    case 8:
                        sprintf(out, "r%d,r%d,HA(%.200s)", instruction->operandData.operands[0].value.reg,
                                instruction->operandData.operands[1].value.reg,
                                COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name);
                        break;
                    case 7:
                        sprintf(out, "r%d,r%d,HI(%.200s)", instruction->operandData.operands[0].value.reg,
                                instruction->operandData.operands[1].value.reg,
                                COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name);
                        break;
                    default: {
                        int displacement;
                        if ((displacement = instruction->operandData.operands[2].value.signed_value) == 0)
                            sprintf(out, "r%d,r%d,%.200s", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    instruction->operandData.operands[1].value.reg);
                        else if (displacement > 0)
                            sprintf(out, "r%d,r%d,%.200s+%d", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    instruction->operandData.operands[2].value.unsigned_value,
                                    instruction->operandData.operands[1].value.reg);
                        else
                            sprintf(out, "r%d,r%d,%.200s-%d", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                    -instruction->operandData.operands[2].value.unsigned_value,
                                    instruction->operandData.operands[1].value.reg);
                    } break;
                }
            } else {
                sprintf(out, "r%d,r%d,", instruction->operandData.operands[0].value.reg,
                        instruction->operandData.operands[1].value.reg);
                format_operand((PCodeOperand *)&instruction->operandData.operands[2], out);
            }
            break;
        case PC_ADDIC:
        case PC_ADDICR:
        case PC_MULLI:
        case PC_SUBFIC:
        case PC_SRAWI:
            sprintf(out, "r%d,r%d,", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            format_operand((PCodeOperand *)&instruction->operandData.operands[2], out);
            break;
        case PC_CMPI:
        case PC_CMPLI:
            sprintf(out, "cr%d,r%d,", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            format_operand((PCodeOperand *)&instruction->operandData.operands[2], out);
            break;
        case PC_ANDI:
        case PC_ANDIS:
        case PC_ORIS:
        case PC_XORI:
        case PC_XORIS:
            sprintf(out, "r%d,r%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value);
            break;
        case PC_ADDME:
        case PC_ADDZE:
        case PC_NEG:
        case PC_SUBFME:
        case PC_SUBFZE:
        case PC_EXTSB:
        case PC_EXTSH:
        case PC_CNTLZW:
        case PC_MR:
        case PC_NOT:
            sprintf(out, "r%d,r%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_LI:
        case PC_LIS:
            if (instruction->operand_count == 2) {
                if (instruction->operandData.operands[1].kind == PCOp_MEMORY) {
                    unsigned char operandFlags = instruction->operandData.operands[1].flags;
                    switch (operandFlags) {
                        case 8:
                            sprintf(out, "r%d,HA(%.200s)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[1].object)->name);
                            break;
                        default:
                            if (instruction->operandData.operands[1].value.signed_value == 0)
                                sprintf(
                                    out, "r%d,%.200s", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[1].object)->name);
                            else if (instruction->operandData.operands[2].value.signed_value > 0)
                                sprintf(out, "r%d,%.200s+%d", instruction->operandData.operands[0].value.reg,
                                        COptimizer_GetFunctionObject(instruction->operandData.operands[1].object)->name,
                                        instruction->operandData.operands[1].value.unsigned_value);
                            else
                                sprintf(out, "r%d,%.200s-%d", instruction->operandData.operands[0].value.reg,
                                        COptimizer_GetFunctionObject(instruction->operandData.operands[1].object)->name,
                                        -instruction->operandData.operands[1].value.unsigned_value);
                            break;
                    }
                } else {
                    sprintf(out, "r%d,%d", instruction->operandData.operands[0].value.reg,
                            instruction->operandData.operands[1].value.unsigned_value);
                }
            } else {
                if (instruction->operandData.operands[2].kind == PCOp_MEMORY) {
                    unsigned char operandFlags = instruction->operandData.operands[2].flags;
                    switch (operandFlags) {
                        case 8:
                            sprintf(out, "r%d,HA(%.200s)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name);
                            break;
                        case 7:
                            sprintf(out, "r%d,HI(%.200s)", instruction->operandData.operands[0].value.reg,
                                    COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name);
                            break;
                        default: {
                            int secondOperand;
                            if ((secondOperand = instruction->operandData.operands[1].value.reg) == 0) {
                                {
                                    int displacement;
                                    if ((displacement = instruction->operandData.operands[2].value.signed_value) == 0)
                                        sprintf(
                                            out, "r%d,%.200s", instruction->operandData.operands[0].value.reg,
                                            COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)
                                                ->name);
                                    else if (displacement > 0)
                                        sprintf(
                                            out, "r%d,%.200s+%d", instruction->operandData.operands[0].value.reg,
                                            COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)
                                                ->name,
                                            instruction->operandData.operands[2].value.unsigned_value);
                                    else
                                        sprintf(
                                            out, "r%d,%.200s-%d", instruction->operandData.operands[0].value.reg,
                                            COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)
                                                ->name,
                                            -instruction->operandData.operands[2].value.unsigned_value);
                                }
                            } else {
                                {
                                    int displacement;
                                    if ((displacement = instruction->operandData.operands[2].value.signed_value) == 0)
                                        sprintf(
                                            out, "r%d,%.200s(r%d)", instruction->operandData.operands[0].value.reg,
                                            COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)
                                                ->name,
                                            secondOperand);
                                    else if (displacement > 0)
                                        sprintf(
                                            out, "r%d,%.200s+%d(r%d)", instruction->operandData.operands[0].value.reg,
                                            COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)
                                                ->name,
                                            instruction->operandData.operands[2].value.unsigned_value, secondOperand);
                                    else
                                        sprintf(
                                            out, "r%d,%.200s-%d(r%d)", instruction->operandData.operands[0].value.reg,
                                            COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)
                                                ->name,
                                            -instruction->operandData.operands[2].value.unsigned_value, secondOperand);
                                }
                            }
                        } break;
                    }
                } else {
                    sprintf(out, "r%d,r%d,%d", instruction->operandData.operands[0].value.reg,
                            instruction->operandData.operands[1].value.reg,
                            instruction->operandData.operands[2].value.unsigned_value);
                }
            }
            break;
        case PC_RLWINM:
        case PC_RLWIMI:
            sprintf(out, "r%d,r%d,%d,%d,%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value,
                    instruction->operandData.operands[3].value.unsigned_value,
                    instruction->operandData.operands[4].value.unsigned_value);
            break;
        case PC_RLWNM:
            sprintf(out, "r%d,r%d,r%d,%d,%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg,
                    instruction->operandData.operands[3].value.unsigned_value,
                    instruction->operandData.operands[4].value.unsigned_value);
            break;
        case PC_MTXER:
        case PC_MTCTR:
        case PC_MTLR:
        case PC_MFXER:
        case PC_MFCTR:
        case PC_MFLR:
        case PC_MFCR:
            sprintf(out, "r%d", instruction->operandData.operands[0].value.reg);
            break;
        case PC_MTCRF:
            sprintf(out, "%#x,r%d", instruction->operandData.operands[0].value.unsigned_value,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_MFFS:
            sprintf(out, "f%d", instruction->operandData.operands[0].value.reg);
            break;
        case PC_MTFSF:
            sprintf(out, "%#x,f%d", instruction->operandData.operands[0].value.unsigned_value,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_BLR:
        case PC_BCTR:
        case PC_BCTRL:
        case PC_BLRL:
        case PC_EIEIO:
        case PC_ISYNC:
        case PC_SYNC:
        case PC_NOP:
            *out = 0;
            break;
        case PC_LFS:
        case PC_LFSU:
        case PC_LFD:
        case PC_LFDU:
        case PC_STFS:
        case PC_STFSU:
        case PC_STFD:
        case PC_STFDU:
            if (instruction->operandData.operands[2].kind == PCOp_MEMORY) {
                if (instruction->operandData.operands[2].flags == 6) {
                    sprintf(out, "f%d,LO(%.200s)(r%d)", instruction->operandData.operands[0].value.reg,
                            COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                            instruction->operandData.operands[1].value.reg);
                } else {
                    int displacement;
                    if ((displacement = instruction->operandData.operands[2].value.signed_value) == 0) {
                        sprintf(out, "f%d,%.200s(r%d)", instruction->operandData.operands[0].value.reg,
                                COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                instruction->operandData.operands[1].value.reg);
                    } else if (displacement > 0) {
                        sprintf(out, "f%d,%.200s+%d(r%d)", instruction->operandData.operands[0].value.reg,
                                COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                instruction->operandData.operands[2].value.unsigned_value,
                                instruction->operandData.operands[1].value.reg);
                    } else {
                        sprintf(out, "f%d,%.200s-%d(r%d)", instruction->operandData.operands[0].value.reg,
                                COptimizer_GetFunctionObject(instruction->operandData.operands[2].object)->name,
                                -instruction->operandData.operands[2].value.unsigned_value,
                                instruction->operandData.operands[1].value.reg);
                    }
                }
            } else {
                sprintf(out, "f%d,", instruction->operandData.operands[0].value.reg);
                format_operand((PCodeOperand *)&instruction->operandData.operands[2], out);
                sprintf(addressSuffix, "(r%d)", instruction->operandData.operands[1].value.reg);
                CPrep_AppendStringBounded(out, addressSuffix, 300);
            }
            break;
        case PC_LFSX:
        case PC_LFSUX:
        case PC_LFDX:
        case PC_LFDUX:
        case PC_STFSX:
        case PC_STFSUX:
        case PC_STFDX:
        case PC_STFDUX:
        case PC_STFIWX:
            sprintf(out, "f%d,(r%d,r%d)", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_FMR:
        case PC_FABS:
        case PC_FNEG:
        case PC_FNABS:
        case PC_FRES:
        case PC_FRSQRTE:
        case PC_FRSP:
        case PC_FCTIW:
        case PC_FCTIWZ:
        case PC_PS_RES:
        case PC_PS_ABS:
        case PC_PS_NABS:
        case PC_PS_NEG:
        case PC_PS_MR:
        case PC_PS_RSQRTE:
            sprintf(out, "f%d,f%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_FADD:
        case PC_FADDS:
        case PC_FSUB:
        case PC_FSUBS:
        case PC_FMUL:
        case PC_FMULS:
        case PC_FDIV:
        case PC_FDIVS:
        case PC_PS_ADD:
        case PC_PS_SUB:
        case PC_PS_MUL:
        case PC_PS_DIV:
        case PC_PS_MERGE00:
        case PC_PS_MERGE01:
        case PC_PS_MERGE10:
        case PC_PS_MERGE11:
        case PC_PS_MULS0:
        case PC_PS_MULS1:
            sprintf(out, "f%d,f%d,f%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_FMADD:
        case PC_FMADDS:
        case PC_FMSUB:
        case PC_FMSUBS:
        case PC_FNMADD:
        case PC_FNMADDS:
        case PC_FNMSUB:
        case PC_FNMSUBS:
        case PC_FSEL:
        case PC_PS_MADD:
        case PC_PS_MSUB:
        case PC_PS_NMADD:
        case PC_PS_NMSUB:
        case PC_PS_SEL:
        case PC_PS_SUM0:
        case PC_PS_SUM1:
        case PC_PS_MADDS0:
        case PC_PS_MADDS1:
            sprintf(out, "f%d,f%d,f%d,f%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg,
                    instruction->operandData.operands[3].value.reg);
            break;
        case PC_FCMPU:
        case PC_FCMPO:
        case PC_PS_CMPU0:
        case PC_PS_CMPO0:
        case PC_PS_CMPU1:
        case PC_PS_CMPO1:
            sprintf(out, "cr%d,f%d,f%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_MTSPR:
            if (instruction->operandData.operands[0].kind == PCOp_IMMEDIATE)
                sprintf(out, "%d,r%d", instruction->operandData.operands[0].value.unsigned_value,
                        instruction->operandData.operands[1].value.reg);
            else
                sprintf(out, "%d,r%d", instruction->operandData.operands[0].value.reg,
                        instruction->operandData.operands[1].value.reg);
            break;
        case PC_MFSPR:
            if (instruction->operandData.operands[0].kind == PCOp_IMMEDIATE)
                sprintf(out, "r%d,%d", instruction->operandData.operands[0].value.reg,
                        instruction->operandData.operands[1].value.unsigned_value);
            else
                sprintf(out, "r%d,%d", instruction->operandData.operands[0].value.reg,
                        instruction->operandData.operands[1].value.reg);
            break;
        case PC_MTDCR:
            sprintf(out, "%d,r%d", instruction->operandData.operands[0].value.unsigned_value,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_MFDCR:
            sprintf(out, "r%d,%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.unsigned_value);
            break;
        case PC_LSWI:
        case PC_STSWI:
            sprintf(out, "r%d,r%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value);
            break;
        case PC_MCRFS:
            sprintf(out, "%d,%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.unsigned_value);
            break;
        case PC_MCRXR:
            sprintf(out, "%d", instruction->operandData.operands[0].value.reg);
            break;
        case PC_MFTB:
            sprintf(out, "r%d,%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.unsigned_value);
            break;
        case PC_MFSR:
        case PC_MTSR:
            sprintf(out, "r%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.unsigned_value);
            break;
        case PC_MTFSB0:
        case PC_MTFSB1:
            sprintf(out, "%d", instruction->operandData.operands[0].value.unsigned_value);
            break;
        case PC_MFSRIN:
        case PC_MTSRIN:
        case PC_MTFSFI:
        case PC_MFROM:
            sprintf(out, "r%d,r%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_FSQRT:
        case PC_FSQRTS:
            sprintf(out, "f%d,f%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_MTMSR:
        case PC_MFMSR:
        case PC_TLBIE:
        case PC_TLBLD:
        case PC_TLBLI:
            sprintf(out, "r%d", instruction->operandData.operands[0].value.reg);
            break;
        case PC_TW:
            sprintf(out, "%s,r%d,r%d", data_005621e0[instruction->operandData.operands[0].value.unsigned_value],
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_TWI:
            sprintf(out, "%s,r%d,0x%x", data_005621e0[instruction->operandData.operands[0].value.unsigned_value],
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value);
            break;
        case PC_OPWORD:
            *out = 0;
            format_operand((PCodeOperand *)&instruction->operandData.operands[0], out);
            break;
        case PC_CLCS:
            sprintf(out, "r%d,r%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_NABS:
        case PC_ABS:
        case PC_DOZI:
            sprintf(out, "r%d,r%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value);
            break;
        case PC_RLMI:
            sprintf(out, "r%d,r%d,r%d,%d,%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg,
                    instruction->operandData.operands[3].value.unsigned_value,
                    instruction->operandData.operands[4].value.unsigned_value);
            break;
        case PC_SLE:
        case PC_SLEQ:
        case PC_SLLQ:
        case PC_SLQ:
        case PC_SRAQ:
        case PC_SRE:
        case PC_SREA:
        case PC_SREQ:
        case PC_SRLQ:
        case PC_SRQ:
        case PC_MASKG:
        case PC_MASKIR:
        case PC_LSCBX:
        case PC_DIV:
        case PC_DIVS:
        case PC_DOZ:
        case PC_MUL:
        case PC_RRIB:
            sprintf(out, "r%d,r%d,r%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_SLIQ:
        case PC_SLLIQ:
        case PC_SRAIQ:
        case PC_SRIQ:
        case PC_SRLIQ:
            sprintf(out, "r%d,r%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value);
            break;
        case PC_DSTT:
        case PC_DSTSTT:
            sprintf(out, "r%d,r%d,STRM %d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value);
            break;
        case PC_DST:
        case PC_DSTST:
            sprintf(out, "r%d,r%d,STRM %d, %d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value,
                    instruction->operandData.operands[3].value.unsigned_value);
            break;
        case PC_DSS:
        case PC_DSSALL:
            sprintf(out, "STRM %d, %d", instruction->operandData.operands[0].value.unsigned_value,
                    instruction->operandData.operands[1].value.unsigned_value);
            break;
        case PC_LVEBX:
        case PC_LVEHX:
        case PC_LVEWX:
        case PC_LVSL:
        case PC_LVSR:
        case PC_LVX:
        case PC_LVXL:
        case PC_STVEBX:
        case PC_STVEHX:
        case PC_STVEWX:
        case PC_STVX:
        case PC_STVXL:
            sprintf(out, "vr%d,(r%d,r%d)", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_VADDCUW:
        case PC_VADDFP:
        case PC_VADDSBS:
        case PC_VADDSHS:
        case PC_VADDSWS:
        case PC_VADDUBM:
        case PC_VADDUBS:
        case PC_VADDUHM:
        case PC_VADDUHS:
        case PC_VADDUWM:
        case PC_VADDUWS:
        case PC_VAND:
        case PC_VANDC:
        case PC_VAVGSB:
        case PC_VAVGSH:
        case PC_VAVGSW:
        case PC_VAVGUB:
        case PC_VAVGUH:
        case PC_VAVGUW:
        case PC_VCMPBFP:
        case PC_VCMPEQFP:
        case PC_VCMPEQUB:
        case PC_VCMPEQUH:
        case PC_VCMPEQUW:
        case PC_VCMPGEFP:
        case PC_VCMPGTFP:
        case PC_VCMPGTSB:
        case PC_VCMPGTSH:
        case PC_VCMPGTSW:
        case PC_VCMPGTUB:
        case PC_VCMPGTUH:
        case PC_VCMPGTUW:
        case PC_VMAXFP:
        case PC_VMAXSB:
        case PC_VMAXSH:
        case PC_VMAXSW:
        case PC_VMAXUB:
        case PC_VMAXUH:
        case PC_VMAXUW:
        case PC_VMINFP:
        case PC_VMINSB:
        case PC_VMINSH:
        case PC_VMINSW:
        case PC_VMINUB:
        case PC_VMINUH:
        case PC_VMINUW:
        case PC_VMRGHB:
        case PC_VMRGHH:
        case PC_VMRGHW:
        case PC_VMRGLB:
        case PC_VMRGLH:
        case PC_VMRGLW:
        case PC_VMULESB:
        case PC_VMULESH:
        case PC_VMULEUB:
        case PC_VMULEUH:
        case PC_VMULOSB:
        case PC_VMULOSH:
        case PC_VMULOUB:
        case PC_VMULOUH:
        case PC_VNOR:
        case PC_VOR:
        case PC_VPKPX:
        case PC_VPKSHSS:
        case PC_VPKSHUS:
        case PC_VPKSWSS:
        case PC_VPKSWUS:
        case PC_VPKUHUM:
        case PC_VPKUHUS:
        case PC_VPKUWUM:
        case PC_VPKUWUS:
        case PC_VRLB:
        case PC_VRLH:
        case PC_VRLW:
        case PC_VSL:
        case PC_VSLB:
        case PC_VSLH:
        case PC_VSLO:
        case PC_VSLW:
        case PC_VSR:
        case PC_VSRAB:
        case PC_VSRAH:
        case PC_VSRAW:
        case PC_VSRB:
        case PC_VSRH:
        case PC_VSRO:
        case PC_VSRW:
        case PC_VSUBCUW:
        case PC_VSUBFP:
        case PC_VSUBSBS:
        case PC_VSUBSHS:
        case PC_VSUBSWS:
        case PC_VSUBUBM:
        case PC_VSUBUBS:
        case PC_VSUBUHM:
        case PC_VSUBUHS:
        case PC_VSUBUWM:
        case PC_VSUBUWS:
        case PC_VSUMSWS:
        case PC_VSUM2SWS:
        case PC_VSUM4SBS:
        case PC_VSUM4SHS:
        case PC_VSUM4UBS:
        case PC_VXOR:
            sprintf(out, "vr%d,vr%d,vr%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg);
            break;
        case PC_VCFSX:
        case PC_VCFUX:
        case PC_VCTSXS:
        case PC_VCTUXS:
        case PC_VSPLTB:
        case PC_VSPLTH:
        case PC_VSPLTW:
            sprintf(out, "vr%d,vr%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg,
                    instruction->operandData.operands[2].value.unsigned_value);
            break;
        case PC_VEXPTEFP:
        case PC_VLOGEFP:
        case PC_VREFP:
        case PC_VRFIM:
        case PC_VRFIN:
        case PC_VRFIP:
        case PC_VRFIZ:
        case PC_VRSQRTEFP:
        case PC_VUPKHPX:
        case PC_VUPKHSB:
        case PC_VUPKHSH:
        case PC_VUPKLPX:
        case PC_VUPKLSB:
        case PC_VUPKLSH:
        case PC_VMR:
        case PC_VMRP:
            sprintf(out, "vr%d,vr%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg);
            break;
        case PC_VSPLTISB:
        case PC_VSPLTISH:
        case PC_VSPLTISW:
            sprintf(out, "vr%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.unsigned_value);
            break;
        case PC_VMADDFP:
        case PC_VMHADDSHS:
        case PC_VMHRADDSHS:
        case PC_VMLADDUHM:
        case PC_VMSUMMBM:
        case PC_VMSUMSHM:
        case PC_VMSUMSHS:
        case PC_VMSUMUBM:
        case PC_VMSUMUHM:
        case PC_VMSUMUHS:
        case PC_VNMSUBFP:
        case PC_VPERM:
        case PC_VSEL:
            sprintf(out, "vr%d,vr%d,vr%d,vr%d", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg,
                    instruction->operandData.operands[3].value.reg);
            break;
        case PC_VSLDOI:
            sprintf(out, "vr%d,vr%d,vr%d,0x%x", instruction->operandData.operands[0].value.reg,
                    instruction->operandData.operands[1].value.reg, instruction->operandData.operands[2].value.reg,
                    instruction->operandData.operands[3].value.unsigned_value);
            break;
        case PC_MFVSCR:
        case PC_MTVSCR:
            sprintf(out, "vr%d", instruction->operandData.operands[0].value.reg);
            break;
        case PC_RFI:
        case PC_SC:
        case PC_TLBIA:
        case PC_TLBSYNC:
        case PC_TRAP:
        case PC_DSA:
        case PC_ESA:
            break;
        case PC_BTCTR:
        case PC_BFCTR:
        case PC_DCCCI:
        case PC_DCREAD:
        case PC_ICBT:
        case PC_ICCCI:
        case PC_ICREAD:
        case PC_RFCI:
        case PC_TLBRE:
        case PC_TLBSX:
        case PC_TLBWE:
        case PC_WRTEE:
        case PC_WRTEEI:
        default:
            CError_FATAL(1107);
            break;
    }
    if (instruction->flags & fIsConst)
        strcat(out, "; fIsConst");
    if (instruction->flags & fIsVolatile)
        strcat(out, "; fIsVolatile");
    if (instruction->flags & fSideEffects)
        strcat(out, "; fSideEffects");
    if (instruction->flags & fLink)
        strcat(out, "; fLink");
    if (instruction->flags & fAbsolute)
        strcat(out, "; fAbsolute");
    if (instruction->flags & fOverflow)
        strcat(out, "; fOverflow");
    if (instruction->flags & fCallerSPRelative)
        strcat(out, "; fCallerSPRelative");
    if (instruction->flags & fIsLive)
        strcat(out, "; fIsLive");
    if (instruction->flags & fIsPtrOp)
        strcat(out, "; fIsPtrOp");
}

static void PrintOp0(PCodeInstruction *p, char *out)
{
    unsigned char t = p->operandData.operands[0].kind;
    const char *sign;
    int *q;
    if (t == 5) {
        sprintf(out, "%.200s", COptimizer_GetFunctionObject(p->operandData.operands[0].object)->name);
    } else if (t != 6) {
        sign = p->operandData.operands[0].value.signed_value >= 0 ? "+" : "";
        sprintf(out, "*%s%ld", sign, p->operandData.operands[0].value.signed_value);
    } else {
        q = (int *)((int *)p->operandData.operands[0].value.signed_value)[1];
        if (q == NULL)
            sprintf(out, "B<unknown>");
        else
            sprintf(out, "B%ld", q[7]);
    }
}

void fn_004c4be0(void)
{
    return;
}

void fn_004c4bd0(const char *function_name, const char *stage)
{
    Explain_ListBlocks(stage);
}

void fn_004c4bc0(const char *format, int register_count)
{
    return;
}

void fn_004c4bb0(char *listing, char *filename)
{
}

void fn_004c4ba0(void)
{
    return;
}

void pclistdataflowanalysis(UInt32 *use, UInt32 *def, UInt32 *in, UInt32 *out, UInt32 size)
{
    formatdataflowset("use", use, size);
    formatdataflowset("def", def, size);
    formatdataflowset("in ", in, size);
    formatdataflowset("out", out, size);
}

static void pclistblock(PCodeBlock *block)
{
    PCodeInstruction *instr;
    PCodeBlockLink *link;

    fprintf(stdout, ":SRC_LINE=%ld:{%4.4x}::::::::::::::::::::::::::::::::::::::::LOOPWEIGHT=%ld\n", block->line,
            block->code_offset, block->execution_weight);
    fprintf(stdout, "B%ld: ", block->index);
    fprintf(stdout, "Successors = { ");
    for (link = block->successors; link; link = link->next)
        fprintf(stdout, "B%ld ", link);
    fprintf(stdout, "}  ");
    fprintf(stdout, "Predecessors = { ");
    for (link = block->predecessors; link; link = link->next)
        fprintf(stdout, "B%ld ", link);
    fprintf(stdout, "}  Labels = { ");
    fprintf(stdout, "L%ld ", block->labels);
    fprintf(stdout, "}\n\n");
    for (instr = block->instructions; instr; instr = instr->next)
        fprintf(stdout, "    %.8lX  %.8lX %4ld    %-7s%c %s\n", instr, block, block->line, "", ' ', "");
    fprintf(stdout, "............................................................\n");
}

static void pclistonoff(int flag)
{
    if (flag)
        fprintf(stdout, "On\n");
    else
        fprintf(stdout, "Off\n");
}

static void formatflags(char *buf, UInt32 flags)
{
    *buf = 0;
    if (flags & 1)
        strcat(buf, "fSpilled");
    if (flags & 2) {
        if (*buf)
            strcat(buf, "|");
        strcat(buf, "fPushed");
    }
    if (flags & 4) {
        if (*buf)
            strcat(buf, "|");
        strcat(buf, "fCoalesced");
    }
    if (flags & 8) {
        if (*buf)
            strcat(buf, "|");
        strcat(buf, "fCoalescedInto");
    }
    if (flags & 0x10) {
        if (*buf)
            strcat(buf, "|");
        strcat(buf, "fPairHigh");
    }
    if (flags & 0x20) {
        if (*buf)
            strcat(buf, "|");
        strcat(buf, "fPairLow");
    }
    if (!*buf)
        strcpy(buf, "no_flags");
}

/* ---- Explain instrumentation (not part of mwcceppc.exe), see compiler/Explain.h ---- */

int explain_active;
int explain_ir_level = 1;
FILE *explain_out;
static int explain_initialized;
static char *explain_names;

#define EXPLAIN_MAX_SLOTS 1024
static Object *explain_slots[EXPLAIN_MAX_SLOTS];
static int explain_slot_count;

/* The blocks that code generation started at a statement because the one before held over 100 instructions. */
#define EXPLAIN_MAX_CUTS 512
static PCodeBlock *explain_cuts[EXPLAIN_MAX_CUTS];
static int explain_cut_instructions[EXPLAIN_MAX_CUTS];
static int explain_cut_count;

static int Explain_NameMatches(const char *name)
{
    const char *p;
    const char *n;

    if (explain_names == NULL || name == NULL)
        return 0;
    if (explain_names[0] == '*' && explain_names[1] == 0)
        return 1;
    p = explain_names;
    while (*p) {
        n = name;
        while (*p && *p != ',' && *p == *n) {
            p++;
            n++;
        }
        if ((*p == 0 || *p == ',') && *n == 0)
            return 1;
        while (*p && *p != ',')
            p++;
        if (*p == ',')
            p++;
    }
    return 0;
}

/* The source line of the statement that generated each instruction, kept on the side (instruction -> line) so that
 * the compiler's own structures don't change. Filled while the statements are turned into instructions. */
static PCodeInstruction **explain_line_keys;
static long *explain_line_values;
static unsigned long explain_line_capacity;
static unsigned long explain_line_count;

static unsigned long Explain_LineSlot(PCodeInstruction *instr)
{
    unsigned long i;

    i = (((unsigned long)instr >> 3) * 2654435761UL) & (explain_line_capacity - 1);
    while (explain_line_keys[i] != NULL && explain_line_keys[i] != instr)
        i = (i + 1) & (explain_line_capacity - 1);
    return i;
}

static void Explain_ResetLines(void)
{
    free(explain_line_keys);
    free(explain_line_values);
    explain_line_keys = NULL;
    explain_line_values = NULL;
    explain_line_capacity = 0;
    explain_line_count = 0;
}

static long Explain_LineOf(PCodeInstruction *instr)
{
    unsigned long i;

    if (explain_line_capacity == 0)
        return 0;
    i = Explain_LineSlot(instr);
    return explain_line_keys[i] == instr ? explain_line_values[i] : 0;
}

/* The line for code outside this file (the what-if descriptions). */
long Explain_InstrLine(PCodeInstruction *instr)
{
    return Explain_LineOf(instr);
}

static int Explain_GrowLines(void)
{
    PCodeInstruction **keys;
    long *values;
    unsigned long capacity;
    unsigned long i;
    unsigned long slot;

    keys = explain_line_keys;
    values = explain_line_values;
    capacity = explain_line_capacity;
    explain_line_capacity = capacity != 0 ? capacity * 2 : 4096;
    explain_line_keys = (PCodeInstruction **)calloc(explain_line_capacity, sizeof(*explain_line_keys));
    explain_line_values = (long *)calloc(explain_line_capacity, sizeof(*explain_line_values));
    if (explain_line_keys == NULL || explain_line_values == NULL) {
        free(explain_line_keys);
        free(explain_line_values);
        explain_line_keys = keys;
        explain_line_values = values;
        explain_line_capacity = capacity;
        return 0;
    }
    for (i = 0; i < capacity; i++) {
        if (keys[i] != NULL) {
            slot = Explain_LineSlot(keys[i]);
            explain_line_keys[slot] = keys[i];
            explain_line_values[slot] = values[i];
        }
    }
    free(keys);
    free(values);
    return 1;
}

/* Give every instruction that has no line yet the line of the statement just generated (0 before the first). */
void Explain_TagStatement(long line)
{
    PCodeBlock *block;
    PCodeInstruction *instr;
    unsigned long slot;

    if (!explain_active)
        return;
    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        for (instr = block->instructions; instr != NULL; instr = instr->next) {
            if ((explain_line_count + 1) * 2 > explain_line_capacity && !Explain_GrowLines())
                return;
            slot = Explain_LineSlot(instr);
            if (explain_line_keys[slot] == NULL) {
                explain_line_keys[slot] = instr;
                explain_line_values[slot] = line;
                explain_line_count++;
            }
        }
    }
}

void Explain_BeginFunction(Object *function)
{
    char *value;

    if (!explain_initialized) {
        explain_initialized = 1;
        explain_names = getenv("MWCC_EXPLAIN");
        value = getenv("MWCC_EXPLAIN_IR");
        if (value != NULL && value[0] >= '0' && value[0] <= '9')
            explain_ir_level = value[0] - '0';
    }
    explain_active = 0;
    explain_slot_count = 0;
    explain_cut_count = 0;
    Explain_ResetLines();
    if (function != NULL && function->name != NULL && Explain_NameMatches(function->name->name)) {
        if (explain_out == NULL) {
            value = getenv("MWCC_EXPLAIN_OUT");
            explain_out = fopen(value != NULL ? value : "mwcc_explain.txt", "ab");
        }
        if (explain_out != NULL) {
            explain_active = 1;
            fprintf(explain_out, "\n##### FUNCTION %s\n", function->name->name);
        }
    }
    IroDump_SetOutput(explain_out, explain_active && explain_ir_level > 0);
    DumpIR_SetOutput(explain_out);
}

void Explain_EndFunction(void)
{
    if (explain_active) {
        fprintf(explain_out, "\n##### END\n");
        fflush(explain_out);
    }
    explain_active = 0;
    IroDump_SetOutput(explain_out, 0);
}

const char *Explain_ObjectName(Object *object)
{
    if (object == NULL)
        return "-";
    if (object->name == NULL)
        return "?";
    return object->name->name;
}

const char *Explain_ClassName(int reg_class)
{
    if (reg_class == 0)
        return "r";
    if (reg_class == 1)
        return "f";
    return "v";
}

/* After the late passes merge blocks, a successor or predecessor link can point to a block that is gone: print only
 * links to blocks still in the list. */
static void Explain_PrintLinks(const char *label, PCodeBlockLink *link)
{
    PCodeBlock *block;
    int count;

    fprintf(explain_out, " %s {", label);
    for (count = 0; link != NULL && count < 1000; link = link->next, count++) {
        for (block = gPCodeBlocks; block != NULL; block = block->next) {
            if (block == link->payload.block)
                break;
        }
        if (block != NULL)
            fprintf(explain_out, " B%ld", block->index);
        else
            fprintf(explain_out, " ?");
    }
    fprintf(explain_out, " }");
}

/* The original formatter follows a label operand to its block: check that the block is still in the list. */
static int Explain_LabelsValid(PCodeInstruction *instr)
{
    int i;
    PCodeBlock *block;
    PCodeLabel *label;

    for (i = 0; i < instr->operand_count; i++) {
        if (instr->operandData.operands[i].kind != PCOp_LABEL)
            continue;
        label = instr->operandData.operands[i].value.label;
        if (label == NULL)
            return 0;
        for (block = gPCodeBlocks; block != NULL; block = block->next) {
            if (block == label->target.block)
                break;
        }
        if (block == NULL)
            return 0;
    }
    return 1;
}

void Explain_BlockCut(void)
{
    if (explain_active && explain_cut_count < EXPLAIN_MAX_CUTS && gCurrentBlock->prev != NULL) {
        explain_cut_instructions[explain_cut_count] = gCurrentBlock->prev->instruction_count;
        explain_cuts[explain_cut_count++] = gCurrentBlock;
    }
}

const char *Explain_BlockLines(PCodeBlock *block)
{
    static char buffers[4][40];
    static int next;
    char *buffer = buffers[next++ & 3];
    PCodeInstruction *instr;
    long line, low = 0, high = 0;

    for (instr = block->instructions; instr != NULL; instr = instr->next) {
        line = Explain_InstrLine(instr);
        if (line > 0) {
            if (low == 0 || line < low)
                low = line;
            if (line > high)
                high = line;
        }
    }
    if (low == 0)
        sprintf(buffer, "no line");
    else if (low == high)
        sprintf(buffer, "line %ld", low);
    else
        sprintf(buffer, "lines %ld-%ld", low, high);
    return buffer;
}

static int Explain_IsCall(PCodeInstruction *instr)
{
    return instr->opcode == PC_BL || instr->opcode == PC_BCTRL || instr->opcode == PC_BLRL;
}

void Explain_BlockStarts(void)
{
    PCodeBlock *block;
    PCodeBlock *previous = NULL;
    PCodeInstruction *last;
    PCodeBlockLink *link;
    int i, predecessors;
    const char *why;
    char text[160];

    if (!explain_active)
        return;
    fprintf(explain_out, "\n=== BLOCKS AT CODE GENERATION ===\n");
    fprintf(explain_out, "Why each block starts, and its instructions before any optimization (a block is cut at a "
                         "statement once it holds over 100; blocks merge later only if together 100 or fewer)\n");
    for (block = gPCodeBlocks; block != NULL; previous = block, block = block->next) {
        predecessors = 0;
        for (link = block->predecessors; link != NULL; link = link->next)
            predecessors++;
        why = NULL;
        for (i = 0; i < explain_cut_count; i++) {
            if (explain_cuts[i] == block) {
                sprintf(text, "a statement start: the block before held %d instructions, over 100",
                        explain_cut_instructions[i]);
                why = text;
            }
        }
        last = previous != NULL ? previous->reverse_instructions : NULL;
        if (why != NULL) {
        } else if (previous == NULL) {
            why = "the function's entry";
        } else if (block->flags & 2) {
            why = "the epilogue";
        } else if (last != NULL && Explain_IsCall(last)) {
            why = "after a call (a call ends its block)";
        } else if (last != NULL && last->opcode == PC_B) {
            why = "after a jump";
        } else if (last != NULL && (last->flags & fIsBranch)) {
            why = "after a conditional branch";
        } else if (predecessors > 1) {
            why = "at a label that other blocks branch to (a loop head, the join after an if, a case)";
        } else {
            why = "at a label";
        }
        fprintf(explain_out, "B%ld: %s, %d instructions, %d predecessor%s: %s%s\n", (long)block->index,
                Explain_BlockLines(block), block->instruction_count, predecessors, predecessors == 1 ? "" : "s", why,
                predecessors > 1 && strncmp(why, "at a label", 10) != 0
                    ? ", and a label that other blocks branch to (a loop head, the join after an if, a case)"
                    : "");
    }
    fflush(explain_out);
}

void Explain_BlockMerge(const char *format, ...)
{
    if (!explain_active)
        return;
    vfprintf(explain_out, format, (char *)&format + sizeof(format));
    fputc('\n', explain_out);
    fflush(explain_out);
}

void Explain_ListBlocks(const char *stage)
{
    PCodeBlock *block;
    PCodeInstruction *instr;
    PCodeBlockLink *link;
    char buf[640];
    const char *mnemonic;
    int length;
    long line;

    if (!explain_active)
        return;
    fprintf(explain_out, "\n=== PCODE %s ===\n", stage);
    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        fprintf(explain_out, "B%ld: line %ld weight %ld", block->index, block->line, block->execution_weight);
        Explain_PrintLinks("succ", block->successors);
        Explain_PrintLinks("pred", block->predecessors);
        fprintf(explain_out, "\n");
        fflush(explain_out);
        for (instr = block->instructions; instr != NULL; instr = instr->next) {
            mnemonic = gPCodeOpcodeDescriptors[instr->opcode].mnemonic;
            length = strlen(mnemonic);
            if ((instr->flags & fRecordBit) && length > 0 && mnemonic[length - 1] != '.')
                fprintf(explain_out, "    %08lX  %s.%*s ", (unsigned long)instr, mnemonic, length < 8 ? 7 - length : 0,
                        "");
            else
                fprintf(explain_out, "    %08lX  %-8s ", (unsigned long)instr, mnemonic);
            buf[0] = 0;
            if (Explain_LabelsValid(instr))
                fn_004c4bf0(instr, buf);
            else
                strcpy(buf, "B<removed> (label of a block that a late pass removed)");
            line = Explain_LineOf(instr);
            if (line > 0)
                fprintf(explain_out, "%s ;@%ld\n", buf, line);
            else
                fprintf(explain_out, "%s\n", buf);
        }
    }
}

void Explain_CoalesceWindow(int reg_class, int first, int last)
{
    if (!explain_active)
        return;
    fprintf(explain_out, "\n=== COALESCE %s: copies between two virtual registers merge only inside %s%d..%s%d ===\n",
            Explain_ClassName(reg_class), Explain_ClassName(reg_class), first, Explain_ClassName(reg_class), last);
}

void Explain_Copy(PCodeInstruction *instr, int dest, int src, int dest_root, int src_root, const char *result)
{
    const char *p;

    if (!explain_active)
        return;
    p = "r";
    if (instr->operandData.operands[0].kind == PCOp_FPR)
        p = "f";
    else if (instr->operandData.operands[0].kind == PCOp_VR)
        p = "v";
    fprintf(explain_out, "  copy %08lX  %s%d <- %s%d (roots %s%d, %s%d): %s\n", (unsigned long)instr, p, dest, p, src,
            p, dest_root, p, src_root, result);
}

/* The spill costs that SpillCode_ComputeSpillCosts would add, computed on the side so the graph is not touched. */
static int *Explain_SpillCosts(int reg_class, int register_count)
{
    int *costs;
    PCodeBlock *block;
    PCodeInstruction *instruction;
    PCodeOperand *operand;
    int weight;
    int i;

    costs = (int *)calloc(register_count, sizeof(int));
    if (costs == NULL)
        return NULL;
    for (block = gPCodeBlocks; block != NULL; block = block->next) {
        weight = copts.optimizesize ? 1 : block->execution_weight;
        for (instruction = block->instructions; instruction != NULL; instruction = instruction->next) {
            operand = instruction->operandData.operands;
            for (i = 0; i < instruction->operand_count; i++, operand++) {
                if (operand->kind != reg_class || operand->value.reg >= register_count)
                    continue;
                if (((signed char)operand->flags & PCodeOperand_Use) != 0)
                    costs[operand->value.reg] += weight * 2;
                if (((signed char)operand->flags & PCodeOperand_Definition) != 0)
                    costs[operand->value.reg] += weight;
            }
        }
    }
    return costs;
}

/* spill_limit is gColoringRegisterCount: nodes numbered at or above it (spill temps) are never spill candidates. */
void Explain_DumpGraph(int reg_class, int register_count, int available, int spill_limit)
{
    int reg;
    int i;
    InterferenceNode *node;
    const char *p;
    int *costs;

    if (!explain_active)
        return;
    p = Explain_ClassName(reg_class);
    fprintf(explain_out, "\n=== INTERFERENCE %s: %d virtual registers, %d colours ===\n", p, register_count - 32,
            available);
    fprintf(explain_out, "  spill limit %s%d\n", p, spill_limit);
    costs = Explain_SpillCosts(reg_class, register_count);
    for (reg = 32; reg < register_count; reg++) {
        node = gInterferenceGraph[reg];
        if (node->flags & Interference_Coalesced) {
            fprintf(explain_out, "  %s%d coalesced into %s%d\n", p, reg, p, node->physical_register);
            continue;
        }
        if (node->neighbor_count == 0 && node->object == NULL) {
            /* never used in this class */
            continue;
        }
        fprintf(explain_out, "  %s%d [%s] degree %d cost %d", p, reg, Explain_ObjectName(node->object), node->degree,
                node->spill_cost + (costs != NULL ? costs[reg] : 0));
        if (node->physical_register != -1)
            fprintf(explain_out, " phys %d", node->physical_register);
        fprintf(explain_out, ":");
        for (i = 0; i < node->neighbor_count; i++)
            fprintf(explain_out, " %s%d", p, node->neighbors[i]);
        fprintf(explain_out, "\n");
    }
    free(costs);
}

void Explain_DumpStack(InterferenceNode *stack)
{
    if (!explain_active)
        return;
    fprintf(explain_out, "  colouring order (first coloured first):");
    while (stack != NULL) {
        fprintf(explain_out, " %d", stack->virtual_register);
        stack = stack->next;
    }
    fprintf(explain_out, "\n");
}

void Explain_SelectNode(int reg_class, InterferenceNode *node, unsigned int colors, int claimed)
{
    const char *p;
    int i;
    InterferenceNode *neighbor;
    int color;

    if (!explain_active)
        return;
    p = Explain_ClassName(reg_class);
    if (node == NULL) {
        const unsigned char *used = Registers_UsedPhysical(reg_class);

        fprintf(explain_out, "  colours, lowest first:");
        for (color = 0; color < 32; color++)
            if (colors & (1U << color))
                fprintf(explain_out, " %s%d", p, color);
        fprintf(explain_out, "\n  claim order:");
        for (color = 31; color >= (reg_class == 2 ? 20 : 14); color--)
            if (used[color] == 0)
                fprintf(explain_out, " %s%d", p, color);
        fprintf(explain_out, "\n");
        return;
    }
    fprintf(explain_out, "  %s%d [%s]: taken", p, node->virtual_register, Explain_ObjectName(node->object));
    for (i = 0; i < node->neighbor_count; i++) {
        neighbor = gInterferenceGraph[node->neighbors[i]];
        color = neighbor->physical_register;
        if (color != -1 && color < 32 && (colors & (1U << color))) {
            if (neighbor->virtual_register < 32)
                fprintf(explain_out, " %s%d", p, color);
            else
                fprintf(explain_out, " %s%d=%s%d", p, color, p, neighbor->virtual_register);
        }
    }
    if (node->flags & Interference_Spilled)
        fprintf(explain_out, " -> SPILL\n");
    else if (claimed)
        fprintf(explain_out, " -> %s%d (claimed, none free)\n", p, node->physical_register);
    else
        fprintf(explain_out, " -> %s%d\n", p, node->physical_register);
}

void Explain_DumpAssignments(int reg_class, int register_count)
{
    int reg;
    int color;
    InterferenceNode *node;
    const char *p;

    if (!explain_active)
        return;
    p = Explain_ClassName(reg_class);
    fprintf(explain_out, "  result:");
    for (reg = 32; reg < register_count; reg++) {
        node = gInterferenceGraph[reg];
        if (node->neighbor_count == 0 && node->object == NULL && !(node->flags & Interference_Coalesced))
            continue;
        if (node->flags & Interference_Spilled) {
            fprintf(explain_out, " %s%d=SPILLED", p, reg);
            continue;
        }
        color = node->physical_register;
        while (color >= 32) {
            color = gInterferenceGraph[color]->physical_register;
        }
        if (node->object != NULL)
            fprintf(explain_out, " %s%d[%s]=%s%d", p, reg, Explain_ObjectName(node->object), p, color);
        else
            fprintf(explain_out, " %s%d=%s%d", p, reg, p, color);
    }
    fprintf(explain_out, "\n");
}

void Explain_Slot(Object *object, int size, int alignment, int offset)
{
    if (!explain_active)
        return;
    fprintf(explain_out, "  slot %s size %d align %d -> locals+0x%X\n", Explain_ObjectName(object), size, alignment,
            offset);
    if (explain_slot_count < EXPLAIN_MAX_SLOTS)
        explain_slots[explain_slot_count++] = object;
}

/* What made each unnamed (@) object: an inlined function's variable, an optimizer temp or a spill slot. Kept for the
 * whole unit, because the inliner runs before the function's code generation (and, with -inline deferred, long
 * before); an @ name is unique in the unit, so nothing is ever removed. Only names (HashNameNodes, which live as long
 * as the unit) are kept, never the objects, which are freed per function. */
typedef struct ExplainOrigin {
    HashNameNode *object;
    HashNameNode *function; /* the inlined function, or the variable that a later web belongs to */
    HashNameNode *name;     /* the inlined function's parameter or local */
    const char *maker;      /* EXPLAIN_MADE: what made it */
    int kind;
    int reg;                /* EXPLAIN_SPILL: register class * 100000 + virtual register */
} ExplainOrigin;

enum { EXPLAIN_INLINE_LOCAL, EXPLAIN_INLINE_PARAM, EXPLAIN_INLINE_RESULT, EXPLAIN_MADE, EXPLAIN_SPILL };

static ExplainOrigin *explain_origins;
static unsigned long explain_origin_count;
static unsigned long explain_origin_capacity;
static int explain_origin_recording = -1;

static ExplainOrigin *Explain_NewOrigin(Object *object, int kind)
{
    ExplainOrigin *grown;
    ExplainOrigin *origin;
    unsigned long capacity;

    if (explain_origin_recording < 0)
        explain_origin_recording = getenv("MWCC_EXPLAIN") != NULL;
    if (!explain_origin_recording || object == NULL || object->name == NULL)
        return NULL;
    if (explain_origin_count == explain_origin_capacity) {
        capacity = explain_origin_capacity != 0 ? explain_origin_capacity * 2 : 256;
        grown = (ExplainOrigin *)realloc(explain_origins, capacity * sizeof(*grown));
        if (grown == NULL)
            return NULL;
        explain_origins = grown;
        explain_origin_capacity = capacity;
    }
    origin = &explain_origins[explain_origin_count++];
    origin->object = object->name;
    origin->function = NULL;
    origin->name = NULL;
    origin->maker = NULL;
    origin->kind = kind;
    origin->reg = 0;
    return origin;
}

void Explain_InlineVar(Object *object, Object *function, HashNameNode *name, int is_argument)
{
    ExplainOrigin *origin;

    origin = Explain_NewOrigin(object, is_argument == 2 ? EXPLAIN_INLINE_RESULT
                                       : is_argument ? EXPLAIN_INLINE_PARAM : EXPLAIN_INLINE_LOCAL);
    if (origin != NULL) {
        origin->function = function != NULL ? function->name : NULL;
        origin->name = name;
    }
}

void Explain_TempObject(Object *object, const char *maker, Object *variable)
{
    ExplainOrigin *origin;

    if ((origin = Explain_NewOrigin(object, EXPLAIN_MADE)) != NULL) {
        origin->maker = maker;
        origin->function = variable != NULL ? variable->name : NULL;
    }
}

void Explain_SpillObject(Object *object, int reg_class, int reg)
{
    ExplainOrigin *origin;

    if ((origin = Explain_NewOrigin(object, EXPLAIN_SPILL)) != NULL)
        origin->reg = reg_class * 100000 + reg;
}

static const ExplainOrigin *Explain_FindOriginByName(HashNameNode *name)
{
    unsigned long i;

    if (name == NULL)
        return NULL;
    for (i = explain_origin_count; i-- > 0;) {
        if (explain_origins[i].object == name)
            return &explain_origins[i];
    }
    return NULL;
}

static const ExplainOrigin *Explain_FindOrigin(Object *object)
{
    return object != NULL ? Explain_FindOriginByName(object->name) : NULL;
}

static void Explain_PrintOriginText(const ExplainOrigin *origin)
{
    const ExplainOrigin *of;
    const char *function;

    function = origin->function != NULL ? origin->function->name : "?";
    switch (origin->kind) {
        case EXPLAIN_INLINE_LOCAL:
        case EXPLAIN_INLINE_PARAM:
            fprintf(explain_out, "inlined %s's %s %s", function,
                    origin->kind == EXPLAIN_INLINE_PARAM ? "parameter" : "local",
                    origin->name != NULL ? origin->name->name : "?");
            break;
        case EXPLAIN_INLINE_RESULT:
            fprintf(explain_out, "inlined %s's result", function);
            break;
        case EXPLAIN_MADE:
            fprintf(explain_out, "%s", origin->maker);
            if (origin->function != NULL) {
                fprintf(explain_out, " %s", function);
                /* A later web of an unnamed variable: say what that one is (an inlined variable, never another
                 * made object, so this doesn't recurse further). */
                of = Explain_FindOriginByName(origin->function);
                if (of != NULL && of->kind != EXPLAIN_MADE) {
                    fprintf(explain_out, ", ");
                    Explain_PrintOriginText(of);
                }
            }
            break;
        case EXPLAIN_SPILL:
            fprintf(explain_out, "spill slot of %s%d", Explain_ClassName(origin->reg / 100000),
                    origin->reg % 100000);
            break;
    }
}

/* After an object's name, what made it, when the name doesn't say. */
static void Explain_PrintOrigin(Object *object)
{
    const ExplainOrigin *origin;

    if ((origin = Explain_FindOrigin(object)) != NULL) {
        fprintf(explain_out, " (");
        Explain_PrintOriginText(origin);
        fprintf(explain_out, ")");
    }
}

void Explain_FrameLayout(void)
{
    int i;
    unsigned int base;

    if (!explain_active)
        return;
    base = fn_004a9f90();
    fprintf(explain_out, "\n=== FRAME ===\n");
    fprintf(explain_out, "  frame size 0x%lX: linkage 0x%X, outgoing arguments 0x%X, locals 0x%lX, GPR saves %d, FPR saves %d\n",
            stack_frame_size, data_005880cc, outgoing_argument_size, gStackFrameSize, gGPRSaveSpan, gFPRSaveSpan);
    fprintf(explain_out, "  locals start at r1+0x%X\n", base);
    for (i = 0; i < explain_slot_count; i++) {
        fprintf(explain_out, "  0x%lX(r1) %s size %ld", base + explain_slots[i]->u.var.uid,
                Explain_ObjectName(explain_slots[i]), explain_slots[i]->type->size);
        Explain_PrintOrigin(explain_slots[i]);
        fprintf(explain_out, "\n");
    }
}

/* What made each @ object of this function so far (the inliner and the IR optimizer; spill slots come later, and only
 * the FRAME section shows them). */
static void Explain_ObjectOrigins(void)
{
    ObjectList *list;
    const ExplainOrigin *origin;

    fprintf(explain_out, "\n=== OBJECT ORIGINS ===\n");
    for (list = locals; list != NULL; list = list->next) {
        if ((origin = Explain_FindOrigin(list->object)) != NULL) {
            fprintf(explain_out, "  %s ", list->object->name->name);
            Explain_PrintOriginText(origin);
            fprintf(explain_out, "\n");
        }
    }
}

/* The virtual register of every parameter and named local, in the order of the compiler's lists: parameters in
 * declaration order, then the named locals in reverse declaration order. */
void Explain_RegisterNumbers(void)
{
    ObjectList *list;
    VarInfo *info;
    int pass;

    if (!explain_active)
        return;
    Explain_ObjectOrigins();
    fprintf(explain_out, "\n=== REGISTER NUMBERS ===\n");
    for (pass = 0; pass < 2; pass++) {
        for (list = pass == 0 ? arguments : locals; list != NULL; list = list->next) {
            if (list->object == NULL || list->object->name == NULL)
                continue;
            if (pass == 1 && CParser_IsNullOrAtOrDollarPrefixedName(list->object->name))
                continue;
            info = Registers_GetInfo(list->object);
            if (info == NULL || info->reg == 0 || info->used == 0 || info->noregister != 0)
                continue;
            fprintf(explain_out, "  %s %s%d %s\n", pass == 0 ? "param" : "local",
                    info->is_vector ? "v" : (info->is_fpr ? "f" : "r"), info->reg, Explain_ObjectName(list->object));
        }
    }
}
