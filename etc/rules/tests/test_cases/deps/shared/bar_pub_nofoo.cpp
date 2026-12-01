#include "bar/bar_pub.hpp"
#include <iostream>

// does not call foo(), so a static foo is not part of the shared library
int bar() {
  std::cout << "bar\n";
  return 0;
}
