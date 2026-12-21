#pragma once

#include <string>
#include <typeinfo>

std::string getTypeName(const std::type_info& ti);

#include "Typename.inl"
