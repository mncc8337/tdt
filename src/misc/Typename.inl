#pragma once

#include "Typename.h"

template <typename T>
std::string getTypeName(const T& item) {
    return getTypeName(typeid(item));
}
