// Holds on to a Direct3D object and lets go of it on its own.
#pragma once
#include <utility>

template <class T> class Ref {
public:
    T* p = nullptr;
    Ref() = default;
    Ref(const Ref& o) : p(o.p) { if (p) p->AddRef(); }
    Ref(Ref&& o) noexcept : p(o.p) { o.p = nullptr; }
    Ref& operator=(Ref o) noexcept { std::swap(p, o.p); return *this; }
    ~Ref() { if (p) p->Release(); }
    T* operator->() const { return p; }
    T** operator&() {
        if (p) { p->Release(); p = nullptr; }
        return &p;
    }
    explicit operator bool() const { return p; }
};
