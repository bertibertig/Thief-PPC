// Thief PPC: x:\prj\tech\libsrc\input\kbasctab.cpp (Dromed.exe data
// 0x0079A448, kb_cnv_table), the keyboard's cooked codes per scan code:
// unshifted, shifted and with the right Alt key (AltGr; only the countries
// set that column). The table of 1.37 follows a few rules, which are
// written out here instead of the table:
//
// - The keys that type something have their ASCII code with 0x0600 (may
//   take Ctrl and Alt); the letters add 0x8000 (caps lock shifts them);
//   Tab shifted is 0x1609 (Shift kept).
// - The numeric keypad's digits and point are 0x6600 (num lock) and
//   0x7600 shifted, its operators 0x2600 and 0x3600 shifted.
// - Every other key below 0x80 is special: 0x1E00 and its scan code.
// - The extended keys (0x80 + the E0-prefixed scan code) are 0x3E00 and
//   their scan code without 0x80, except the keypad's Enter (0x260D) and
//   slash (0x262F).
//
// kbcntry.c changes entries for the countries (kb_set_country).

#include "kb.h"

ushort kb_cnv_table[KB_CNV_TBLSIZE][3];

// The US keys from scan code 0x02 to 0x35, unshifted and shifted (0: not
// a typing key).
static const char kUsKeys[][2] = {
    { '1', '!' }, { '2', '@' }, { '3', '#' }, { '4', '$' }, { '5', '%' }, { '6', '^' }, { '7', '&' },
    { '8', '*' }, { '9', '(' }, { '0', ')' }, { '-', '_' }, { '=', '+' }, { 0, 0 }, { 0, 0 },
    { 'q', 'Q' }, { 'w', 'W' }, { 'e', 'E' }, { 'r', 'R' }, { 't', 'T' }, { 'y', 'Y' }, { 'u', 'U' },
    { 'i', 'I' }, { 'o', 'O' }, { 'p', 'P' }, { '[', '{' }, { ']', '}' }, { 0, 0 }, { 0, 0 },
    { 'a', 'A' }, { 's', 'S' }, { 'd', 'D' }, { 'f', 'F' }, { 'g', 'G' }, { 'h', 'H' }, { 'j', 'J' },
    { 'k', 'K' }, { 'l', 'L' }, { ';', ':' }, { '\'', '"' }, { '`', '~' }, { 0, 0 }, { '\\', '|' },
    { 'z', 'Z' }, { 'x', 'X' }, { 'c', 'C' }, { 'v', 'V' }, { 'b', 'B' }, { 'n', 'N' }, { 'm', 'M' },
    { ',', '<' }, { '.', '>' }, { '/', '?' },
};

// The keypad from 0x47 to 0x53: '+' and '-' are operators.
static const char kKeypad[] = "789-456+1230.";

static void SetKey(int scan, ushort unshifted, ushort shifted)
{
    kb_cnv_table[scan][0] = unshifted;
    kb_cnv_table[scan][1] = shifted;
    kb_cnv_table[scan][2] = 0;
}

static struct sKbCnvTableInit {
    sKbCnvTableInit()
    {
        int scan;
        ushort flags;

        for (scan = 0; scan < 0x80; ++scan)
            SetKey(scan, 0x1E00 | scan, 0x1E00 | scan);
        for (scan = 0x80; scan < KB_CNV_TBLSIZE; ++scan)
            SetKey(scan, 0x3E00 | (scan - 0x80), 0x3E00 | (scan - 0x80));
        for (scan = 0x02; scan <= 0x35; ++scan) {
            if (kUsKeys[scan - 2][0] == 0)
                continue;
            flags = kUsKeys[scan - 2][0] >= 'a' && kUsKeys[scan - 2][0] <= 'z' ? 0x8600 : 0x0600;
            SetKey(scan, flags | (uchar)kUsKeys[scan - 2][0], flags | (uchar)kUsKeys[scan - 2][1]);
        }
        SetKey(0x01, 0x061B, 0x061B); // Escape
        SetKey(0x0E, 0x0608, 0x0608); // Backspace
        SetKey(0x0F, 0x0609, 0x1609); // Tab
        SetKey(0x1C, 0x060D, 0x060D); // Enter
        SetKey(0x39, 0x0620, 0x0620); // Space
        SetKey(0x37, 0x262A, 0x262A); // keypad *
        for (scan = 0x47; scan <= 0x53; ++scan) {
            if (kKeypad[scan - 0x47] == '-' || kKeypad[scan - 0x47] == '+')
                SetKey(scan, 0x2600 | kKeypad[scan - 0x47], 0x3600 | kKeypad[scan - 0x47]);
            else
                SetKey(scan, 0x6600 | kKeypad[scan - 0x47], 0x7600 | kKeypad[scan - 0x47]);
        }
        SetKey(0x9C, 0x260D, 0x260D); // keypad Enter
        SetKey(0xB5, 0x262F, 0x262F); // keypad /
    }
} s_kbCnvTableInit;
