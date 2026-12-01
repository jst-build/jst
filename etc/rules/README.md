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

### Rule `//cc:binary`

A binary written in C++

| Field | Description |
| ----- | ----------- |
| `name` | The name of the binary |
| `stage` | The logical location of all header and source files, as well as the resulting binary file. Individual directory components are joined with `'/'`. |
| `private_defines` | List of defines set for source files local to this target. Each list entry will be prepended by `'-D'`. |
| `private_cflags` | List of compile flags set for source files local to this target. |
| `private_ldflags` | Additional linker flags for linking external libraries. |
| `pure_C` | If true, compile as C sources rather than C++ sources. In particular, CC is used to compile rather than CXX. The binary is also linked with CC, unless a dependency it links statically contains C++ code (see provider `link_cxx` of `//cc:library`). |
| `srcs` | The source files of the library. |
| `private_hdrs` | Any header files that need to be present when compiling the source files. |
| `private_deps` | Any other libraries this binary depends upon. |
| `private_proto` | Any `//proto:library` this target depends upon directly. The creation of C++ bindings for this proto library as well as of is dependencies will be taken care of (as anonymous targets, so no duplicate work will be carried out, even if the same proto library is used at various places). |

| Config variable | Description |
| --------------- | ----------- |
| `DWP` | The DWARF format packaging tool to use in debug builds that enable debug fission. If None, the respective value from `//:cc_opts` will be taken. |
| `DEBUG` | Either a logically false value to disable debugging, `true` to enable debugging, or a non-empty map to enable debugging with the following options.

The key `'USE_DEBUG_FISSION'` expects a flag which enables the debug fission mode, but does not add any flags. The key `'FISSION_CONFIG'` expects a map configuring debug fission.  - subkey `'USE_SPLIT_DWARF'` expects a flag that, if true, adds the `-gsplit-dwarf` compile flag.  - subkey `'DWARF_VERSION'` expects a string that adds the `-gdwarf-<value>` compile flag.  - subkey `'USE_GDB_INDEX'` expects a flag that, if true, adds the `-Wl,--gdb-index` linker flag.  - subkey `'USE_DEBUG_TYPES_SECTION'` expects a flag that, if true, adds the `-fdebug-types-section` compile flag.

If no compile flags are otherwise configured, `['-g']` will be taken. |
| `LINT` | Also provide nodes describing compile actions and header files; those can be used by lint rules (doing also the config transition) for additional checks. |

### Rule `//cc:library`

A C++ library

| Field | Description |
| ----- | ----------- |
| `name` | The name of the library (without leading `'lib'` or trailing `'.a'`). |
| `stage` | The logical location of all header and source files, as well as the resulting library file. Individual directory components are joined with `'/'`. |
| `defines` | List of defines set for this target and its consumers. Each list entry will be prepended by `'-D'`. |
| `private_defines` | List of defines set for source files local to this target. Each list entry will be prepended by `'-D'`. |
| `cflags` | List of compile flags set for this target and its consumers. |
| `private_cflags` | List of compile flags set for source files local to this target. |
| `ldflags` | Additional linker flags for linking external libraries for this target and its consumers (not built by this tool, typically system libraries). |
| `private_ldflags` | Additional linker flags for linking external libraries (not built by this tool, typically system libraries). |
| `version` | The library version, used for shared libraries as suffix of the file name (`lib<name>.so.<version>`), and as default for the fields `soversion` and `pkg_version`. Individual version components are joined with `'.'`. |
| `soversion` | The SOVERSION for shared libraries, i.e., the suffix of the shared object name (`lib<name>.so.<soversion>`) recorded in the library and in the consumers linking it. Individual version components are joined with `'.'`. If empty, the field `version` is taken. If the shared object name differs from the file name, it is additionally provided as symlink to the library. |
| `pkg_name` | Name to use for pkg-config files. If this field is empty, the field `name` is used instead. |
| `pkg_version` | Version to use for pkg-config files. Individual version components are joined with `'.'`. If this field is empty, the field `version` is used instead. |
| `pure_C` | If true, compile as C sources rather than C++ sources. In particular, CC is used to compile rather than CXX (or their respective defaults). A shared library is also linked with CC, unless a dependency it links statically contains C++ code (see provider `link_cxx`). |
| `srcs` | The source files of the library. |
| `hdrs` | Any public header files of the library. |
| `private_hdrs` | Any header files that only need to be present when compiling the source files, but are not needed for any consumer of the library. |
| `deps` | Any other libraries this library depends upon. If this library is shared, it consumes all transitive public static libraries fully (whole-archive), up to shared libraries. |
| `private_deps` | Any other libraries this library depends upon but does not include in its public headers. If this library is shared, it consumes the direct static libraries fully (whole-archive), but not their dependencies. |
| `hidden_private_deps` | Only allowed for shared library: like `private_deps`, but the symbols of consumed static libraries are linked as needed and not exported, so this library has a private copy of them. They must not be part of this library's public interface. |
| `proto` | Any `//proto:library` this target depends upon directly. The creation of C++ bindings for this proto library as well as of its dependencies will be taken care of (as anonymous targets, so no duplicate work will be carried out, even if the same proto library is used at various places). |
| `private_proto` | Any `//proto:library` this target depends upon privately. The creation of C++ bindings for this proto library as well as of its dependencies will be taken care of (as anonymous targets, so no duplicate work will be carried out, even if the same proto library is used at various places). |
| `components` | Any other libraries that are considered part of this library; all object files of those are included unconditionally into this library. |
| `private_components` | Any other libraries that are considered part of this library; all object files of those are included unconditionally into this library but without forwarding their transitive public headers. |
| `shared` | If true, produce a shared instead of a static library. Static libraries from direct dependencies (also private) and from all transitive public dependencies get consumed fully (whole-archived) with full visibility. Use hidden_private_deps to selectively remove their visibility; useful for declaring deliberate private copies within a shared library. |

| Config variable | Description |
| --------------- | ----------- |
| `DWP` | The DWARF format packaging tool to use in debug builds that enable debug fission. If None, the respective value from `//:cc_opts` will be taken. |
| `BUILD_OBJECT_ONLY` | If true, produce an object library, resulting in object files added to the linker line of all depending targets. If this configuration is set, the `shared` option is ignored. This variable is cleared for all dependencies. |
| `BUILD_OBJECT_ONLY_DROP_OBJECT_LINKING` | If true, do not include the objects in the provided `'link_args'`. This allows consuming libraries that pick on the objects themselves to still forward the `'link_args'` of that library, and thus getting correct linking instructions for the resulting library. |
| `DEBUG` | Either a logically false value to disable debugging, `true` to enable debugging, or a non-empty map to enable debugging with the following options.

