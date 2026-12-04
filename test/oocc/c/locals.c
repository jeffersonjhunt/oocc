/* oocc C1(a): locals, initialised and assigned, int and char. expect: 42 */
int f(int a)
{
    int x;
    int y = a;
    char c = 2;
    x = y + c;
    return x;
}
int main(void) { return f(40); }
