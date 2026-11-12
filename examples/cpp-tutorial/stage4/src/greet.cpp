#include "greet/greet.hpp"

#ifdef HAVE_FMTLIB
#include <fmt/format.h>
#else
#include <sstream>
#endif

std::string greet(std::string const &name) {
  auto greeting = "Hello";

#ifdef HAVE_FMTLIB
  return fmt::format("{} {}!", greeting, name);
#else
  std::ostringstream out{};
  out << greeting;
  out << " ";
  out << name;
  out << "!";
  return out.str();
#endif
}
