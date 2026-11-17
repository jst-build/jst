#include "top/top.hpp"
#include "mid/mid.hpp"
#include <iostream>

int top() {
  std::cout << "top\n";
  return mid();
}
