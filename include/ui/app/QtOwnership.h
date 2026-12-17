#pragma once
#include <utility>

template <typename T, typename... Args>
T* makeQt(Args&&... args) {
    return new T(std::forward<Args>(args)...); // NOSONAR cpp:S5025 - the Qt parent object takes ownership
}
