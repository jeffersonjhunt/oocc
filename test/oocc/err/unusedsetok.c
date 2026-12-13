/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc (plans/unused-warn.md): variables that are read, or that stay silent though only set, beside unusedset.c's
** that are set but never read. This file must compile natively with no message at all (test/oocc/run.sh). From
** castv on (oocc#8, 1.0's review M1): a plain store in parentheses or beside a comma whose value is used, as gcc 14's
** -Wunused-but-set-variable doesn't warn them (nor a "?:"'s arm, nor a cast to void). */
struct pt { int x; int y; };
int g;
int ext;
int use (int v);
int usep (int* p);
static int fsread = 1;
static int fsinc;

int fs (void) { fsinc++; return fsread; }
int postinc (void) { int w = 1; w++; return 0; }
int postdec (void) { int w = 1; w--; return 0; }
int preinc (void) { int w = 1; ++w; return 0; }
int compound (void) { int w = 1, v = 2, u = 3; w += 1; v -= 1; u |= 4; return 0; }
int addr (void) { int a = 1; return usep (&a); }
int addr2 (void) { int a; int* p = &a; return *p; }
int addr3 (void) { struct pt s; s.x = 1; return usep (&s.y); }
int size (void) { int big[10]; big[0] = 1; return sizeof big; }
int size2 (void) { long l = 1; return sizeof (l); }
int vol (void) { volatile int v; volatile int va[2]; v = 1; va[1] = 2; return 0; }
int voidcast (void) { int v = 1; (void) v; return 0; }
#pragma warn (unreachable-code, push, off)
int unreach (void) { int r = 1; if (0) { use (r); } return 0; }
int unreach2 (void) { int r = 1; return 0; use (r); }
#pragma warn (unreachable-code, pop)
int konst (void) { const int k = 5; const int ka[2] = { 1, 2 }; return 0; }
int attr (void) { int u __attribute__ ((unused)) = 1; int u2 __attribute__ ((unused)); u2 = 2; return 0; }
int extd (void) { extern int ext; ext = 1; return 0; }
int glob (void) { g = 1; return 0; }
int param (int p) { p = 1; return 0; }
int selfadd (void) { int x = 1; x = x + 1; return 0; }
int index (void) { int a[4]; a[a[0]] = 1; return 0; }
int pstore (void) { int buf[2]; int* p = buf; *p = 1; return 0; }
int arrow (void) { struct pt s; struct pt* p = &s; p->x = 1; return 0; }
int copy (void) { struct pt a, b; a.x = 1; a.y = 2; b = a; return b.x; }
int pass (void) { int a[4]; a[1] = 2; return usep (a); }
int swapped (void) { int a[4]; 1[a] = 2; return 0; }
int loop (void) { int i; for (i = 0; i < 3; i++) { } return 0; }
int deref (void) { int a; *&a = 1; return 0; }
int reg (void) { register int r = g; return r; }
int st (void) { static int cnt; cnt = cnt + 1; return 0; }
int fptr (void) { int (*fp) (int) = use; return fp (1); }
int asmv (void) { static unsigned char av; av = 1; __asm__ ("lda %v", av); return 0; }
int cond (void) { int c = g; return c ? 1 : 2; }
int ret (void) { int r; r = g; return r; }
int value (void) { int n; if ((n = g) < 0) { return 1; } return 0; }
int chain (void) { int c1, c2; c1 = c2 = g; return c1; }
int comma (void) { int a, b; return (a = g, b = a); }
int castv (void) { int a; (void) (a = g); return 0; }
int parenret (void) { int a; return (a = g); }
int parenarg (void) { int a; use ((a = g)); return 0; }
int parenop (void) { int a; return (a = g) + 1; }
int commaval (void) { int a; return (use (g), (a = g)); }
int commaval2 (void) { int a, b; b = (use (g), (a = g)); return b; }
int condarm (void) { int a; g ? (a = 1) : (a = 2); return 0; }
int condtest (void) { int a; return (a = g) ? 1 : 2; }
int whilev (void) { int a; while (use (0), (a = g)) { } return 0; }
int ifp (void) { int a; if ((a = g)) { return 1; } return 0; }
int argcomma (void) { int a; return use ((a = g, 1)) + a; }
