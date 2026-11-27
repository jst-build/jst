#!/bin/sh
# Copyright 2026 The jst-build authors.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

# An import whose alias is already taken (by a declared repository or by an
# earlier import) is skipped with a warning instead of being renamed.

set -eu

readonly JUST_LOCK="${PWD}/bin/lock-tool-under-test"
readonly LBR="${TEST_TMPDIR}/local-build-root"
readonly REPO_DIRS="${TEST_TMPDIR}/repos"
readonly WRKDIR="${PWD}/work"

for name in dep other; do
  mkdir -p "${REPO_DIRS}/${name}"
  cat > "${REPO_DIRS}/${name}/repos.json" <<EOF
{ "main": "lib"
, "repositories":
  { "lib":
    { "repository": {"type": "file", "path": "${name}-src"}
    , "bindings": {"helper": "helper"}
    }
  , "helper": {"repository": {"type": "file", "path": "${name}-helper"}}
  }
}
EOF
done

mkdir -p "${WRKDIR}"
cd "${WRKDIR}"
cat > repos.in.json <<EOF
{ "main": ""
, "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "bindings": {"foo": "foo", "bar": "bar"}
    }
  , "foo": {"repository": {"type": "file", "path": "mine"}}
  }
, "imports":
  [ { "source": "file"
    , "path": "${REPO_DIRS}/dep"
    , "repos": [{"alias": "foo"}, {"alias": "bar"}]
    }
  , { "source": "file"
    , "path": "${REPO_DIRS}/other"
    , "repos": [{"alias": "bar"}]
    }
  ]
}
EOF

"${JUST_LOCK}" -C repos.in.json -o repos.json --local-build-root "${LBR}" \
    2>log || { cat log; exit 1; }
cat log
cat repos.json
echo

# The declared "foo" is kept, its clashing import is skipped
[ "$(jq -r '.repositories.foo.repository.path' repos.json)" = "mine" ]
grep -q "Skipping import of repository 'lib', as a repository named 'foo'" log
# The first import as "bar" wins, the second one is skipped
[ "$(jq -r '.repositories.bar.repository.path' repos.json)" \
    = "${REPO_DIRS}/dep/dep-src" ]
grep -q "Skipping import of repository 'lib', as a repository named 'bar'" log
# Nothing got imported under a renamed name
[ "$(jq -c '[.repositories | keys[] | select(startswith("foo/"))]' \
    repos.json)" = "[]" ]
[ "$(jq -c '[.repositories | keys[] | select(startswith("bar/"))]' \
    repos.json)" = '["bar/helper"]' ]

echo "OK"
