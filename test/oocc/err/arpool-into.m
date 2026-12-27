/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#248: a jump into an @autoreleasepool block is refused, one error on each line marked ERR (a goto forward,
** found at its label, a goto back, a case label and a default label of a switch outside the block), since it would
** reach code whose pool was never pushed; an @autoreleasepool with no block after it, too. A goto out of a block, or
** within one, and a switch inside one, give no message. */

int f (int x)
{
    int y = 0;

    if (x < 0) {
        goto later;
    }
    @autoreleasepool {
        y = 1;
later:                                                  /* ERR */
        y = 2;
    }
    @autoreleasepool {
        y = 3;
early:
        y = 4;
    }
    if (x > 9) {
        goto early;                                     /* ERR */
    }
    switch (x) {
        case 1:
            y = 5;
            @autoreleasepool {
                case 2:                                 /* ERR */
                    y = 6;
                default:                                /* ERR */
                    y = 7;
            }
    }
    @autoreleasepool {
        switch (x) {
            case 3:
                y = 8;
                goto within;
            default:
                goto out;
        }
within:
        y = 9;
    }
out:
    @autoreleasepool y = 10;                            /* ERR */
    return y;
}
