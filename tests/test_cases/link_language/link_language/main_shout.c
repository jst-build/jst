#include <stdio.h>

#include "c_lib.h"
#include "cxx.hpp"

int main(void) {
    printf("%s\n%s\n", c_greeting(), cxx_shout());
    return 0;
}
