# C/C++ rules for the `jst` build system

A collection of rules for building C/C++ libraries and binaries.

Contents:

- [How to use this Repository](#how-to-use-this-repository)
- [Build Rules](#build-rules): libraries, binaries, tests, and more
- [Option Rules](#option-rules): tools, flags, and toolchains
- [Include scanner](#include-scanner): for code bases with large header trees
- [Debug fission](#debug-fission): split debug information per compilation unit
- [CMake interoperability](#cmake-interoperability): consume and be consumed by CMake

## How to use this Repository

To import `rules-cc` to your repository, add the following code to the *imports
section* of your `repos.in.json` and run `jst lock` to generate the final
repository lock-file

~~~jsonc
"imports": [
  {
    "source": "git",
    "branch": "master",
    "url": "https://github.com/jst-build/rules-cc",
    "repos": [{"alias": "rules-cc"}]
  },
  // ...
],
~~~

## Build Rules

The rules to define libraries, binaries, tests, and other targets of a
project. They take their tools and flags from the options targets (see
[Option Rules](#option-rules)).

In this documentation, the standard configuration variables
`AR`, `CC`, `CXX`, `CFLAGS`, `CXXFLAGS`,`LDFLAGS`,
`ADD_CFLAGS`, `ADD_CXXFLAGS`, `ADD_LDFLAGS`, `ENV`,
`BUILD_POSITION_INDEPENDENT` are omitted.

@BUILD_RULES@

## Option Rules

The rules do not hard-code any tools or flags. They read them from *options
targets* with fixed names, which are looked up in the target root of the rules
repository. When importing this repository, bind it with your own target root
(the *target layer*) to provide your toolchain; the file `rules/TARGETS` is the
default layer, using the tools of the host system.

| Target | Rule | Used by |
| ------ | ---- | ------- |
| `cc_opts` | `//cc:options` | all C/C++ rules |
| `cc_proto_opts` | `//cc/proto:options` | generated C++ code (protobuf and gRPC) |
| `cc_grpc_opts` | `//cc/grpc:options` | generated C++ code (gRPC services) |
| `cc_foreign_opts` | `//cc/foreign:options` | foreign builds (CMake, make, shell) |
| `cc_pkgconfig_opts` | `//cc/pkgconfig:options` | system libraries via pkg-config |
| `sh_opts` | `//shell:options` | all rules running shell commands |
| `patch_opts` | `//patch:options` | patch rules |

Each options target may inherit from other targets of the same rule via its
field `base`, e.g., to extend the options of an imported toolchain.

@OPTION_RULES@

## Include scanner

By default, every compile action gets the headers of all dependencies as
inputs. For code bases with large header trees, this means large actions to
stage, and a change to any header invalidates all compile actions depending on
the library, even if they do not include that header. An *include scanner*
runs the preprocessor (`-E -M`) before each compile action and keeps only the
headers of dependencies that are actually included. This costs an additional
(cheap) action per source file, but compile actions get minimal inputs and are
only rerun if a used header changes.

To enable it, set the field `include_scanner` of `cc_opts` in your target
layer. The scanner is built for the host and without scanning includes
itself. This repository provides three implementations, all with the same
interface (see the field `include_scanner` of `//cc:options`). The following
examples assume the default case, where the workspace root of the repository
with the target layer is the rules directory of this repository, so that file
names refer to the files provided here.

- The shell version (requires GNU coreutils):
  ~~~jsonnet
  cc_opts: {
    type: '//cc:options',
    // ...
    include_scanner: 'include_scan',
  },
  ~~~
- The Python version (requires `python3`):
  ~~~jsonnet
  cc_opts: {
    type: '//cc:options',
    // ...
    include_scanner: 'include_scan.py',
  },
  ~~~
- The C version (fastest; built with your toolchain):
  ~~~jsonnet
  cc_opts: {
    type: '//cc:options',
    // ...
    include_scanner: 'c_include_scanner',
  },

  // include scanner built from the C sources
  c_include_scanner: {
    type: '//cc:binary',
    name: 'scan_includes',
    pure_C: true,
    srcs: ['include_scan.c'],
  },
  ~~~

## Debug fission

The C/C++ rules have support for debug fission, which splits the debug symbols
of each compilation unit into separate artifacts, with several benefits in terms
of artifact caching, distribution, and build time.

For more details regarding this feature, see
[debug fission support](./doc/debug-fission.md).

## CMake interoperability

For interoperability with CMake projects, see

- [Consume CMake libraries](./doc/consume-cmake-libraries.md)
- [Being consumed by CMake](./doc/being-consumed-by-cmake.md)
