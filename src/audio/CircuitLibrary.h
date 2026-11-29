#pragma once

#include <string_view>
#include <vector>

namespace ft::circuit
{

/** Eingebaute Pedalschaltungen (Netzlisten, aus Schaltplaenen abgeschrieben; Format siehe Circuit.h).
    Leer, wenn es die Kennung nicht gibt. */
std::string_view builtinNetlist (std::string_view id);

/** Kennungen aller eingebauten Schaltungen. */
std::vector<std::string_view> builtinCircuitIds();

} // namespace ft::circuit
