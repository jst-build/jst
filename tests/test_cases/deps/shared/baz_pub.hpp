#ifndef BAZ_PUB_HPP
#define BAZ_PUB_HPP

#include "bar/bar_pub.hpp"

int baz();

// uses bar's (and transitively foo's) API in the public header
inline int baz_and_bar() { return baz() + bar_and_foo(); }

#endif
