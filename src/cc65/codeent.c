/*****************************************************************************/
/*                                                                           */
/*                                 codeent.c                                 */
/*                                                                           */
/*                            Code segment entry                             */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2001-2009, Ullrich von Bassewitz                                      */
/*                Roemerstrasse 52                                           */
/*                D-70794 Filderstadt                                        */
/* EMail:         uz@cc65.org                                                */
/*                                                                           */
/*                                                                           */
/* Altered for oocc by Jefferson J Hunt @ OOE, 2026.                         */
/*                                                                           */
/* This software is provided 'as-is', without any expressed or implied       */
/* warranty.  In no event will the authors be held liable for any damages    */
/* arising from the use of this software.                                    */
/*                                                                           */
/* Permission is granted to anyone to use this software for any purpose,     */
/* including commercial applications, and to alter it and redistribute it    */
/* freely, subject to the following restrictions:                            */
/*                                                                           */
/* 1. The origin of this software must not be misrepresented; you must not   */
/*    claim that you wrote the original software. If you use this software   */
/*    in a product, an acknowledgment in the product documentation would be  */
/*    appreciated but is not required.                                       */
/* 2. Altered source versions must be plainly marked as such, and must not   */
/*    be misrepresented as being the original software.                      */
/* 3. This notice may not be removed or altered from any source              */
/*    distribution.                                                          */
/*                                                                           */
/*****************************************************************************/



#include <errno.h>
#include <limits.h>
#include <stdlib.h>

/* common */
#include "chartype.h"
#include "check.h"
#include "debugflag.h"
#include "xmalloc.h"
#include "xsprintf.h"

/* cc65 */
#include "asmlabel.h"
#include "codeent.h"
#include "codelab.h"
#include "error.h"
#include "global.h"
#include "ident.h"
#include "opcodes.h"
#include "output.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Empty argument */
static char EmptyArg[] = "";



/*****************************************************************************/
/*                             Helper functions                              */
/*****************************************************************************/



static void FreeArg (char* Arg)
/* Free a code entry argument */
{
    if (Arg != EmptyArg) {
        xfree (Arg);
    }
}



static char* GetArgCopy (const char* Arg)
/* Create an argument copy for assignment */
{
    if (Arg && Arg[0] != '\0') {
        /* Create a copy */
        return xstrdup (Arg);
    } else {
        /* Use the empty argument string */
        return EmptyArg;
    }
}



static void FreeParsedArg (char* ArgBase)
/* Free a code entry parsed argument */
{
    if (ArgBase != 0 && ArgBase != EmptyArg) {
        xfree (ArgBase);
    }
}



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



