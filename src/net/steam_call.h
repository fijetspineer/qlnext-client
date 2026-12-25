// Steam client interfaces, called through their published method order.
#pragma once

template <class R, class... A> static R vcall(void* o, int slot, A... a) {
    return reinterpret_cast<R (*)(void*, A...)>((*reinterpret_cast<void***>(o))[slot])(o, a...);
}
