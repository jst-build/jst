#include "bar/bar_pub.hpp"
#include <iostream>

int bar() {
  std::cout << "bar\n";
  return foo();
}
