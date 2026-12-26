/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#211: port32 for long long. With -W +port32 each line marked WARN must warn, and no other: arithmetic done
** in 16 or 32 bits stored into a long long, and a long long stored into a narrower integer; its look-alikes that are
** safe (an operand cast to long long first, long long to long long, constants that fit, a long long into a _Bool)
** warn on nothing; and (the review, R211-2 and R211-4) a long long cast to an int and widened again, and an unsigned
** constant of 2^63 or more into an int, warn. Without
** -W +port32, nothing at all (test/oocc/run.sh). */
long tolong(long long v)
{
    return v;                       /* returned into a long */                      /* WARN */
}
int toint(long long v)
{
    return v;                       /* returned into an int */                      /* WARN */
}
char tochar(long long v)
{
    return v;                       /* returned into a char */                      /* WARN */
}
long long keep(long long v)
{
    return v;                       /* long long to long long */
}
void takel(long v);
void takei(int v);
void takec(char v);
void takell(long long v);
int main(void)
{
    int a = 300, k = 400, n = 3;
    long la = 100000L, lb = 70000L;
    long long t, v = 5LL;
    long l;
    int i;
    char c;
    _Bool b;

    /* arithmetic in 16 or 32 bits, then widened to a long long */
    t = a * k;                      /* int * int */                                 /* WARN */
    t = la * lb;                    /* long * long */                               /* WARN */
    t = a << n;                     /* int << n */                                  /* WARN */
    t = la + lb;                    /* long + long */                               /* WARN */
    takell(la * lb);                /* passed */                                    /* WARN */
    t = v + la * lb;                /* an operand of a long long's arithmetic */    /* WARN */
    t += la * lb;                   /* a compound assignment's */                   /* WARN */
    /* a long long into a narrower integer */
    l = v;                          /* assigned into a long */                      /* WARN */
    i = v;                          /* assigned into an int */                      /* WARN */
    c = v;                          /* assigned into a char */                      /* WARN */
    takel(v);                       /* passed into a long */                        /* WARN */
    takei(v);                       /* passed into an int */                        /* WARN */
    takec(v);                       /* passed into a char */                        /* WARN */
    l += v;                         /* compound-assigned into a long */             /* WARN */
    l = (int) v;                    /* cast to a 16-bit int, widened again */       /* WARN */
    i = 0xFFFFFFFFFFFFFFFFULL;      /* an unsigned constant of 2^63 or more */      /* WARN */

    /* safe: an operand cast to long long first */
    t = (long long) a * k;
    t = (long long) la * lb;
    t = (long long) a << n;
    t = (long long) la + lb;
    takell((long long) la * lb);
    /* safe: long long to long long, and widened values that aren't arithmetic */
    t = v;
    t = keep(v) * v;
    takell(v);
    t = la;
    t = a;
    /* safe: constants that fit */
    l = 100000LL;
    i = 1000LL;
    c = 100LL;
    takel(-5LL);
    takei(7LL);
    t = 300 * 400L;
    /* safe: a _Bool keeps whether the value is 0 */
    b = v;
    return (int) (t + l + i + c + b + tolong(v) + toint(v) + tochar(v));
}
