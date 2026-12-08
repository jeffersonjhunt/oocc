/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(b): crt0 clears BSS. run816's memory starts zeroed, so the first run proves nothing: main dirties BSS
** and DATA, then runs the startup again (crt0's oocc_restart), and the second run must find them as the image
** had them. A word at $0F00, below what crt0 touches, says which run this is. data_var is the last of DATA, just
** below BSS, and its bytes are nonzero, so a clear that starts a byte low is seen. expect: 42 */
int oocc_restart(void);

int bss_var;
int data_var = 0x0505;

int main(void)
{
    int* second = (int*) 0x0F00;
    if (*second == 0x5A5A) {
        if (bss_var != 0) return 1;
        if (data_var != 0x0505) return 2;
        return 42;
    }
    bss_var = 7;
    data_var = 6;
    *second = 0x5A5A;
    return oocc_restart();
}
