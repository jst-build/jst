Creating Tests
==============

To run tests with *jst-build*, we do **not** have a dedicated `test`
subcommand. Instead, we consider tests to be a specific action that
generates a test report. Consequently, we use the `build` subcommand to
build the test report, and thereby run the test action. Test actions,
however, are slightly different from normal actions in that we don't
want the build of the test report to be aborted if a test action fails
(but still, we want only successful actions to be taken from cache). Rules
defining targets containing such special actions have to identify
themselves as *tainted* by specifying a string explaining why such
special actions are justified; in our case, the string is `"test"`.
Besides the implicit marking by using a tainted rule, those tainting
strings can also be explicitly assigned by the user in the definition of
a target, e.g., to mark test data. Any target has to be tainted with (at
least) all the strings any of its dependencies is tainted with. In this
way, it is ensured that no test target will end up in a production
build.

For the remainder of this section, we expect to have available the project files
resulting from successfully completing the tutorial section on
[*Building C++ Hello World*](./hello-world.md). We will demonstrate how
to write a test binary for the `greet` library and a shell test for the
`helloworld` binary.

Creating a C++ test binary
--------------------------

First, we will create a C++ test binary for testing the correct
functionality of the `greet` library. To do so, we need to provide
a C++ source file that performs the actual testing and returns
non-`0` on failure. For simplicity, we do not use a testing
framework for this tutorial and place the tests into the same logical
repository as the main project; when using additional third-party
code for tests (like a test framework), it is advisable to put tests
in a separate logical repository so that third-party test code is
only fetched when testing is requested. Let us place this code in the
subdirectory `tests`

``` sh
mkdir -p ./tests
```

A simple test that captures standard output and verifies it with the expected
output should be provided in the file `tests/greet.test.cpp`:

``` {.cpp srcname="tests/greet.test.cpp"}
#include <functional>
#include <iostream>
#include <string>
#include <unistd.h>
#include "greet/greet.hpp"

template <std::size_t kMaxBufSize = 1024>
auto capture_stdout(std::function<void()> const& func) -> std::string {
  int fd[2];
  if (pipe(fd) < 0) return {};
  int fd_stdout = dup(fileno(stdout));
  fflush(stdout);
  dup2(fd[1], fileno(stdout));

  func();
  fflush(stdout);

  std::string buf(kMaxBufSize, '\0');
  auto n = read(fd[0], &(*buf.begin()), kMaxBufSize);
  close(fd[0]);
  close(fd[1]);
  dup2(fd_stdout, fileno(stdout));
  return buf.substr(0, n);
}

auto test_greet(std::string const& name) -> bool {
  auto expect = std::string{"Hello "} + name + "!\n";
  auto result = capture_stdout([&name] { greet(name); });
  std::cout << "greet output: " << result << std::endl;
  return result == expect;
}

int main() {
  return test_greet("World") && test_greet("Universe") ? 0 : 1;
}
```

Next, a new test target needs to be created in module `greet`. This
target uses the rule `'@rules//cc/test:test'` and needs to
depend on the `'//greet:greet'` target. To create the test target,
add the following to `tests/TARGETS`:

``` {.jsonnet srcname="tests/TARGETS"}
{
  greet: {
    type: '@rules//cc/test:test',
    name: 'test_greet',
    srcs: ['greet.test.cpp'],
    private_deps: ['//greet:greet'],
  },
}
```

Before we can run the test, the options for all parts of the rules the
test uses have to be available in our target layer. Besides the C/C++
options `cc_opts`, the test also uses the shell options `sh_opts`, e.g.,
for summarizing multiple runs per test (to detect flakiness) if the
configuration variable `RUNS_PER_TEST` is set. Moreover, the test runner
and the summarizer are implicit dependencies as well; by defining a
target of the respective name in the target layer, they can be
overridden, otherwise the files of that name from the rules are used.
The precise location of those implicit dependencies can be seen via
`jst describe`.