int ParseOpcArgStr (const char* Arg, unsigned short* ArgInfo, struct StrBuf* Name, long* Offset)
/* Break the opcode argument string into a symbol name/label part plus an offset.
** Both parts are optional, but if there are any characters in the string that
** can't be parsed, it's an failure.
** The caller is responsible for managing the StrBuf.
** Return whether parsing succeeds or not.
*/
{
    unsigned short  Flags = 0;
    const char*     OffsetPart = 0;
    const char*     NameEnd = 0;
    int             Negative = 0;
    int             Parentheses = 0;
    unsigned long   NumVal = 0;
    long long       AccOffset = 0;

    if (ArgInfo != 0) {
        *ArgInfo = 0;
    }
    *Offset = 0;

    /* A numeric address is treated as an unnamed address with the numeric part as the offset */
    if (IsDigit (Arg[0]) || Arg[0] == '$') {
        /* A call to a numeric address */
        SB_Clear (Name);
        SB_Terminate (Name);
        OffsetPart = Arg;

    } else {

        const char* End;            /* Used for checking errors */

        /* <, >, ^ */
        if (Arg[0] == '<') {
            Flags |= AIF_LOBYTE;
        } else if (Arg[0] == '>') {
            Flags |= AIF_HIBYTE;
        } else if (Arg[0] == '^') {
            Flags |= AIF_BANKBYTE;
        }

        if ((Flags & (AIF_FAR)) != 0) {
            /* Skip this char */
            ++Arg;
        }

        /* Skip spaces */
        while (Arg[0] == ' ') {
            ++Arg;
        }

        /* Strip parentheses off if exist */
        if (Arg[0] == '(') {
            /* Skip this char */
            ++Arg;

            End = strchr (Arg, ')');
            if (End == 0 || End[1] != '\0') {
                /* Not closed at the end, bail out */
                *Offset = 0;
                if (ArgInfo != 0) {
                    *ArgInfo = Flags | AIF_FAILURE;
                }
                return 0;
            }

            /* Found */
            Parentheses = 1;

            /* Skip spaces */
            while (Arg[0] == ' ') {
                ++Arg;
            }
        }

        /* If the symbol name starts with an underline, it is an external symbol.
        ** If the symbol does not start with an underline, it may be a built-in
        ** symbol.
        */
        if (Arg[0] == '_') {
            Flags |= AIF_EXTERNAL;
        } else {
            Flags |= AIF_BUILTIN;
        }

        /* Rip off the offset if present. */
        OffsetPart = strchr (Arg, '+');
        if (OffsetPart == 0) {
            OffsetPart = strchr (Arg, '-');
        }

        if (OffsetPart != 0) {
            /* Get the real arg name */
            NameEnd = strchr (Arg, ' ');
            if (NameEnd == 0 || NameEnd > OffsetPart) {
                NameEnd = OffsetPart;
            }
            SB_CopyBuf (Name, Arg, NameEnd - Arg);
            SB_Terminate (Name);

        } else {
            /* No offset */
            if (Parentheses == 0) {
                SB_CopyStr (Name, Arg);
            } else {
                SB_CopyBuf (Name, Arg, End - Arg);
            }
            SB_Terminate (Name);
        }

        if ((Flags & AIF_EXTERNAL) == 0) {
            if (SB_GetLen (Name) > 0) {
                Flags |= AIF_HAS_NAME;

                /* See if the name is a local label */
                if (IsLocalLabelName (SB_GetConstBuf (Name))) {
                    Flags |= AIF_LOCAL;
                }
            }

        } else {
            if (SB_GetLen (Name) <= 0) {
                /* Invalid external name */
                Flags &= ~AIF_EXTERNAL;
                *Offset = 0;
                if (ArgInfo != 0) {
                    *ArgInfo = Flags | AIF_FAILURE;
                }
                return 0;
            }
            Flags |= AIF_HAS_NAME;
        }

        /* A byte size expression with no parentheses but an offset is not
        ** handled correctly for now, so just bail out in such cases.
        */
        if ((Flags & AIF_FAR) != 0  &&
            Parentheses == 0        &&
            OffsetPart != 0         &&
            OffsetPart[0] != '\0') {
            /* Bail out */
            *Offset = 0;
            if (ArgInfo != 0) {
                *ArgInfo = Flags | AIF_FAILURE;
            }
            return 0;
        }
    }

    /* Get the offset */
    while (OffsetPart != 0       &&
           OffsetPart[0] != '\0' &&
           OffsetPart[0] != ')') {

        char* End;              /* Used for checking errors */

        /* Skip spaces */
        while (OffsetPart[0] == ' ') {
            ++OffsetPart;
        }

        Negative = 0;
        if (OffsetPart[0] == '+') {
            ++OffsetPart;
        } else if (OffsetPart[0] == '-') {
            Negative = 1;
            ++OffsetPart;
        }

        /* Skip spaces */
        while (OffsetPart[0] == ' ') {
            ++OffsetPart;
        }

        /* Determine the base and convert the value. strtol/strtoul is not
        ** exactly what we want here, but it's cheap and may be replaced by
        ** something fancier later.
        */
        if (OffsetPart[0] == '$') {
            /* Base 16 hexedemical */
            NumVal = strtoul (OffsetPart+1, &End, 16);
        } else if (OffsetPart[0] != '%') {
            /* Base 10 decimal */
            NumVal = strtoul (OffsetPart, &End, 10);
        } else {
            /* Base 2 binary */
            NumVal = strtoul (OffsetPart+1, &End, 2);
        }

        /* Check if the conversion was successful */
        if (*End != '\0' && *End != ' ' && *End != '+' && *End != '-' && *End != ')') {
            /* Could not convert */
            *Offset = 0;
            if (ArgInfo != 0) {
                *ArgInfo = Flags | AIF_FAILURE;
            }
            return 0;
        }

        /* Check for out of range result */
        if (NumVal == ULONG_MAX && errno == ERANGE) {
            /* Could not convert */
            *Offset = 0;
            if (ArgInfo != 0) {
                *ArgInfo = Flags | AIF_FAILURE;
            }
            return 0;
        }

        /* This argument does have an offset */
        Flags |= AIF_HAS_OFFSET;

        if (Negative) {
            AccOffset -= (long long)NumVal;
        } else {
            AccOffset += (long long)NumVal;
        }

        /* See if there are more */
        Arg = OffsetPart;
        OffsetPart = strchr (Arg, '+');
        if (OffsetPart == 0) {
            OffsetPart = strchr (Arg, '-');
        }
    }

    if (AccOffset > LONG_MAX || AccOffset < LONG_MIN) {
        /* Could not convert */
        *Offset = 0;
        if (ArgInfo != 0) {
            *ArgInfo = Flags | AIF_FAILURE;
        }
        return 0;
    }
    *Offset = (long)AccOffset;
    if (ArgInfo != 0) {
        *ArgInfo = Flags & ~AIF_FAILURE;
    }

    return 1;
}



