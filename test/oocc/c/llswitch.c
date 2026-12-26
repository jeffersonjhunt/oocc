/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#123, design revision 3's T5: switches on long long whose cases differ only in their high words
** (0x100000000, 0x200000000, -0x100000000, LLONG_MIN and 1, 0), and on unsigned long long with a case at
** 0xFFFFFFFF00000000 beside 0 and 0xFFFFFFFF. A case value narrowed anywhere on its way (CaseVal, LabelCtrl.Value,
** GetIntegerTypeMin and Max, InsertCaseValue, the code generator's prefix) is taken as another case's, a
** duplicate, or out of range, and dropped. CC65.816 compiles this file on OODOS too (test/oodos/cc.sh).
** expect: 42 */

#include <limits.h>

typedef long long ll;
typedef unsigned long long ull;

static int s (ll v)
{
    switch (v) {
        case 0:                         return 1;
        case 1:                         return 2;
        case 0x100000000LL:             return 3;
        case 0x200000000LL:             return 4;
        case -0x100000000LL:            return 5;
        case LLONG_MIN:                 return 6;
        case 0x100000001LL:             return 7;
        case -1:                        return 8;
        default:                        return 9;
    }
}

static int u (ull v)
{
    switch (v) {
        case 0:                         return 1;
        case 0xFFFFFFFFULL:             return 2;
        case 0xFFFFFFFF00000000ULL:     return 3;
        case 0xFFFFFFFFFFFFFFFFULL:     return 4;
        default:                        return 5;
    }
}

static const ll sv[] = { 0, 1, 0x100000000LL, 0x200000000LL, -0x100000000LL, LLONG_MIN, 0x100000001LL, -1,
                         0x300000000LL, 2, LLONG_MAX, -0x200000000LL };
static const int se[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 9, 9 };
static const ull uv[] = { 0, 0xFFFFFFFFULL, 0xFFFFFFFF00000000ULL, 0xFFFFFFFFFFFFFFFFULL, 0x100000000ULL,
                          0xFFFFFFFEULL, 0xFFFFFFFE00000000ULL };
static const int ue[] = { 1, 2, 3, 4, 5, 5, 5 };

int main (void)
{
    unsigned i;
    for (i = 0; i < sizeof (sv) / sizeof (sv[0]); ++i) {
        if (s (sv[i]) != se[i]) {
            return 1 + (int) i;
        }
    }
    for (i = 0; i < sizeof (uv) / sizeof (uv[0]); ++i) {
        if (u (uv[i]) != ue[i]) {
            return 20 + (int) i;
        }
    }
    return 42;
}
