#ifndef MID_HPP
#define MID_HPP

int mid();

// uses f2 of f12 in the public header (declared here, so that it also
// compiles if f12 is a private dependency)
int f2();
inline int mid_f2() { return f2(); }

#endif
