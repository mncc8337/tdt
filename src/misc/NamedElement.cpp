#include "NamedElement.h"

NamedElement::NamedElement(unsigned id, std::string name):
    name(name),
    id(id) {}

NamedElement::~NamedElement() {}

const std::string NamedElement::getName() const {
    return name;
}

void NamedElement::setName(const std::string& name) {
    this->name = name;
}

const unsigned NamedElement::getID() const {
    return id;
}
