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

# Roots not given explicitly default to the workspace root, independently of
# each other; in particular, the rule root does not default to the target root,
# unless --justbuild-compat is given.

set -eu

TOOL=$(realpath ./bin/tool-under-test)
BUILDROOT="${TEST_TMPDIR}/build-root"
OUTDIR="${TEST_TMPDIR}/out"

mkdir work
cd work
WORK=$(pwd)

cat > RULES <<'EOF'
{ "gen":
  { "string_fields": ["data"]
  , "expression":
    { "type": "RESULT"
    , "artifacts":
      { "type": "singleton_map"
      , "key": "out.txt"
      , "value":
        { "type": "BLOB"
        , "data":
          { "type": "join"
          , "$1": {"type": "FIELD", "name": "data"}
          }
        }
      }
    }
  }
}
EOF

mkdir targets
cat > targets/TARGETS <<'EOF'
{"": {"type": "gen", "data": ["from workspace rules"]}}
EOF
# A rule file in the target root that must not be consulted
cat > targets/RULES <<'EOF'
{ "gen":
  { "string_fields": ["data"]
  , "expression": {"type": "fail", "msg": "rule root defaulted to target root"}
  }
}
EOF

cat > repos.json <<EOF
{ "repositories":
  { "":
    { "workspace_root": ["file", "${WORK}"]
    , "target_root": ["file", "${WORK}/targets"]
    }
  }
}
EOF

"${TOOL}" install -B repos.json --local-build-root "${BUILDROOT}" \
    -o "${OUTDIR}" 2>&1
cat "${OUTDIR}/out.txt"
echo
grep 'from workspace rules' "${OUTDIR}/out.txt"

# With --justbuild-compat, the rule root defaults to the target root, as in
# upstream justbuild
cat > targets/RULES <<'EOF'
{ "gen":
  { "string_fields": ["data"]
  , "expression":
    { "type": "RESULT"
    , "artifacts":
      { "type": "singleton_map"
      , "key": "out.txt"
      , "value": {"type": "BLOB", "data": "from target-root rules"}
      }
    }
  }
}
EOF
rm -rf "${OUTDIR}"
"${TOOL}" install -B repos.json --local-build-root "${BUILDROOT}" \
    -o "${OUTDIR}" --justbuild-compat 2>&1
cat "${OUTDIR}/out.txt"
echo
grep 'from target-root rules' "${OUTDIR}/out.txt"

echo DONE
