#include <iostream>
#include "thide/thide.hpp"
#include "tally/tally.hpp"

int main() {
  int a = thide();
  int b = tally();
  std::cout << "thide=" << a << " tally=" << b << "\n";
  return 0;
}
