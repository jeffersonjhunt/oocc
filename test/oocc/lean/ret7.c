/* oocc: the lean start (plans/lean-start.md). main(void) that returns 7: no stream, no argv, no heap. Under OODOS
** (test/oodos/run.sh) its map must hold no stdio, heap, system layer or argv module. expect: 7 */
int main (void)
{
    return 7;
}
