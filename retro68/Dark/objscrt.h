// Thief PPC: src\script\objscrt.h: the value types the script services
// and the script modules pass around: an object (its ObjID) and a
// true_bool (a 4-byte truth value, returned by value through a hidden
// pointer in 1.37's __stdcall services).
//
// 1.37 (miss01.osm 0x10005490, 0x10005640, 0x10006100, 0x10007240,
// 0x10004CF0): object is one int with int conversion and ==/!=; true_bool
// one int, nonzero for true.
#ifndef OBJSCRT_H
#define OBJSCRT_H

typedef int ObjID;

class object {
public:
    object(ObjID id = 0) : m_id(id) {}
    operator ObjID() const { return m_id; }
    int operator==(const object &other) const { return m_id == other.m_id; }
    int operator!=(const object &other) const { return m_id != other.m_id; }

private:
    ObjID m_id;
};

struct true_bool {
    true_bool(int value = 0) : m_value(value != 0) {}
    operator int() const { return m_value; }
    const true_bool &operator=(int value)
    {
        m_value = value != 0;
        return *this;
    }

private:
    int m_value;
};

#endif
