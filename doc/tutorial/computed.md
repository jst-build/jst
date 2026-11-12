# Computed Roots

The general approach of writing a build description side-by-side with
the source code works in most cases. There are, however, cases where
the build description depends on the contents of source-like files.

Here we consider a somewhat contrived example that, however, shows
all the various types of derived roots. Let's say we have a very
regular structure of our code base: one top-level directory for
each library, and if there are dependencies, then there is a plain
file `deps` listing, one entry per line, the libraries depended
upon. From that structure we want a derived build description that
is not maintained manually.

As an example, say, so far we have the file structure
```
src
 +--foo
 |    +-- foo.hpp
 |    +-- foo.cpp
 |
 +--bar
     +-- bar.hpp
     +-- bar.cpp
     +-- deps
```
where `src/bar/deps` contains a single line, saying `foo`.

The first step is to write a generator for a single `TARGETS` file. To clearly
separate the infrastructure files from the sources, we add the generator as
`utils/generate.py`.

```{.python srcname="utils/generate.py"}
#!/usr/bin/env python3

import sys

name = sys.argv[1]

deps = []
if len(sys.argv) > 2:
    with open(sys.argv[2]) as f:
        deps = f.read().splitlines()

# references to the default target "" of each dependency's module
refs = ", ".join(f"'//{dep}:\"\"'" for dep in deps)

# the target file in jstlang (literal braces are doubled in the f-string)
with open("TARGETS", "w") as f:
    f.write(f"""\
{{
  '': {{
    type: '@rules//cc:library',
    name: '{name}',
    hdrs: [jst.glob('*.hpp')],
    srcs: [jst.glob('*.cpp')],
    deps: [{refs}],
    stage: '{name}',
  }},
}}
""")
```

A `TARGETS` file has to be created for every directory containing
files (and not just other directories). Additionally, there needs to be
an exported top-level target staging all those files. This can
be implemented by another script, say `utils/call-generator-targets.py`.
As its target file needs no `jst` functions, it can simply be written as
JSON, which is valid jstlang, with references as plain strings.

```{.python srcname="utils/call-generator-targets.py"}
#!/usr/bin/env python3

import json
import sys
import os

targets = {}
stage = {}

for root, dirs, files in os.walk("."):
    if files:
        target_name = "lib " + root
        with_deps = "deps" in files
        deps_name = os.path.join(root, "deps")
        entry = {"type": "generic",
                 "outs": ["TARGETS"],
                 "deps": (["@utils//:generate.py"]
                          + ([":" + deps_name] if with_deps else [])),
                 "cmds": ["./generate.py " + os.path.normpath(root)
                          + (" " + deps_name if with_deps else "")]}
        targets[target_name] = entry
        stage[os.path.normpath(os.path.join(root, "TARGETS"))] = target_name

targets["stage"] = {"type": "install", "files": stage}
targets[""] = {"type": "export", "target": "stage"}

with open(sys.argv[1], "w") as f:
    json.dump(targets, f, sort_keys=True)
    f.write("\n")
```

Of course, those scripts have to be executable.
```shell
$ chmod 755 utils/*.py
```

With that, we can generate the build description for generating
the target files. We first write a target file `utils/targets.generate`.

``` {.jsonnet srcname="utils/targets.generate"}
{
  '': {
    type: 'export',
    target: 'generate',
  },

  generate: {
    type: 'generic',
    cmds: ['cd src && ../call-generator-targets.py ../TARGETS'],
    outs: ['TARGETS'],
    deps: ['@utils//:call-generator-targets.py', 'src'],
  },

  src: {
    type: 'install',
    dirs: [[jst.tree('.'), 'src']],
  },
}
```

As we intend to make `utils` a separate logical repository, we also
add a trivial top-level targets file.

```shell
$ echo {} > utils/TARGETS
```

Next we can start a repository description. Here we notice that
the tasks to be performed to generate the target files only depend
on the tree structure of the `src` repository. So, we use the
tree structure as workspace root to avoid unnecessary runs of
`utils/targets.generate`.

``` {.json srcname="etc/repos.json"}
{
  "repositories": {
    "src": {
      "repository": {
        "type": "file",
        "path": "src",
        "pragma": {"to_git": true}
      }
    },
    "utils": {
      "repository": {
        "type": "file",
        "path": "utils",
        "pragma": {"to_git": true}
      }
    },
    "src target tasks description": {
      "repository": {
        "type": "tree structure",
        "repo": "src"
      },
      "target_root": "utils",
      "target_file_name": "targets.generate",
      "bindings": {"utils": "utils"}
    }
  }
}
```

