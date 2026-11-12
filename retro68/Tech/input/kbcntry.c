/* Thief PPC: x:\prj\tech\winsrc\input\kbcntry.c (Dromed.exe module
 * kbcntry.obj), the keyboard countries. A country replaces some entries of
 * kb_cnv_table (unshifted, shifted, AltGr; codes of code page 437/850).
 * 1.37 has tables for France, Germany, the UK, French Canada, Italy and
 * Spain (Dromed.exe 0x00799FF0..). The port has the German one; the
 * others answer FALSE.
 *
 * 1.37 turns its tables into differences against the US table on the
 * first call (0x005F5D80) and adds/subtracts them; the port keeps the US
 * entries it replaced and puts them back, which ends the same. */

#include "kb.h"

typedef struct {
    uchar scan;
    ushort codes[3];
} sKbCountryKey;

/* Germany (QWERTZ): y and z swapped, the umlauts and sharp s, the
 * symbols on the digits and AltGr's braces, brackets and the like. */
static const sKbCountryKey kGermany[] = {
    { 0x32, { 0x866D, 0x864D, 0x86E6 } }, /* m M mu */
    { 0x10, { 0x8671, 0x8651, 0x0640 } }, /* q Q @ */
    { 0x15, { 0x867A, 0x865A, 0x0000 } }, /* z Z */
    { 0x2C, { 0x8679, 0x8659, 0x0000 } }, /* y Y */
    { 0x0B, { 0x0630, 0x063D, 0x067D } }, /* 0 = } */
    { 0x03, { 0x0632, 0x0622, 0x06FD } }, /* 2 " superscript 2 */
    { 0x04, { 0x0633, 0x0615, 0x06FC } }, /* 3 section superscript 3 */
    { 0x07, { 0x0636, 0x0626, 0x0000 } }, /* 6 & */
    { 0x08, { 0x0637, 0x062F, 0x067B } }, /* 7 / { */
    { 0x09, { 0x0638, 0x0628, 0x065B } }, /* 8 ( [ */
    { 0x0A, { 0x0639, 0x0629, 0x065D } }, /* 9 ) ] */
    { 0x28, { 0x8684, 0x868E, 0x0000 } }, /* a-umlaut */
    { 0x33, { 0x062C, 0x063B, 0x0000 } }, /* , ; */
    { 0x0C, { 0x86E1, 0x063F, 0x065C } }, /* sharp s ? backslash */
    { 0x34, { 0x062E, 0x063A, 0x0000 } }, /* . : */
    { 0x35, { 0x062D, 0x065F, 0x0000 } }, /* - _ */
    { 0x27, { 0x8694, 0x8699, 0x0000 } }, /* o-umlaut */
    { 0x0D, { 0x0627, 0x0660, 0x0000 } }, /* acute (as ') ` */
    { 0x1A, { 0x8681, 0x869A, 0x0000 } }, /* u-umlaut */
    { 0x1B, { 0x062B, 0x062A, 0x067E } }, /* + * ~ */
    { 0x29, { 0x065E, 0x06F8, 0x0000 } }, /* ^ degree */
    { 0x2B, { 0x0623, 0x0627, 0x0000 } }, /* # ' */
    { 0x56, { 0x063C, 0x063E, 0x067C } }, /* < > | */
};

static const struct {
    const sKbCountryKey *keys;
    int count;
} kCountries[KBC_CNTRY] = {
    { 0, 0 },
    { 0, 0 },
    { kGermany, sizeof(kGermany) / sizeof(kGermany[0]) },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
};

static uchar s_country = KBC_US;
static ushort s_saved[sizeof(kGermany) / sizeof(kGermany[0])][3];

/* Dromed.exe 0x005F5C70 */
bool kb_set_country(uchar country)
{
    const sKbCountryKey *keys;
    int i, j;

    if (country == s_country)
        return TRUE;
    if (country >= KBC_CNTRY || (country != KBC_US && kCountries[country].keys == 0))
        return FALSE;
    keys = kCountries[s_country].keys;
    for (i = 0; i < kCountries[s_country].count; ++i)
        for (j = 0; j < 3; ++j)
            kb_cnv_table[keys[i].scan][j] = s_saved[i][j];
    s_country = country;
    keys = kCountries[country].keys;
    for (i = 0; i < kCountries[country].count; ++i)
        for (j = 0; j < 3; ++j) {
            s_saved[i][j] = kb_cnv_table[keys[i].scan][j];
            kb_cnv_table[keys[i].scan][j] = keys[i].codes[j];
        }
    return TRUE;
}

uchar kb_get_country(void)
{
    return s_country;
}