The key `'USE_DEBUG_FISSION'` expects a flag which enables the debug fission mode, but does not add any flags. The key `'FISSION_CONFIG'` expects a map configuring debug fission.  - subkey `'USE_SPLIT_DWARF'` expects a flag that, if true, adds the `-gsplit-dwarf` compile flag.  - subkey `'DWARF_VERSION'` expects a string that adds the `-gdwarf-<value>` compile flag.  - subkey `'USE_GDB_INDEX'` expects a flag that, if true, adds the `-Wl,--gdb-index` linker flag.  - subkey `'USE_DEBUG_TYPES_SECTION'` expects a flag that, if true, adds the `-fdebug-types-section` compile flag.

If no compile flags are otherwise configured, `['-g']` will be taken. |
| `LINT` | Also provide nodes describing compile actions and header files; those can be used by lint rules (doing also the config transition) for additional checks. |

### Rule `//cc/prebuilt:library`

A prebuilt C++ library

| Field | Description |
| ----- | ----------- |
| `name` | The name of the library (without leading `'lib'` or trailing file name extension), also used as name for pkg-config files. |
| `version` | The library version, used for pkg-config files. Individual version components are joined with `'.'`. |
| `stage` | The logical location of all header and source files, as well as the resulting library file. Individual directory components are joined with `'/'`. |
| `defines` | List of defines set for this target and its consumers. Each list entry will be prepended by `'-D'`. |
| `cflags` | List of compile flags set for this target and its consumers. |
| `ldflags` | Additional linker flags (typically for linking system libraries). |
| `pure_C` | If true, the library consists of C code only, so targets linking it statically do not need the C++ compiler for linking. Otherwise (the default), it is considered a C++ library. Has no effect on how the library itself is built, nor for shared libraries. |
| `lib` | The actual prebuilt library. If multiple libraries are specified (e.g., one depends on the other), the order matters. Library types cannot be mixed. All of them have to be either static or shared. |
| `hdrs` | Any public header files of the library. |
| `deps` | Any other libraries this library depends upon. |
| `pkg_config` | Pkg-config file for optional infer of public cflags and ldflags. If multiple files are specified (e.g., one depends on the other), the first one is used as entry. Note that if this field is non-empty the tool `'pkg-config'` must be available in `PATH`, which is taken from `//:cc_opts` or the `ENV` variable. |

### Rule `//cc/pkgconfig:system_library`

A system library via pkg-config

| Field | Description |
| ----- | ----------- |
| `name` | The pkg-config name of the library. |
| `args` | Additional pkg-config arguments (e.g., `'--define-prefix'` or `'--static'`), appended to the config variable `PKG_CONFIG_ARGS`. |
| `stage` | The stage of the internally created flag files. |

| Config variable | Description |
| --------------- | ----------- |
| `PKG_CONFIG_ARGS` | Additional pkg-config arguments (e.g., `'--define-prefix'` or `'--static'`). |

### Rule `//cc:install_with_deps`

Install target's artifacts with transitive dependencies. Depending on the target, artifacts and dependencies will be installed to subdirectories `'bin'`, `'include'`, and `'lib'`. For library targets, a pkg-config file is generated and provided in `'lib/pkgconfig'`. In debug mode, depending on the target, additional artifacts needed for local debugging are gathered and installed, depending on target, to `'work'` and `'include'`.

| Field | Description |
| ----- | ----------- |
| `prefix` | The prefix used for pkg-config files. The path will be made absolute and individual directory components are joined with `'/'`. If no prefix is specified, the value from the config variable `PREFIX` is taken, with the default value being `'/'`. |
| `flat_libs` | Install libraries flat to the `'lib'` subdirectory. Be aware that conflicts may occur if any of the (transitive) libraries happen to have the same base name. |
| `hdrs_only` | Only collect headers from deps (without subdirectory). |
| `skip_debug_stage` | If in debug mode, skip installing additional artifacts gathered if no local debugging is needed, but debug targets are nonetheless desired. |
| `targets` | Targets to install artifacts from. |

| Config variable | Description |
| --------------- | ----------- |
| `PREFIX` | The absolute path that is used as prefix inside generated pkg-config files. The default value for this variable is `'/'`. This variable is ignored if the field `prefix` is set. |

### Rule `//cc/test:test`

A test written in C++

| Field | Description |
| ----- | ----------- |
| `name` | The name of the test

Used to name the test binary as well as for staging the test result |
| `args` | Command line arguments for the test binary |
| `stage` | The logical location of all header and source files. Individual directory components are joined with `'/'`. |
| `private_defines` | List of defines set for source files local to this target. Each list entry will be prepended by `'-D'`. |
| `private_cflags` | List of compile flags set for source files local to this target. |
| `private_ldflags` | Additional linker flags for linking external libraries (not built by this tool, typically system libraries). |
| `pure_C` | If true, compile as C sources rather than C++ sources. In particular, CC is used to compile rather than CXX. The test binary is also linked with CC, unless a dependency it links statically contains C++ code (see provider `link_cxx` of `//cc:library`). |
| `srcs` | The sources of the test binary

The resulting test binary is run in an environment where it can assume that the environment variable TEST_TMPDIR points to a directory that may be used exclusively by this test. For convenience, the environment variable TMPDIR is also set to TEST_TMPDIR.

This running of the test is carried out by the implicit dependency on the target `//:cc/test/runner`. By setting this target in the target layer of this rules repository (instead of letting it default to the respective file), the C/C++ test environment can be modified globally. |
| `private_hdrs` | Any additional header files that need to be present when compiling the test binary. |
| `data` | Any files the test binary needs access to when running |

| Config variable | Description |
| --------------- | ----------- |
| `TARGET_ARCH` | The architecture to build the test for.

Will only be honored, if that architecture is available in the ARCH_DISPATCH map. Otherwise, the test will be built for and run on the host architecture. |
| `TEST_ENV` | The environment for executing the test runner. |
| `TIMEOUT_SCALE` | Factor on how to scale the timeout for this test. Defaults to 1.0. |
| `CC_TEST_LAUNCHER` | List of strings representing the launcher that is prepend to the command line for running the test binary. |
| `RUNS_PER_TEST` | The number of times the test should be run in order to detect flakyness. If set, no test action will be taken from cache.

Test runs are summarized by the implicit dependency on the target `//:shell/test/summarizer` that is also used by shell tests (see there). |
| `ARCH_DISPATCH` | Map of architectures to execution properties that ensure execution on that architecture. Only the actual test binary will be run with the specified execution properties (i.e., on the target architecture); all building will be done on the host architecture. |
| `TEST_SUMMARY_EXECUTION_PROPERTIES` | Additional remote-execution properties for the test-summarizing action in case RUNS_PER_TEST is set; defaults to the empty map. |
| `LINT` | Also provide nodes describing compile actions and header files; those can be used by lint rules (doing also the config transition) for additional checks. |