const char* MakeHexArg (unsigned Num)
/* Convert Num into a string in the form $XY, suitable for passing it as an
** argument to NewCodeEntry, and return a pointer to the string.
** BEWARE: The function returns a pointer to a static buffer, so the value is
** gone if you call it twice (and apart from that it's not thread and signal
** safe).
*/
{
    static char Buf[16];
    xsprintf (Buf, sizeof (Buf), "$%02X", (unsigned char) Num);
    return Buf;
}



void PreparseArg (CodeEntry* E)
/* Parse the argument string and memorize the result for the code entry */
{
    StrBuf B = AUTO_STRBUF_INITIALIZER;

    /* Parse the argument string */
    if (ParseOpcArgStr (E->Arg, &E->ArgInfo, &B, &E->ArgOff)) {
        E->ArgBase = SB_GetBuf (&B);

        if ((E->ArgInfo & (AIF_HAS_NAME | AIF_HAS_OFFSET)) == AIF_HAS_OFFSET) {
            E->Flags |= CEF_NUMARG;

            /* Use the new numerical value */
            E->Num = E->ArgOff;
        }

    } else {
        /* Parsing fails. Issue an error/warning so that this could be spotted and fixed. */
        E->ArgBase = EmptyArg;
        SB_Done (&B);
        if (Debug) {
            Warning ("Parsing argument \"%s\" failed!", E->Arg);
        }
    }
}



CodeEntry* NewCodeEntry (opc_t OPC, am_t AM, const char* Arg,
                         CodeLabel* JumpTo, LineInfo* LI)
/* Create a new code entry, initialize and return it */
{
    /* Get the opcode description */
    const OPCDesc* D = GetOPCDesc (OPC);

    /* Allocate memory */
    CodeEntry* E = xmalloc (sizeof (CodeEntry));

    /* Initialize the fields */
    E->OPC      = D->OPC;
    E->AM       = AM;
    E->Size     = GetInsnSize (E->OPC, E->AM);
    E->Arg      = GetArgCopy (Arg);
    E->Flags    = 0;
    E->Info     = D->Info;
    E->ArgInfo  = 0;
    E->JumpTo   = JumpTo;
    E->LI       = UseLineInfo (LI);

    /* Parse the argument string if it's given */
    if (Arg == 0 || Arg[0] == '\0') {
        E->ArgBase = EmptyArg;
    } else {
        PreparseArg (E);
    }

    InitCollection (&E->Labels);

    /* If we have a label given, add this entry to the label */
    if (JumpTo) {
        CollAppend (&JumpTo->JumpFrom, E);
    }

    /* Return the initialized struct */
    return E;
}



void FreeCodeEntry (CodeEntry* E)
/* Free the given code entry */
{
    /* Free the argument base string if we have one */
    FreeParsedArg (E->ArgBase);

    /* Free the string argument if we have one */
    FreeArg (E->Arg);

    /* Cleanup the collection */
    DoneCollection (&E->Labels);

    /* Release the line info */
    ReleaseLineInfo (E->LI);

    /* Free the entry */
    xfree (E);
}



void CE_ReplaceOPC (CodeEntry* E, opc_t OPC)
/* Replace the opcode of the instruction. This will also replace related info,
** Info and Size, but it will NOT update any arguments or labels.
*/
{
    /* Get the opcode descriptor */
    const OPCDesc* D = GetOPCDesc (OPC);

    /* Replace the opcode */
    E->OPC  = OPC;
    E->Info = D->Info;
    E->Size = GetInsnSize (E->OPC, E->AM);
}



int CodeEntriesAreEqual (const CodeEntry* E1, const CodeEntry* E2)
/* Check if both code entries are equal */
{
    return (E1->OPC == E2->OPC && E1->AM == E2->AM && strcmp (E1->Arg, E2->Arg) == 0);
}



void CE_AttachLabel (CodeEntry* E, CodeLabel* L)
/* Attach the label to the entry */
{
    /* Add it to the entries label list */
    CollAppend (&E->Labels, L);

    /* Tell the label about it's owner */
    L->Owner = E;
}



