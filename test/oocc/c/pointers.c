/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b): pointers to locals and globals, char and int through pointers, pointer arithmetic, arrays of int
** and of structs, struct members. Each check returns its own number; all pass: 42. expect: 42 */
struct point { int x; unsigned char tag; int y; };

struct point pts[3];
int garr[5] = { 1, 2, 3, 4, 5 };

void set(int* p, int v) { *p = v; }
void setc(unsigned char* p, unsigned char v) { *p = v; }
int sum(const int* p, int n)
{
    int s = 0;
    while (n > 0) {
        s += *p++;
        --n;
    }
    return s;
}

int main(void)
{
    int a = 0;
    unsigned char c = 0;
    int local[4];
    int* p;
    struct point* q;
    struct point lp;

    set(&a, 1234);
    if (a != 1234) return 1;
    setc(&c, 0xF0);
    if (c != 0xF0) return 2;
    set(&garr[2], -7);
    if (garr[2] != -7 || garr[1] != 2 || garr[3] != 4) return 3;
    p = garr;
    p += 3;
    if (*p != 4 || p[1] != 5 || p - garr != 3) return 4;
    if (sum(garr, 5) != 1 + 2 - 7 + 4 + 5) return 5;
    local[0] = 10; local[1] = 20; local[2] = 30; local[3] = 40;
    if (sum(local, 4) != 100) return 6;
    p = &local[1];
    *p += 5;
    if (local[1] != 25) return 7;
    pts[2].x = 300;
    pts[2].tag = 0x81;
    pts[2].y = -300;
    q = &pts[2];
    if (q->x != 300 || q->tag != 0x81 || q->y != -300) return 8;
    if (pts[1].x != 0 || pts[1].y != 0) return 9;
    q->tag += 1;
    if (pts[2].tag != 0x82) return 10;
    lp.x = 5; lp.tag = 6; lp.y = 7;
    q = &lp;
    if (q->x + q->tag + q->y != 18) return 11;
    return 42;
}