### Rule `//shell:cmds`

Execute commands using the shell

This rule behaves similar to the built-in `generic` rule, however with the difference that the shell toolchain is honored.

| Field | Description |
| ----- | ----------- |
| `cmds` | The command to be executed. Individual entries are joined by newline characters; the whole script is then prefixed by commands necessary to set up the work environment using the shell toolchain. |
| `outs` | The expected file outputs |
| `out_dirs` | The expected output directories |
| `deps` | Any  inputs to the argument. Both, artifacts and runfiles of the dependencies are staged into the (effective) working directory of the action. Conflicts are resolved by giving artifacts priority to runfiles, and within each of those priority to ones brought by the latest dependency. |

### Rule `//shell/test:script`

Shell test, given by a test script

| Field | Description |
| ----- | ----------- |
| `keep` | List of names (relative to the test working directory) of files that the test might generate that should be kept as part of the output. This might be useful for further analysis of the test |
| `keep_dirs` | List of names (relative to the test working directory) of directories that the test might generate that should be kept as part of the output. This might be useful for further analysis of the test |
| `name` | A name for the test, used in reporting, as well as for staging the test result tree in the runfiles |
| `deps` | Any targets that should be staged (with artifacts and runfiles) into the tests working directory |
| `test` | The shell script for the test, launched with sh.

An empty directory is created to store any temporary files needed by the test, and it is made available in the environment variable TEST_TMPDIR. The test should not assume write permissions outside the working directory and the TEST_TMPDIR. For convenience, the environment variable TMPDIR is also set to TEST_TMPDIR.

If the configuration variable RUNS_PER_TEST is set, the environment variable TEST_RUN_NUMBER will also be set to the number of the attempt, counting from 0.

This running of the test is carried out by the implicit dependency on the target `//:shell/test/runner`. By setting this target in the target layer of this rules repository (instead of letting it default to the respective file), the shell test environment can be modified globally. |

| Config variable | Description |
| --------------- | ----------- |
| `RUNS_PER_TEST` | The number of times the test should be run in order to detect flakyness. If set, no test action will be taken from cache.

The individual test runs will be summarized by the implicit dependency on the target `//:shell/test/summarizer`. By setting this target in the target layer of this rules repository (instead of letting it default to the respective file) the layout of the summary can be changed globally. If the new summarizer needs other artifacts of the test runs than `'result'`, `'time-start'`, and `'time-stop'`, define it with the rule `//shell/test:summarizer`. |
| `TEST_ENV` | Additional environment for executing the test runner. |
| `TIMEOUT_SCALE` | Factor on how to scale the timeout for this test. Defaults to 1.0. |
| `TARGET_ARCH` | The architecture to build the test for.

Will only be honored, if that architecture is available in the ARCH_DISPATCH map. Otherwise, the test will be built for and run on the host architecture. |
| `ARCH_DISPATCH` | Map of architectures to execution properties that ensure execution on that architecture. Only the actual test binary will be run with the specified execution properties (i.e., on the target architecture); all building will be done on the host architecture. |
| `TEST_SUMMARY_EXECUTION_PROPERTIES` | Additional remote-execution properties for the test-summarizing action in case RUNS_PER_TEST is set; defaults to the empty map. |

### Rule `//cc/foreign/cmake:library`

Library produced by CMake configure, build, and install.

All variables accessible to commands and options are: `TMPDIR`, `LOCALBASE`, `CC`, `CXX`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, and `AR`. `LOCALBASE` contains the path to the installed artifacts from `deps`.

| Field | Description |
| ----- | ----------- |
| `subdir` | The subdirectory that contains the entry CMakeLists.txt. Individual directory components are joined with `'/'`. |
| `name` | The name of the library (without leading `'lib'` or trailing file name extension), also used as name for pkg-config files. |
| `version` | The library version, used for pkg-config files. Individual version components are joined with `'.'`. |
| `stage` | The logical location of the public headers and library files. Individual directory components are joined with `'/'`. |
| `options` | CMake options for the configuration phase (e.g., `['-GNinja', '-Ax64']`). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `defines` | CMake defines for the configuration phase (e.g., `['CMAKE_BUILD_TYPE=Release']`). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `jobs` | Number of jobs to run simultaneously. If omitted, CMake's default number is used. |
| `pre_cmds` | List of commands executed in the project directory before calling CMake. Useful for renaming files or directories. Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. |
| `post_cmds` | List of commands executed in the install directory after successful installation but before the output files are collected. Useful for renaming files or directories (e.g., in case of SONAME mismatch). Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. The CMake source and build directory can be accessed via `'$CMAKE_SOURCE_DIR'` and `'$CMAKE_BINARY_DIR'`, respectively. |
| `out_hdrs` | Paths to produced public header files. The path is considered relative to the include directory, which can be set via `hdr_prefix`. Note that `out_hdrs` and `out_hdr_dirs` may not overlap. |
| `out_hdr_dirs` | Paths to produced public header directories. The path is considered relative to the include directory, which can be set via `hdr_prefix`. Note that `out_hdrs` and `out_hdr_dirs` may not overlap. |
| `out_libs` | Paths to produced library files. The path is considered relative to the library directory, which can be set via `lib_prefix`. Order matters in the case of one library depending on another. |
| `cflags` | List of compile flags set for this target and its consumers. |
| `ldflags` | Additional linker flags that are required for the consumer of the produced libraries. |
| `pkg_config` | Pkg-config file for optional infer of public cflags and ldflags. If multiple files are specified (e.g., one depends on the other), the first one is used as entry. Note that if this field is non-empty the tool `'pkg-config'` must be available in `PATH`, which is taken from `//:cc_opts` or the `ENV` variable. |
| `hdr_prefix` | Prefix where headers are installed. Individual directory components are joined with `'/'`. Defaults to `'include'` if not set. |
| `lib_prefix` | Prefix where libraries are installed. Individual directory components are joined with `'/'`. Defaults to `'lib'` if not set. |
| `pc_prefix` | Prefix where pkg-config files are installed. Individual directory components are joined with `'/'`. Defaults to `'lib/pkgconfig'` if not set. |
| `resolve_symlinks` | Resolve all symlinks in the install directory. This operation is performed immediately after the install, before `post_cmds` are run. |
| `pure_C` | If true, the library consists of C code only, so targets linking it statically do not need the C++ compiler for linking. Otherwise (the default), it is considered a C++ library. Has no effect on how the library itself is built, nor for shared libraries. |
| `project` | The CMake project directory. It should contain a single tree artifact |
| `deps` | Public dependency on other CC libraries; they are installed to `LOCALBASE`. |