void CE_ClearJumpTo (CodeEntry* E)
/* Clear the JumpTo entry and the argument (which contained the name of the
** label). Note: The function will not clear the backpointer from the label,
** so use it with care.
*/
{
    /* Clear the JumpTo entry */
    E->JumpTo = 0;

    /* Clear the argument */
    CE_SetArg (E, 0);
}



void CE_MoveLabel (CodeLabel* L, CodeEntry* E)
/* Move the code label L from it's former owner to the code entry E. */
{
    /* Delete the label from the owner */
    CollDeleteItem (&L->Owner->Labels, L);

    /* Set the new owner */
    CollAppend (&E->Labels, L);
    L->Owner = E;
}



void CE_SetArg (CodeEntry* E, const char* Arg)
/* Replace the whole argument by the new one. */
{
    /* Free the old parsed argument base */
    FreeParsedArg (E->ArgBase);

    /* Free the old argument */
    FreeArg (E->Arg);

    /* Assign the new one */
    E->Arg = GetArgCopy (Arg);

    /* Parse the new argument string */
    PreparseArg (E);
}



void CE_SetArgBaseAndOff (CodeEntry* E, const char* ArgBase, long ArgOff)
/* Replace the new argument base and offset. Argument base is always applied.
** Argument offset is applied if and only if E has the AIF_HAS_OFFSET flag set.
*/
{
    if (ArgBase != 0 && ArgBase[0] != '\0') {

        /* The argument base is not blank */
        char Buf[IDENTSIZE + 16];
        char* Str = Buf;
        size_t Len = strlen (ArgBase) + 16;
        if (Len >= sizeof (Buf)) {
            Str = xmalloc (Len);
        }

        if ((E->ArgInfo & AIF_FAR) == 0) {
            if (CE_HasArgOffset (E)) {
                sprintf (Str, "%s%+ld", ArgBase, ArgOff);
            } else {
                sprintf (Str, "%s", ArgBase);
            }
            CE_SetArg (E, Str);
        } else {
            /* A byte expression */
            const char* Expr = "";
            if ((E->ArgInfo & AIF_FAR) == AIF_LOBYTE) {
                Expr = "<";
            } else if ((E->ArgInfo & AIF_FAR) == AIF_HIBYTE) {
                Expr = ">";
            } else if ((E->ArgInfo & AIF_FAR) == AIF_BANKBYTE) {
                Expr = "^";
            } else {
                Internal ("Invalid byte size flag in CE_SetArgBaseAndOff");
            }

            if (CE_HasArgOffset (E)) {
                sprintf (Str, "%s(%s%+ld)", Expr, ArgBase, ArgOff);
            } else {
                sprintf (Str, "%s(%s)", Expr, ArgBase);
            }
        }

        CE_SetArg (E, Str);

        if (Str != Buf) {
            xfree (Str);
        }

    } else {
        /* The argument has no base */
        if ((E->ArgInfo & AIF_HAS_OFFSET) != 0) {
            /* This is a numeric argument */
            E->Flags |= CEF_NUMARG;
            CE_SetNumArg (E, ArgOff);
        } else {
            /* Empty argument */
            CE_SetArg (E, EmptyArg);
        }
    }
}



void CE_SetArgBase (CodeEntry* E, const char* ArgBase)
/* Replace the argument base by the new one.
** The entry must have an existing base.
*/
{
    /* Check that the entry has a base name */
    CHECK (CE_HasArgBase (E));

    CE_SetArgBaseAndOff (E, ArgBase, E->ArgOff);
}



void CE_SetArgOffset (CodeEntry* E, long ArgOff)
/* Replace the argument offset by the new one */
{
    CE_SetArgBaseAndOff (E, E->ArgBase, ArgOff);
}



void CE_SetNumArg (CodeEntry* E, long Num)
/* Set a new numeric argument for the given code entry that must already
** have a numeric argument.
*/
{
    char Buf[16];

    /* Check that the entry has a numerical argument */
    CHECK (CE_HasNumArg (E));

    /* Make the new argument string */
    if (E->Size == 2) {
        Num &= 0xFF;
        xsprintf (Buf, sizeof (Buf), "$%02X", (unsigned) Num);
    } else if (E->Size == 3 || E->Size == 5) {
        Num &= 0xFFFF;
        xsprintf (Buf, sizeof (Buf), "$%04X", (unsigned) Num);
    } else {
        Internal ("Invalid instruction size in CE_SetNumArg");
    }

    /* Replace the whole argument by the new one */
    CE_SetArg (E, Buf);
}



