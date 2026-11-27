% JST-LOCK(1) | General Commands Manual

NAME
====

jst-lock - generate and maintain a multi-repository configuration file

SYNOPSIS
========

**`jst-lock`** \[*`OPTION`*\]... \[*`CONFIGFILE`*\]

DESCRIPTION
===========

**`jst-lock`** is a tool that encompasses several functionalities related to
generating and maintaining the **`jst-repo-config`**(5) of a *jst-build*
project, centered around multi-repository configuration composition.

The main functionality of the tool is to import declared dependencies from
other *jst-build* projects and generate a repository configuration that can
directly be used by **`jst`**(1). Each imported repository is named by its
alias, and its transitive dependencies are renamed so that no conflicts arise,
and in a way that records which repository pulled them in as a dependency. An
import whose alias is already taken is skipped with a warning. This mirrors the capabilities of existing tools such as
**`jst-import-git`**(1) and extends them by features such as implicitly
allowing multiple imports to take place and supporting imports from sources
other than Git repositories (e.g., distfiles, local clones, repositories under
arbitrary version control systems).

By default, the final configuration has the repositories deduplicated, by
merging indistinguishable repositories, other than the `"main"` repository and
explicitly stated ones, to a single entry. This mirrors the capability available
standalone in **`jst-deduplicate-repos`**(1).

The tool performs these operations based on a provided **`jst-lock-config`**(5)
input file and outputs the resulting configuration file at either an explicitly
given location or at a location expected by **`jst`**(1).

Apart from errors and warnings, the tool by default only reports which input
file is being locked and, on success, which output file was written, together
with a brief summary of how many repositories were imported and how many
sources were fetched, generated, taken from the local cache, or cloned. The
individual steps are only reported if **`-v`** is given.

OPTIONS
=======

**`-h`**, **`--help`**  
Output a usage message and exit.

*`CONFIGFILE`*  
Use the specified file as the input **`jst-lock-config`**(5) file.
If not specified, a file with filename `repos.in.json` is searched for in the
same _directories_ as **`jst`** does when invoked with **`--norc`** when
searching for its configuration file.

**`-C`** *`CONFIGFILE`*  
Deprecated way of specifying the input **`jst-lock-config`**(5) file; a
warning is reported when used. If the input file is also given as positional
argument, the positional argument takes precedence and this option is ignored.

**`-o`** *`CONFIGFILE`*  
Use the specified file as the output **`jst-repo-config`**(5) file.
If not specified, it is derived from the input configuration file: an input
file of the form `<path>/<name>.in.json` results in output file
`<path>/<name>.json`. It is an error to not specify this option if the input
file name does not end in `.in.json`.

**`--local-build-root`** *`PATH`*  
Root for local CAS, cache, and build directories. The path will be created if
it does not exist already.  
Default: path *`".cache/jst"`* in user's home directory.

**`--backend`** *`PATH`*  
Name in *`PATH`* of, or path to, the binary carrying out the build; which
binary that is, is an implementation detail of **`jst`**(1).
Default: *`"jst_backend"`*.

**`-L`**, **`--local-launcher`** *`JSON_ARRAY`*  
JSON array with the list of strings representing the launcher to prepend
any commands being executed locally.  
Default: *`["env", "--"]`*.

**`--git`** *`PATH`*  
Path to the git binary in *`PATH`* or path to the git binary. Used when
shelling out to git is needed.  
Default: *`"git"`*.

**`-v`**, **`--verbose`**  
Also report every individual step.

**`--clone`** *`JSON_MAP`*  
JSON map from filesystem path to pair of repository name and list of bindings.  
For each map entry, the target repository, found by following the bindings from
a given start repository, after all repositories have been imported, will have
its workspace root cloned in the specified filesystem directory and its
description in the output configuration made to point to this clone.  
The start repository names must be known, i.e., they must be an initial
repository or a declared import, and both the start and target repositories
will be kept during deduplication.

See also
========

**`git`**(1),
**`jst-lock-config`**(5),
**`jst-import-git`**(1),
**`jst-deduplicate-repos`**(1),
**`jst-repo-config`**(5),
**`jst`**(1)