| Config variable | Description |
| --------------- | ----------- |
| `TIMEOUT_SCALE` | The scaling of the timeout for the invocation of the foreign build. Defaults to 10. |
| `FOREIGN_EXECUTION_PROPERTIES` | A map with extra remote-execution properties to be added to the foreign build action. |

### Rule `//cc/foreign/cmake:data`

Data produced by CMake configure, build, and install.

All variables accessible to commands and options are: `TMPDIR`, `LOCALBASE`, `CC`, `CXX`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, and `AR`. `LOCALBASE` contains the path to the installed artifacts from `deps`.

| Field | Description |
| ----- | ----------- |
| `subdir` | The subdirectory that contains the entry CMakeLists.txt. Individual directory components are joined with `'/'`. |
| `options` | CMake options for the configuration phase (e.g., `['-GNinja', '-Ax64']`). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `defines` | CMake defines for the configuration phase (e.g., `['CMAKE_BUILD_TYPE=Release']`). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `targets` | The CMake targets to build in the specified order (default: `['install']`). |
| `jobs` | Number of jobs to run simultaneously. If omitted, CMake's default number is used. |
| `pre_cmds` | List of commands executed in the project directory before calling CMake. Useful for renaming files or directories. Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. |
| `post_cmds` | List of commands executed in the install directory after successful installation but before the output files are collected. Useful for renaming files or directories (e.g., in case of SONAME mismatch). Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. The CMake source and build directory can be accessed via `'$CMAKE_SOURCE_DIR'` and `'$CMAKE_BINARY_DIR'`, respectively. |
| `out_files` | Paths to the produced output files. The paths are considered relative to the install directory. Note that `out_files` and `out_dirs` may not overlap. |
| `out_dirs` | Paths to the produced output directories. The paths are considered relative to the install directory. Note that `out_files` and `out_dirs` may not overlap. |
| `resolve_symlinks` | Resolve all symlinks in the install directory. This operation is performed immediately after the install, before `post_cmds` are run. |
| `project` | The CMake project directory. It should contain a single tree artifact |

| Config variable | Description |
| --------------- | ----------- |
| `TIMEOUT_SCALE` | The scaling of the timeout for the invocation of the foreign build. Defaults to 10. |
| `FOREIGN_EXECUTION_PROPERTIES` | A map with extra remote-execution properties to be added to the foreign build action. |

### Rule `//cc/foreign/make:library`

Library produced by Configure and Make build and install.

All variables accessible to commands and options are: `TMPDIR`, `LOCALBASE`, `CC`, `CXX`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `AR`, and `PREFIX`. `LOCALBASE` contains the path to the installed artifacts from `deps`.

| Field | Description |
| ----- | ----------- |
| `subdir` | The subdirectory that contains the configure and Makefile. Individual directory components are joined with `'/'`. |
| `name` | The name of the library (without leading `'lib'` or trailing file name extension), also used as name for pkg-config files. |
| `version` | The library version, used for pkg-config files. Individual version components are joined with `'.'`. |
| `stage` | The logical location of the public headers and library files. Individual directory components are joined with `'/'`. |
| `configure_options` | The configure options (the `'--prefix'` option is automatically set). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `targets` | The Make targets to build in the specified order (default: `['install']`). |
| `prefix` | The prefix used for the Make target. The path will be made absolute and individual directory components are joined with `'/'`. If no prefix is specified, the value from the config variable `PREFIX` is taken, with the default value being `'/'`. |
| `options` | Make options for the build phase (e.g., `['-f', 'Makefile', 'ARCH=x86', 'LD=$(CC)']`). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `jobs` | Number of jobs to run simultaneously. If omitted, Make's default number is used. |
| `pre_cmds` | List of commands executed in the project directory before calling Configure or Make. Useful for renaming files or directories. Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. |
| `post_cmds` | List of commands executed in the install directory after successful installation but before the output files are collected. Useful for renaming files or directories (e.g., in case of SONAME mismatch). Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. |
| `out_hdrs` | Paths to produced public header files. The path is considered relative to the include directory, which can be set via `hdr_prefix`. Note that `out_hdrs` and `out_hdr_dirs` may not overlap. |
| `out_hdr_dirs` | Paths to produced public header directories. The path is considered relative to the include directory, which can be set via `hdr_prefix`. Note that `out_hdrs` and `out_hdr_dirs` may not overlap. |
| `out_libs` | Paths to produced library files. The path is considered relative to the library directory, which can be set via `lib_prefix`. Order matters in the case of one library depending on another. |
| `cflags` | List of compile flags set for this target and its consumers. |
| `ldflags` | Additional linker flags that are required for the consumer of the produced libraries. |
| `pkg_config` | Pkg-config file for optional infer of public cflags and ldflags. If multiple files are specified (e.g., one depends on the other), the first one is used as entry. Note that if this field is non-empty the tool `'pkg-config'` must be available in `PATH`, which is taken from `//:cc_opts` or the `ENV` variable. |
| `hdr_prefix` | Prefix where headers are installed. Individual directory components are joined with `'/'`. Defaults to `'include'` if not set. |
| `lib_prefix` | Prefix where libraries are installed. Individual directory components are joined with `'/'`. Defaults to `'lib'` if not set. |
| `pc_prefix` | Prefix where pkg-config files are installed. Individual directory components are joined with `'/'`. Defaults to `'lib/pkgconfig'` if not set. |
| `configure` | Run ./configure if true. |
| `resolve_symlinks` | Resolve all symlinks in the install directory. This operation is performed immediately after the install, before `post_cmds` are run. |
| `pure_C` | If true, the library consists of C code only, so targets linking it statically do not need the C++ compiler for linking. Otherwise (the default), it is considered a C++ library. Has no effect on how the library itself is built, nor for shared libraries. |
| `project` | The Make project directory. It should contain a single tree artifact |
| `deps` | Public dependency on other CC libraries; they are installed to `LOCALBASE`. |

| Config variable | Description |
| --------------- | ----------- |
| `PREFIX` | The absolute path that is used as prefix inside generated pkg-config files. The default value for this variable is `'/'`. This variable is ignored if the field `prefix` is set. |
| `TIMEOUT_SCALE` | The scaling of the timeout for the invocation of the foreign build. Defaults to 10. |
| `FOREIGN_EXECUTION_PROPERTIES` | A map with extra remote-execution properties to be added to the foreign build action. |

### Rule `//cc/foreign/make:data`

Data produced by Configure and Make build and install.

All variables accessible to commands and options are: `TMPDIR`, `LOCALBASE`, `CC`, `CXX`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `AR`, and `PREFIX`. `LOCALBASE` contains the path to the installed artifacts from `deps`.

