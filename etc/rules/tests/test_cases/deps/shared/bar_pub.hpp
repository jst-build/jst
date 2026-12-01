#ifndef BAR_PUB_HPP
#define BAR_PUB_HPP

#include "foo/foo.hpp"

int bar();

// uses foo's API in the public header, so consumers need foo as well
inline int bar_and_foo() { return bar() + foo(); }

#endif
