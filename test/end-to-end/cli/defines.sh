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

TOOL=$(realpath ./bin/tool-under-test)
MR_TOOL=$(realpath ./bin/mr-tool-under-test)
BUILDROOT="${TEST_TMPDIR}/build-root"
OUTDIR="${TEST_TMPDIR}/out"

mkdir work
cd work
touch ROOT

cat > repos.json <<'EOF'
{"repositories": {"": {"repository": {"type": "file", "path": "."}}}}
EOF

cat > TARGETS <<'EOF'
{ "":
  { "type": "file_gen"
  , "arguments_config": ["FOO", "BAR", "CFG"]
  , "name": "out.json"
  , "data":
    { "type": "json_encode"
    , "$1": {"type": "env", "vars": ["FOO", "BAR", "CFG"]}
    }
  }
}
EOF

check() {
  # $1: expected JSON, remaining: tool invocation
  expected="$1"
  shift
  rm -rf "${OUTDIR}"
  "$@" -o "${OUTDIR}" 2>&1
  cat "${OUTDIR}/out.json"
  echo
  [ "$(jq -cS . "${OUTDIR}/out.json")" = "$(echo "${expected}" | jq -cS .)" ]
}

for mode in backend launcher
do
  echo "=== ${mode} ==="
  if [ "${mode}" = backend ]
  then
    set -- "${TOOL}" install --local-build-root "${BUILDROOT}"
  else
    set -- "${MR_TOOL}" install --norc --local-build-root "${BUILDROOT}" \
        --backend "${TOOL}" -C repos.json
  fi

  # bare variable defaults to true; equivalent spellings
  check '{"FOO": true, "BAR": null, "CFG": null}' "$@" -DFOO
  check '{"FOO": true, "BAR": null, "CFG": null}' "$@" -DFOO=true
  check '{"FOO": true, "BAR": null, "CFG": null}' "$@" -D'{"FOO": true}'
  check '{"FOO": true, "BAR": null, "CFG": null}' "$@" -D FOO

  # arbitrary JSON values
  check '{"FOO": "bar", "BAR": ["x", "y"], "CFG": {"FAMILY": "gnu"}}' "$@" \
        -DFOO='"bar"' -DBAR='["x", "y"]' -DCFG='{"FAMILY": "gnu"}'

  # latest wins, across both forms
  check '{"FOO": false, "BAR": "y", "CFG": null}' "$@" \
        -DFOO -DBAR='"x"' -D'{"BAR": "y", "FOO": true}' -DFOO=false

  # invalid values are rejected
  for bad in 'FOO=bar' 'FOO=' '=true' '{"FOO"' '{'
  do
    if "$@" -D"${bad}" -o "${OUTDIR}" 2>"${TEST_TMPDIR}/log"
    then
      echo "-D${bad} unexpectedly accepted"
      exit 1
    fi
    cat "${TEST_TMPDIR}/log"
  done
  "$@" -DFOO=bar -o "${OUTDIR}" 2>&1 | grep -F -- "-DFOO='\"bar\"'"
done

echo DONE
