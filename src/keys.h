#pragma once
#include <string>

namespace keys {
// A key name as written in ini files ("F8", "End", "Num4", "0x5B") -> virtual-key code; 0 = not a key name.
int Parse(const std::string& name);
// The name written for a virtual-key code (the first name in the table for keys with several).
std::string Name(int vk);
}  // namespace keys
