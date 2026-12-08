/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, H1 (plans/rvalue-addr.md): a "?:" used as an address by the operator above it, in an expression statement
** or a for clause. Such a statement was parsed with its value unused, and that was passed down through *, ->, [],
** ++, -- and an assignment's left side to the "?:", which then left its arms unloaded: the store went through
** whatever the primary held (UPSTREAM-BUGS.md). Each form is checked in a statement, in a for clause's first and
** third parts, nested in another "?:" (in parentheses and as the arm of one that is the whole statement), with a
** comma, with a post-increment in an arm, and through a pointer member of a struct rvalue (one carried as a basic
** type, one by its address). A wrong one prints its line; all right: 42.
** Seen to fail against the compiler before the fix (main 884e97770), both models, plain and -O: each store in a
** statement or a for clause went elsewhere; the one used as a value passed.
** expect: 42 */

#include <stdio.h>

struct pt { int x; int y; };
struct sp { int* p; };                  /* carried as a basic type */
struct sq { int* p; struct pt* self; long pad; };      /* carried by its address */

static volatile int one = 1, zero = 0;
static int a, b, c, arr1[3], arr2[3];
static struct pt p1, p2;
static int bad;

static void chk(long got, long want, int line)
{
    if (got != want) {
        printf("line %d: %ld, expected %ld\n", line, got, want);
        bad = 1;
    }
}

static void clear(void)
{
    a = b = c = 0;
    arr1[0] = arr1[1] = arr1[2] = arr2[0] = arr2[1] = arr2[2] = 0;
    p1.x = p1.y = p2.x = p2.y = 0;
}

static struct sp fsp(int* p) { struct sp s; s.p = p; return s; }

int main(void)
{
    int i, r;
    int *pa = arr1, *pb = arr2;
    struct sp sp1, sp2;
    struct sq sq1, sq2;

    /* In a statement of its own */
    clear(); *(one ? &a : &b) = 5; chk(a, 5, __LINE__); chk(b, 0, __LINE__);
    clear(); *(zero ? &a : &b) = 6; chk(a, 0, __LINE__); chk(b, 6, __LINE__);
    clear(); (one ? &p1 : &p2)->y = 9; chk(p1.y, 9, __LINE__); chk(p2.y, 0, __LINE__);
    clear(); (zero ? &p1 : &p2)->x = 8; chk(p2.x, 8, __LINE__); chk(p1.x, 0, __LINE__);
    clear(); (one ? pa : pb)[1] = 7; chk(arr1[1], 7, __LINE__); chk(arr2[1], 0, __LINE__);
    clear(); (zero ? pa : pb)[2] = 4; chk(arr2[2], 4, __LINE__); chk(arr1[2], 0, __LINE__);
    clear(); ++*(one ? &a : &b); chk(a, 1, __LINE__); chk(b, 0, __LINE__);
    clear(); --*(zero ? &a : &b); chk(b, -1, __LINE__); chk(a, 0, __LINE__);
    clear(); (*(one ? &a : &b))++; chk(a, 1, __LINE__); chk(b, 0, __LINE__);
    clear(); *(one ? &a : &b) += 3; chk(a, 3, __LINE__); chk(b, 0, __LINE__);
    clear(); *(zero ? &a : &b) |= 12; chk(b, 12, __LINE__); chk(a, 0, __LINE__);

    /* In a for clause, the first and the third */
    clear();
    for (*(one ? &a : &b) = 10, i = 0; i < 3; *(one ? &a : &b) += 1, ++i) {
    }
    chk(a, 13, __LINE__); chk(b, 0, __LINE__);
    clear();
    for (i = 0; i < 4; ++*(zero ? &a : &b)) {
        ++i;
    }
    chk(b, 4, __LINE__); chk(a, 0, __LINE__);
    clear();
    i = 0;
    for ((zero ? &p1 : &p2)->y = 1; p2.y < 50 && ++i < 10; (one ? pb : pa)[0] = p2.y) {
        p2.y *= 3;
    }
    chk(p2.y, 81, __LINE__); chk(arr2[0], 81, __LINE__); chk(p1.y, 0, __LINE__); chk(arr1[0], 0, __LINE__);

    /* Nested in another "?:" */
    clear(); *(one ? (zero ? &b : &a) : &c) = 4; chk(a, 4, __LINE__); chk(b + c, 0, __LINE__);
    clear(); *(zero ? &c : (one ? &b : &a)) = 3; chk(b, 3, __LINE__); chk(a + c, 0, __LINE__);
    clear(); one ? (*(zero ? &b : &a) = 6) : 0; chk(a, 6, __LINE__); chk(b, 0, __LINE__);
    clear(); zero ? (void)0 : (void)(*(one ? &c : &b) = 2); chk(c, 2, __LINE__); chk(b, 0, __LINE__);
    clear(); one ? ++*(one ? &a : &b) : 0; chk(a, 1, __LINE__); chk(b, 0, __LINE__);

    /* With a comma, inside the address and around it */
    clear(); *(++c, one ? &a : &b) = 5; chk(a, 5, __LINE__); chk(b, 0, __LINE__); chk(c, 1, __LINE__);
    clear(); ++c, *(zero ? &a : &b) = 5; chk(b, 5, __LINE__); chk(a, 0, __LINE__);
    clear(); *(one && !zero ? &a : &b) = 2; chk(a, 2, __LINE__); chk(b, 0, __LINE__);

    /* A post-increment in an arm, done at the "?:"'s sequence point */
    clear(); pa = arr1; *(one ? pa++ : pb) = 3; chk(arr1[0], 3, __LINE__); chk(pa - arr1, 1, __LINE__);
    clear(); pa = arr1 + 1; *(zero ? pb : pa--) = 5; chk(arr1[1], 5, __LINE__); chk(pa - arr1, 0, __LINE__);
    pa = arr1;

    /* Through a pointer member of a struct rvalue */
    sp1.p = &a; sp2.p = &b;
    clear(); *(one ? sp1 : sp2).p = 2; chk(a, 2, __LINE__); chk(b, 0, __LINE__);
    clear(); *(zero ? sp1 : sp2).p = 2; chk(b, 2, __LINE__); chk(a, 0, __LINE__);
    clear(); *fsp(&c).p = 7; chk(c, 7, __LINE__);
    sq1.p = &a; sq1.self = &p1; sq2.p = &b; sq2.self = &p2;
    clear(); *(one ? sq1 : sq2).p = 2; chk(a, 2, __LINE__); chk(b, 0, __LINE__);
    clear(); (one ? sq1 : sq2).self->y = 3; chk(p1.y, 3, __LINE__); chk(p2.y, 0, __LINE__);
    clear(); (zero ? sq1 : sq2).self->x = 4; chk(p2.x, 4, __LINE__); chk(p1.x, 0, __LINE__);

    /* Its value used: right before the fix too */
    clear(); r = (*(one ? &b : &a) = 5); chk(r, 5, __LINE__); chk(b, 5, __LINE__); chk(a, 0, __LINE__);

    return bad? 1 : 42;
}
