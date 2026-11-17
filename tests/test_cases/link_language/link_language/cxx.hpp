#ifndef CXX_HPP
#define CXX_HPP

#ifdef __cplusplus
extern "C" {
#endif

// Implemented in C++, using the C++ run-time.
const char* cxx_greeting(void);

// Implemented in C++ (separate object), not used by the C library.
const char* cxx_shout(void);

#ifdef __cplusplus
}
#endif

#endif
