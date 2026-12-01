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

# The subcommand `jst lock` is handed over to the executable `jst-lock`,
# searched for next to jst and in PATH. Unknown subcommands are not.

set -eu

TOOL=$(realpath ./bin/tool-under-test)
MR_TOOL=$(realpath ./bin/mr-tool-under-test)
LOG="${TEST_TMPDIR}/log"

# jst itself, in a directory of its own, so that its sibling can be tested
mkdir -p jstdir pathdir
cp "${MR_TOOL}" jstdir/jst
JST=$(realpath jstdir/jst)
export PATH=$(realpath pathdir):${PATH}

echo === built-in lock is listed in the help ===
"${JST}" --help > "${LOG}" 2>&1
cat "${LOG}"
grep -E '^ +lock ' "${LOG}"

echo === built-in lock without jst-lock is reported ===
set +e
env PATH="$(realpath pathdir)" "${JST}" lock > "${LOG}" 2>&1
rc=$?
set -e
cat "${LOG}"
[ ${rc} -ne 0 ]
grep -F "Subcommand 'lock' requires executable 'jst-lock'" "${LOG}"

cat > jstdir/jst-lock <<'EOF'
#!/bin/sh
printf 'jst-lock:'
printf ' [%s]' "$@"
echo
exit 3
EOF
chmod 755 jstdir/jst-lock

echo === built-in lock calls jst-lock, arguments passed unchanged ===
set +e
"${JST}" lock --help 'x y' -C repos.in.json > "${LOG}" 2>&1
rc=$?
set -e
cat "${LOG}"
[ ${rc} -eq 3 ]
grep -F 'jst-lock: [--help] [x y] [-C] [repos.in.json]' "${LOG}"

echo === built-in lock without arguments ===
set +e
"${JST}" lock > "${LOG}" 2>&1
rc=$?
set -e
cat "${LOG}"
[ ${rc} -eq 3 ]
grep -Fx 'jst-lock: []' "${LOG}"

echo === options of jst before built-in lock are rejected ===
set +e
"${JST}" --norc lock > "${LOG}" 2>&1
rc=$?
set -e
cat "${LOG}"
[ ${rc} -ne 0 ]
grep -F "does not support any options before external subcommand 'lock'" \
     "${LOG}"
grep -F -- '--norc' "${LOG}"
! grep 'jst-lock:' "${LOG}"

echo === unknown options are still reported ===
for cmd in build lock; do
  set +e
  "${JST}" --no-such-option ${cmd} > "${LOG}" 2>&1
  rc=$?
  set -e
  cat "${LOG}"
  [ ${rc} -ne 0 ]
  grep -- '--no-such-option' "${LOG}"
  ! grep 'jst-lock:' "${LOG}"
done

echo === unknown subcommands are not handed over ===
cat > jstdir/jst-foo <<'EOF'
#!/bin/sh
echo SHOULD NOT RUN
EOF
chmod 755 jstdir/jst-foo
set +e
"${JST}" foo > "${LOG}" 2>&1
rc=$?
set -e
cat "${LOG}"
[ ${rc} -ne 0 ]
! grep 'SHOULD NOT RUN' "${LOG}"

echo === a subcommand is still required ===
set +e
"${JST}" > "${LOG}" 2>&1
rc=$?
set -e
cat "${LOG}"
[ ${rc} -ne 0 ]

echo === backend passthrough still works ===
"${JST}" backend --help > "${LOG}" 2>&1 || true
cat "${LOG}" | head -n 5
"${JST}" backend --norc --backend "${TOOL}" version > "${LOG}" 2>&1
cat "${LOG}"
grep '"version"' "${LOG}"

echo DONE