| Field | Description |
| ----- | ----------- |
| `subdir` | The subdirectory that contains the configure and Makefile. Individual directory components are joined with `'/'`. |
| `configure_options` | The configure options (the `'--prefix'` option is automatically set). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `targets` | The Make targets to build in the specified order (default: `['install']`). |
| `prefix` | The prefix used for the Make target. The path will be made absolute and individual directory components are joined with `'/'`. If no prefix is specified, the value from the config variable `PREFIX` is taken, with the default value being `'/'`. |
| `options` | Make options for the build phase (e.g., `['-f', 'Makefile', 'ARCH=x86', 'LD=$(CC)']`). Variables can be accessed via `'$(<varname>)'`, e.g., `'$(TMPDIR)'` for variable `'$TMPDIR'`. |
| `jobs` | Number of jobs to run simultaneously. If omitted, Make's default number is used. |
| `pre_cmds` | List of commands executed in the project directory before calling Configure or Make. Useful for renaming files or directories. Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. |
| `post_cmds` | List of commands executed in the install directory after successful installation but before the output files are collected. Useful for renaming files or directories (e.g., in case of SONAME mismatch). Note that data between `pre_cmds` and `post_cmds` can be exchanged via `'$TMPDIR'`, which is uniquely reserved for this action. |
| `out_files` | Paths to the produced output files. The paths are considered relative to the install directory. Note that `out_files` and `out_dirs` may not overlap. |
| `out_dirs` | Paths to the produced output directories. The paths are considered relative to the install directory. Note that `out_files` and `out_dirs` may not overlap. |
| `configure` | Run ./configure if true. |
| `resolve_symlinks` | Resolve all symlinks in the install directory. This operation is performed immediately after the install, before `post_cmds` are run. |
| `project` | The Make project directory. It should contain a single tree artifact |

| Config variable | Description |
| --------------- | ----------- |
| `PREFIX` | The absolute path that is used as prefix inside generated pkg-config files. The default value for this variable is `'/'`. This variable is ignored if the field `prefix` is set. |
| `TIMEOUT_SCALE` | The scaling of the timeout for the invocation of the foreign build. Defaults to 10. |
| `FOREIGN_EXECUTION_PROPERTIES` | A map with extra remote-execution properties to be added to the foreign build action. |

### Rule `//cc/foreign/shell:library`

Library produced by generic shell commands with toolchain support.

All variables accessible to commands and options are: `TMPDIR`, `LOCALBASE`, `WORKDIR`, `DESTDIR`, `CC`, `CXX`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, and `AR`. `LOCALBASE` contains the path to the staged artifacts from `localbase` and the installed artifacts from `deps`. Furthermore, the variable `ACTION_DIR` points to the current action directory, if needed for achieving reproducibility.

| Field | Description |
| ----- | ----------- |
| `name` | The name of the library (without leading `'lib'` or trailing file name extension), also used as name for pkg-config files. |
| `version` | The library version, used for pkg-config files. Individual version components are joined with `'.'`. |
| `stage` | The logical location of the public headers and library files. Individual directory components are joined with `'/'`. |
| `cmds` | List of commands to execute by `'sh'`. Multiple commands will be joined with the newline character. |
| `out_hdrs` | Paths to produced public header files. The path is considered relative to the include directory, which can be set via `hdr_prefix`. Note that `out_hdrs` and `out_hdr_dirs` may not overlap. |
| `out_hdr_dirs` | Paths to produced public header directories. The path is considered relative to the include directory, which can be set via `hdr_prefix`. Note that `out_hdrs` and `out_hdr_dirs` may not overlap. |
| `out_libs` | Paths to produced library files. The path is considered relative to the library directory, which can be set via `lib_prefix`. Order matters in the case of one library depending on another. |
| `cflags` | List of compile flags set for this target and its consumers. |
| `ldflags` | Additional linker flags that are required for the consumer of the produced libraries. |
| `pkg_config` | Pkg-config file for optional infer of public cflags and ldflags. If multiple files are specified (e.g., one depends on the other), the first one is used as entry. Note that if this field is non-empty the tool `'pkg-config'` must be available in `PATH`, which is taken from `//:cc_opts` or the `ENV` variable. |
| `hdr_prefix` | Prefix where headers are installed. Individual directory components are joined with `'/'`. Defaults to `'include'` if not set. |
| `lib_prefix` | Prefix where libraries are installed. Individual directory components are joined with `'/'`. Defaults to `'lib'` if not set. |
| `pc_prefix` | Prefix where pkg-config files are installed. Individual directory components are joined with `'/'`. Defaults to `'lib/pkgconfig'` if not set. |
| `resolve_symlinks` | Resolve all symlinks in the install directory. This operation is performed immediately after `cmds` were executed. |
| `pure_C` | If true, the library consists of C code only, so targets linking it statically do not need the C++ compiler for linking. Otherwise (the default), it is considered a C++ library. Has no effect on how the library itself is built, nor for shared libraries. |
| `project` | The project directory. The disjoint union of the artifacts of the targets specified here are taken as project directory. Its path can be accessed via the `WORKDIR` variable. |
| `localbase` | Artifacts to stage to `LOCALBASE`. |
| `deps` | Public dependency on other CC libraries; they are installed to `LOCALBASE`. |

| Config variable | Description |
| --------------- | ----------- |
| `PREFIX` | The absolute path that is used as prefix inside generated pkg-config files. The default value for this variable is `'/'`. |
| `TIMEOUT_SCALE` | The scaling of the timeout for the invocation of the foreign build. Defaults to 10. |
| `FOREIGN_EXECUTION_PROPERTIES` | A map with extra remote-execution properties to be added to the foreign build action. |

### Rule `//cc/foreign/shell:data`

Data produced by generic shell commands with toolchain support.

All variables accessible to commands and options are: `TMPDIR`, `LOCALBASE`, `WORKDIR`, `DESTDIR`, `CC`, `CXX`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, and `AR`. `LOCALBASE` contains the path to the staged artifacts from `localbase` and the installed artifacts from `deps`. Furthermore, the variable `ACTION_DIR` points to the current action directory, if needed for achieving reproducibility.

| Field | Description |
| ----- | ----------- |
| `cmds` | List of commands to execute by `'sh'`. Multiple commands will be joined with the newline character. |
| `outs` | Paths to the produced output files in `DESTDIR`. |
| `out_dirs` | Paths to the produced output directories in `DESTDIR`. |
| `resolve_symlinks` | Resolve all symlinks in the install directory. This operation is performed immediately after `cmds` were executed. |
| `project` | The project directory. The disjoint union of the artifacts of the targets specified here are taken as project directory. Its path can be accessed via the `WORKDIR` variable. |
| `localbase` | Artifacts to stage to `LOCALBASE`. |
| `deps` | CC targets to install to `LOCALBASE`. |

| Config variable | Description |
| --------------- | ----------- |
| `PREFIX` | The absolute path that is used as prefix inside generated pkg-config files. The default value for this variable is `'/'`. |
| `TIMEOUT_SCALE` | The scaling of the timeout for the invocation of the foreign build. Defaults to 10. |
| `FOREIGN_EXECUTION_PROPERTIES` | A map with extra remote-execution properties to be added to the foreign build action. |

