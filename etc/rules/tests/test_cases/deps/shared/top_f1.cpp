#include "top/top.hpp"
#include "f12/f12.hpp"
#include <iostream>

// only uses f1 of f12
int top() {
  std::cout << "top\n";
  return f1();
}
