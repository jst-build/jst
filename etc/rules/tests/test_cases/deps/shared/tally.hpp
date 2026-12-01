#ifndef TALLY_HPP
#define TALLY_HPP

// increments and returns a global counter
int tally();

// never used (by a hidden dependent, it must not be linked)
void tally_unused();

#endif