``` sh
$ jst describe //tests:greet
INFO: Found 3 repositories involved
TARGET  '@tutorial//tests:greet'
RULE    '@rules-cc//cc/test:test'  (user-defined)

  A test written in C++

STRING FIELDS (7)
  name
    The name of the test
...

IMPLICIT DEPENDENCIES (4)
  cc_opts
    The C/C++ options (tools, flags, paths, toolchain, and implicit
    dependencies). Required target, defined with rule `//cc:options`.
    - '@rules-cc//:cc_opts'
  runner
    The test runner which starts the actual test binary after providing the
    respective environment. The runner also takes care of capturing
    stdout/stderr and timing information. Optional target: if the target
    layer does not define it, the file of that name is used. Any target with
    a single executable artifact can be used.
    - '@rules-cc//:cc/test/runner'
  sh_opts
    The shell options (shell, paths, and toolchain). Required target,
    defined with rule `//shell:options`.
    - '@rules-cc//:sh_opts'
  summarizer
    Tool to aggregate the results of individual test runs (for flakyness
    detection) to an overall test result. Optional target: if the target
    layer does not define it, the file of that name is used. Besides
    `'result'`, it gets the artifacts `'time-start'` and `'time-stop'` of
    each run. A summarizer needing other artifacts has to be defined with
    rule `//shell/test:summarizer`; otherwise any target with a single
    executable artifact can be used.
    - '@rules-cc//:shell/test/summarizer'
...
```

In our case, we want to use the default runner and summarizer, so it is
sufficient to add the shell options to our target layer. To do so, we
extend the file `tutorial-config/TARGETS` by the target `sh_opts`

``` {.jsonnet srcname="tutorial-config/TARGETS"}
{
  cc_opts: {
    type: '//cc:options',
    cc: 'cc',
    cxx: 'c++',
    add_compile_flags: ['-O2', '-Wall'],
    ar: 'ar',
    dwp: 'dwp',
    path: ['/bin', '/usr/bin'],
  },
  sh_opts: {type: '//shell:options'},
}
```

indicating that we simply use the default options for the shell.
Now we can run the test (i.e., build the test result):

``` sh
$ jst build //tests:greet
INFO: Found 3 repositories involved
INFO: Requested target '@tutorial//tests:greet' with config: {}
INFO: Target tainted ["test"].
INFO: Discovered 5 actions, 0 tree overlays, 3 trees, 1 blobs
INFO: Processed 5 actions, 2 cache hits.
INFO: Artifacts built, logical paths are:
        pwd [22b121af0c81943f8174754055d169f69d95789c:313:f]
        result [7ef22e9a431ad0272713b71fdc8794016c8ef12f:5:f]
        stderr [8b137891791fe96927ad78e64b0aad7bded08bdc:1:f]
        stdout [ae6c6813755da67954a4a562f6d2ef01578c3e89:60:f]
        time-start [7ca67f9c9a4b4f2b1948cc769469f6476e7bd320:11:f]
        time-stop [7ca67f9c9a4b4f2b1948cc769469f6476e7bd320:11:f]
      (1 runfiles omitted.)
INFO: Target tainted ["test"].
$
```

Note that the target is correctly reported as tainted with `"test"`. It
will produce 3 additional actions for compiling, linking, and running the
test binary.

The result of the test target consists of 5 artifacts: `result` (containing
`UNKNOWN`, `PASS`, or `FAIL`), `stderr`, `stdout`, `time-start`, and
`time-stop`, and a single runfile (omitted in the output above), which
is a tree artifact with the name `test_greet` that contains all of the
above artifacts. The test ran successfully; otherwise the reported
artifacts would have been tagged as `FAILED` in the output, and
*jst-build* would have returned the exit code `2`.

To immediately print the standard output produced by the test binary on
the command line, the `-P` option can be used. Argument to this option
is the name of the artifact that should be printed on the command line,
in our case `stdout`:

``` sh
$ jst build -P stdout //tests:greet
INFO: Found 3 repositories involved
INFO: Requested target '@tutorial//tests:greet' with config: {}
INFO: Target tainted ["test"].
INFO: Discovered 5 actions, 0 tree overlays, 3 trees, 1 blobs
INFO: Processed 5 actions, 5 cache hits.
INFO: Artifacts built, logical paths are:
        pwd [22b121af0c81943f8174754055d169f69d95789c:313:f]
        result [7ef22e9a431ad0272713b71fdc8794016c8ef12f:5:f]
        stderr [8b137891791fe96927ad78e64b0aad7bded08bdc:1:f]
        stdout [ae6c6813755da67954a4a562f6d2ef01578c3e89:60:f]
        time-start [7ca67f9c9a4b4f2b1948cc769469f6476e7bd320:11:f]
        time-stop [7ca67f9c9a4b4f2b1948cc769469f6476e7bd320:11:f]
      (1 runfiles omitted.)
greet output: Hello World!

greet output: Hello Universe!