### Rule `//proto:library`

A proto library as abstract data structure.

Such a library does not produce any artifacts itself, but it can be used as a dependency for various language-specific rules.

| Field | Description |
| ----- | ----------- |
| `stage` | The directory to stage the source files to. Directory components are joined by `'/'`. |
| `name` | The name of the (abstract) library. |
| `service` | If true, generate a service library (with access to `'rpc'` definitions) instead of a regular one. The C/C++ rules implement services with gRPC (rule `//cc/grpc:library`, options `//:cc_proto_opts` and `//:cc_grpc_opts`). |
| `srcs` | The proto files for this library |
| `deps` | Any other proto library this library depends on |

### Rule `//data:staged`

Stage data to a logical subdirectory.

| Field | Description |
| ----- | ----------- |
| `stage` | The logical directory to stage the files to. Individual directory components are joined with `'/'`. |
| `drop` | List of paths to drop from (each of) the `srcs` targets before joining and staging. In this way, GLOB constructs can be used is `srcs`. |
| `srcs` | The files to be staged |
| `deps` | Targets of with their runfiles should be added as well. Their staging is not changed. |

### Rule `//data:overlay`

Overlay the artifacts of `deps` targets in a latest-wins fashion.

| Field | Description |
| ----- | ----------- |
| `deps` | The targets of which to overlay the artifacts |

### Rule `//patch:file`

Replace a file, logically in place, by a patched version

| Field | Description |
| ----- | ----------- |
| `src` | The single source file to patch, typically an explicit file reference. |
| `patch` | The patch to apply. |

### Rule `//cc/auto:config`

Generate a C/C++ config header

Generate a C/C++ configuration header using defines specified via the target configuration. In the usual case, a target using this rule is configured by depending on it from a target that uses the built-in `configure` rule.

| Field | Description |
| ----- | ----------- |
| `name` | Name of the header file to generate (incl. file name ext). |
| `stage` | The location of the header. Path segments are joined with `'/'`. |
| `guard` | The include guard. Multiple segments are joined with `'_'`. |
| `hdrs` | Additional header files to be available in the include path. Useful for providing additional header files to values given in `have_{cfile,cxxfile,ctype,cxxtype,csymbol,cxxsymbol}`. |
| `deps` | Additional public header files from targets to be available in the include path. Useful for providing additional header files to values given in `have_{cfile,cxxfile,ctype,cxxtype,csymbol,cxxsymbol}`. |

| Config variable | Description |
| --------------- | ----------- |
| `defines` | Set a define to a specific value unless its value is `'null'`. Must contain a list of pairs. The first element of each pair is the define name and the second argument is the value to set. Strings must be properly escaped. Defines generated from this field are added last, so that they can refer to defines from other `defines*`, `have_*`, and `size_*` values. |
| `defines1` | Set a define to `'1'` unless its value is untrue. Must contain a list of pairs. The first element of each pair is the define name and the second argument is the value. |
| `defines01` | Set a define to `'0'` or `'1'` depending on its value being true. Must contain a list of pairs. The first element of each pair is the define name and the second argument is the value. |
| `have_cfile` | Set a define to `'1'` if the specified C header is in the include path. Must contain a list of pairs. The first element of each pair is the define name and the second argument is the C header file name. |
| `have_cxxfile` | Set a define to `'1'` if the specified C++ header is in the include path. Must contain a list of pairs. The first element of each pair is the define name and the second argument is the C++ header file name. |
| `have_ctype` | Set a define to `'1'` if the specified C type is defined. Must contain a list of pairs. The first element of each pair is the define name and the second argument is name of the C type. If the specified C type is not a built-in type, additionally the headers `'sys/types.h'`, `'stdint.h'`, and `'stddef.h'` are checked as well. |
| `have_cxxtype` | Set a define to `'1'` if the specified C++ type is defined. Must contain a list of pairs. The first element of each pair is the define name and the second argument is name of the C++ type. If the specified C++ type is not a built-in type, additionally the headers `'sys/types.h'`, `'stdint.h'`, and `'stddef.h'` are checked as well. |
| `have_csymbol` | Set a define to `'1'` if the specified C symbol is defined by one of the specified headers in the include path. Must contain a list of pairs. The first element of each pair is the define name and the second argument is another pair. This pair's first value is the C symbol to search for and the second value is a list with the header file names to consider for searching. If the header file defines the symbol as a macro it is considered available and assumed to work. |
| `have_cxxsymbol` | Set a define to `'1'` if the specified C++ symbol is defined by one of the specified headers in the include path. Must contain a list of pairs. The first element of each pair is the define name and the second argument is another pair. This pair's first value is the C++ symbol to search for and the second value is a list with the header file names to consider for searching. If the header file defines the symbol as a macro it is considered available and assumed to work. |
| `size_ctype` | Set a define to size of the specified C type. Must contain a list of pairs. The first element of each pair is the define name and the second argument is another pair. This pair's first value is the C type to check for and the second value is a list with possible sizes as numbers. If none of the specified sizes matches, the action fails. |
| `size_cxxtype` | Set a define to size of the specified C++ type. Must contain a list of pairs. The first element of each pair is the define name and the second argument is another pair. This pair's first value is the C++ type to check for and the second value is a list with possible sizes as numbers. If none of the specified sizes matches, the action fails. |

### Rule `//cc/auto:config_file`

Generate a C/C++ config header from a given template

Generate a C/C++ configuration header using defines specified via the target configuration. In the usual case, a target using this rule is configured by depending on it from a target that uses the built-in `configure` rule.

The actual generation of the header file from the template is done by the implicit dependency on the `//:cc/auto/runner` target which can be changed globally by setting this target in the target layer of this repository.

| Field | Description |
| ----- | ----------- |
| `magic_string` | The magic string (e.g., `'cmakedefine'`) which identifies in which line we have to `'#define'` or `'#undef'` variables according to what is defined in the config field `defines`. |
| `output` | Name of the header file to generate (incl. file name ext). Components are joined with /. |
| `only_at_vars` | If true, only replace `@VAR@` and not `${VAR}`. |
| `input` | The input configuration file, used as template. |

| Config variable | Description |
| --------------- | ----------- |
| `defines` | Set a define to a specific value unless its value is `'null'`. Must contain a list of pairs. The first element of each pair is the define name and the second argument is the value to set. Strings must be properly escaped. Defines generated from this field are added last, so that they can refer to defines from other `defines*` values. |

### Rule `//test:suite`

Form a compound target out of many test targets.

More precisely, take the runfiles of the given `deps`, take their disjoint union and stage the result. Also propagate relevant providers.

