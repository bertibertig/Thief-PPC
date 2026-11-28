// Thief PPC: x:\prj\tech\libsrc\namedres\resstr.cpp (Dromed.exe module
// resstr.obj): the string resource's parser and lookup (resstr.h).
//
// 1.37 reads the stream a character at a time (Getc, unget by SetPos)
// into a text block that grows by 64 KB, each string NUL-terminated,
// and an index (cStringResIndexHash, a caseless hash set of
// cStringResEntry {name, offset}). The port reads the stream into memory
// first (a .crf stream is inflated: stepping back in it would inflate
// again) and parses that the same way.

#include "resstr.h"

#include <ctype.h>

#include "storeapi.h"

// The text being parsed with 1.37's stream calls: Getc (-1 at the end)
// and the unget by one or two characters.
struct cStringResource::sReader {
    const char *text;
    long size;
    long pos;

    int Getc() { return pos < size ? (uchar)text[pos++] : -1; }
    void Back(long n) { pos = pos >= n ? pos - n : 0; }
};

cStringResource::cStringResource() : m_Index(101), m_pText(NULL), m_nSize(0)
{
}

cStringResource::~cStringResource()
{
    int i;

    for (i = m_Index.IterFirst(); i >= 0; i = m_Index.IterNext(i))
        f_free((void *)m_Index.IterKey(i));
    f_free(m_pText);
}

// Dromed.exe 0x00647ED0: to the next line; FALSE at the end.
BOOL cStringResource::SkipLine(sReader *in)
{
    int c;

    do {
        if ((c = in->Getc()) == -1)
            return FALSE;
    } while (c != '\n');
    return TRUE;
}

// Dromed.exe 0x00647F20: over blanks, line ends and comments (// to the
// line's end, /* */) to the next character, left unread; FALSE at the end.
BOOL cStringResource::SkipWhitespace(sReader *in)
{
    int c = in->Getc();

    for (;;) {
        if (c == -1)
            return FALSE;
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r' && c != '/') {
            in->Back(1);
            return TRUE;
        }
        if (c == '/') {
            if ((c = in->Getc()) == -1)
                return FALSE;
            if (c == '/') {
                do {
                    if ((c = in->Getc()) == -1)
                        return FALSE;
                } while (c != '\n');
            } else if (c == '*') {
                do {
                    do {
                        if ((c = in->Getc()) == -1)
                            return FALSE;
                    } while (c != '*');
                    if ((c = in->Getc()) == -1)
                        return FALSE;
                } while (c != '/');
            } else {
                // A lone '/' starts the next token.
                in->Back(2);
                return TRUE;
            }
        }
        c = in->Getc();
    }
}

// Dromed.exe 0x00647FF0: the next "name:" (letters, digits, '_'; at
// most 64, else the line is skipped), the colon read; lines that do not
// start so are skipped. FALSE at the end.
BOOL cStringResource::GetStrName(sReader *in, char *name)
{
    int c, n;

    if (!SkipWhitespace(in))
        return FALSE;
    for (;;) {
        n = 0;
        for (;;) {
            if ((c = in->Getc()) == -1)
                return FALSE;
            if (!isalnum(c) && c != '_')
                break;
            if (n > 0x3F)
                goto skip;
            name[n++] = (char)c;
        }
        in->Back(1);
        if (n != 0) {
            name[n] = '\0';
            if (!SkipWhitespace(in))
                return FALSE;
            if ((c = in->Getc()) == -1)
                return FALSE;
            if (c == ':')
                return TRUE;
        }
    skip:
        if (!SkipLine(in))
            return FALSE;
        if (!SkipWhitespace(in))
            return FALSE;
    }
}

void cStringResource::AddChar(long *length, char c)
{
    char *text;

    if (*length >= m_nSize) {
        text = (char *)f_malloc(m_nSize + 0x10000);
        if (m_pText != NULL)
            memcpy(text, m_pText, *length);
        f_free(m_pText);
        m_pText = text;
        m_nSize += 0x10000;
    }
    m_pText[(*length)++] = c;
}

// Dromed.exe 0x006483A0: name, blanks, then a quoted string (escapes
// \n \t, a backslash before \n or \r\n continues the line, any other
// escaped character is itself); a value that is not quoted skips the
// line. A string the end cuts off is not added.
void cStringResource::Parse(const char *text, long size)
{
    sReader in = { text, size, 0 };
    char name[0x48];
    long length = 0, start;
    int c;

    while (GetStrName(&in, name) && SkipWhitespace(&in)) {
        if ((c = in.Getc()) == -1)
            break;
        if (c != '"') {
            if (!SkipLine(&in))
                break;
            continue;
        }
        start = length;
        while ((c = in.Getc()) != -1 && c != '"') {
            if (c == '\\') {
                if ((c = in.Getc()) == -1)
                    break;
                switch (c) {
                case '\n':
                    break;
                case '\r':
                    c = in.Getc();
                    break;
                case 'n':
                    AddChar(&length, '\n');
                    break;
                case 't':
                    AddChar(&length, '\t');
                    break;
                default:
                    AddChar(&length, (char)c);
                    break;
                }
                if (c == -1)
                    break;
            } else {
                AddChar(&length, (char)c);
            }
        }
        if (c == -1)
            break;
        AddChar(&length, '\0');
        if (m_Index.HasKey(name)) {
            m_Index.Set(name, start);
        } else {
            char *key = (char *)f_malloc(strlen(name) + 1);

            strcpy(key, name);
            m_Index.Insert(key, start);
        }
    }
}

BOOL cStringResource::Load(IStoreStream *stream)
{
    long size = stream->GetSize();
    char *text;

    if (size < 0)
        return FALSE;
    text = (char *)f_malloc(size + 1);
    stream->SetPos(0);
    if (stream->Read(size, text) != size) {
        f_free(text);
        return FALSE;
    }
    Parse(text, size);
    f_free(text);
    return TRUE;
}

const char *cStringResource::StringLock(const char *name) const
{
    long offset;

    if (name == NULL || !m_Index.Lookup(name, &offset))
        return NULL;
    return m_pText + offset;
}

BOOL cStringResource::StringExtract(const char *name, char *buf, int size) const
{
    const char *str = StringLock(name);

    if (str == NULL) {
        buf[0] = '\0';
        return FALSE;
    }
    strncpy(buf, str, size - 1);
    buf[size - 1] = '\0';
    return TRUE;
}
