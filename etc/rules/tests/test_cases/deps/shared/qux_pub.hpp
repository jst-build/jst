#ifndef QUX_PUB_HPP
#define QUX_PUB_HPP

#include "baz/baz_pub.hpp"
#include "foo/foo.hpp"

int qux();

// uses foo's and baz's API in the public header
inline int qux_and_all() { return qux() + foo() + baz_and_bar(); }

#endif
