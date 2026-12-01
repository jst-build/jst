#include <string>

#include "cxx.hpp"

extern "C" const char* cxx_shout(void) {
    static std::string const shout{"HELLO FROM C++"};
    return shout.c_str();
}
