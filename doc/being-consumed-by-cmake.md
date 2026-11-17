Being consumed by CMake
=======================

To make libraries built with *jst-build* consumable by CMake, use the rule
`//cc:install_with_deps`. It installs the library's artifacts, its public
headers, and a pkg-config file, which CMake can use to consume the library.

In this example, we build and install the `ssl` library with *jst-build*, so
that CMake can pick it up afterwards.

Example: Build and install the `ssl` library with *jst-build*
-------------------------------------------------------------

First make sure that `jst` is available in your `PATH`. Then, define a new
workspace by creating the `ROOT` marker.

``` sh
$ touch ROOT
```

The `ssl` library is provided by the `imports-cc` repository (branch
`boringssl/<version>`, repository `ssl`), and the rules by the `rules-cc`
repository. Declare both as imports in the following `repos.in.json` file.

``` {.json srcname="repos.in.json"}
{
  "main": "ssl",
  "repositories": {
    "ssl": {
      "repository": {"type": "file", "path": "."},
      "bindings": {"rules": "rules-cc", "imported_ssl": "boringssl"}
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
      "branch": "boringssl/v0.20260803.0",
      "url": "https://github.com/jst-build/imports-cc",
      "repos": [{"alias": "boringssl", "repo": "ssl"}]
    }
  ]
}
```

Generate the multi-repository configuration `repos.json` (the lockfile) from
it via:

``` sh
$ jst lock
```

Next, provide the following `TARGETS` file.

``` {.jsonnet srcname="TARGETS"}
{
  ssl_lib: {
    type: '@rules//cc:library',
    name: 'ssl',
    deps: ['@imported_ssl//:ssl'],
  },

  ssl_pkg: {
    type: '@rules//cc:install_with_deps',
    targets: ['ssl_lib'],
  },
}
```

The library target `ssl_lib` specifies the name `ssl` (also used as package
name) and a dependency on the `ssl` library of the imported repository. Note
that although this library target is merely a "wrapper" (a header-only library
without headers), it could equally well be a full-blown library target. The
package target `ssl_pkg` installs `ssl_lib` including its dependencies and
generates a pkg-config file that CMake can use later.

Finally, build and install the `ssl_pkg` target to a specific `PREFIX` (also
set whatever configuration variables your toolchain requires, e.g. `OS` and
`ARCH`).

``` sh
$ export PREFIX=/tmp/jst_ssl
$ jst install -DOS=\"linux\" -DARCH=\"x86_64\" -DPREFIX=\"$PREFIX\" -o $PREFIX ssl_pkg
...
INFO: Artifacts can be found in:
        /tmp/jst_ssl/include/openssl/aead.h [...]
        ...
        /tmp/jst_ssl/lib/libcrypto.a [...]
        /tmp/jst_ssl/lib/libssl.a [...]
        /tmp/jst_ssl/lib/pkgconfig/ssl.pc [...]
$
```

Example: Consume the installed `ssl` library with CMake
-------------------------------------------------------

As an example, create a minimal `main.cpp` file that depends on the `ssl`
library.

``` {.cpp srcname="main.cpp"}
#include <openssl/evp.h>

int main(int argc, char** argv) {
  OpenSSL_add_all_algorithms();
  return 0;
}
```

In the `CMakeLists.txt` file, the `pkg_check_modules()` macro determines the
compile and linker flags needed to consume our `ssl` library with CMake.

``` {.cmake srcname="CMakeLists.txt"}
cmake_minimum_required(VERSION 3.1)

project(test_ssl)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SSL REQUIRED ssl)

add_executable(main main.cpp)
target_include_directories(main PRIVATE ${SSL_INCLUDE_DIRS})
target_compile_options(main PRIVATE ${SSL_CFLAGS_OTHER})
target_link_directories(main PRIVATE ${SSL_LIBRARY_DIRS})
target_link_libraries(main PRIVATE ${SSL_LDFLAGS_OTHER} ${SSL_LIBRARIES})
```

Note that `${SSL_LDFLAGS_OTHER}` can be omitted if the `ssl_pkg` target sets
the bool field `flat_libs: true` (see the documentation of
`//cc:install_with_deps`, e.g. via
`jst describe --rule @rules//cc:install_with_deps`).

Finally, when running CMake, set `CMAKE_PREFIX_PATH` to the install prefix
used above, so that CMake finds the installed `ssl` library and its
pkg-config file. Also set `PKG_CONFIG_ARGN` to `--define-prefix`, so that
pkg-config derives the `prefix` variable from the location of the
pkg-config file instead of using the value recorded at install time. This
keeps the package relocatable.

``` sh
$ cmake -DCMAKE_PREFIX_PATH=/tmp/jst_ssl \
        -DPKG_CONFIG_ARGN=--define-prefix -S . -B /tmp/test_ssl
...
-- Found PkgConfig: /usr/bin/pkg-config (found version "0.29.2")
-- Checking for module 'ssl'
--   Found ssl, version unknown
-- Configuring done
-- Generating done
-- Build files have been written to: /tmp/test_ssl
$ cmake --build /tmp/test_ssl
[ 50%] Building CXX object CMakeFiles/main.dir/main.cpp.o
[100%] Linking CXX executable main
[100%] Built target main
$
```

**Warning:** CMake versions older than 3.22 do not support `PKG_CONFIG_ARGN`
and silently ignore it. With such a version, pkg-config uses the `prefix`
recorded in `lib/pkgconfig/ssl.pc` at install time. If the package was moved
to a different location after the installation, update the `prefix` variable
in that file accordingly. The recorded prefix can be set explicitly via the
field `prefix` of `//cc:install_with_deps` (default: the configuration
variable `PREFIX`).
