/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#293: a -muldiv program on a chipset without the NorthBridge's
** multiply and divide unit (revision 6 or before) stops here, from the
** start-up check's constructor (libsrc/muldiv/mdstart.s), before main(): the
** message on stderr, as the target's system layer writes it (run816's
** mailbox, the OO-2's monitor, OODOS's console), and exit status 1. Nothing
** else has run (the constructor is the first), so nothing needs flushing.
*/

#include "oocc_sys.h"

static const char Message[] =
    "this program needs the NorthBridge multiplier: chipset revision 7 or later\n";

void _oocc_muldiv_fail (void)
{
    _oocc_write (2, Message, sizeof (Message) - 1);
    _oocc_exit (1);
}