| Field | Description |
| ----- | ----------- |
| `stage` | The logical location this test suite is to be placed. Individual entries will be joined with `'/'`. |
| `deps` | The targets that suite is composed of. |

### Rule `//test:matrix`

Given a group of tests, build them in a variety of configurations.

The configuration variable TEST_MATRIX is expected to be a map with each value being a map itself. Sequentially for each key, all possible values of the associated map are tried and staged to the appropriate key. Thus, the tests in `deps` are built in an exponential number of configurations.

If TEST_MATRIX is unset, `{}` will be assumed, i.e., all the `deps` will be built precisely once, in the current configuration. In this way, the `matrix` rule can be used instead of the `suite` rule to allow user-defined configuration matrices, dispatching over parameters for dependencies (e.g., the toolchain).

| Field | Description |
| ----- | ----------- |
| `stage` | The logical location this test suite is to be placed. Individual entries will be joined with `'/'`. |
| `deps` | The targets that suite is composed of. |

| Config variable | Description |
| --------------- | ----------- |
| `TEST_MATRIX` | Map describing the dimensions of the matrix to run the tests for.

Keys are config variables. The value for each key has to be a map mapping the stage name to the corresponding value for that config variable. |

### Rule `//lint:targets`

Run a given linter on the lint information provided by the given targets.

The lint and summary actions are run with `PATH` set to the paths of the C/C++ options (`//:cc_opts`) followed by those of the shell options (`//:sh_opts`), e.g., for finding the compiler, or the interpreter for the runner. Further tools can be brought via the field `config`.

| Field | Description |
| ----- | ----------- |
| `name` | Name of the kind of lint check performed, to be reported when an action is failing. |
| `linter` | Single artifact running the lint checks.

This program is invoked with - `argv[1]` the file to lint, and - `argv[2:]` the original command line. This invocation happens in an environment with - CONFIG pointing to the directory with all the artifacts given   by the field `config`, and - OUT pointing to a directory to which files with the lint result   can be written. - META pointing to a json file containing   - at key `'direct_inputs'` a list of the paths of all input     artifacts that come from the target itself or are runfiles of a     direct dependency.   - at key `'extra_outputs'` a list of the paths of extra output     artifacts that the command might produce, such as DWARF objects if     debug fission is enabled. - TMPDIR pointing to a directory location that can be used to   create additional temporary files. It is supposed to indicate by the exit code whether the file to lint complies with the given linting policy, with 0 meaning compliant. Stdout and stderr, as well as the directory `${OUT}` can be used to provide additional information. |
| `config` | Any configuration or other files needed by the linter. |
| `summarizer` | Single artifact generating a summary of the individual lint results. It will be called in a directory where all subdirectories except . and .. represent the results of the individual lint actions. Those are given as  - a file `'result'` with content `'PASS'` if and only if the lint    action exited 0,  - files `'stdout'` and `'stderr'` with stdout and stderr of the lint    action, and  - a directory `'out'` with the additional information provided by the    lint action. The summarizer is required to indicate the overall result by the exit code, produce a human-readable summary on stdout, and optionally additional information in the directory `${OUT}`. |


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

### Rule `//cc:options`

A rule to provide options for the C/C++ rules. All C/C++ targets take their options for tools, flags, etc from the target `//:cc_opts`. This is probably the only sensible use of this rule. As targets form a different root, the options can be provided without changing this directory.

| Field | Description |
| ----- | ----------- |
| `cc` | The C compiler to use. If `toolchain` is non-empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `cxx` | The C++ compiler to use. If `toolchain` is non-empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `ar` | The archiver tool to use. If `toolchain` is non-empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `dwp` | The DWARF format packaging tool to use. Required by debug builds that enable debug fission. If `toolchain` is non-empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `cflags` | Flags for C compilation (not to be confused with the per-target `cflags` of the C/C++ rules). Specifying this field overwrites values from `base`. |
| `cxxflags` | Flags for C++ compilation. Specifying this field overwrites values from `base`. |
| `ldflags` | Linker flags for linking the final C/C++ library or binary (not to be confused with the per-target `ldflags` of the C/C++ rules). Specifying this field overwrites values from `base`. |
| `arflags` | Arguments to tell the archiver to create an archive with the specified object files. If the resulting flags are empty, the rules will use `['cqs']`. Specifying this field overwrites values from `base`. |
| `debugflags` | Flags to be used for the debug-stage for both C and C++, instead of the resulting `cflags` and `cxxflags`, respectively. Specifying this field overwrites values from `base`. |
| `add_compile_flags` | Additional compilation flags for C and C++, appended to `cflags` and `cxxflags`. |
| `add_cflags` | Additional compilation flags for C, appended to `cflags`. |
| `add_cxxflags` | Additional compilation flags for C++, appended to `cxxflags`. |
| `add_ldflags` | Additional linker flags, appended to `ldflags`. |
| `add_arflags` | Additional archiver flags, appended to `arflags`. |
| `add_debugflags` | Additional compilation flags for the debug-stage, for both C and C++. |
| `path` | Paths for looking up the tools. Individual paths are joined with `':'`. Specifying this field extends values from `base`. |
| `system_tools` | List of tools (`'cc'`, `'cxx'`, `'ar'`, or `'dwp'`) that should be taken from the system instead of from `toolchain` (if specified). |
| `base` | Other targets (using the same rule) to inherit values from. |
| `toolchain` | Optional toolchain directory. A collection of artifacts that provide the tools `cc`, `cxx`, `ar`, and `dwp` (if needed). Note that only artifacts of the specified targets are considered (no runfiles etc.). Specifying this field extends artifacts from `base`. If the toolchain supports cross-compilation, it should perform a dispatch on the configuration variable `BUILD_ARCH` to determine for which architecture to generate code for. |
| `deps` | Optional C/C++ libraries any C/C++ library and binary implicitly depends on. Those are typically `'libstdc++'` or `'libc++'` for C++ targets. Specifying this field extends dependencies from `base`. |
| `include_scanner` | Specify an include scanner to be run before each compile action, which removes unused headers from the include tree. The given target must contain a single executable artifact, a script or binary. The tool specified must accept as first argument the `<out_dir>` path and as remaining arguments the argv of the preprocessor command (`-E -M`). The input headers are located in the local directory `'include'` and the scanner should copy all used headers to `'<out_dir>/include'`. The files `include_scan` (shell), `include_scan.py` (Python), and `include_scan.c` (C) in the top-level module of the rules are such scanners. Specifying this field overwrites values from `base`. |

| Config variable | Description |
| --------------- | ----------- |
| `ARCH` | The unqualified architecture. Is taken as a default for `HOST_ARCH` and `TARGET_ARCH` if not set. |
| `HOST_ARCH` | The architecture on which the build actions are carried out. |
| `TARGET_ARCH` | The architecture for which to build. |
| `DEBUG` | If logically true (`true` or a non-empty map), use debug-related options, otherwise not. |