int CE_IsArgStrParsed (const CodeEntry* E)
/* Return true if the argument of E was successfully parsed last time */
{
    return (E->ArgInfo & AIF_FAILURE) == 0;
}



int CE_HasArgBase (const CodeEntry* E)
/* Return true if the argument of E has a non-blank base name */
{
    return (E->ArgInfo & AIF_HAS_NAME) != 0 && E->ArgBase[0] != '\0';
}



int CE_HasArgOffset (const CodeEntry* E)
/* Return true if the argument of E has a non-zero offset */
{
    return (E->ArgInfo & AIF_HAS_OFFSET) != 0 && E->ArgOff != 0;
}



int CE_IsConstImm (const CodeEntry* E)
/* Return true if the argument of E is a constant immediate value */
{
    return (E->AM == AM65_IMM && CE_HasNumArg (E));
}



int CE_IsKnownImm (const CodeEntry* E, unsigned long Num)
/* Return true if the argument of E is a constant immediate value that is
** equal to Num.
*/
{
    return (E->AM == AM65_IMM && CE_HasNumArg (E) && E->Num == Num);
}



void CE_Output (const CodeEntry* E)
/* Output the code entry to the output file */
{
    const OPCDesc* D;
    unsigned Chars;
    int Space;
    const char* Target;

    /* If we have a label, print that */
    unsigned LabelCount = CollCount (&E->Labels);
    unsigned I;
    for (I = 0; I < LabelCount; ++I) {
        CL_Output (CollConstAt (&E->Labels, I));
    }

    /* Get the opcode description */
    D = GetOPCDesc (E->OPC);

    /* Print the mnemonic */
    Chars = WriteOutput ("\t%s", D->Mnemo);

    /* Space to leave before the operand */
    Space = 9 - Chars;

    /* Print the operand */
    switch (E->AM) {

        case AM65_IMP:
            /* implicit */
            break;

        case AM65_ACC:
            /* accumulator */
            Chars += WriteOutput ("%*sa", Space, "");
            break;

        case AM65_IMM:
            /* immidiate */
            Chars += WriteOutput ("%*s#%s", Space, "", E->Arg);
            break;

        case AM65_ZP:
        case AM65_ABS:
            /* zeropage and absolute */
            Chars += WriteOutput ("%*s%s", Space, "", E->Arg);
            break;

        case AM65_ZPX:
        case AM65_ABSX:
            /* zeropage,X and absolute,X */
            Chars += WriteOutput ("%*s%s,x", Space, "", E->Arg);
            break;

        case AM65_ABSY:
            /* absolute,Y */
            Chars += WriteOutput ("%*s%s,y", Space, "", E->Arg);
            break;

        case AM65_ZPX_IND:
            /* (zeropage,x) */
            Chars += WriteOutput ("%*s(%s,x)", Space, "", E->Arg);
            break;

        case AM65_ZP_INDY:
            /* (zeropage),y */
            Chars += WriteOutput ("%*s(%s),y", Space, "", E->Arg);
            break;

        case AM65_ZP_IND:
            /* (zeropage) */
            Chars += WriteOutput ("%*s(%s)", Space, "", E->Arg);
            break;

        case AM65_BRA:
            /* branch */
            Target = E->JumpTo? E->JumpTo->Name : E->Arg;
            Chars += WriteOutput ("%*s%s", Space, "", Target);
            break;

        /* 65816 native (oocc) */
        case AM65_SR:
            Chars += WriteOutput ("%*s%s,s", Space, "", E->Arg);
            break;

        case AM65_SR_INDY:
            Chars += WriteOutput ("%*s(%s,s),y", Space, "", E->Arg);
            break;

        case AM65_ZP_INDL:
            Chars += WriteOutput ("%*s[%s]", Space, "", E->Arg);
            break;

        case AM65_ZP_INDLY:
            Chars += WriteOutput ("%*s[%s],y", Space, "", E->Arg);
            break;

        case AM65_ABSL:
            Chars += WriteOutput ("%*sf:%s", Space, "", E->Arg);
            break;

        case AM65_ABSLX:
            Chars += WriteOutput ("%*sf:%s,x", Space, "", E->Arg);
            break;

        default:
            Internal ("Invalid addressing mode");

    }

    /* Print the size if requested by the debugging flag. oocc: cc65's 6502
    ** register use and contents went with the 6502 back end
    ** (plans/clean-fork.md, unit 3)
    */
    if (Debug) {
        WriteOutput ("%*s; SIZE: %u", (int)(30-Chars), "", E->Size);
    }

    /* Terminate the line */
    WriteOutput ("\n");
}
