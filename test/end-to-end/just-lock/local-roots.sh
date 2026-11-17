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

set -eu

readonly JUST_LOCK="${PWD}/bin/lock-tool-under-test"
readonly JUST="${PWD}/bin/tool-under-test"
readonly JUST_MR="${PWD}/bin/mr-tool-under-test"
readonly LBR="${TEST_TMPDIR}/local-build-root"
readonly OUT="${TEST_TMPDIR}/build-output"
readonly WRKDIR="${PWD}/work"

mkdir -p "${WRKDIR}/targets" "${WRKDIR}/rules" "${WRKDIR}/other"
cd "${WRKDIR}"
touch ROOT

cat > rules/RULES <<'EOF'
{
  greet: {
    string_fields: ['msg'],
    expression: jst.result(artifacts={
      'out.txt': jst.make_blob(jst.join(jst.field('msg'))),
    }),
  },
}
EOF

cat > targets/TARGETS <<'EOF'
{'': {type: 'greet', msg: 'Hello from local roots'}}
EOF

echo === Local target and rule roots ===

cat > repos.in.json <<'EOF'
{ "main": ""
, "keep": ["other"]
, "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "local_target_root": "targets"
    , "local_rule_root": "rules"
    }
  , "other":
    { "repository": {"type": "file", "path": "other"}
    , "local_target_root": "./targets/"
    }
  }
}
EOF

"${JUST_LOCK}" repos.in.json -o repos.json --local-build-root "${LBR}" 2>&1
cat repos.json
echo

# The local roots are replaced by references to generated "file" repositories,
# named by their normalized path and created only once per path
[ "$(jq -c '.repositories | keys' repos.json)" \
  = '["","other","rules","targets"]' ]
[ "$(jq -c '.repositories[""] | [.target_root, .rule_root]' repos.json)" \
  = '["targets","rules"]' ]
[ "$(jq -r '.repositories.other.target_root' repos.json)" = targets ]
[ "$(jq -c '.repositories.targets' repos.json)" \
  = '{"repository":{"type":"file","path":"targets"}}' ]
[ "$(jq -c '.repositories.rules' repos.json)" \
  = '{"repository":{"type":"file","path":"rules"}}' ]

# The roots are used
"${JUST_MR}" install --norc --backend "${JUST}" --local-build-root "${LBR}" \
  -o "${OUT}" 2>&1
cat "${OUT}/out.txt"
echo
grep -q 'Hello from local roots' "${OUT}/out.txt"

echo === Local root and root must not both be given ===

cat > repos.in.json <<'EOF'
{ "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "target_root": "targets"
    , "local_target_root": "targets"
    }
  , "targets": {"repository": {"type": "file", "path": "targets"}}
  }
}
EOF

"${JUST_LOCK}" repos.in.json -o repos.json --local-build-root "${LBR}" \
  2>&1 && exit 1 || :

echo === Repository for local root must not exist already ===

cat > repos.in.json <<'EOF'
{ "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "local_target_root": "targets"
    }
  , "targets": {"repository": {"type": "file", "path": "targets"}}
  }
}
EOF

"${JUST_LOCK}" repos.in.json -o repos.json --local-build-root "${LBR}" \
  > log.txt 2>&1 && exit 1 || :
cat log.txt
# reported early, i.e., before the imports
grep 'While reading field "local_target_root"' log.txt
grep 'Repository "targets" exists already' log.txt

echo === Repository for local root must not be imported ===

mkdir -p "${TEST_TMPDIR}/foreign" etc/config
cat > "${TEST_TMPDIR}/foreign/repos.json" <<'EOF'
{ "main": ""
, "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "bindings": {"config": "config"}
    }
  , "config": {"repository": {"type": "file", "path": "config"}}
  }
}
EOF

# the transitive dependency "config" is imported as "etc/config"
cat > repos.in.json <<EOF
{ "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "local_target_root": "etc/config"
    , "bindings": {"etc": "etc"}
    }
  }
, "imports":
  [ { "source": "file"
    , "path": "${TEST_TMPDIR}/foreign"
    , "repos": [{"alias": "etc"}]
    }
  ]
}
EOF

"${JUST_LOCK}" repos.in.json -o repos.json --local-build-root "${LBR}" \
  > log.txt 2>&1 && exit 1 || :
cat log.txt
# reported after the imports
grep 'While resolving field "local_target_root"' log.txt
grep 'Repository "etc/config" exists already' log.txt

echo === Repository for local root must not be imported directly ===

cat > repos.in.json <<EOF
{ "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "local_target_root": "etc"
    , "bindings": {"etc": "etc"}
    }
  }
, "imports":
  [ { "source": "file"
    , "path": "${TEST_TMPDIR}/foreign"
    , "repos": [{"alias": "etc"}]
    }
  ]
}
EOF

"${JUST_LOCK}" repos.in.json -o repos.json --local-build-root "${LBR}" \
  > log.txt 2>&1 && exit 1 || :
cat log.txt
# reported early, i.e., before the imports
grep 'While reading field "local_target_root"' log.txt
grep 'Repository "etc" is imported already' log.txt

echo === Local root has to exist ===

cat > repos.in.json <<'EOF'
{ "repositories":
  { "":
    { "repository": {"type": "file", "path": "."}
    , "local_rule_root": "does-not-exist"
    }
  }
}
EOF

"${JUST_LOCK}" repos.in.json -o repos.json --local-build-root "${LBR}" \
  2>&1 && exit 1 || :

echo "OK"