INFO: Target tainted ["test"].
$
```

To also strip *jst-build*'s `INFO:` prints from this output, the argument
`--log-limit 1` can be passed to the `jst` call.

Our test binary does not have any useful options for interacting with
it directly. When working with test frameworks, it can sometimes be
desirable to get hold of the test binary itself for manual
interaction. The running of the test binary is the last action
associated with the test and the test binary is, of course, one of its
inputs.

``` sh
$ jst analyse --request-action-input -1 //tests:greet
INFO: Found 3 repositories involved
INFO: Requested target '@tutorial//tests:greet' with config: {}
INFO: Request is input of action #-1
INFO: Result of input of action #-1 of target ['@tutorial//tests:greet',{}]: {
        "artifacts": {
          "runner": {"data":{"file_type":"x","id":"4984b1766a38849c7039f8ae9ede9dae891eebc3","size":2004},"type":"KNOWN"},
          "test": {"data":{"id":"cd8801144beca99330c0003ea464f7c44e9547f4582317f5037b304425ee2d8b","path":"work/test_greet"},"type":"ACTION"},
          "test-args.json": {"data":{"file_type":"f","id":"0637a088a01e8ddab3bf3fa98dbe804cbde1a0dc","size":2},"type":"KNOWN"},
          "test-launcher.json": {"data":{"file_type":"f","id":"0637a088a01e8ddab3bf3fa98dbe804cbde1a0dc","size":2},"type":"KNOWN"}
        },
        "provides": {
          "cmd": [
            "./runner"
          ],
          "env": {
          },
          "may_fail": "CC test /test_greet failed",
          "output": [
            "pwd",
            "result",
            "stderr",
            "stdout",
            "time-start",
            "time-stop"
          ],
          "output_dirs": [
          ]
        },
        "runfiles": {
        }
      }
INFO: Target tainted ["test"].
$
```

The provided data also shows us the precise description of the action
for which we request the input. This allows us to manually rerun the
action. Or we can simply interact with the test binary manually after
installing the inputs to this action. Requesting the inputs of an action
can also be useful when debugging a build failure.

``` sh
$ jst install -o work --request-action-input -1 //tests:greet
INFO: Found 3 repositories involved
INFO: Requested target '@tutorial//tests:greet' with config: {}
INFO: Request is input of action #-1
INFO: Target tainted ["test"].
INFO: Discovered 5 actions, 0 tree overlays, 3 trees, 1 blobs
INFO: Building input of action #-1 of ['@tutorial//tests:greet',{}].
INFO: Processed 4 actions, 4 cache hits.
INFO: Artifacts can be found in:
        /tmp/tutorial/work/runner [4984b1766a38849c7039f8ae9ede9dae891eebc3:2004:x]
        /tmp/tutorial/work/test [306e9440ba06bf615f51d84cde0ce76563723c3d:24448:x]
        /tmp/tutorial/work/test-args.json [0637a088a01e8ddab3bf3fa98dbe804cbde1a0dc:2:f]
        /tmp/tutorial/work/test-launcher.json [0637a088a01e8ddab3bf3fa98dbe804cbde1a0dc:2:f]
INFO: Target tainted ["test"].
$ cd work/
$ ./test

greet output: Hello World!

greet output: Hello Universe!

$ echo $?
0
$ cd ..
$ rm -rf work
```

When looking at the reported actions, we also see the difference
between the action graph and the part of the action graph that
is needed to compute the requested artifacts. Targets are always
analyzed completely, including all actions occurring in their
definition. When building, however, only that part of the graph is
traversed that is needed for the requested artifacts. In our case,
the actual test action is not considered in the build, even though
it is part of the definition of the target.

A larger difference between actions discovered in the analysis and
actions processed during the build can occur when rules only use parts
of a target; consider, e.g., the auxiliary target `DEV`
that collects the (partially generated) header files of the external
dependencies, but not the actual libraries. In this case, the
actions for generating those libraries (compiling sources, calling
the archive tool) are discovered when analyzing the target, but
never visited during the build.

Creating a shell test
---------------------

Similarly, to create a shell test for testing the `helloworld` binary, a
test script `tests/test_helloworld.sh` must be provided:

``` {.sh srcname="tests/test_helloworld.sh"}
set -e
[ "$(./helloworld)" = "Hello Universe!" ]
```

The test target for this shell test uses the rule
`'@rules//shell/test:script'` and must depend on the
`"helloworld"` target. To create the test target, add the following to
the `tests/TARGETS` file:

``` {.jsonnet srcname="tests/TARGETS"}
...
  helloworld: {
    type: '@rules//shell/test:script',
    name: 'test_helloworld',
    test: 'test_helloworld.sh',
    deps: ['//:helloworld'],
  },
