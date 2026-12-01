#include <iostream>

// registers itself at load time; nothing references this object
namespace {
struct Registration {
  Registration() { std::cout << "reg-init\n"; }
} registration;
}  // namespace
