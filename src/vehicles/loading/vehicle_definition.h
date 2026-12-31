#pragma once
#include "src/core/xml_element.h"

namespace fleet::legacy {
using E = pilot::Element;
#include "cargo_stores.inl"
}

namespace fleet {
// Resolve a selected file before interpreting vehicle metadata or components.
// Keep the optional base filename separate from the assembled XML.
inline pilot::Element resolvedVehicle(const fs::path &file,string *carrierBase=nullptr){
    auto choice=pilot::Element::read(file);
    if(carrierBase)*carrierBase=choice.attr("CarrierBase");
    return legacy::cargoDefinition(file,move(choice));
}
}