### Rule `//cc/proto:options`

A rule to provide protobuf options. Used to implement `//:cc_proto_opts` for C/C++ proto libraries.

| Field | Description |
| ----- | ----------- |
| `protoc` | The proto compiler. If `toolchain` is empty, this field's value is considered the proto compiler name that is looked up in `path`. If `toolchain` is non-empty, this field's value is assumed to be the relative path to the proto compiler in `toolchain`. Specifying this field overwrites values from `base`. |
| `protocflags` | Protobuf compiler flags. Specifying this field overwrites values from `base`. |
| `ldflags` | Linker flags for linking the final C/C++ library. Specifying this field overwrites values from `base`. |
| `add_protocflags` | Additional protobuf compiler flags, appended to `protocflags`. |
| `add_ldflags` | Additional linker flags, appended to `ldflags`. |
| `path` | Path for looking up the proto compiler. Individual paths are joined with `':'`. Specifying this field extends values from `base`. |
| `base` | Other targets (using the same rule) to inherit values from. If multiple targets are specified, for values that are overwritten (see documentation of other fields) the last specified value wins. |
| `toolchain` | Optional toolchain directory. A collection of artifacts that provide the protobuf compiler. Note that only artifacts of the specified targets are considered (no runfiles etc.). Specifying this field extends artifacts from `base`. |
| `deps` | Optional C/C++ libraries the resulting C/C++ proto libraries (and gRPC libraries) implicitly depend on, typically `'libprotobuf'`. Specifying this field extends dependencies from `base`. |

| Config variable | Description |
| --------------- | ----------- |
| `ARCH` | The unqualified architecture. Is taken as a default for `HOST_ARCH` and `TARGET_ARCH` if not set. |
| `HOST_ARCH` | The architecture on which the build actions are carried out. |
| `DEBUG` | If logically true (`true` or a non-empty map), use debug-related options, otherwise not. |

### Rule `//cc/grpc:options`

A rule to provide gRPC options. Used to implement `//:cc_grpc_opts` for C/C++ gRPC libraries (rule `library`), which implement proto libraries with `service` set to true. The protobuf compiler and its options are not part of the gRPC options; they are taken from `//:cc_proto_opts`.

| Field | Description |
| ----- | ----------- |
| `grpc_plugin` | The gRPC plugin for the proto compiler. If `toolchain` is empty, this field's value is considered to be the absolute system path to the plugin. If `toolchain` is non-empty, this field's value is assumed to be the relative path to the plugin in `toolchain`. Specifying this field overwrites values from `base`. |
| `base` | Other targets (using the same rule) to inherit values from. If multiple targets are specified, for values that are overwritten (see documentation of other fields) the last specified value wins. |
| `toolchain` | Optional toolchain directory. A collection of artifacts that provide the gRPC plugin. Note that only artifacts of the specified targets are considered (no runfiles etc.). Specifying this field extends artifacts from `base`. |
| `deps` | Optional C/C++ libraries the resulting C/C++ gRPC libraries implicitly depend on, typically `'libgrpcxx'`. Specifying this field extends dependencies from `base`. |

| Config variable | Description |
| --------------- | ----------- |
| `ARCH` | The unqualified architecture. Is taken as a default for `HOST_ARCH` and `TARGET_ARCH` if not set. |
| `HOST_ARCH` | The architecture on which the build actions are carried out. |
| `DEBUG` | If logically true (`true` or a non-empty map), use debug-related options, otherwise not. |

### Rule `//cc/foreign:options`

A rule to provide options for foreign rules. All foreign rules take their options for make, cmake, etc from the target `//:cc_foreign_opts`.

| Field | Description |
| ----- | ----------- |
| `make` | The make binary to use. If `toolchain` is non-empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `cmake` | The cmake binary to use. If `toolchain` is non-empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `path` | Path for looking up the tools. Individual paths are joined with `':'`. Specifying this field extends values from `base`. |
| `system_tools` | List of tools (`'make'`, `'cmake'`) that should be taken from the system instead of from `toolchain` (if specified). |
| `base` | Other targets (using the same rule) to inherit values from. |
| `toolchain` | Optional toolchain directory. A collection of artifacts that provide the tools `make` and `cmake`. Note that only artifacts of the specified targets are considered (no runfiles etc.). Specifying this field extends artifacts from `base`. |

### Rule `//cc/pkgconfig:options`

A rule to provide options for pkg-config

| Field | Description |
| ----- | ----------- |
| `pkg_config` | The name of the pkg-config binary to use, potentially with full path. Specifying this field overwrites values from `base`. |
| `path` | Additional paths to add to `PATH` when calling pkg-config. Specifying this field extends values from `base`. |
| `pkg_config_path` | Additional paths to add to `PKG_CONFIG_PATH` when calling pkg-config. Specifying this field extends values from `base`. |
| `base` | Other targets (using the same rule) to inherit from. |

### Rule `//shell:options`

A rule to provide options for the usage of the shell

All targets using invocations of the shell use the target `//:sh_opts` to determine which shell to use and how to invoke it. The definition of this target is probably the only meaningful use of this rule.

| Field | Description |
| ----- | ----------- |
| `sh` | The name of the sh binary; if the field `toolchain` is not empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `path` | Paths for looking up system tools. Specifying this field extends values from `base`. |
| `bin_dirs` | Directories of the toolchain that contain additional binaries. Shell-specific rules will add those into `PATH`. Specifying this field extends values from `base`. |
| `base` | Other targets (using the same rule) to inherit values from. |
| `toolchain` | Optional toolchain directory. A collection of artifacts that form the toolchain, in particular the shell itself, where not taken from the ambient host environment. Values provided from base are extended. This field is built for the host. |

### Rule `//patch:options`

A rule to provide options for patching. All targets take their options for patch from the target `//:patch_opts`. This is probably the only sensible use of this rule. As targets form a different root, the options can be provided without changing this directory.

| Field | Description |
| ----- | ----------- |
| `patch` | The patch binary to use. If `toolchain` is non-empty, the value is interpreted as relative to the toolchain directory. Specifying this field overwrites values from `base`. |
| `path` | Path for looking up the tools. Individual paths are joined with `':'`. Specifying this field extends values from `base`. |
| `system_tools` | List of tools (`'patch'`) that should be taken from the system instead of from `toolchain` (if specified). |
| `base` | Other targets (using the same rule) to inherit values from. |
| `toolchain` | Optional toolchain directory. A collection of artifacts that provide the tool `patch`. Note that only artifacts of the specified targets are considered (no runfiles etc.). Specifying this field extends artifacts from `base`. |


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
