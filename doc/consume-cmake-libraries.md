Consume CMake Libraries
=======================

To consume libraries built with CMake in *jst-build*, use the rule
`//cc/foreign/cmake:library`. It runs CMake and collects the library's
artifacts, public headers, and pkg-config files (if available), producing a
proper *jst-build* library target.

In this example, we consume the `gtest` library, built with CMake, from
*jst-build*.

Example: Build the `gtest` library with CMake
---------------------------------------------

First make sure that `jst` and `cmake` are available in your `PATH`. Then,
define a new workspace by creating a `ROOT` marker.

``` sh
$ touch ROOT
```

To define a repository for the
[gtest](https://github.com/google/googletest/tree/v1.13.0) library, create the
following `repos.in.json` file. The `gtest` sources are imported as is (they
do not provide a *jst-build* configuration); the target file describing how
to build them comes from the local `imports` directory.

``` {.json srcname="repos.in.json"}
{
  "main": "tests",
  "repositories": {
    "imports": {"repository": {"type": "file", "path": "imports"}},
    "gtest": {
      "repository": "gtest_sources",
      "target_root": "imports",
      "target_file_name": "gtest.TARGETS",
      "bindings": {"rules": "rules-cc"}
    },
    "tests": {
      "repository": {"type": "file", "path": "."},
      "bindings": {"rules": "rules-cc", "gtest": "gtest"}
    }
  },
  "imports": [
    {
      "source": "git",
      "branch": "master",
      "url": "https://github.com/jst-build/rules-cc",
      "repos": [{"alias": "rules-cc", "repo": "rules"}]
    },
    {
      "source": "git",
      "branch": "v1.13.0",
      "url": "https://github.com/google/googletest",
      "repos": [{"alias": "gtest_sources"}],
      "as plain": true
    }
  ]
}
```

Generate the multi-repository configuration `repos.json` from it via:

``` sh
$ jst lock
```

Create the file `imports/gtest.TARGETS` with the following content.

``` {.jsonnet srcname="imports/gtest.TARGETS"}
{
  gtest_main: {
    type: '@rules//cc/foreign/cmake:library',
    name: 'gtest_main',
    version: '1.13.0',
    project: [jst.tree('.')],
    defines: ['BUILD_SHARED_LIBS=ON'],
    out_hdr_dirs: ['gtest'],
    out_libs: ['libgtest_main.so.1.13.0', 'libgtest.so.1.13.0'],
    pkg_config: ['gtest_main.pc', 'gtest.pc'],
  },
}
```

The library `gtest_main` uses the rule `//cc/foreign/cmake:library`:

- `defines` builds shared libraries.
- `out_hdr_dirs` collects the public header directory `gtest`.
- `out_libs` collects the libraries `libgtest_main.so.1.13.0` and
  `libgtest.so.1.13.0`, in this link order.
- `pkg_config` names the pkg-config files `gtest_main.pc` and `gtest.pc`. They
  are read to infer the public compile and link flags (e.g., a link
  dependency on the system's `pthread` library); the first one is the entry
  point and depends on the second.

The tools (`cmake`, `make`, the C/C++ compilers) and their flags are taken
from the options targets of the rules (`cc_foreign_opts`, `cc_opts`), which
can be configured in the target layer of the rules repository.

Now, create the actual `test` target, which consumes the `gtest_main` library,
in the following `TARGETS` file.

``` {.jsonnet srcname="TARGETS"}
{
  test: {
    type: '@rules//cc/test:test',
    name: 'test',
    srcs: ['test.cpp'],
    private_deps: ['@gtest//:gtest_main'],
  },
}
```

The last missing file is the test source `test.cpp`.

``` {.cpp srcname="test.cpp"}
#include <gtest/gtest.h>

TEST(CastTest, double) {
  EXPECT_EQ (42.0, double(42));
}
```

Finally, build the `test` target to run the test, printing its `stdout`.

``` sh
$ jst build test -P stdout
...
INFO: Artifacts built, logical paths are:
        result [...]
        stderr [...]
        stdout [...]
        time-start [...]
        time-stop [...]
      (1 runfiles omitted.)
Running main() from src/gtest_main.cc
[==========] Running 1 test from 1 test suite.
[----------] Global test environment set-up.
[----------] 1 test from CastTest
[ RUN      ] CastTest.double
[       OK ] CastTest.double (0 ms)
[----------] 1 test from CastTest (0 ms total)

[----------] Global test environment tear-down
[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.

INFO: Target tainted ["test"].
$
```