Of course, the `"to_git"` pragma works best if we have everything under version
control (which is a good idea in general anyway).
```shell
$ git init
$ git add .
$ git commit -m 'Initial commit'
```

Now the default target of `"src target tasks description"` shows how to
build the target files we want.

```shell
$ jst build --main 'src target tasks description' -p
INFO: Found 3 repositories involved
INFO: Repository "src target tasks description" depends on 1 top-level computed roots
INFO: Requested target '@src target tasks description//:""' with config: {}
INFO: Export targets found: 0 cached, 1 uncached, 0 not eligible for caching
INFO: Discovered 1 actions, 0 tree overlays, 0 trees, 0 blobs
INFO: Artifacts built, logical paths are:
        TARGETS [d3bdb5a4e100351af39109914638601fb94a0a50:407:f]
INFO: Processed 1 actions in 0.0s (0 cache hits).
{"": {"target": "stage", "type": "export"}, "lib ./bar": {"cmds": ["./generate.py bar ./bar/deps"], "deps": ["@utils//:generate.py", ":./bar/deps"], "outs": ["TARGETS"], "type": "generic"}, "lib ./foo": {"cmds": ["./generate.py foo"], "deps": ["@utils//:generate.py"], "outs": ["TARGETS"], "type": "generic"}, "stage": {"files": {"bar/TARGETS": "lib ./bar", "foo/TARGETS": "lib ./foo"}, "type": "install"}}
INFO: Backing up artifacts of 1 export targets
```

From that, we can, step by step, define the actual build description.

 - The tasks to generate the target files form a computed root of
   `"src target tasks description"`, using the top-level target
   `//:""`. We call it `"src target tasks"`.
 - This root will be the target root in the repository `src target
   build` describing how to generate the actual target files.
 - The `"src targets"` are then, again, a computed root.
 - Finally, we can define the top-level repository `""`. As we want
   to be able to build with uncommitted changes as long as they
   do not affect the target description, we use an explicit file
   repository instead of referring to the `to_git` repository `"src"`.
 - As the top-level targets also depend on our C/C++ rules, we
   include those as well and set an appropriate binding for `""`.

Therefore, our final repository description looks as follows.
``` {.json srcname="etc/repos.json"}
{
  "repositories": {
    "src": {
      "repository": {
        "type": "file",
        "path": "src",
        "pragma": {"to_git": true}
      }
    },
    "utils": {
      "repository": {
        "type": "file",
        "path": "utils",
        "pragma": {"to_git": true}
      }
    },
    "src target tasks description": {
      "repository": {
        "type": "tree structure",
        "repo": "src"
      },
      "target_root": "utils",
      "target_file_name": "targets.generate",
      "bindings": {"utils": "utils"}
    },
    "src target tasks": {
      "repository": {
        "type": "computed",
        "repo": "src target tasks description",
        "target": ["", ""]
      }
    },
    "src target build": {
      "repository": "src",
      "target_root": "src target tasks",
      "bindings": {"utils": "utils"}
    },
    "src targets": {
      "repository": {
        "type": "computed",
        "repo": "src target build",
        "target": ["", ""]
      }
    },
    "": {
      "repository": {
        "type": "file",
        "path": "src"
      },
      "target_root": "src targets",
      "bindings": {"rules": "rules"}
    },
    "rules": {
      "repository": {
        "type": "git",
        "branch": "master",
        "commit": "889fdd1f0d055589671cedb5b7694a35ad45e60c",
        "repository": "https://github.com/jst-build/rules-cc.git",
        "subdir": "rules"
      }
    }
  }
}
```

With that, we can now analyse `'//bar:""'` and see that the dependency we
wrote in `src/bar/deps` is honored. With increased log level we can also see
hints on the computation of the computed roots.