...
```

A shell test depends on the shell options `sh_opts`. Therefore, if we
bring our own options for our rules, we have to provide them here as
well. In this case, however, we have already added them to our target
layer before running the C++ test, as that also uses the shell options
for summarizing results.

Now we can run the shell test (i.e., build the test result):

``` sh
$ jst build //tests:helloworld
INFO: Found 3 repositories involved
INFO: Requested target '@tutorial//tests:helloworld' with config: {}
INFO: Target tainted ["test"].
INFO: Discovered 5 actions, 0 tree overlays, 4 trees, 2 blobs
INFO: Processed 5 actions, 4 cache hits.
INFO: Artifacts built, logical paths are:
        pwd [00dc0e2b2c82d1cc616173b339e220249fe9debd:313:f]
        result [7ef22e9a431ad0272713b71fdc8794016c8ef12f:5:f]
        stderr [e69de29bb2d1d6434b8b29ae775ad8c2e48c5391:0:f]
        stdout [e69de29bb2d1d6434b8b29ae775ad8c2e48c5391:0:f]
        time-start [7ca67f9c9a4b4f2b1948cc769469f6476e7bd320:11:f]
        time-stop [7ca67f9c9a4b4f2b1948cc769469f6476e7bd320:11:f]
      (1 runfiles omitted.)
INFO: Target tainted ["test"].
$
```

The result is similar, again containing the 5 artifacts and a single
runfile (omitted in the output above), which is a tree artifact with the
name `test_helloworld` that contains all of the above artifacts.

Creating a compound test target
-------------------------------

As most people probably do not want to call every test target by
hand, it is desirable to have a compound test target that triggers
the build of multiple test reports. The simplest way to do so
is to use an `"install"` target. The field `"deps"` of an install
target is a list of targets for which the runfiles are collected.
As for the tests the runfiles happen to be tree artifacts named
the same way as the test and containing all test results, this is
precisely what we need. Furthermore, as the dependent test targets
are tainted by `"test"`, the compound test target must be tainted by
the same string as well. To create the compound test target combining
the two tests above (the tests `"greet"` and `"helloworld"` from
module `"tests"`), add the following to the `tests/TARGETS` file:

``` {.jsonnet srcname="tests/TARGETS"}
...
  ALL_simple: {
    type: 'install',
    tainted: ['test'],
    deps: ['greet', 'helloworld'],
  },
...
```

Now we can run all tests at once by just building the compound test
target `"ALL_simple"`:

``` sh
$ jst build //tests:ALL_simple
INFO: Found 3 repositories involved
INFO: Requested target '@tutorial//tests:ALL_simple' with config: {}
INFO: Target tainted ["test"].
INFO: Discovered 8 actions, 0 tree overlays, 5 trees, 3 blobs
INFO: Processed 8 actions, 8 cache hits.
INFO: Artifacts built, logical paths are:
        test_greet [37b6cb11b5bf862f370df78ef3c0ae9b1437ffeb:208:t]
        test_helloworld [1345b72ef6ec592fd83ac0614343ab9042358bcd:208:t]
INFO: Target tainted ["test"].
$
```

As a result it reports the runfiles (result directories) of both tests
as artifacts. Both tests ran successfully, as none of the artifacts in
the output above are tagged as `FAILED`.

While the built-in `"install"` rule works in principle, the preferred
way is to use the rule `'@rules//test:suite'`. For
artifacts and runfiles it does the same as `"install"`, however it
also propagates the provided information appropriately; this means it
can also be used, e.g., as a target for [linting](lint.md), allowing all
code that went into all tests to be linted from a single target. The usage
is similar, and, as a test target, it is also implicitly tainted.

``` {.jsonnet srcname="tests/TARGETS"}
...
  ALL: {
    type: '@rules//test:suite',
    deps: ['greet', 'helloworld'],
  },
...
```

Again, we can run all tests at once by building the compound target.
``` sh
$ jst build //tests:ALL
INFO: Found 3 repositories involved
INFO: Requested target '@tutorial//tests:ALL' with config: {}
INFO: Target tainted ["test"].
INFO: Discovered 8 actions, 0 tree overlays, 5 trees, 3 blobs
INFO: Processed 8 actions, 8 cache hits.
INFO: Artifacts built, logical paths are:
        test_greet [37b6cb11b5bf862f370df78ef3c0ae9b1437ffeb:208:t]
        test_helloworld [1345b72ef6ec592fd83ac0614343ab9042358bcd:208:t]
INFO: Target tainted ["test"].
$
```

As the output structure is again one tree per test, test suites can
be put into other test suites; to avoid conflicts, the `"stage"`
field of the test suite can be used to put all outputs into a
suite-specific subdirectory.
