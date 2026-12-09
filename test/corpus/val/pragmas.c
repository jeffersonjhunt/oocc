/* Note: This tests just if the #pragmas are understood. It doesn't test if
** they do really work. This would require much more work. (oocc: each must
** be known, since test/oocc/val.sh fails a compile that warns "Unknown
** pragma"; and zpsym names a variable main reads, so it has an effect, an
** .exportzp in place of an .export.)
*/

int zz;
#pragma bss-name(push, "BSS")
#pragma bss_name(pop)
#pragma charmap(1, 1)
#pragma code-name(push, "CODE")
#pragma code_name("CODE")
#pragma data-name("DATA")
#pragma data_name("DATA")
#pragma local-strings(off)
#pragma local_strings(off)
#pragma message("in a bottle")
#pragma optimize(off)
#pragma rodata-name("RODATA")
#pragma rodata_name("RODATA")
#pragma signed-chars(off)
#pragma signed_chars(on)
#pragma static-locals(off)
#pragma static_locals(on)
#pragma warn(unused-param, on)
#pragma writable-strings(on)
#pragma writable_strings(off)
#pragma zpsym("zz")

int main ()
{
    return zz;
}