```shell
$ jst analyse --log-limit 4 '//bar:""'
INFO: Found 8 repositories involved
INFO: Repository "" depends on 1 top-level computed roots
PERF: Export target '@src target tasks description//:""' taken from cache: [9f1b119a221f31c7203c4f7b63e9c100f136c8d0:120:f] -> [24666fce5a8e614ab5cabf6324f8a38cd70fd7f0:582:f]
PERF: Root ['@src target tasks description//:""',{}] evaluated to be8c2c5f6babb3110e599739a7ba86e43a801693, log ec9cc96288d27291ed788d1967f4aeefd710f1ed
PERF: Export target '@src target build//:""' registered for caching: [f287cc11e86e18a7bcc0fbd7a8ee7df54ae71df2:120:f]
PERF: Root ['@src target build//:""',{}] evaluated to cb7fd75456853142191efdd3a80818700bb71603, log 9808456a839beb94d8e90f530d68586935335b30
INFO: Requested target '@""//bar:""' with config: {}
INFO: Result of target ['@""//bar:""',{}]: {
        "artifacts": {
          "bar/libbar.a": {"data":{"id":"081122c668771bb09ef30b12687c6f131583506714a992595133ab9983366ce7","path":"work/bar/libbar.a"},"type":"ACTION"}
        },
        "provides": {
          "compile_args": [
          ],
          "compile_deps": {
            "foo/foo.hpp": {"data":{"path":"foo/foo.hpp","repository":""},"type":"LOCAL"}
          },
          "debug_hdrs": {
          },
          "debug_srcs": {
          },
          "dwarf_pkg": {
          },
          "link_args": [
            "bar/libbar.a",
            "foo/libfoo.a"
          ],
          "link_cxx": true,
          "link_deps": {
            "foo/libfoo.a": {"data":{"id":"613a6756639b7fac44a698379581f7ac9113536f95722e4180cae3af45befeb9","path":"work/foo/libfoo.a"},"type":"ACTION"}
          },
          "lint": [
          ],
          "own_archive_ids": {
            "bar/libbar.a": true
          },
          "package": {
            "cflags_files": {},
            "ldflags_files": {},
            "name": "bar",
            "version": null
          },
          "public_archive_ids": {
            "bar/libbar.a": true,
            "foo/libfoo.a": true
          },
          "run_libs": {
          },
          "run_libs_args": [
          ],
          "static_lib_contents": {
          }
        },
        "runfiles": {
          "bar/bar.hpp": {"data":{"path":"bar/bar.hpp","repository":""},"type":"LOCAL"}
        }
      }
```

The quoted logs can be inspected with the `install-cas` subcommand as usual.

To see how target files adapt to source changes, let's
add a new directory `baz` with source and header files,
as well as a `deps` file saying `bar`.

```shell
$ mkdir src/baz
$ echo '#include "bar/bar.hpp" #...' > src/baz/baz.hpp
$ touch src/baz/baz.cpp
$ echo 'bar' > src/baz/deps
```

As this affects the target structure, we commit those changes.

```shell
$ git add . && git commit -m 'New library baz'
```

After that, we can immediately build the new library.
```shell
$ jst build --log-limit 4 '//baz:""'
INFO: Found 8 repositories involved
INFO: Repository "" depends on 1 top-level computed roots
PERF: Export target '@src target tasks description//:""' registered for caching: [5233ef720fe9db00ddff2b53e9ad1ca916941249:120:f]
PERF: Root ['@src target tasks description//:""',{}] evaluated to fc0fc26a09f9a562014f5e440ff653f23b9725e5, log a3aa4d19dfe11d1a14c2cd12709c90f4b10c846d
PERF: Export target '@src target build//:""' registered for caching: [a6f9cc8756d21f6dfc577fa50f231d4ccdcf8c05:120:f]
PERF: Root ['@src target build//:""',{}] evaluated to 2037fd2345efdb4fc5bb1c32cf6fb11f0a1fecb5, log 6c9c61fffb8f7fb34e9a4036c67a3c5a691e72c8
INFO: Requested target '@""//baz:""' with config: {}
INFO: Discovered 6 actions, 0 tree overlays, 3 trees, 0 blobs
INFO: Artifacts built, logical paths are:
        baz/libbaz.a [48a5c76db6e39397d9f2f1be1f9a38b93fe3a506:1060:f]
      (1 runfiles omitted.)
INFO: Processed 2 actions in 0.0s (0 cache hits).
```

Obviously, the tree structure has changed, so the `"src target tasks
description"` target gets rebuilt. The `"src target build"` target
gets rebuilt as well, but if we inspect the log, we see that 2 out
of 3 actions are taken from cache.

A similar construction is also used in the `jst-build` main `git`
repository for describing the task of formatting all JSON files: the
target root of the logical repository `"format-json"` is computed,
based on the underlying tree structure. Again, the workspace root
for `"format-json"` is the plain file root, so that uncommitted
changes (to committed files) are taken into account.
