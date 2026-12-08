/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(d), the owner's answer to question 1: natively a cast either way between a function pointer and a data
** pointer is an error (24 bits don't fit 16, and a bank-0 address isn't code). test/oocc/run.sh compiles this
** and requires the error on exactly the lines marked ERR; NULL, 0 and a long are allowed. */
#define NULL ((void *) 0)
int f(int x) { return x; }
int (*fp)(int) = NULL;
void* v;
long l;
int main(void)
{
    fp = NULL;
    fp = 0;
    l = (long) f;
    fp = (int (*)(int)) l;
    v = (void*) f;                  /* ERR */
    fp = (int (*)(int)) v;          /* ERR */
    v = fp;                         /* ERR */
    v = l ? f : v;                  /* ERR */
    if (fp == v) return 1;          /* ERR */
    if (fp == NULL || v == NULL || fp == 0) return 2;
    fp = l ? f : NULL;
    return 0;
}
